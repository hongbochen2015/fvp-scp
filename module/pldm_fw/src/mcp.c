/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <internal/mod_pldm_fw_int.h>

#include <mod_pldm.h>
#include <mod_pldm_fw.h>

#include <fwk_log.h>
#include <fwk_mm.h>

#define MOD_NAME "[MCP]: "
#define MCP_TID  0

pldm_fw_terminus_ctx_t pldm_fw_mcp_ctx;

pldm_cper_event_data_firmware_error_record_reference cper_event_data1 = {
    .format_version = 0x01,
    .format_type = 0x00,
    .event_data_length = sizeof(EFI_COMMON_ERROR_RECORD_HEADER) + sizeof(EFI_ERROR_SECTION_DESCRIPTOR) + sizeof(EFI_FIRMWARE_ERROR_DATA),
    .header = {
        .SignatureStart = 0x52455043, //CPER
        .Revision = 0x00,
        .SignatureEnd = 0xFFFFFFFF,
        .SectionCount = 1,
        .ErrorSeverity = 2,
        .ValidationBits = 3,
        .RecordLength = 232,
        .TimeStamp = {0x15, 0x1E, 0x10, 0x00, 0x19, 0x07, 0x25, 0x20},
        .PlatformID = {0x00},
        .PartitionID = {0x00},
        .CreatorID = {0x00},
        .NotificationType = {0x4e292f96, 0xd843, 0x4a55, {0xa8, 0xc2, 0xd4, 0x81, 0xf2, 0x7e, 0xbe, 0xee}},
        .RecordID = 0x6b8b4567,
        .Flags = 0x04,
        .PersistenceInfo = 0x00,
        .Resv1 = {0x00},
    },
    .section_descriptor = {
        .SectionOffset = 200,
        .SectionLength = sizeof(EFI_FIRMWARE_ERROR_DATA),
        .Revision = 0x202c,
        .SecValidMask = 0x3,
        .Resv1 = 0x00,
        .SectionFlags = 0x53,
        .SectionType = {0x81212a96, 0x09ed, 0x4996, {0x94, 0x71, 0x8d, 0x72, 0x9c, 0x8e, 0x69, 0xed}},
        .FruId = { 0xd56bcc48, 0x0f1d, 0x1894, {0x9b, 0x87, 0x56, 0x29, 0x1f, 0x79, 0x62, 0xad}},
        .Severity = 0x01,
        .FruString = "Arm MCP Firmware",
    },
    .section_data = {
        .ErrorType = 2,
        .Revision = 2,
        .RecordIdGuid = {0xc121d261, 0x1f16, 0x4583, {0x88, 0x48, 0xe8, 0x89, 0xd9, 0x03, 0xbd, 0x19}},
    },
};

pldm_event_data_numeric_sensor_state_uint8 numeric_sensor_event_data1 = {
    .sensor_id = PLDM_NUMERIC_SENSOR_ID_CPU0_TEMP,
    .sensor_event_class = PLDM_NUMERIC_SENSOR_STATE,
    .event_state = PLDM_SENSOR_WARNING,
    .previous_event_state = PLDM_SENSOR_NORMAL,
    .sensor_data_size = PLDM_SENSOR_DATA_SIZE_UINT8,
    .presentReading = 0x5b,
};

pldm_event_data_state_sensor_state state_sensor_event_data1 = {
    .sensor_id = PLDM_STATE_SENSOR_ID_HEALTH,
    .sensor_event_class = PLDM_STATE_SENSOR_STATE,
    .sensor_offset = 1,
    .event_state = PLDM_SENSOR_WARNING,
    .previous_event_state = PLDM_SENSOR_NORMAL,
};

// Fru Record Table
const uint8_t fru_record_table[] = {
    0x0, // record_set_id
    0x0,
    0x01, // record_type:general FRU record
    0x06, // number of FRU fields
    0x01, // encoding type=ASCII
    // FRU Field#1
    0x03, // type:part number
    0x06, // length
    '1',
    '2',
    '3',
    '4',
    '5',
    '6',
    // FRU field#2
    0x04, // type:serial number
    0x07, // length
    'S',
    'N',
    '1',
    '2',
    '3',
    '4',
    '5',
    // FRU field#3
    0x08, // type:name
    0x03, // length
    'F',
    'V',
    'P',
    // FRU Field#4
    0x05, // type:manufacturer
    0x03, // length
    'A',
    'r',
    'm',
    // FRU Field#5
    0x02, // type:model
    0x0C, // length
    'A',
    'r',
    'm',
    'P',
    'r',
    'o',
    'c',
    'e',
    's',
    's',
    'o',
    'r',
    // FRU Field#6
    0x0A, // type:version
    0x06, // length
    'R',
    'D',
    'V',
    '3',
    'R',
    '1',
};

file_t fd_table[MAX_FD] = { 0 };

int get_available_file_table(void)
{
    int i;
    for (i = 0; i < MAX_FD; i++) {
        if (fd_table[i].file_used == 0) {
            return i;
        }
    }

    return -1;
}

