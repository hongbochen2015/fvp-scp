/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021-2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <internal/telemetry_agent.h>
#include <mcp_cfgd_timer.h>

#include <mod_pldm_fw.h>
#include <mod_telemetry_agent.h>
#include <mod_timer.h>

#include <fwk_core.h>
#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_status.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define MOD_NAME "[TELEMETRY_AGENT] "

#define POLL_SENSOR_ID                  2
#define TELEMETRY_BUFFER_SIZE           3072
#define TELEMETRY_BUFFER_THRESHOLD_SIZE 2048

fwk_id_t telemetry_agent_alarm_id = FWK_ID_SUB_ELEMENT_INIT(
    FWK_MODULE_IDX_TIMER,
    0,
    RD_CONFIG_TIMER_TELEMETRY_AGENT);

/* Forward Declarations */
static int setup_mhu3_isr(void);
static int send_scmi_inband_command(bool tele_enable);
static int send_scmi_inband_get_reading(uint32_t sensor_id);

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

/* telemetry_agent context */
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

    /* scmi_telemetry enabled flag */
    bool telemetry_enabled;

    /* Telemetry data accumulation buffer ring */
    uint8_t *telemetry_buffer;
    size_t telemetry_buffer_size;
    size_t telemetry_position;
    bool telemetry_been_read;
    bool telemetry_buffer_full;
};

struct telemetry_agent_ctx *ctx;

sensor_map mcp_map;

static int hash_function(int key, int size)
{
    const uint32_t A = 2654435769U; // Large prime (approx. 2^32 / golden ratio)
    return (key * A) >>
        (32 - __builtin_ctz(size)); // Extract bits for table size
}

static void init_hash_map(sensor_map *map, int init_size)
{
    if (!map || init_size <= 0) {
        return;
    }

    map->size = init_size;
    map->count = 0;
    map->init = true;

    map->table = fwk_mm_alloc(init_size, sizeof(sensor_entry));
    if (!map->table) {
        return;
    }

    for (int i = 0; i < init_size; i++) {
        map->table[i].sensor_id = EMPTY;
    }

    return;
}

static void resize_hash_map(sensor_map *map)
{
    int new_size = map->size * 2;
    sensor_entry *new_table = fwk_mm_alloc(new_size, sizeof(sensor_entry));

    if (!new_table) {
        return;
    }

    for (int i = 0; i < new_size; i++) {
        new_table[i].sensor_id = EMPTY;
    }

    // Rehash existing entries
    for (int i = 0; i < map->size; i++) {
        if (map->table[i].sensor_id != EMPTY) {
            int new_index = hash_function(map->table[i].sensor_id, new_size);
            while (new_table[new_index].sensor_id != EMPTY) {
                new_index = (new_index + 1) % new_size;
            }
            new_table[new_index] = map->table[i];
        }
    }

    fwk_mm_free(map->table);
    map->table = new_table;
    map->size = new_size;

    return;
}

static void ensure_initialized(sensor_map *map, int num_sensors)
{
    if (!map->init) {
        init_hash_map(map, num_sensors);
    }
}

static void insert_sensor(
    sensor_map *map,
    uint16_t sensor_id,
    uint64_t val,
    uint64_t timestamp)
{
    if ((float)map->count / map->size >= 0.7) {
        resize_hash_map(map); // Resize map if occupancy > 70%
    }
    int index = hash_function(sensor_id, map->size);

    while (map->table[index].sensor_id != EMPTY) {
        if (map->table[index].sensor_id == sensor_id) {
            // Sensor ID already exists, update the value
            map->table[index].val = val;
            map->table[index].timestamp = timestamp;
            return;
        }
        index = (index + 1) % map->size; // Wrap around
    }
    // Insert new sensor entry
    map->table[index].sensor_id = sensor_id;
    map->table[index].val = val;
    map->table[index].timestamp = timestamp;
    map->count++;
}

