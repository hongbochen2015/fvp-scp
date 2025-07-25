/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022-2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      Message Handling Unit 3 (MHU3) Device Driver.
 */

#include <internal/mhu3.h>

#include <mod_mhu3.h>

#ifdef BUILD_HAS_MOD_TIMER
#    include <mod_timer.h>
#endif

#include <mod_transport.h>

#include <fwk_id.h>
#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_status.h>
#include <fwk_string.h>

#include <stddef.h>
#include <stdint.h>

/*
 * Maximum number doorbell channels.
 *
 * MHUv3 architecture supports up to 128 channels but
 * only few channels are expected to be configured on
 * a typical platform for communication between
 *    SCP <---> MCP
 *    SCP <---> RSS
 *    SCP <---> AP
 *    SCP <---> LCPn
 */
#define MHU_DOORBELL_CHANNEL_COUNT_MAX 6

/* MHU channel context */
struct mhu3_channel_ctx {
    /* ID of the transport channel the MHUv3 channel is bound to */
    fwk_id_t transport_id;
    /* Indicates whether the transport channel is bound to the MHUv3 channel */
    bool transport_id_bound;
    /* Transport API */
    const struct mod_transport_driver_input_api *transport_api;
    /*! Fast Channel Callback Parameter */
    uintptr_t callback_param;
    /*! Fast Channel Callback on isr */
    void (*callback)(uintptr_t param);
};

/* MHU device context */
struct mhu3_device_ctx {
    /* Pointer to the device configuration */
    const struct mod_mhu3_device_config *config;
    /* Table of channel contexts */
    struct mhu3_channel_ctx *channel_ctx_table;
    /* Number of channels (represented by sub-elements) */
    unsigned int channels_count;
#ifdef BUILD_HAS_MOD_TIMER
    /*! Timer API */
    const struct mod_timer_api *timer_api;
#endif
};

/* MHU context */
struct mod_mhu3_ctx {
    /* Table of device contexts */
    struct mhu3_device_ctx *device_ctx_table;
    /* Number of devices in the device context table */
    unsigned int device_count;
    // Data for IMPDEF MCP multiple notif

    /* Buffer holding TDCR to be sent */
    uint32_t *buffer;

    /* How many messages do we need to send */
    uint32_t outgoing_msg;

    /* How many did we send */
    uint32_t sent_msg;

    /* Which slot do we use ? SCP <-> MCP */
    fwk_id_t slot_id;

    /* Remaining payload */
    size_t remaining_payload;
};

struct channel_status_data {
    /* Pointer to channel status register */
    const volatile uint32_t *st_reg;
    /* Channel flag position */
    uint32_t position;
};

static void mhu2_continue_message(
    uint32_t *buffer,
    fwk_id_t slot_id,
    size_t remaining_payload);

static struct mod_mhu3_ctx mhu3_ctx;