int get_fru_record_table_size()
{
    return sizeof(fru_record_table);
}

const uint8_t *get_fru_record_table_data()
{
    return fru_record_table;
}

int event_queue_put(
    uint8_t *event_data,
    uint32_t event_size,
    uint8_t event_class,
    uint32_t checksum)
{
    static uint16_t event_id = 1;
    struct pldm_event_queue *queue = &pldm_fw_mcp_ctx.event_queue;

    if (event_size > EVENT_MAX_SIZE) {
        return -1; // over max event size
    }

    if (queue->tail == queue->head && queue->length > 0) {
        // queue is full
        // DSP0248 13.4 PLDM event log clearing policies
        // Policy: FIFO, when queue full, discard oldest event
        queue->head = (queue->tail + 1) % EVENT_QUEUE_SIZE;
        FWK_LOG_INFO(MOD_NAME "event_queue_put 1");
    } else {
        FWK_LOG_INFO(MOD_NAME "event_queue_put 2");
        queue->length++;
    }
    queue->events[queue->tail].class = event_class;
    queue->events[queue->tail].id = event_id;
    queue->events[queue->tail].size = event_size;
    queue->events[queue->tail].checksum = checksum;
    memcpy(queue->events[queue->tail].data, event_data, event_size);
    queue->tail = (queue->tail + 1) % EVENT_QUEUE_SIZE;

    event_id++;
    if (event_id == 0xffff) {
        event_id = 1;
    }
    return 0;
}

int event_queue_get(
    uint8_t *event_data,
    uint32_t *event_size,
    uint16_t *event_id,
    uint8_t *event_class,
    uint32_t *checksum)
{
    struct pldm_event_queue *queue = &pldm_fw_mcp_ctx.event_queue;

    if (queue->length == 0) {
        *event_id = 0;
        *event_size = 0;
        *event_class = 0;
        *checksum = 0;
        FWK_LOG_INFO(MOD_NAME "event_queue_get 1, empty queue");
    } else {
        *event_id = queue->events[queue->head].id;
        *event_size = queue->events[queue->head].size;
        *event_class = queue->events[queue->head].class;
        *checksum = queue->events[queue->head].checksum;
        memcpy(
            event_data,
            queue->events[queue->head].data,
            queue->events[queue->head].size);
        queue->head = (queue->head + 1) % EVENT_QUEUE_SIZE;
        queue->length--;
        FWK_LOG_INFO(
            MOD_NAME
            "event_queue_get id=0x%04x, size=%ld, class=0x%02x checksum=%08lx",
            *event_id,
            *event_size,
            *event_class,
            *checksum);
    }
    return 0;
}

/*
 * mcp acts as a responder. BMC would implement the initializing agent which is
 * responsible for carrying out disccovery
 */