// retrieve sensor value if valid sensor id in map
static int get_sensor_val(sensor_map *map, uint16_t sensor_id, uint64_t *val)
{
    if (!map || !val) {
        return FWK_E_PARAM;
    }

    if (!map->init) {
        return FWK_E_STATE;
    }

    int index = hash_function(sensor_id, map->size);
    int iter_count = 0;

    while (map->table[index].sensor_id != EMPTY && iter_count < map->size) {
        if (map->table[index].sensor_id == sensor_id) {
            *val = map->table[index].val;
            return FWK_SUCCESS;
        }
        index = (index + 1) % map->size;
        iter_count++;
    }

    return FWK_E_DATA;
}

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
    FWK_LOG_INFO(MOD_NAME "MBX has %u doorbell channels\n", channel_num);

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

    ctx->telemetry_enabled = false;
    ctx->telemetry_buffer =
        fwk_mm_calloc(TELEMETRY_BUFFER_SIZE, sizeof(uint8_t));
    ctx->telemetry_buffer_size = 0;
    ctx->telemetry_position = 0;
    ctx->telemetry_been_read = false;
    ctx->telemetry_buffer_full = false;

    if (ctx->telemetry_buffer == NULL) {
        FWK_LOG_ERR(MOD_NAME "Failed to allocate telemetry buffer\n");
        return FWK_E_NOMEM;
    }
    // Initialize sensor_map
    ensure_initialized(&mcp_map, SENSOR_MAP_BASE_SIZE);
    FWK_LOG_INFO(
        MOD_NAME "Telemetry buffer initialized: size=%zu\n",
        TELEMETRY_BUFFER_SIZE);

    return FWK_SUCCESS;
}

static int telemetry_agent_process_get_sensor(
    uint16_t *sensor_id,
    uint64_t *sensor_data)
{
    int rc = get_sensor_val(&mcp_map, *sensor_id, sensor_data);
    if (rc != 0) {
        FWK_LOG_ERR(
            MOD_NAME "Unable to get requested sensor value of id: %u.\n",
            *sensor_id);
        return 1;
    }

    return 0;
}

static int mod_telemetry_agent_bind(fwk_id_t id, unsigned int round)
{
    int status = FWK_SUCCESS;
    if (round == 1) {
        return FWK_SUCCESS;
    }
    FWK_LOG_INFO(MOD_NAME "Binding Telemetry Agent to alarm\n");
    status = fwk_module_bind(
        telemetry_agent_alarm_id, MOD_TIMER_API_ID_ALARM, &ctx->alarm_api);
    if (status != FWK_SUCCESS) {
        return status;
    }
    FWK_LOG_INFO(MOD_NAME "Bound Telemetry Agent to alarm\n");
    return status;
}
static void alarm_callback(uintptr_t param)
{
    struct fwk_event_light event = (struct fwk_event_light){
        .id = FWK_ID_EVENT(
            FWK_MODULE_IDX_TELEMETRY_AGENT,
            TELEMETRY_AGENT_EVENT_SCMI_SENSOR_SENSOR_READING_GET),
        .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
        .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
    };

    event.id = FWK_ID_EVENT(
        FWK_MODULE_IDX_TELEMETRY_AGENT,
        TELEMETRY_AGENT_EVENT_SCMI_SENSOR_SENSOR_READING_GET);
    fwk_put_event(&event);
}