static void mhu3_isr(void)
{
    int status;
    unsigned int interrupt;
    unsigned int device_idx;
    struct mhu3_device_ctx *device_ctx;
    struct mod_mhu3_channel_config *channel;
    struct mhu3_channel_ctx *channel_ctx;
    struct mhu3_mbx_reg *mbx_reg;
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg;
    unsigned int pending = 0U;

    // FWK_LOG_CRIT("mhu3_isr\n");
    status = fwk_interrupt_get_current(&interrupt);
    if (status != FWK_SUCCESS) {
        return;
    }

    for (device_idx = 0U; device_idx < mhu3_ctx.device_count; device_idx++) {
        device_ctx = &mhu3_ctx.device_ctx_table[device_idx];
        if (device_ctx->config->irq == interrupt) {
            break;
        }
    }

    if (device_idx >= mhu3_ctx.device_count) {
        return;
    }
    mbx_reg = (struct mhu3_mbx_reg *)device_ctx->config->in;
    /*
     * In case we need to use it for doorbell. This way we don't have to assign
     * it every time we have a doorbell channel inside the loop
     */
    mdbcw_reg = (struct mhu3_mbx_mdbcw_reg
                     *)((uint8_t *)mbx_reg + MHU3_MBX_MDBCW_PAGE_OFFSET);

    // FWK_LOG_CRIT("device idx %u\n", device_idx);
    // FWK_LOG_CRIT("DBCH INT ST %lu\n", mbx_reg->MBX_DBCH_INT_ST[0]);

    while (pending < device_ctx->channels_count) {
        channel = &(device_ctx->config->channels[pending]);
        channel_ctx = &(device_ctx->channel_ctx_table[pending]);
        switch (channel->type) {
        case MOD_MHU3_CHANNEL_TYPE_DBCH:
            /*
             * This implementation will not work if configured hardware(MHU3)
             * requires to support more than 32 doorbell channels.
             *
             * Status of the interrupts of doorbell channel
             * is read using MBX_DBCH_INT_ST<n> register where
             * n = 0..3, that is, each 32 bits of MBX_DBCH_INT_ST<n> will
             * indicate status of each corresponding doorbell channel
             * 0b1 indicates interrupt pending.
             *
             * NOTE: We only check MBX_DBCH_INT_ST[0] because
             * although MHUv3 supports upto 128 channels, it is not
             * expected hardware to be configured more than 32 channels.
             */
            // FWK_LOG_CRIT("mbx channel is %u\n", channel->dbch.mbx_channel);
            //  We need this to work like MHU2 -- verify each bit of the
            //  doorbell channel 0 is A2P 1 is P2A 2 is custom to send a message
            //  in chunks Just to make sure, we only do this for MCP-SCP MHU --
            //  device idx 2
            if (device_idx == 2) {
                unsigned int slot;
                slot = __builtin_ctz(
                    mdbcw_reg[channel->dbch.mbx_channel].MDBCW_ST);
                if (slot == channel->dbch.mbx_flag_pos) { // Clear IRQ 0 or 1
                    mdbcw_reg[channel->dbch.mbx_channel].MDBCW_CLR |=
                        (1UL << channel->dbch.mbx_flag_pos);
                    if (channel_ctx->transport_id_bound) { // FWK_LOG_CRIT("transport_id_bound
                                                           // device 2\n");
                        channel_ctx->transport_api->signal_message(
                            channel_ctx->transport_id);
                    }
                }

                // if slot == 2, we want the last pass to do
                // mhu2_continue_message
                if ((slot == 2) &&
                    (pending == device_ctx->channels_count - 1)) {
                    mhu2_continue_message(
                        mhu3_ctx.buffer,
                        mhu3_ctx.slot_id,
                        mhu3_ctx.remaining_payload);
                    mdbcw_reg[channel->dbch.mbx_channel].MDBCW_CLR |=
                        (1UL << slot);
                }

                break;
            }

            if (((1u << channel->dbch.mbx_channel) &
                 mbx_reg->MBX_DBCH_INT_ST[0]) != 0u) {
                /*
                 * Clear Doorbell flag, we should clear only the flag(bit) which
                 * is set. However, we are using only one flag(bit) of
                 * corresponding doorbell channel for communication.
                 */

                mdbcw_reg[channel->dbch.mbx_channel].MDBCW_CLR |=
                    (1UL << channel->dbch.mbx_flag_pos);
                if (channel_ctx->transport_id_bound) {
                    // FWK_LOG_CRIT("transport_id_bound\n");
                    channel_ctx->transport_api->signal_message(
                        channel_ctx->transport_id);
                }
            }
            break;

        case MOD_MHU3_CHANNEL_TYPE_FCH:
            if (((mbx_reg->MBX_FCH_GRP_INT_ST[channel->fch.grp_num] >>
                  channel->fch.idx) &
                 1u) != 0u) {
                channel_ctx = &(device_ctx->channel_ctx_table[pending]);
                /*
                 * We only check for whether the callback is NULL as the
                 * register callback function checks for both callback and
                 * callback_param before registering so that we can save a few
                 * cycles here.
                 */
                if (channel_ctx->callback != NULL) {
                    channel_ctx->callback(channel_ctx->callback_param);
                }
            }
            break;

        default:
            break;
        }
        pending++;
    }
}

static bool is_channel_free(void *channel_data)
{
    bool status = false;
    struct channel_status_data *channel_stat = channel_data;

    if ((*channel_stat->st_reg & channel_stat->position) == 0) {
        status = true;
    } else {
        FWK_LOG_DEBUG("[MHU3] channel busy");
    }

    return status;
}

static int mhu3_raise_interrupt(fwk_id_t ch_id)
{
    int status;
    struct mhu3_device_ctx *device_ctx;
    unsigned int ch_idx;
    struct mhu3_pbx_reg *pbx_reg;
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg;
    struct mod_mhu3_channel_config *channel;
    struct mod_mhu3_dbch_config *dbch_channel;
    struct channel_status_data channel_stat;

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(ch_id)];
    ch_idx = fwk_id_get_sub_element_idx(ch_id);
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;
    channel = &(device_ctx->config->channels[ch_idx]);

    // FWK_LOG_CRIT("mhu3_raise_interrupt ch_idx %u\n", ch_idx);
    switch (channel->type) {
    case MOD_MHU3_CHANNEL_TYPE_DBCH:
        pdbcw_reg = (struct mhu3_pbx_pdbcw_reg
                         *)((uint8_t *)pbx_reg + MHU3_PBX_PDBCW_PAGE_OFFSET);
        dbch_channel = &(channel->dbch);
        channel_stat.st_reg = &pdbcw_reg[dbch_channel->pbx_channel].PDBCW_ST;
        channel_stat.position = 0x1u << dbch_channel->pbx_flag_pos;

        // FWK_LOG_CRIT("st_reg %lu position %lu\n", *channel_stat.st_reg,
        // channel_stat.position);
        /*
         * We can use up to 32 flags(bits) per channels for 32 events, however
         * we are using only 1 flag(bit) per channel
         */
#ifdef BUILD_HAS_MOD_TIMER
        status = device_ctx->timer_api->wait(
            device_ctx->config->timer_id,
            device_ctx->config->resp_wait_timeout_us,
            is_channel_free,
            (void *)&channel_stat);

        if (status != FWK_SUCCESS) {
            return FWK_E_TIMEOUT;
        }
#else
        if (!is_channel_free(&channel_stat)) {
            return FWK_E_STATE;
        }
#endif

        // FWK_LOG_CRIT("raising IRQ channel %u flag %u\n",
        // dbch_channel->pbx_channel, dbch_channel->pbx_flag_pos);
        pdbcw_reg[dbch_channel->pbx_channel].PDBCW_SET |= 0x1u
            << dbch_channel->pbx_flag_pos;
        status = FWK_SUCCESS;
        break;

    default:
        status = FWK_E_PARAM;
        break;
    }

    return status;
}