void mcp_set_ctx(pldm_fw_terminus_ctx_t *ctx)
{
    ver32_t versions[] = {
        { 0xF1, 0xF0, 0xF0, 0x00 },
        { 0xF1, 0xF2, 0xF0, 0x00 },
    };

    /*
     * Though we statically configure the TID. It is upto BMC to decide if this
     * TID is okay for this node. If not, it could change this field using set
     * tid command
     */
    ctx->tid = MCP_TID;
    ctx->types_count = 4;

    ctx->pldm_info = fwk_mm_calloc(ctx->types_count, sizeof(pldm_info_t));

    MM_ASSERT(ctx->pldm_info);

    // PLDM Base
    ctx->pldm_info[0].type = PLDM_BASE;
    ctx->pldm_info[0].version_count = 1;
    ctx->pldm_info[0].version =
        fwk_mm_calloc(ctx->pldm_info[0].version_count, sizeof(version_t));

    MM_ASSERT(ctx->pldm_info[0].version);

    ctx->pldm_info[0].version[0].version = versions[0];
    ctx->pldm_info[0].version[0].commands_count = 4;
    ctx->pldm_info[0].version[0].commands = fwk_mm_calloc(
        ctx->pldm_info[0].version[0].commands_count, sizeof(uint8_t));

    MM_ASSERT(ctx->pldm_info[0].version[0].commands);

    ctx->pldm_info[0].version[0].commands[0] = PLDM_GET_TID;
    ctx->pldm_info[0].version[0].commands[1] = PLDM_GET_PLDM_VERSION;
    ctx->pldm_info[0].version[0].commands[2] = PLDM_GET_PLDM_TYPES;
    ctx->pldm_info[0].version[0].commands[3] = PLDM_GET_PLDM_COMMANDS;

    // PLDM Platform
    ctx->pldm_info[1].type = PLDM_PLATFORM;
    ctx->pldm_info[1].version_count = 1;
    ctx->pldm_info[1].version =
        fwk_mm_calloc(ctx->pldm_info[1].version_count, sizeof(version_t));

    MM_ASSERT(ctx->pldm_info[1].version);

    ctx->pldm_info[1].version[0].version = versions[1];
    ctx->pldm_info[1].version[0].commands_count = 6;
    ctx->pldm_info[1].version[0].commands = fwk_mm_calloc(
        ctx->pldm_info[1].version[0].commands_count, sizeof(uint8_t));

    MM_ASSERT(ctx->pldm_info[1].version[0].commands);

    ctx->pldm_info[1].version[0].commands[0] = PLDM_SET_NUMERIC_EFFECTER_VALUE;
    ctx->pldm_info[1].version[0].commands[1] = PLDM_SET_STATE_EFFECTER_STATES;
    ctx->pldm_info[1].version[0].commands[2] = PLDM_GET_PDR;
    ctx->pldm_info[1].version[0].commands[3] = PLDM_SET_EVENT_RECEIVER;
    ctx->pldm_info[1].version[0].commands[4] = PLDM_PLATFORM_EVENT_MESSAGE;
    ctx->pldm_info[1].version[0].commands[5] = PLDM_GET_STATE_EFFECTER_STATES;

    // PLDM File Transfer
    ctx->pldm_info[2].type = PLDM_FILE;
    ctx->pldm_info[2].version_count = 1;
    ctx->pldm_info[2].version =
        fwk_mm_calloc(ctx->pldm_info[2].version_count, sizeof(version_t));

    MM_ASSERT(ctx->pldm_info[2].version);

    ctx->pldm_info[2].version[0].version = versions[1];
    ctx->pldm_info[2].version[0].commands_count = 2;
    ctx->pldm_info[2].version[0].commands = fwk_mm_calloc(
        ctx->pldm_info[2].version[0].commands_count, sizeof(uint8_t));

    MM_ASSERT(ctx->pldm_info[2].version[0].commands);

    ctx->pldm_info[2].version[0].commands[0] = PLDM_FILE_CMD_DF_OPEN;
    ctx->pldm_info[2].version[0].commands[1] = PLDM_FILE_CMD_DF_CLOSE;

    // PLDM FRU
    ctx->pldm_info[3].type = PLDM_FRU;
    ctx->pldm_info[3].version_count = 1;
    ctx->pldm_info[3].version =
        fwk_mm_calloc(ctx->pldm_info[3].version_count, sizeof(version_t));

    MM_ASSERT(ctx->pldm_info[3].version);

    ctx->pldm_info[3].version[0].version = versions[1];
    ctx->pldm_info[3].version[0].commands_count = 2;
    ctx->pldm_info[3].version[0].commands = fwk_mm_calloc(
        ctx->pldm_info[3].version[0].commands_count, sizeof(uint8_t));

    MM_ASSERT(ctx->pldm_info[3].version[0].commands);

    ctx->pldm_info[3].version[0].commands[0] =
        PLDM_GET_FRU_RECORD_TABLE_METADATA;
    ctx->pldm_info[3].version[0].commands[1] = PLDM_GET_FRU_RECORD_TABLE;

    ctx->event_terminus_max_buffer_size = EVENT_MAX_BUFFER_SIZE;
    ctx->event_receiver_max_buffer_size = EVENT_MAX_BUFFER_SIZE;
}

void init_pldm_file_descriptor_pdr_telemetry_data(
    pldm_file_descriptor_pdr_t **file_desc_pdr,
    uint16_t rec_handle,
    uint32_t *file_desc_pdr_size)
{
    pldm_file_descriptor_pdr_t *pdr;
    pldm_file_descriptor_file_name_t *file_ptr;
    uint8_t file_name[14] = { 'T', 'e', 'l', 'e', 'm', 'e', 't',
                              'r', 'y', 'D', 'a', 't', 'a', 0x0 };
    uint32_t pdr_size = sizeof(pldm_file_descriptor_pdr_t) -
        sizeof(pdr->file_name) + sizeof(file_ptr->file_name_length) +
        sizeof(file_name);

    pdr = (pldm_file_descriptor_pdr_t *)fwk_mm_calloc(1, pdr_size);

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_FILE_DESCRIPTOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = pdr_size - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->file_identifier = PLDM_FILE_IDENTIFIER_TELEMETRY;
    pdr->entity_type = PLDM_ENTITY_DEVICE_FILE; // entity id - device file 0x09
    pdr->entity_instance_num = 0x1;
    pdr->entity_container_id = 0x0;
    pdr->superior_directory_file_identifier = 0xFFFF; // Device File
    pdr->file_classification = 8; // TelemetryDataFile
    pdr->oem_file_classification = 0x0;
    pdr->file_capabilities.value = 0x150; // TODO
    pdr->file_version.alpha = 0x0;
    pdr->file_version.update = 0x0;
    pdr->file_version.minor = 0x0;
    pdr->file_version.major = 0xF1;
    pdr->file_maximum_size = 4096; // 4KB
    pdr->file_maximum_file_descriptor_count = 1;

    file_ptr = (pldm_file_descriptor_file_name_t *)pdr->file_name;
    file_ptr->file_name_length = sizeof(file_name);
    memcpy(file_ptr->file_name, file_name, sizeof(file_name));

    *file_desc_pdr = pdr;
    *file_desc_pdr_size = pdr_size;
}