static void __attribute__((unused)) debug_channels(void)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    uint8_t channel_count, ch;
    uint8_t db_ch = 0;
    uint32_t msg_ptr[32];
    uint8_t idx = 0;
    struct scmi_shared_memory *message;

    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
    for (ch = 0; ch < channel_count; ch++) {
        if (ch == db_ch)
            continue;

        channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
        for (ch = 0; ch < channel_count; ch++) {
            FWK_LOG_DEBUG(
                MOD_NAME "mdbcw_reg[%u].MDBCW_ST = 0x%lx\n",
                ch,
                mdbcw_reg[ch].MDBCW_ST);
        }

        /* Save response */
        msg_ptr[idx++] = mdbcw_reg[ch].MDBCW_ST;

        /* Clear the message status register */
        // FWK_LOG_CRIT("mdbcw_reg[%u].MDBCW_ST = 0x%lx\n", ch,
        // mdbcw_reg[ch].MDBCW_ST);
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }

    /* Checkt response by message_header */
    message = (struct scmi_shared_memory *)msg_ptr;
    if (message->message_header == 0x5406) // scmi_sensor sensor_reading_get
    {
        if (message->payload[0] == 0) {
            insert_sensor(&mcp_map, POLL_SENSOR_ID, message->payload[1], -1);
        }
    }
}
static void __attribute__((unused)) clear_channels(void)
{
    struct mhu3_mbx_mdbcw_reg *mdbcw_reg =
        (struct mhu3_mbx_mdbcw_reg
             *)((uint8_t *)ctx->recv + MHU3_MBX_MDBCW_PAGE_OFFSET);
    uint8_t channel_count, ch;
    uint8_t db_ch = 0;
    uint32_t msg_ptr[32];
    uint8_t idx = 0;
    struct scmi_shared_memory *message;

    FWK_LOG_DEBUG(MOD_NAME "Clearing channels\n");

    channel_count = ctx->recv->MBX_DBCH_CFG0 & 0xFF;
    for (ch = 0; ch < channel_count; ch++) {
        if (ch == db_ch)
            continue;

        /* Save response */
        msg_ptr[idx++] = mdbcw_reg[ch].MDBCW_ST;

        /* Clear the message status register */
        FWK_LOG_DEBUG(
            MOD_NAME "mdbcw_reg[%u].MDBCW_ST = 0x%lx\n",
            ch,
            mdbcw_reg[ch].MDBCW_ST);
        mdbcw_reg[ch].MDBCW_CLR = 0xffffffff;
    }

    /* Check response by message_header */
    message = (struct scmi_shared_memory *)msg_ptr;
    if (message->message_header == 0x5406) // scmi_sensor sensor_reading_get
    {
        if (message->payload[0] == 0) // SCMI_SUCCESS
        {
            insert_sensor(&mcp_map, POLL_SENSOR_ID, message->payload[1], -1);
            FWK_LOG_DEBUG(
                MOD_NAME
                "Sensor reading updated: value=0x%08lx for sensor_id=%u\n",
                message->payload[1],
                POLL_SENSOR_ID);
        } else {
            FWK_LOG_ERR(
                MOD_NAME "SCMI sensor reading failed: status=%lu\n",
                message->payload[0]);
        }
    } else if (
        message->message_header ==
        MESSAGE_HEADER_CRASHDUMP_EVENT) // Receive watchdog interrupt
    {
        FWK_LOG_DEBUG(MOD_NAME "Send PLDM Health State Event - Crashdump\n");
        struct fwk_event event = {
            .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_PLDM_FW),
            .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
            .id = FWK_ID_EVENT_INIT(
                FWK_MODULE_IDX_PLDM_FW, PLDM_FW_EVENT_IDX_PLDM_EVENT_CRASHDUMP),
        };

        fwk_put_event(&event);
    }
}