#ifdef BUILD_HAS_FAST_CHANNELS

static int mhu3_get_fch_address(
    fwk_id_t fch_id,
    struct mod_transport_fast_channel_addr *fch_addr)
{
    int status = FWK_E_PARAM;
    unsigned int ch_idx, fch_offset;
    struct mhu3_device_ctx *device_ctx;
    struct mhu3_pbx_reg *pbx_reg, *pbx_reg_target;
    struct mhu3_mbx_reg *mbx_reg, *mbx_reg_target;
    uintptr_t fcw_regs, fcw_regs_target;
    struct mod_mhu3_channel_config *channel;
    struct mod_mhu3_fc_config *fch_channel;
    uint32_t fch_cfg0;

    if (!fwk_module_is_valid_sub_element_id(fch_id) || (fch_addr == NULL)) {
        return status;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(fch_id)];
    ch_idx = fwk_id_get_sub_element_idx(fch_id);
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;
    mbx_reg = (struct mhu3_mbx_reg *)device_ctx->config->in;

    pbx_reg_target = (struct mhu3_pbx_reg *)device_ctx->config->out_target;
    mbx_reg_target = (struct mhu3_mbx_reg *)device_ctx->config->in_target;

    channel = &(device_ctx->config->channels[ch_idx]);

    switch (channel->type) {
    case MOD_MHU3_CHANNEL_TYPE_FCH:
        fch_channel = &(channel->fch);
        if (fch_channel->direction == MOD_MHU3_FCH_DIR_OUT) {
            fcw_regs = (uintptr_t)pbx_reg + MHU3_PBX_PFCW_PAGE_OFFSET;
            fcw_regs_target =
                (uintptr_t)mbx_reg_target + MHU3_MBX_MDFCW_PAGE_OFFSET;
            fch_cfg0 = pbx_reg->PBX_FCH_CFG0;

            status = FWK_SUCCESS;
        } else if (fch_channel->direction == MOD_MHU3_FCH_DIR_IN) {
            fcw_regs = (uintptr_t)mbx_reg + MHU3_MBX_MDFCW_PAGE_OFFSET;
            fcw_regs_target =
                (uintptr_t)pbx_reg_target + MHU3_PBX_PFCW_PAGE_OFFSET;
            fch_cfg0 = mbx_reg->MBX_FCH_CFG0;

            status = FWK_SUCCESS;
        }

        if (status == FWK_SUCCESS) {
            fch_offset = fch_channel->idx +
                fch_channel->grp_num *
                    MHU3_MASKED_RECOVER(
                        fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_PER_GRP_MASK,
                        MHU3_FCH_CFG0_NUM_FCH_PER_GRP_BITSTART,
                        MHU3_FCH_CFG0_NUM_FCH_PER_GRP_LEN);
            fch_addr->length = (MHU3_MASKED_RECOVER(
                                    fch_cfg0 & MHU3_FCH_CFG0_FCH_WS_MASK,
                                    MHU3_FCH_CFG0_FCH_WS_BITSTART,
                                    MHU3_FCH_CFG0_FCH_WS_LEN) == FCH_WS_32BIT) ?
                sizeof(uint32_t) :
                sizeof(uint64_t);
            fch_offset *= fch_addr->length;
            fch_addr->local_view_address = fcw_regs + fch_offset;
            fch_addr->target_view_address = fcw_regs_target + fch_offset;
        }

        break;

    default:
        break;
    }

    return status;
}

static int mhu3_get_fch_interrupt_type(
    fwk_id_t fch_id,
    enum mod_transport_fch_interrupt_type *fch_interrupt_type)
{
    struct mhu3_device_ctx *device_ctx;
    struct mod_mhu3_channel_config *channel;
    unsigned int ch_idx;

    if (!fwk_module_is_valid_sub_element_id(fch_id) ||
        (fch_interrupt_type == NULL)) {
        return FWK_E_PARAM;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(fch_id)];
    ch_idx = fwk_id_get_sub_element_idx(fch_id);
    channel = &(device_ctx->config->channels[ch_idx]);

    if (channel->type != MOD_MHU3_CHANNEL_TYPE_FCH) {
        return FWK_E_PARAM;
    }

    *fch_interrupt_type = MOD_TRANSPORT_FCH_INTERRUPT_TYPE_HW;