void init_pldm_file_descriptor_pdr_crashdump_file(
    pldm_file_descriptor_pdr_t **file_desc_pdr,
    uint16_t rec_handle,
    uint32_t *file_desc_pdr_size)
{
    pldm_file_descriptor_pdr_t *pdr;
    pldm_file_descriptor_file_name_t *file_ptr;
    uint8_t file_name[11] = { 'C', 'r', 'a', 's', 'h', 'D',
                              'u', 'm', 'p', '0', 0x0 };
    uint32_t pdr_size = sizeof(pldm_file_descriptor_pdr_t) -
        sizeof(pdr->file_name) + sizeof(file_ptr->file_name_length) +
        sizeof(file_name);

    pdr = (pldm_file_descriptor_pdr_t *)fwk_mm_calloc(1, pdr_size);

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_FILE_DESCRIPTOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = pdr_size - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->file_identifier = PLDM_FILE_IDENTIFIER_CRASHDUMP;
    pdr->entity_type = PLDM_ENTITY_DEVICE_FILE; // entity id - device file 0x09
    pdr->entity_instance_num = 0x2;
    pdr->entity_container_id = 0x0;
    pdr->superior_directory_file_identifier = 0xFFFF; // Device File
    pdr->file_classification = 5; // CrashDumpFile
    pdr->oem_file_classification = 0x0;
    pdr->file_capabilities.value = 0x50; // TODO
    pdr->file_version.alpha = 0x0;
    pdr->file_version.update = 0x0;
    pdr->file_version.minor = 0x0;
    pdr->file_version.major = 0xF1;
    pdr->file_maximum_size = 65536; // 64KB
    pdr->file_maximum_file_descriptor_count = 1;

    file_ptr = (pldm_file_descriptor_file_name_t *)pdr->file_name;
    file_ptr->file_name_length = sizeof(file_name);
    memcpy(file_ptr->file_name, file_name, sizeof(file_name));

    *file_desc_pdr = pdr;
    *file_desc_pdr_size = pdr_size;
}

/*
 * this function would initialize pldm pdr objects and add them to pdr
 * repository.
 */
void init_pldm_state_sensor_pdr(
    pldm_state_sensor_pdr_t **state_pdr,
    uint16_t rec_handle,
    uint32_t *pdr_size)
{
    pldm_state_sensor_pdr_t *pdr;
    uint8_t possible_states[4];
    uint32_t size = sizeof(pldm_state_sensor_pdr_t) -
        sizeof(pdr->possible_states) + sizeof(possible_states);

    pdr = (pldm_state_sensor_pdr_t *)fwk_mm_calloc(1, size);

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_STATE_SENSOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = size - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->sensor_id = PLDM_STATE_SENSOR_ID_HEALTH;
    pdr->entity_type = PLDM_ENTITY_PROC_MODULE;
    pdr->entity_instance = 0x0;
    pdr->container_id = 0x0;
    pdr->sensor_init = 0x0; // noInit
    pdr->sensor_auxiliary_names_pdr = false;
    pdr->composite_sensor_count = 0x1;

    // Health State
    possible_states[0] = PLDM_STATE_SET_PROC_ERROR_STATUS & 0xFF;
    possible_states[1] = (PLDM_STATE_SET_PROC_ERROR_STATUS >> 8) & 0xFF;
    possible_states[2] = 0x02; /* 1 ~ 2 */
    possible_states[3] = 0x07;

    memcpy(pdr->possible_states, possible_states, sizeof(possible_states));

    *state_pdr = pdr;
    *pdr_size = size;
}

/*
 * this function would initialize pldm pdr objects and add them to pdr
 * repository.
 */
void init_pldm_state_effecter_pdr(
    pldm_state_effecter_pdr_t **state_effecter_pdr,
    uint16_t rec_handle,
    uint32_t *pdr_size)
{
    pldm_state_effecter_pdr_t *pdr;
    uint8_t possible_states[4];
    uint32_t size = sizeof(pldm_state_effecter_pdr_t) -
        sizeof(pdr->possible_states) + sizeof(possible_states);

    pdr = (pldm_state_effecter_pdr_t *)fwk_mm_calloc(1, size);

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_STATE_EFFECTER_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = size - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->effecter_id = PLDM_STATE_EFFECTER_ID_TELEMETRY;
    pdr->entity_type =
        PLDM_ENTITY_MGMT_CONTROLLER_FW; // Management Controller FW
    pdr->entity_instance = 0x0;
    pdr->container_id = 0x0;
    pdr->effecter_semantic_id = 0x0;
    pdr->effecter_init = PLDM_NO_INIT;
    pdr->has_description_pdr = false;
    pdr->composite_effecter_count = 1;

    // Operational Running Status
    possible_states[0] = 11;
    possible_states[1] = 0;
    possible_states[2] = 0x01; /* Start & Stop */
    possible_states[3] = 0x1 | 0x2;

    memcpy(pdr->possible_states, possible_states, sizeof(possible_states));

    *state_effecter_pdr = pdr;
    *pdr_size = size;
}

