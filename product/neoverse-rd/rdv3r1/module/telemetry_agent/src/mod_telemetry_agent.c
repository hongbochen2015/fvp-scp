/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021-2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <internal/telemetry_agent.h>
#include <mcp_cfgd_timer.h>

#include <mod_telemetry_agent.h>
#include <mod_timer.h>

#include <fwk_core.h>
#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_status.h>
#define MOD_NAME "[TELEMETRY_AGENT] "

fwk_id_t telemetry_agent_alarm_id =
    FWK_ID_SUB_ELEMENT_INIT(FWK_MODULE_IDX_TIMER, 0, RD_ALARM_TELEMETRY_AGENT);

/* Forward Declarations */
static int setup_mhu3_isr(void);
static int send_scmi_inband_command(bool tele_enable);

struct scmi_shared_memory {
    uint32_t reserved0;
    volatile uint32_t status;
    uint64_t reserved1;
    uint32_t flags;
    volatile uint32_t length; /* message_header + payload */
    uint32_t message_header;
    uint32_t payload[];
};
static int __attribute__((unused))
mhu2_get_message(struct scmi_shared_memory *message);
static int __attribute__((unused)) mhu2_continue_message(uint32_t *payload);

/* MCP Platform context */
struct telemetry_agent_ctx {
    /* MCP Receive IRQ */
    uint32_t irq;
    /* Pointer to send register set */
    struct mhu3_pbx_reg *send;
    /* Pointer to receive register set */
    struct mhu3_mbx_reg *recv;
    /* Pointers to channel-specific register sets */
    struct mhu2_send_channel_reg *send_channel;
    struct mhu2_recv_channel_reg *recv_channel;
    /* Alaram module APIs. */
    const struct mod_timer_alarm_api *alarm_api;
    /* Message Buffer */
    // Same as mod_transport_buffer
    struct scmi_shared_memory *message;

    unsigned int payload_idx;

    unsigned int num_dwords;

    /* mhu2_continue_message() */
    size_t remaining_payload;
};

struct telemetry_agent_ctx *ctx;
static int mod_telemetry_agent_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *data)
{
    struct mod_telemetry_agent_config *config =
        (struct mod_telemetry_agent_config *)data;
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg;
    uint8_t channel_num;

    /* No elements support */
    if (element_count > 0)
        return FWK_E_DATA;
    ctx = fwk_mm_alloc(1, sizeof(struct telemetry_agent_ctx));
    if (!ctx) {
        return FWK_E_NOMEM;
    }
    ctx->irq = (uint32_t)config->irq;
    ctx->send = (struct mhu3_pbx_reg *)config->send;
    ctx->recv = (struct mhu3_mbx_reg *)config->recv;
    /*
     * Mask the channels used for transferring in-band messages.
     * Only the doorbell channel should be used to raise interrupt.
     */

    // INBAND
    mdbcw_reg = (struct mhu3_mbx_mdbcw_reg
                     *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);

    channel_num = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
    FWK_LOG_CRIT("MBX has %u doorbell channels\n", channel_num);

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

    ctx->message = fwk_mm_alloc(1, 128 * sizeof(uint32_t));
    if (!ctx->message) {
        return FWK_E_NOMEM;
    }

    return FWK_SUCCESS;
}

static int mod_telemetry_agent_bind(fwk_id_t id, unsigned int round)
{
    int status = FWK_SUCCESS;
    if (round == 1) {
        return FWK_SUCCESS;
    }
    FWK_LOG_INFO("Binding MCP to alarm\n");
    status = fwk_module_bind(
        telemetry_agent_alarm_id, MOD_TIMER_API_ID_ALARM, &ctx->alarm_api);
    if (status != FWK_SUCCESS) {
        return status;
    }
    FWK_LOG_INFO("Bound MCP to alarm\n");
    return status;
}
static void alarm_callback(uintptr_t param)
{
    struct fwk_event_light event = (struct fwk_event_light){
        .id = FWK_ID_EVENT(FWK_MODULE_IDX_TELEMETRY_AGENT, 0),
        .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
        .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
    };

    int status = FWK_SUCCESS;
    status = ctx->alarm_api->stop(telemetry_agent_alarm_id);
    if (status == FWK_SUCCESS)
        FWK_LOG_INFO("Alarm API Callback\n");

    fwk_put_event(&event);
}

static void __attribute__((unused)) debug_channels(void)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    uint8_t channel_count, ch;

    FWK_LOG_INFO("Debugging\n");

    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
    for (ch = 0; ch < channel_count; ch++) {
        FWK_LOG_CRIT(
            "mdbcw_reg[%u].MDBCW_ST = 0x%lx\n", ch, mdbcw_reg[ch].MDBCW_ST);
    }
}
static void __attribute__((unused)) clear_channels(void)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    uint8_t channel_count, ch;
    uint8_t db_ch = 0;

    FWK_LOG_INFO("Clearing channels\n");

    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
    for (ch = 0; ch < channel_count; ch++) {
        if (ch == db_ch)
            continue;
        /* Clear the message status register */
        FWK_LOG_CRIT(
            "mdbcw_reg[%u].MDBCW_ST = 0x%lx\n", ch, mdbcw_reg[ch].MDBCW_ST);
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }
}