    return FWK_SUCCESS;
}

static int mhu3_fch_register_callback(
    fwk_id_t fch_id,
    uintptr_t param,
    void (*fch_callback)(uintptr_t param))
{
    struct mhu3_device_ctx *device_ctx;
    unsigned int ch_idx;
    struct mhu3_channel_ctx *channel_ctx;

    if ((fch_callback == NULL) || ((void *)param == NULL)) {
        return FWK_E_PARAM;
    }

    if (!fwk_module_is_valid_sub_element_id(fch_id)) {
        return FWK_E_PARAM;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(fch_id)];
    ch_idx = fwk_id_get_sub_element_idx(fch_id);
    channel_ctx = &(device_ctx->channel_ctx_table[ch_idx]);
    channel_ctx->callback = fch_callback;
    channel_ctx->callback_param = param;

    return FWK_SUCCESS;
}

#endif

/*
 * transport module driver API
 */

static void mhu2_continue_message(
    uint32_t *buffer,
    fwk_id_t slot_id,
    size_t remaining_payload)
{
    struct mhu3_pbx_reg *pbx_reg;
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg;
    struct mhu3_device_ctx *device_ctx;
    uint8_t channel_count;
    uint8_t db_ch = 0, ch = 0;
    uint32_t buffer_idx = 0;

    // FWK_LOG_CRIT("mh2_continue_message remaining %d\n", remaining_payload);

    device_ctx =
        &mhu3_ctx.device_ctx_table
             [2 /*fwk_id_get_element_idx(device_id)*/]; // hardcode for now
    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    /* Get a pointer to MHUv3 send register */
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;
    pdbcw_reg = (struct mhu3_pbx_pdbcw_reg
                     *)((uint8_t *)pbx_reg + MHU3_PBX_PDBCW_PAGE_OFFSET);

    /* Read the number of channels implemented */
    channel_count = pbx_reg->PBX_DBCH_CFG0 & 0xFF;

    /* We can send channel_count - 1 u32 every message */
    buffer_idx = (channel_count - 1) * mhu3_ctx.sent_msg;

    /* Turn on receiver */

    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    // This is the case on the last outgoing message -- we do not
    // necessarily use all registers
    if ((channel_count - 1) > (int)(remaining_payload / sizeof(uint32_t)))
        channel_count = remaining_payload / sizeof(uint32_t) + 1;
    /* Copy the in-band message to the message status registers */
    for (uint8_t idx = 0; ch < channel_count; ch++) {
        /* Skip the doorbell channel */
        if (ch == db_ch)
            continue;

        // FWK_LOG_CRIT("send->channel[%u].STAT_SET =0x%lx\n", ch,
        // buffer[buffer_idx + idx]);
        pdbcw_reg[ch].PDBCW_SET = buffer[buffer_idx + idx];
        idx++;
    }

    mhu3_ctx.sent_msg++;
    if (mhu3_ctx.sent_msg !=
        mhu3_ctx.outgoing_msg) // Still need to send messages
        // DB register does not send any info
        mhu3_ctx.remaining_payload -= (channel_count - 1) * sizeof(uint32_t);
    else { // Finished, clean up
        fwk_mm_free(mhu3_ctx.buffer);
        mhu3_ctx.outgoing_msg = 0;
        mhu3_ctx.sent_msg = 0;
        mhu3_ctx.slot_id = FWK_ID_NONE;
        mhu3_ctx.remaining_payload = 0;
    }

    pdbcw_reg[db_ch].PDBCW_SET = 1 << 2;
}