#define init_pldm_numeric_sensor_pdr(ctx, rec, id, aux) \
    _Generic((ctx), pldm_numeric_sensor_pdr_int8_t * \
             : init_pldm_numeric_sensor_pdr_uint8, \
               pldm_numeric_sensor_pdr_int16_t * \
             : init_pldm_numeric_sensor_pdr_uint16, \
               pldm_numeric_sensor_pdr_int32_t * \
             : init_pldm_numeric_sensor_pdr_uint32)(ctx, rec, id, aux)

void init_pldm_numeric_sensor_pdr_uint8(
    pldm_numeric_sensor_pdr_int8_t *pdr,
    uint16_t rec_handle,
    uint16_t sensor_id,
    bool sensor_auxiliary_names_pdr)
{
    /* setup pdr object with dummy values */
    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_NUMERIC_SENSOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length =
        sizeof(pldm_numeric_sensor_pdr_int8_t) - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->sensor_id = sensor_id;
    pdr->entity_type = PLDM_ENTITY_PROC;
    pdr->entity_instance = 0x0;
    pdr->container_id = 0x0;
    pdr->sensor_init = 0x0; // noInit
    pdr->sensor_auxiliary_names_pdr = sensor_auxiliary_names_pdr;
    pdr->base_unit = 2; // Degress c
    pdr->unit_modifier = 0;
    pdr->rate_unit = 0;
    pdr->base_oem_unit_handle = 0;
    pdr->aux_unit = 0;
    pdr->aux_unit_modifier = 0;
    pdr->aux_rate_unit = 0;
    pdr->rel = 0;
    pdr->aux_oem_unit_handle = 0;
    pdr->is_linear = true;
    pdr->sensor_data_size = PLDM_SENSOR_DATA_SIZE_UINT8;
    pdr->resolution = 1.0f; // m
    pdr->offset = 0.0f; // B
    pdr->accuracy = 100; // +- 1.00%
    pdr->plus_tolerance = 0;
    pdr->minus_tolerance = 0;
    pdr->hysteresis = 0; // not use hysteresis
    pdr->supported_thresholds.byte = 0x3F;
    pdr->threshold_and_hysteresis_volatility.byte = 0x1f;
    pdr->state_transition_interval = 5.0f;
    pdr->update_interval = 1.0f;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->range_field_format = PLDM_RANGE_FIELD_FORMAT_UINT8;
    pdr->range_field_support.byte = 0x78;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->nominal_value = 0;
    pdr->normal_max = 0;
    pdr->normal_min = 0;
    pdr->warning_high = 90;
    pdr->warning_low = 5;
    pdr->critical_high = 100;
    pdr->critical_low = 0;
    pdr->fatal_high = 0;
    pdr->fatal_low = 0;
}

void init_pldm_numeric_sensor_pdr_uint16(
    pldm_numeric_sensor_pdr_int16_t *pdr,
    uint16_t rec_handle,
    uint16_t sensor_id,
    bool sensor_auxiliary_names_pdr)
{
    /* setup pdr object with dummy values */
    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_NUMERIC_SENSOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length =
        sizeof(pldm_numeric_sensor_pdr_int16_t) - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->sensor_id = sensor_id;
    pdr->entity_type = PLDM_ENTITY_PROC;
    pdr->entity_instance = 0x0;
    pdr->container_id = 0x0;
    pdr->sensor_init = 0x0; // noInit
    pdr->sensor_auxiliary_names_pdr = sensor_auxiliary_names_pdr;
    pdr->base_unit = 2; // Degress c
    pdr->unit_modifier = 0;
    pdr->rate_unit = 0;
    pdr->base_oem_unit_handle = 0;
    pdr->aux_unit = 0;
    pdr->aux_unit_modifier = 0;
    pdr->aux_rate_unit = 0;
    pdr->rel = 0;
    pdr->aux_oem_unit_handle = 0;
    pdr->is_linear = true;
    pdr->sensor_data_size = PLDM_SENSOR_DATA_SIZE_UINT16;
    pdr->resolution = 1.0f; // m
    pdr->offset = 0.0f; // B
    pdr->accuracy = 100; // +- 1.00%
    pdr->plus_tolerance = 0;
    pdr->minus_tolerance = 0;
    pdr->hysteresis = 0; // not use hysteresis
    pdr->supported_thresholds.byte = 0x3F;
    pdr->threshold_and_hysteresis_volatility.byte = 0x1f;
    pdr->state_transition_interval = 5.0f;
    pdr->update_interval = 1.0f;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->range_field_format = PLDM_RANGE_FIELD_FORMAT_UINT16;
    pdr->range_field_support.byte = 0x78;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->nominal_value = 0;
    pdr->normal_max = 0;
    pdr->normal_min = 0;
    pdr->warning_high = 90;
    pdr->warning_low = 5;
    pdr->critical_high = 100;
    pdr->critical_low = 0;
    pdr->fatal_high = 0;
    pdr->fatal_low = 0;
}