static int mod_telemetry_agent_start(fwk_id_t id)
{
    int status = FWK_SUCCESS;
    struct mhu3_pbx_reg *pbx;
    struct mhu3_mbx_reg *mbx;

    status = ctx->alarm_api->start(
        telemetry_agent_alarm_id,
        1000 /* 1 second after _start() */,
        MOD_TIMER_ALARM_TYPE_ONCE,
        alarm_callback,
        (uintptr_t)0);
    if (status != FWK_SUCCESS) {
        return status;
    }
    pbx = (struct mhu3_pbx_reg *)ctx->send;
    mbx = (struct mhu3_mbx_reg *)ctx->recv;

    if (pbx != NULL) {
        pbx->PBX_CTRL |= MHU3_OP_REQ;
    }

    if (mbx != NULL) {
        mbx->MBX_CTRL |= MHU3_OP_REQ;
    }

    status = setup_mhu3_isr();
    if (status != FWK_SUCCESS) {
        return status;
    }

    FWK_LOG_INFO("MCP RAM firmware initialized\n");
    return FWK_SUCCESS;
}

void mhu3_isr(uintptr_t unused)
{
    struct mhu3_mbx_reg *mbx_reg = ctx->recv;
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg;
    unsigned int slot;

    mdbcw_reg = (struct mhu3_mbx_mdbcw_reg
                     *)((uint8_t *)mbx_reg + MHU3_MBX_MDBCW_PAGE_OFFSET);

    slot = __builtin_ctz(mdbcw_reg[0].MDBCW_ST);
    mdbcw_reg[0].MDBCW_CLR |= (1UL << slot);

    // INBAND
    /* Slot 0 1 2 for Inband Messaging PoC */
    /* Handle response after we send CONFIG_SET */
    if (slot == 0)
        clear_channels();
    /* Handle first reading from Telemetry Notification */
    if (slot == 1)
        mhu2_get_message(ctx->message);
    /* Continue reading data from subsequent Telemetry Notifications */
    if (slot == 2)
        mhu2_continue_message((uint32_t *)&ctx->message->payload);
}

static int setup_mhu3_isr(void)
{
    int status = FWK_SUCCESS;
    status = fwk_interrupt_set_isr_param(ctx->irq, &mhu3_isr, (uintptr_t)NULL);

    if (status != FWK_SUCCESS) {
        /* Failed to set isr */
        fwk_unexpected();
        return status;
    }
    status = fwk_interrupt_enable(ctx->irq);
    if (status != FWK_SUCCESS) {
        /* Failed to enable isr */
        fwk_unexpected();
        return status;
    }
    return FWK_SUCCESS;
}

static int send_scmi_inband_command(bool tele_enable)
{
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg =
        (struct mhu3_pbx_pdbcw_reg
             *)((uint8_t *)ctx->send + MHU3_PBX_PDBCW_PAGE_OFFSET);

    /* A2P MCP to SCP uses channel 0 for doorbell*/
    // Need to populate channels
    pdbcw_reg[1].PDBCW_SET = 0x0; // Reserved
    pdbcw_reg[2].PDBCW_SET = 0x0; // Channel Busy
    pdbcw_reg[3].PDBCW_SET = 0x0; // IMPDEF
    pdbcw_reg[4].PDBCW_SET = 0x0; // IMPDEF
    pdbcw_reg[5].PDBCW_SET = 0x1; // Request IRQ
    pdbcw_reg[6].PDBCW_SET = 0x10; // Length 16 Bytes
    /* Protocol ID 0x1b, message_id 0x8, message_type 0x0
     *  0001 1011 00 0000 1000 -> 0x6C08
     *  TELEMETRY_CONFIG_SET */
    pdbcw_reg[7].PDBCW_SET = 0x6C08; // Message Header

    // Populate Payload
    pdbcw_reg[8].PDBCW_SET = 0; // Group identifier -- unused
    pdbcw_reg[9].PDBCW_SET = tele_enable | (1 << 1); // Telemetry Enable + Mode
    // 16 Bit Seconds + 5 Bit Exponent
    // 2000 msec sampling time
    pdbcw_reg[10].PDBCW_SET = (2000 << 5) | 0x1D; // Sampling Rate

    /* Ring doorbell */
    pdbcw_reg[0].PDBCW_SET = 1;

    return FWK_SUCCESS;
}