static int mhu2_split_and_send_message(
    struct mod_transport_buffer *message,
    fwk_id_t slot_id)
{
    struct mhu3_pbx_reg *pbx_reg;
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg;
    struct mhu3_device_ctx *device_ctx;
    uint8_t channel_count;
    size_t payload_size;
    uint8_t db_ch = 0, ch = 0;
    uint32_t *msg_ptr;

    device_ctx =
        &mhu3_ctx.device_ctx_table
             [2 /*fwk_id_get_element_idx(device_id)*/]; // hardcode for now
    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    /* Get pointer to the message to be sent */
    msg_ptr = (uint32_t *)message;

    /* Get a pointer to MHUv3 send register */
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;
    pdbcw_reg = (struct mhu3_pbx_pdbcw_reg
                     *)((uint8_t *)pbx_reg + MHU3_PBX_PDBCW_PAGE_OFFSET);

    /* Calculate the size of the payload */
    payload_size = message->length - sizeof(message->message_header);

    /* Read the number of channels implemented */
    channel_count = pbx_reg->PBX_DBCH_CFG0 & 0xFF;

    // How many messages do we need to send
    mhu3_ctx.outgoing_msg =
        (payload_size / sizeof(uint32_t) + 7) / (channel_count - 1);
    // If not exact multiple, send 1 more message
    if ((payload_size / sizeof(uint32_t) + 7) % (channel_count - 1))
        mhu3_ctx.outgoing_msg++;

    mhu3_ctx.sent_msg = 0;
    mhu3_ctx.buffer =
        fwk_mm_calloc(7 + payload_size / sizeof(uint32_t), sizeof(uint32_t));
    mhu3_ctx.slot_id = slot_id;
    mhu3_ctx.remaining_payload = payload_size + 7 * sizeof(uint32_t);
    fwk_str_memcpy(mhu3_ctx.buffer, message, mhu3_ctx.remaining_payload);

    /* Turn on receiver */

    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    /* Copy the in-band message to the message status registers */
    for (uint8_t idx = 0; ch < (9 /*min_channels_required*/ - 1); ch++) {
        /* Skip the doorbell channel */
        if (ch == db_ch)
            continue;

        // FWK_LOG_CRIT("send->channel[%u].STAT_SET =0x%lx\n", ch,
        // msg_ptr[idx]);
        pdbcw_reg[ch].PDBCW_SET = msg_ptr[idx];
        idx++;
    }

    /*
     * If we have payload to be sent, copy the payload to message status
     * registers.
     */
    if (payload_size != 0) {
        for (uint8_t payload_idx = 0; payload_idx < channel_count - ch;
             payload_idx++) {
            /* Skip the doorbell channel */
            if ((ch + payload_idx) == db_ch)
                continue;

            // FWK_LOG_CRIT("send->channel[%u].STAT_SET =0x%lx\n", payload_idx +
            // ch, message->payload[payload_idx]);
            pdbcw_reg[payload_idx + ch].PDBCW_SET =
                message->payload[payload_idx];
        }
    }

    /* Receiver no longer required */

    // Update data for mhu2_continue_message()
    mhu3_ctx.remaining_payload -= (channel_count - 1) * sizeof(uint32_t);
    // FWK_LOG_CRIT("ctx.remaining_payload %d\n", mhu3_ctx.remaining_payload);
    mhu3_ctx.sent_msg++;

    return FWK_SUCCESS;
}

static int mhu2_send_message(
    struct mod_transport_buffer *message,
    fwk_id_t slot_id)
{
    struct mhu3_pbx_reg *pbx_reg;
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg;
    struct mhu3_device_ctx *device_ctx;
    uint8_t channel_count;
    size_t payload_size;
    uint8_t db_ch = 0, ch = 0;
    uint8_t channels_used_for_payload = 0;
    uint32_t *msg_ptr;

    // FWK_LOG_CRIT("mhu2_send_message\n");
    device_ctx =
        &mhu3_ctx.device_ctx_table
             [2 /*fwk_id_get_element_idx(device_id)*/]; // hardcode for now
    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    /* Get pointer to the message to be sent */
    msg_ptr = (uint32_t *)message;

    /* Get a pointer to MHUv3 send register */
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;
    pdbcw_reg = (struct mhu3_pbx_pdbcw_reg
                     *)((uint8_t *)pbx_reg + MHU3_PBX_PDBCW_PAGE_OFFSET);

    /* Calculate the size of the payload */
    payload_size = message->length - sizeof(message->message_header);

    /* Calculate the number of channels required for payload */
    if (payload_size) {
        channels_used_for_payload =
            payload_size / 4 /*MHU_CHANNEL_STATUS_REGISTER_WIDTH*/;
    }

    /* Read the number of channels implemented */
    channel_count = pbx_reg->PBX_DBCH_CFG0 & 0xFF;

    // FWK_LOG_CRIT("channel_count %u channels_used_for_payload %u\n",
    // channel_count, channels_used_for_payload);
    /* Check if minimum number of MHUv2 channels are available */
    if (channel_count <
        (9 /*min_channels_required */ + channels_used_for_payload)) {
        // FWK_LOG_INFO(
        //     "[MHUv2] ERROR! Message length exceeds the number of MHUv2"
        //     "channels available");
        // return FWK_E_SUPPORT;
        // How many messages do we need to send to fit all data?
        return mhu2_split_and_send_message(message, slot_id);
    }
    // If round 0, same code as before
    // if round 1 ++, skip min_channels and just use as data.

    /* Turn on receiver */

    /* Get the channel used for doorbell */
    db_ch = 0 /*channel_ctx->config->channel*/; // hardcode for now

    /* Copy the in-band message to the message status registers */
    for (uint8_t idx = 0; ch < (9 /*min_channels_required*/ - 1); ch++) {
        /* Skip the doorbell channel */
        if (ch == db_ch)
            continue;

        // FWK_LOG_CRIT("pdbcw_reg[%u].PDBCW_SET = 0x%lx\n", ch, msg_ptr[idx]);
        pdbcw_reg[ch].PDBCW_SET = msg_ptr[idx];
        idx++;
    }

    /*
     * If we have payload to be sent, copy the payload to message status
     * registers.
     */
    if (payload_size != 0) {
        for (uint8_t payload_idx = 0; payload_idx <
             (payload_size / 4 /*MHU_CHANNEL_STATUS_REGISTER_WIDTH*/);
             payload_idx++) {
            /* Skip the doorbell channel */
            if ((ch + payload_idx) == db_ch)
                continue;

            // FWK_LOG_CRIT("pdbcw_reg[%u].PDBCW_SET = 0x%lx\n", payload_idx +
            // ch, message->payload[payload_idx]);
            pdbcw_reg[payload_idx + ch].PDBCW_SET =
                message->payload[payload_idx];
        }
    }

    return FWK_SUCCESS;
}