void init_pldm_numeric_sensor_pdr_uint32(
    pldm_numeric_sensor_pdr_int32_t *pdr,
    uint16_t rec_handle,
    uint16_t sensor_id,
    bool sensor_auxiliary_names_pdr)
{
    /* setup pdr object with dummy values */
    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_NUMERIC_SENSOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length =
        sizeof(pldm_numeric_sensor_pdr_int32_t) - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x1;
    pdr->sensor_id = sensor_id;
    pdr->entity_type = PLDM_ENTITY_PROC;
    pdr->entity_instance = 0x0;
    pdr->container_id = 0x0;
    pdr->sensor_init = 0x0; // noInit
    pdr->sensor_auxiliary_names_pdr = sensor_auxiliary_names_pdr;
    pdr->base_unit = 2; // Degress c
    pdr->unit_modifier = 0;
    pdr->rate_unit = 0;
    pdr->base_oem_unit_handle = 0;
    pdr->aux_unit = 0;
    pdr->aux_unit_modifier = 0;
    pdr->aux_rate_unit = 0;
    pdr->rel = 0;
    pdr->aux_oem_unit_handle = 0;
    pdr->is_linear = true;
    pdr->sensor_data_size = PLDM_SENSOR_DATA_SIZE_UINT32;
    pdr->resolution = 1.0f; // m
    pdr->offset = 0.0f; // B
    pdr->accuracy = 100; // +- 1.00%
    pdr->plus_tolerance = 0;
    pdr->minus_tolerance = 0;
    pdr->hysteresis = 0; // not use hysteresis
    pdr->supported_thresholds.byte = 0x3F;
    pdr->threshold_and_hysteresis_volatility.byte = 0x1f;
    pdr->state_transition_interval = 5.0f;
    pdr->update_interval = 1.0f;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->range_field_format = PLDM_RANGE_FIELD_FORMAT_UINT32;
    pdr->range_field_support.byte = 0x78;
    pdr->max_readable = 255;
    pdr->min_readable = 0;
    pdr->nominal_value = 0;
    pdr->normal_max = 0;
    pdr->normal_min = 0;
    pdr->warning_high = 90;
    pdr->warning_low = 5;
    pdr->critical_high = 100;
    pdr->critical_low = 0;
    pdr->fatal_high = 0;
    pdr->fatal_low = 0;
}

void init_pldm_compact_numeric_sensor_pdr(
    pldm_compact_numeric_sensor_pdr_t **compact_numeric_sensor_pdr,
    uint16_t rec_handle,
    uint16_t sensor_id,
    uint16_t entity_type,
    uint16_t entity_instance,
    uint16_t container_id,
    char *aux_name,
    uint32_t aux_name_size,
    uint32_t *pdr_size)
{
    pldm_compact_numeric_sensor_pdr_t *pdr;
    uint32_t size;

    size = sizeof(pldm_compact_numeric_sensor_pdr_t) + aux_name_size - 1;
    pdr = (pldm_compact_numeric_sensor_pdr_t *)fwk_mm_calloc(1, size);

    /* setup pdr object with dummy values */
    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_COMPACT_NUMERIC_SENSOR_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = size - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 1;
    pdr->sensor_id = sensor_id;
    pdr->entity_type = entity_type;
    pdr->entity_instance = entity_instance;
    pdr->container_id = container_id;
    pdr->sensor_name_length = aux_name_size;
    pdr->base_unit = 61; // Bytes
    pdr->unit_modifier = 0;
    pdr->occurrence_rate = 0;
    pdr->range_field_support.byte = 0;
    pdr->warning_high = 0;
    pdr->warning_low = 0;
    pdr->critical_high = 0;
    pdr->critical_low = 0;
    pdr->fatal_high = 0;
    pdr->fatal_low = 0;

    memcpy(&pdr->sensor_name[0], aux_name, aux_name_size);

    *compact_numeric_sensor_pdr = pdr;
    *pdr_size = size;
}

