
/*
 * Arm SCP/MCP Software
 * Copyright (c) 2017-2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      telemetry_agent support
 */
#ifndef MOD_TELEMETRY_AGENT_H
#define MOD_TELEMETRY_AGENT_H
#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module_idx.h>

#include <stddef.h>

/* telemetry payload parsing */
#define PROLOGUE_SIZE_DWORD 4
#define STD_LINE_SIZE       4
#define EXT_LINE_SIZE       6

/* offsets for dwords contained in the payload lines */
#define LINE_ID_OFFSET             1
#define LINE_DATA_LOW_OFFSET       2
#define LINE_DATA_HIGH_OFFSET      3
#define LINE_TIMESTAMP_LOW_OFFSET  4
#define LINE_TIMESTAMP_HIGH_OFFSET 5

/* sensor map defines */
#define SENSOR_MAP_BASE_SIZE 120
#define EMPTY                0xFFFF

#define SHMTI_CACHE_SIZE 1024

/* Protocol Id : OEM (0x80), Message Id : 0x3 */
#define MESSAGE_HEADER_CRASHDUMP_EVENT 0x20003

typedef struct {
    uint16_t sensor_id;
    uint64_t val;
    uint64_t timestamp;
} sensor_entry;

typedef struct {
    sensor_entry *table;
    int size;
    int count;
    bool init;
} sensor_map;

struct mod_telemetry_agent_config {
    /*! IRQ number of the receive interrupt line */
    unsigned int irq;
    /*! Base address of the registers of the incoming MHU */
    uintptr_t recv;
    /*! Base address of the registers of the outgoing MHU */
    uintptr_t send;
};

/* type for exposing telemetry_agent apis to be used by other modules */
typedef struct telemetry_agent_api_t {
    int (*telemetry_agent_process_get_sensor)(
        uint16_t *sensor_id,
        uint64_t *sensor_data);
    int (*get_telemetry_shmti)(uint8_t **shmti, size_t *shmti_size);
    int (*get_telemetry_payload_length)(size_t *size);
    int (*set_telemetry_payload_length)(size_t size);
    uint8_t (*get_telemetry_state)(void);
} telemetry_agent_api_t;

enum {
    TELEMETRY_AGENT_BIND_REQ_API_IDX,
    TELEMETRY_AGENT_BIND_REQ_API_IDX_COUNT,
};

enum {
    TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_ENABLE,
    TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_DISABLE,
    TELEMETRY_AGENT_EVENT_SCMI_READY,
    TELEMETRY_AGENT_EVENT_SCMI_SENSOR_SENSOR_READING_GET,
    TELEMETRY_AGENT_EVENT_COUNT,
};

#endif /* MOD_TELEMETRY_AGENT_H */