static int mhu2_get_message(
    struct mod_transport_buffer *message,
    fwk_id_t slot_id)
{
    struct mhu3_mbx_reg *mbx_reg;
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg;
    struct mhu3_device_ctx *device_ctx;
    // unsigned int device_idx;
    size_t payload_size;
    uint8_t db_ch = 0, ch = 0;
    uint32_t *msg_ptr;

    // FWK_LOG_CRIT("mhu3_get_message\n");
    device_ctx =
        &mhu3_ctx.device_ctx_table
             [2 /*fwk_id_get_element_idx(device_id)*/]; // hardcode for now
    /* Get the channel used for doorbell */
    //    db_ch = channel_ctx->config->channel;

    /* Get a pointer to buffer */
    msg_ptr = (uint32_t *)message;

    /* Get a pointer to MHUv3 receive register */
    mbx_reg = (struct mhu3_mbx_reg *)device_ctx->config->in;
    mdbcw_reg = (struct mhu3_mbx_mdbcw_reg
                     *)((uint8_t *)mbx_reg + MHU3_MBX_MDBCW_PAGE_OFFSET);

    // FWK_LOG_CRIT("mbx_reg at %p mdbcw_reg at %p\n", (void *)mbx_reg, (void
    // *)mdbcw_reg);

    /* Copy the in-band message from message status registers */
    for (uint8_t idx = 0; ch < (9 /*min_channels_required*/ - 1); ch++) {
        /* Skip doorbell channel */
        if (ch == db_ch)
            continue;

        msg_ptr[idx++] = mdbcw_reg[ch].MDBCW_ST;
        // FWK_LOG_CRIT("msg_ptr[%u].MDBCW_ST = 0x%lx\n", idx - 1, msg_ptr[idx -
        // 1]);
        /* Clear the message status register */
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }

    /* Calculate size of the received payload */
    payload_size = message->length - sizeof(message->message_header);
    // payload_size = 0;

    /* If payload is present, copy it from the message status registers */
    if (payload_size != 0) {
        for (uint8_t payload_idx = 0; payload_idx <
             (payload_size / 4 /*MHU_CHANNEL_STATUS_REGISTER_WIDTH*/);
             payload_idx++) {
            /* Skip doorbell channel */
            if ((ch + payload_idx) == db_ch)
                continue;

            message->payload[payload_idx] =
                mdbcw_reg[payload_idx + ch].MDBCW_ST;

            // FWK_LOG_CRIT("msg_ptr[%u].MDBCW_ST = 0x%lx\n", payload_idx,
            // msg_ptr[payload_idx]);
            /* Clear the message status register */
            mdbcw_reg[payload_idx + ch].MDBCW_CLR = 0xffffffff;
        }
    }

    return FWK_SUCCESS;
}

static struct mod_transport_driver_api mhu3_mod_transport_driver_api = {
    .trigger_event = mhu3_raise_interrupt,
#ifdef BUILD_HAS_FAST_CHANNELS
    .get_fch_address = mhu3_get_fch_address,
    .get_fch_interrupt_type = mhu3_get_fch_interrupt_type,
    .fch_register_callback = mhu3_fch_register_callback,
#endif
    .send_message = mhu2_send_message,
    .get_message = mhu2_get_message,
};

/*
 * Framework handlers
 */

static int mhu3_init(
    fwk_id_t module_id,
    unsigned int device_count,
    const void *unused)
{
    if (device_count == 0U) {
        return FWK_E_PARAM;
    }

    mhu3_ctx.device_ctx_table =
        fwk_mm_calloc(device_count, sizeof(mhu3_ctx.device_ctx_table[0]));

    mhu3_ctx.device_count = device_count;

    return FWK_SUCCESS;
}