static int __attribute__((unused)) mhu2_continue_message(uint32_t *payload)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg =
        (struct mhu3_pbx_pdbcw_reg
             *)((uint8_t *)ctx->send + MHU3_PBX_PDBCW_PAGE_OFFSET);
    // Using channel 0 for doorbell
    uint8_t db_ch = 0, ch = 0;
    uint8_t channel_count;

    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;

    if ((channel_count - 1) * sizeof(uint32_t) > ctx->remaining_payload) {
        // Possible round up + DB channel
        channel_count = ctx->remaining_payload / sizeof(uint32_t) + 1 + 1;
        ctx->remaining_payload = 0;
    }

    /* Copy the in-band message from message status registers */
    for (; ch < channel_count; ch++) {
        /* Skip doorbell channel */
        if (ch == db_ch)
            continue;

        payload[ctx->payload_idx++] = mdbcw_reg[ch].MDBCW_ST;

        /* Clear the message status register */
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }

    if (ctx->remaining_payload)
        ctx->remaining_payload -= (channel_count - 1) * sizeof(uint32_t);

    if (ctx->remaining_payload) {
        pdbcw_reg[0].PDBCW_SET = 1 << 2; // Same slot as IRQ notif
    } else {
        struct fwk_event_light event = (struct fwk_event_light){
            .id = FWK_ID_EVENT(FWK_MODULE_IDX_TELEMETRY_AGENT, 1),
            .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
            .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
        };

        fwk_put_event(&event); // Notify that we are ready to use data
    }

    return FWK_SUCCESS;
}

static int mhu2_get_message(struct scmi_shared_memory *message)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    struct mhu3_pbx_pdbcw_reg *pdbcw_reg =
        (struct mhu3_pbx_pdbcw_reg
             *)((uint8_t *)ctx->send + MHU3_PBX_PDBCW_PAGE_OFFSET);
    size_t payload_size;
    // Using channel 0 for doorbell
    uint8_t db_ch = 0, ch = 0;
    uint32_t *msg_ptr = (uint32_t *)message;
    uint8_t channel_count;
    bool send_irq = false;
    unsigned int payload_idx;
    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;

    /* Copy the in-band message from message status registers */
    for (uint8_t idx = 0; ch < 8; ch++) {
        /* Skip doorbell channel */
        if (ch == db_ch)
            continue;

        msg_ptr[idx++] = mdbcw_reg[ch].MDBCW_ST;

        /* Clear the message status register */
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }

    /* Calculate size of the received payload */
    payload_size = message->length - sizeof(message->message_header);

    if (payload_size > (channel_count - 8) * sizeof(uint32_t)) {
        ctx->remaining_payload =
            payload_size - (channel_count - 8) * sizeof(uint32_t);
        payload_size = (channel_count - 8) * sizeof(uint32_t);
        send_irq = true;
    }

    /* Reset payload_idx to be safe */
    ctx->payload_idx = 0;

    /* If payload is present, copy it from the message status registers */
    if (payload_size != 0) {
        for (payload_idx = 0; payload_idx < (payload_size / 4); payload_idx++) {
            /* Skip doorbell channel */
            if ((ch + payload_idx) == db_ch)
                continue;

            message->payload[payload_idx] =
                mdbcw_reg[payload_idx + ch].MDBCW_ST;

            if (payload_idx == 2) // We expect 3rd u32 to be num_dwords of notif
                ctx->num_dwords = message->payload[payload_idx];

            /* Clear the message status register */
            mdbcw_reg[payload_idx + ch].MDBCW_CLR = 0xffffffff;
        }
        // Track index so we know where to resume writing in continue_message
        ctx->payload_idx = payload_idx;
    }

    if (send_irq) {
        pdbcw_reg[0].PDBCW_SET = 1 << 2; // Same slot as IRQ notif
    }

    return FWK_SUCCESS;
}

void notification_ready_callback(void)
{
    FWK_LOG_CRIT("notification_ready_callback\n");
    FWK_LOG_CRIT(
        "Printing agent id, status, num_dwords and %u payload dwords\n",
        ctx->num_dwords);

    // First 3 dwords are agent_id + status + num_dwords
    // Rest are Telemetry payload
    for (unsigned int i = 0; i < 3 + ctx->num_dwords; i++)
        FWK_LOG_CRIT(" %lu\n", ctx->message->payload[i]);
}

static int mod_mcp_process_event(
    const struct fwk_event *event,
    struct fwk_event *resp)
{
    int status = FWK_SUCCESS;
    unsigned int event_idx = fwk_id_get_event_idx(event->id);

    if (event_idx == 0) // Booted up, we send CONFIG_SET to start telemetry
        send_scmi_inband_command(true);
    else if (event_idx == 1) // Received notification, we can use the data
        notification_ready_callback();

    return status;
}

const struct fwk_module module_telemetry_agent = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .event_count = 2,
    .bind = mod_telemetry_agent_bind,
    .init = mod_telemetry_agent_init,
    .start = mod_telemetry_agent_start,
    .process_event = mod_mcp_process_event,
};