void init_pldm_sensor_auxiliary_names_pdr(
    pldm_sensor_auxiliary_names_pdr_t **aux_pdr,
    uint16_t rec_handle,
    uint32_t *pdr_size)
{
    pldm_sensor_auxiliary_names_pdr_t *pdr;
    unsigned char tag[3] = { 'e', 'n', 0x0 }; // en
    unsigned char aux_name[18] = {
        0x0, 'C', 0x0, 'o', 0x0, 'r', 0x0, 'e', 0x0,
        'T', 0x0, 'e', 0x0, 'm', 0x0, 'p', 0x0, 0x0
    }; // CoreTemp
    int idx = 0;

    pdr = (pldm_sensor_auxiliary_names_pdr_t *)fwk_mm_calloc(
        1,
        sizeof(pldm_sensor_auxiliary_names_pdr_t) + sizeof(tag) +
            sizeof(aux_name));

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_SENSOR_AUXILIARY_NAMES_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = sizeof(pldm_sensor_auxiliary_names_pdr_t) + sizeof(tag) +
        sizeof(aux_name) - sizeof(struct pldm_pdr_hdr);

    pdr->terminus_handle = 0x01;
    pdr->sensor_id = PLDM_NUMERIC_SENSOR_ID_CPU0_TEMP;
    pdr->sensor_count = 0x1;
    pdr->names[0] = 0x1;

    idx = 1;
    memcpy(&pdr->names[idx], tag, sizeof(tag));

    idx += sizeof(tag);
    memcpy(&pdr->names[idx], aux_name, sizeof(aux_name));

    *aux_pdr = pdr;
    *pdr_size = sizeof(pldm_sensor_auxiliary_names_pdr_t) + sizeof(tag) +
        sizeof(aux_name);
}

void init_pldm_entity_auxiliary_names_pdr(
    pldm_entity_auxiliary_names_pdr_t **aux_pdr,
    uint16_t rec_handle,
    uint32_t *pdr_size)
{
    pldm_entity_auxiliary_names_pdr_t *pdr;
    unsigned char tag[3] = { 'e', 'n', 0x0 }; // en
    unsigned char aux_name[32] = {
        0x0, 'P', 0x0, 'r', 0x0, 'o', 0x0, 'c', 0x0, 'e', 0x0,
        's', 0x0, 's', 0x0, 'o', 0x0, 'r', 0x0, 'M', 0x0, 'o',
        0x0, 'd', 0x0, 'u', 0x0, 'l', 0x0, 'e', 0x0, 0x0
    }; // ProcessorModule

    int idx = 0;

    pdr = (pldm_entity_auxiliary_names_pdr_t *)fwk_mm_calloc(
        1,
        sizeof(pldm_entity_auxiliary_names_pdr_t) + sizeof(tag) +
            sizeof(aux_name));

    pdr->hdr.record_handle = rec_handle;
    pdr->hdr.version = 0x01;
    pdr->hdr.type = PLDM_ENTITY_AUXILIARY_NAMES_PDR;
    pdr->hdr.record_change_num = 0x0;
    pdr->hdr.length = sizeof(pldm_entity_auxiliary_names_pdr_t) + sizeof(tag) +
        sizeof(aux_name) - sizeof(struct pldm_pdr_hdr);

    pdr->entity_type =
        PLDM_ENTITY_MGMT_CONTROLLER_FW; // Management Controller Firmware
    pdr->entity_instance_number = 1;
    pdr->entity_container_id = 0;
    pdr->shared_name_count = 0;
    pdr->names[0] = 1;

    idx = 1;
    memcpy(&pdr->names[idx], tag, sizeof(tag));

    idx += sizeof(tag);
    memcpy(&pdr->names[idx], aux_name, sizeof(aux_name));

    *aux_pdr = pdr;
    *pdr_size = sizeof(pldm_entity_auxiliary_names_pdr_t) + sizeof(tag) +
        sizeof(aux_name);
}

void init_pldm_fru_record_set_pdr(
    uint8_t **pdr,
    uint16_t rec_handle,
    uint16_t fru_id,
    uint32_t *pdr_size)
{
    uint32_t size =
        sizeof(struct pldm_pdr_hdr) + sizeof(pldm_pdr_fru_record_set_t);

    uint8_t *fru_record_set_pdr = (uint8_t *)fwk_mm_calloc(1, size);

    struct pldm_pdr_hdr *hdr = (struct pldm_pdr_hdr *)(&fru_record_set_pdr[0]);

    hdr->record_handle = rec_handle;
    hdr->version = 0x01;
    hdr->type = PLDM_PDR_FRU_RECORD_SET;
    hdr->record_change_num = 0x0;
    hdr->length = size - sizeof(struct pldm_pdr_hdr);

    pldm_pdr_fru_record_set_t *ptr =
        (pldm_pdr_fru_record_set_t
             *)(fru_record_set_pdr + sizeof(struct pldm_pdr_hdr));

    ptr->terminus_handle = 0x01;
    ptr->fru_rsi = fru_id;
    ptr->entity_type = PLDM_ENTITY_PROC;
    ptr->entity_instance_num = 0;
    ptr->container_id = 0;

    *pdr = fru_record_set_pdr;
    *pdr_size = size;
}