static int mhu3_device_init(
    fwk_id_t device_id,
    unsigned int sub_element_count,
    const void *data)
{
    int status = FWK_SUCCESS;
    struct mod_mhu3_device_config *config =
        (struct mod_mhu3_device_config *)data;
    struct mhu3_device_ctx *device_ctx;
    struct mhu3_mbx_reg *mbx_reg;
    struct mhu3_pbx_reg *pbx_reg;
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg;
    uint32_t fch_cfg0, ext_suprt;
    struct mod_mhu3_channel_config *channel;
    unsigned int channel_num;

    if ((config->in == 0u) && (config->out == 0u)) {
        return FWK_E_PARAM;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(device_id)];

    device_ctx->config = config;
    device_ctx->channels_count = sub_element_count;
    device_ctx->channel_ctx_table = fwk_mm_calloc(
        sub_element_count, sizeof(device_ctx->channel_ctx_table[0]));

    mbx_reg = (struct mhu3_mbx_reg *)device_ctx->config->in;
    pbx_reg = (struct mhu3_pbx_reg *)device_ctx->config->out;

    /*
     * Loop to verify that the desired Fast Channel Number and Group
     * are correct according to Hardware
     */
    for (channel_num = 0u; channel_num < sub_element_count; channel_num++) {
        channel = &(device_ctx->config->channels[channel_num]);
        if (channel->type == MOD_MHU3_CHANNEL_TYPE_FCH) {
            if (channel->fch.direction == MOD_MHU3_FCH_DIR_IN) {
                fch_cfg0 = mbx_reg->MBX_FCH_CFG0;
                ext_suprt = mbx_reg->MBX_FEAT_SPT0;
            } else {
                fch_cfg0 = pbx_reg->PBX_FCH_CFG0;
                ext_suprt = pbx_reg->PBX_FEAT_SPT0;
            }
            if (((ext_suprt & MHU3_FEAT_SPT0_FCE_SPT_MASK) == 0u) ||
                (channel->fch.grp_num >
                 MHU3_MASKED_RECOVER(
                     fch_cfg0 & MHU3_FCH_CFG0_NUM_FCG_MASK,
                     MHU3_FCH_CFG0_NUM_FCG_BITSTART,
                     MHU3_FCH_CFG0_NUM_FCG_LEN))) {
                status = FWK_E_PARAM;
                break;
            }
            if ((fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_PER_GRP_MASK) == 0u) {
                if (channel->fch.idx >
                    MHU3_MASKED_RECOVER(
                        fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_MASK,
                        MHU3_FCH_CFG0_NUM_FCH_BITSTART,
                        MHU3_FCH_CFG0_NUM_FCH_LEN)) {
                    status = FWK_E_PARAM;
                    break;
                }
            } else {
                if (channel->fch.idx >
                    MHU3_MASKED_RECOVER(
                        fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_PER_GRP_MASK,
                        MHU3_FCH_CFG0_NUM_FCH_PER_GRP_BITSTART,
                        MHU3_FCH_CFG0_NUM_FCH_PER_GRP_LEN)) {
                    status = FWK_E_PARAM;
                    break;
                }
                if ((channel->fch.grp_num ==
                     MHU3_MASKED_RECOVER(
                         fch_cfg0 & MHU3_FCH_CFG0_NUM_FCG_MASK,
                         MHU3_FCH_CFG0_NUM_FCG_BITSTART,
                         MHU3_FCH_CFG0_NUM_FCG_LEN)) &&
                    ((fch_cfg0 & MHU3_FCH_CFG0_NUM_FCG_MASK) != 0u)) {
                    /*
                     * Verify that the last Group contains an appropiate amounts
                     * of Channels.
                     */
                    if (channel->fch.idx >=
                        (MHU3_MASKED_RECOVER(
                             fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_MASK,
                             MHU3_FCH_CFG0_NUM_FCH_BITSTART,
                             MHU3_FCH_CFG0_NUM_FCH_LEN) -
                         (MHU3_MASKED_RECOVER(
                              fch_cfg0 & MHU3_FCH_CFG0_NUM_FCG_MASK,
                              MHU3_FCH_CFG0_NUM_FCG_BITSTART,
                              MHU3_FCH_CFG0_NUM_FCG_LEN) -
                          1u) *
                             MHU3_MASKED_RECOVER(
                                 fch_cfg0 & MHU3_FCH_CFG0_NUM_FCH_PER_GRP_MASK,
                                 MHU3_FCH_CFG0_NUM_FCH_PER_GRP_BITSTART,
                                 MHU3_FCH_CFG0_NUM_FCH_PER_GRP_LEN))) {
                        status = FWK_E_PARAM;
                        break;
                    }
                }
            }
        }
    }
    // INBAND
    mdbcw_reg = (struct mhu3_mbx_mdbcw_reg
                     *)((uint8_t *)mbx_reg + MHU3_MBX_MDBCW_PAGE_OFFSET);

    channel_num = mbx_reg->MBX_DBCH_CFG0 & 0xFF;
    // FWK_LOG_CRIT("MBX %u has %u doorbell channels\n",
    // fwk_id_get_element_idx(device_id), channel_num); FWK_LOG_CRIT("PBX %u has
    // %lu doorbell channels\n", fwk_id_get_element_idx(device_id),
    // pbx_reg->PBX_DBCH_CFG0 & 0xFF);
    if (fwk_id_get_element_idx(device_id) >= 2) { // HACK, for MCP
        // FWK_LOG_CRIT("Masking MHU\n");
        for (uint8_t ch = 0; ch < channel_num; ch++) {
            /* Skip the channel used for doorbell */
            if (ch == 0) // Doorbell is channel 0
                continue;

            /*
             * Set channel mask.
             *
             * Masked channels don't generate interrupt when data is written
             * to them.
             */
            mdbcw_reg[ch].MDBCW_MSK_SET = 0xffffffff;
        }
    }

    return status;
}