static int mod_telemetry_agent_start(fwk_id_t id)
{
    int status = FWK_SUCCESS;
    struct mhu3_pbx_reg *pbx;
    struct mhu3_mbx_reg *mbx;

    status = ctx->alarm_api->start(
        telemetry_agent_alarm_id,
        1000 /* 10 seconds */,
        MOD_TIMER_ALARM_TYPE_PERIODIC,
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

    FWK_LOG_INFO(MOD_NAME "Telemetry Agent initialized\n");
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
    // 500 msec sampling time
    pdbcw_reg[10].PDBCW_SET = (500 << 5) | 0x1D; // Sampling Rate

    /* Ring doorbell */
    pdbcw_reg[0].PDBCW_SET = 1;

    return FWK_SUCCESS;
}

static int send_scmi_inband_get_reading(uint32_t sensor_id)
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
    pdbcw_reg[6].PDBCW_SET = 0xC; // Length 12 Bytes
    /* Protocol ID 0x15, message_id 0x6, message_type 0x0
     *  0001 0101 00 0000 0110 -> 0x5406
     *  SCMI_SENSOR SENSOR READING_GET */
    pdbcw_reg[7].PDBCW_SET = 0x5406; // Message Head

    // Populate Payload
    pdbcw_reg[8].PDBCW_SET = sensor_id;
    pdbcw_reg[9].PDBCW_SET = 0; // Sync mode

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
            .id = FWK_ID_EVENT(
                FWK_MODULE_IDX_TELEMETRY_AGENT,
                TELEMETRY_AGENT_EVENT_SCMI_READY),
            .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
            .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
        };

        fwk_put_event(&event); // Notify that we are ready to use data
    }

    return FWK_SUCCESS;
}

static int get_telemetry_shmti(uint8_t **shmti, size_t *shmti_size)
{
    *shmti = ctx->telemetry_buffer;
    *shmti_size = ctx->telemetry_buffer_size;

    return FWK_SUCCESS;
}

static int get_telemetry_payload_length(size_t *size)
{
    if (size == NULL) {
        return FWK_E_PARAM;
    }

    if (ctx->telemetry_buffer_size > TELEMETRY_BUFFER_THRESHOLD_SIZE) {
        *size = ctx->telemetry_buffer_size;
    } else {
        *size = 0;
    }

    return FWK_SUCCESS;
}

static int set_telemetry_payload_length(size_t size)
{
    if (size == 0) {
        ctx->telemetry_been_read = 1;
    }

    ctx->telemetry_buffer_size = size;
    return FWK_SUCCESS;
}

static uint8_t get_telemetry_state(void)
{
    return ctx->telemetry_enabled;
}

static const telemetry_agent_api_t telemetry_agent_api = {
    .telemetry_agent_process_get_sensor = telemetry_agent_process_get_sensor,
    .get_telemetry_shmti = get_telemetry_shmti,
    .get_telemetry_payload_length = get_telemetry_payload_length,
    .set_telemetry_payload_length = set_telemetry_payload_length,
    .get_telemetry_state = get_telemetry_state,
};

static int telemetry_agent_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    switch (fwk_id_get_api_idx(api_id)) {
    case TELEMETRY_AGENT_BIND_REQ_API_IDX:
        *api = &telemetry_agent_api;
        break;

    default:
        return FWK_E_PARAM;
    }

    return FWK_SUCCESS;
}

void update_telemetry_data(void *payload, uint32_t payload_size)
{
    if (!payload || payload_size == 0) {
        FWK_LOG_DEBUG(
            MOD_NAME "Invalid telemetry data: payload=%p, size=%u\n",
            payload,
            payload_size);
        return;
    }

    if (ctx->telemetry_been_read) {
        ctx->telemetry_been_read = false;
        ctx->telemetry_position = 0;
        ctx->telemetry_buffer_size = 0;
        ctx->telemetry_buffer_full = false;
        FWK_LOG_DEBUG(MOD_NAME "Reset telemetry buffer after BMC read\n");
    }

    if (payload_size > (TELEMETRY_BUFFER_SIZE - ctx->telemetry_position)) {
        ctx->telemetry_buffer_size = ctx->telemetry_position;
        ctx->telemetry_position = 0;
        ctx->telemetry_buffer_full = true;
        FWK_LOG_DEBUG(
            MOD_NAME "Telemetry buffer wrap-around: old_size=%zu\n",
            ctx->telemetry_buffer_size);
    }

    if (ctx->telemetry_position + payload_size <= TELEMETRY_BUFFER_SIZE) {
        memcpy(
            (void *)ctx->telemetry_buffer + ctx->telemetry_position,
            (void *)payload,
            payload_size);
        ctx->telemetry_position += payload_size;
        if (!ctx->telemetry_buffer_full) {
            ctx->telemetry_buffer_size = ctx->telemetry_position;
        }

        FWK_LOG_DEBUG(
            MOD_NAME
            "Updated telemetry buffer: position=%zu, size=%zu, "
            "payload_size=%u\n",
            ctx->telemetry_position,
            ctx->telemetry_buffer_size,
            payload_size);
    } else {
        FWK_LOG_ERR(
            MOD_NAME
            "Telemetry buffer overflow: payload_size=%lu, available=%zu\n",
            payload_size,
            TELEMETRY_BUFFER_SIZE - ctx->telemetry_position);
    }
}