void mcp_setup_pdr(pldm_pdr_api_t *api)
{
    uint32_t record_handle = 1;
    uint32_t pdr_size = 0;
    pldm_pdr_t *repo;
    pldm_state_sensor_pdr_t *pldm_state_sensor_pdr;
    pldm_state_effecter_pdr_t *pldm_state_effecter_pdr;
    pldm_numeric_sensor_pdr_int32_t pldm_numeric_sensor_pdr_uint32;
    pldm_compact_numeric_sensor_pdr_t *pldm_compact_numeric_sensor_pdr;
    pldm_sensor_auxiliary_names_pdr_t *sensor_aux_name_pdr;
    pldm_entity_auxiliary_names_pdr_t *entity_aux_name_pdr;
    pldm_file_descriptor_pdr_t *file_descriptor_pdr;
    uint8_t *fru_record_set_pdr;

    /* create master repository which would hold all pdrs */
    repo = api->pldm_pdr_init();
    pldm_fw_mcp_ctx.pdr_info.pdr_owner = 1;
    pldm_fw_mcp_ctx.pdr_info.repo = repo;

    /* add the first pdr object to repo */
    // Numeric Sensor PDR
    init_pldm_numeric_sensor_pdr(
        &pldm_numeric_sensor_pdr_uint32,
        record_handle,
        PLDM_NUMERIC_SENSOR_ID_CPU0_TEMP,
        true);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)&pldm_numeric_sensor_pdr_uint32,
        sizeof(pldm_numeric_sensor_pdr_int32_t),
        false,
        1,
        &record_handle);
    record_handle++;

    // Compact Numeric Sensor PDR
    init_pldm_compact_numeric_sensor_pdr(
        &pldm_compact_numeric_sensor_pdr,
        record_handle,
        PLDM_COMPACT_NUMERIC_SENSOR_ID_TELEMETRY_FILE_SIZE,
        PLDM_ENTITY_DEVICE_FILE,
        1,
        0,
        "TelemetryFileSize",
        sizeof("TelemetryFileSize"),
        &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)pldm_compact_numeric_sensor_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(pldm_compact_numeric_sensor_pdr);

    init_pldm_compact_numeric_sensor_pdr(
        &pldm_compact_numeric_sensor_pdr,
        record_handle,
        PLDM_COMPACT_NUMERIC_SENSOR_ID_CRASHDUMP_FILE_SIZE,
        PLDM_ENTITY_DEVICE_FILE,
        2,
        0,
        "CrashDumpFileSize",
        sizeof("CrashDumpFileSize"),
        &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)pldm_compact_numeric_sensor_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(pldm_compact_numeric_sensor_pdr);

    // State Sensor PDR
    init_pldm_state_sensor_pdr(
        &pldm_state_sensor_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)pldm_state_sensor_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(pldm_state_sensor_pdr);

    // File Descriptor PDR for TelemetryDataFile
    init_pldm_file_descriptor_pdr_telemetry_data(
        &file_descriptor_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)file_descriptor_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(file_descriptor_pdr);

    // File Descriptor PDR for CrashDumpFile
    init_pldm_file_descriptor_pdr_crashdump_file(
        &file_descriptor_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)file_descriptor_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(file_descriptor_pdr);

    // Sensor Auxiliary Name PDR
    init_pldm_sensor_auxiliary_names_pdr(
        &sensor_aux_name_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)sensor_aux_name_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(sensor_aux_name_pdr);

    // Entity Auxiliary Name PDR
    init_pldm_entity_auxiliary_names_pdr(
        &entity_aux_name_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)entity_aux_name_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(entity_aux_name_pdr);

    // State Effecter PDR
    init_pldm_state_effecter_pdr(
        &pldm_state_effecter_pdr, record_handle, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)pldm_state_effecter_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(pldm_state_effecter_pdr);

    // Fru Record Set PDR
    init_pldm_fru_record_set_pdr(
        &fru_record_set_pdr, record_handle, 1, &pdr_size);
    api->pldm_pdr_add(
        repo,
        (uint8_t *)fru_record_set_pdr,
        pdr_size,
        false,
        1,
        &record_handle);
    record_handle++;
    fwk_mm_free(fru_record_set_pdr);
}

/*
 * pldm_fw would call into mcp_init to pass control to mcp routines to have bmc
 * initialiazed.
 */
void mcp_init(pldm_pdr_api_t *api)
{
    /* setup context */
    mcp_set_ctx(&pldm_fw_mcp_ctx);
    /* setup pdr */
    mcp_setup_pdr(api);

    /* setup platform event message */
#if 1
    event_queue_put(
        (uint8_t *)&numeric_sensor_event_data1,
        sizeof(numeric_sensor_event_data1),
        PLDM_SENSOR_EVENT,
        0x12345678);
    event_queue_put(
        (uint8_t *)&state_sensor_event_data1,
        sizeof(state_sensor_event_data1),
        PLDM_SENSOR_EVENT,
        0x12345678);
    event_queue_put(
        (uint8_t *)&cper_event_data1,
        sizeof(cper_event_data1),
        PLDM_CPER_EVENT,
        0x5E9F761B);
#endif

    FWK_LOG_INFO(MOD_NAME "mcp context:");
    pldm_fw_terminus_info(&pldm_fw_mcp_ctx);
}