static int mhu3_bind(fwk_id_t id, unsigned int round)
{
    int status;
    struct mhu3_device_ctx *device_ctx;
    struct mhu3_channel_ctx *channel_ctx;
    unsigned int channel_idx;

    if ((round == 1) && fwk_id_is_type(id, FWK_ID_TYPE_ELEMENT)) {
        // FWK_LOG_CRIT("mhu3 bind id %u\n", fwk_id_get_element_idx(id));
        device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(id)];

#ifdef BUILD_HAS_MOD_TIMER
        /* Bind to timer API */
        status = fwk_module_bind(
            device_ctx->config->timer_id,
            FWK_ID_API(FWK_MODULE_IDX_TIMER, MOD_TIMER_API_IDX_TIMER),
            &device_ctx->timer_api);

        if (status != FWK_SUCCESS) {
            return status;
        }

        if (device_ctx->timer_api->wait == NULL) {
            return FWK_E_DATA;
        }
#endif
        for (channel_idx = 0; channel_idx < device_ctx->channels_count;
             channel_idx++) {
            channel_ctx = &device_ctx->channel_ctx_table[channel_idx];
            if (channel_ctx->transport_id_bound) {
                // FWK_LOG_CRIT("mhu3 module_bind channel %u\n", channel_idx);
                status = fwk_module_bind(
                    channel_ctx->transport_id,
                    FWK_ID_API(
                        FWK_MODULE_IDX_TRANSPORT,
                        MOD_TRANSPORT_API_IDX_DRIVER_INPUT),
                    &channel_ctx->transport_api);

                if (status != FWK_SUCCESS) {
                    /* Unable to bind back to TRANSPORT channel */
                    fwk_unexpected();
                    return status;
                }
            }
        }
    }

    return FWK_SUCCESS;
}

static int mhu3_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    enum mod_mhu3_api_idx api_id_type;
    struct mhu3_device_ctx *device_ctx;
    struct mhu3_channel_ctx *channel_ctx;
    unsigned int ch_idx;

    if (!fwk_id_is_type(target_id, FWK_ID_TYPE_SUB_ELEMENT)) {
        /*
         * Something tried to bind to the module or an element. Only binding to
         * a slot (sub-element) is allowed.
         */
        fwk_unexpected();
        return FWK_E_ACCESS;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(target_id)];
    ch_idx = fwk_id_get_sub_element_idx(target_id);

    channel_ctx = &(device_ctx->channel_ctx_table[ch_idx]);
    api_id_type = (enum mod_mhu3_api_idx)fwk_id_get_api_idx(api_id);

    // FWK_LOG_CRIT("mhu3_process_bind_request for device %u sub elem id %u\n",
    // fwk_id_get_element_idx(target_id), ch_idx);
    switch (api_id_type) {
    case MOD_MHU3_API_IDX_TRANSPORT_DRIVER:
        channel_ctx->transport_id = source_id;
        channel_ctx->transport_id_bound = true;
        *api = &mhu3_mod_transport_driver_api;
        break;

    default:
        /* Invalid config */
        fwk_unexpected();
        return FWK_E_PARAM;
    }

    return FWK_SUCCESS;
}

static int mhu3_start(fwk_id_t id)
{
    int status;
    unsigned int i;
    struct mhu3_device_ctx *device_ctx;
    struct mhu3_pbx_reg *pbx;
    struct mhu3_mbx_reg *mbx;

    if (fwk_id_get_type(id) == FWK_ID_TYPE_MODULE) {
        return FWK_SUCCESS;
    }

    device_ctx = &mhu3_ctx.device_ctx_table[fwk_id_get_element_idx(id)];

    pbx = (struct mhu3_pbx_reg *)device_ctx->config->out;
    mbx = (struct mhu3_mbx_reg *)device_ctx->config->in;
    if (pbx != NULL) {
        pbx->PBX_CTRL |= MHU3_OP_REQ;
    }
    if (mbx != NULL) {
        mbx->MBX_CTRL |= MHU3_OP_REQ;
    }

    status = fwk_interrupt_set_isr(device_ctx->config->irq, &mhu3_isr);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_interrupt_enable(device_ctx->config->irq);
    if (status != FWK_SUCCESS) {
        return status;
    }

    for (i = 0u; i < device_ctx->channels_count; i++) {
        if (device_ctx->config->channels[i].type == MOD_MHU3_CHANNEL_TYPE_FCH) {
            mbx->MBX_FCH_CTRL |= SCP_MHU3_MBX_INT_EN;
            mbx->MBX_FCG_INT_EN |= 1u
                << device_ctx->config->channels[i].fch.grp_num;
        }
    }

    return FWK_SUCCESS;
}

/* MHU module definition */
const struct fwk_module module_mhu3 = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .api_count = (unsigned int)MOD_MHU3_API_IDX_COUNT,
    .init = mhu3_init,
    .element_init = mhu3_device_init,
    .bind = mhu3_bind,
    .start = mhu3_start,
    .process_bind_request = mhu3_process_bind_request,
};