static void handle_sensor_reading_response(void)
{
    if (ctx->num_dwords >= 2) {
        uint32_t status = ctx->message->payload[0];
        uint32_t sensor_value = ctx->message->payload[1];

        if (status == 0) {
            insert_sensor(&mcp_map, POLL_SENSOR_ID, sensor_value, -1);
            FWK_LOG_INFO(
                MOD_NAME "Sensor reading updated: value=0x%08lx\n",
                sensor_value);
        }
    }
}

static void handle_telemetry_config_response(void)
{
    if (ctx->num_dwords >= 1) {
        uint32_t status = ctx->message->payload[0];
        if (status == 0) {
            FWK_LOG_INFO("Telemetry configuration successful\n");
        }
    }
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
    FWK_LOG_DEBUG(MOD_NAME "notification_ready_callback\n");

    if (ctx->message != NULL) {
        uint32_t msg_header = ctx->message->message_header;

        FWK_LOG_DEBUG(MOD_NAME "message header - 0x%x\n", msg_header);
        switch (msg_header) {
        case 0x5406: // SCMI_SENSOR_READING_GET
            handle_sensor_reading_response();
            break;
        case 0x5401: // SCMI_TELEMETRY_CONFIG_SET
            handle_telemetry_config_response();
            break;
        default:
            if (ctx->num_dwords > 0) {
                FWK_LOG_DEBUG(
                    MOD_NAME
                    "Processing telemetry notification: num_dwords=%u\n",
                    ctx->num_dwords);

                update_telemetry_data(
                    (void *)&ctx->message->payload[3],
                    ctx->num_dwords * sizeof(uint32_t));
            }
            break;
        }
    }
}

static int mod_mcp_process_event(
    const struct fwk_event *event,
    struct fwk_event *resp)
{
    int status = FWK_SUCCESS;
    unsigned int event_idx = fwk_id_get_event_idx(event->id);

    if (event_idx == TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_ENABLE) {
        // Send CONFIG_SET to start telemetry
        if (!ctx->telemetry_enabled) {
            send_scmi_inband_command(true);
            ctx->telemetry_enabled = true;
        }
    } else if (event_idx == TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_DISABLE) {
        // Send CONFIG_SET to stop telemetry
        if (ctx->telemetry_enabled) {
            send_scmi_inband_command(false);
            ctx->telemetry_enabled = false;
        }
    } else if (event_idx == TELEMETRY_AGENT_EVENT_SCMI_READY) {
        // Received notification, we can use the data
        notification_ready_callback();
    } else if (
        event_idx == TELEMETRY_AGENT_EVENT_SCMI_SENSOR_SENSOR_READING_GET) {
        send_scmi_inband_get_reading(POLL_SENSOR_ID);
    }

    return status;
}

const struct fwk_module module_telemetry_agent = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .api_count = TELEMETRY_AGENT_BIND_REQ_API_IDX_COUNT,
    .event_count = TELEMETRY_AGENT_EVENT_COUNT,
    .bind = mod_telemetry_agent_bind,
    .init = mod_telemetry_agent_init,
    .start = mod_telemetry_agent_start,
    .process_event = mod_mcp_process_event,
    .process_bind_request = telemetry_agent_process_bind_request,
};
