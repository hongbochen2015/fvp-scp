/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_PLDM_FW_INT_H
#define MOD_PLDM_FW_INT_H

#include <internal/Cper.h>
#include <internal/UefiBaseTypes.h>

#include <mod_mctp_fw.h>
#include <mod_pldm.h>
#include <mod_pldm_fw.h>
#include <mod_telemetry_agent.h>

#include <fwk_assert.h>

/* Helper macros to simplify nested access */
#define PLDM_BASE_API  pldm_base_api
#define PLDM_BASE_ELEM pldm_base_elem

#define PLDM_PLATFORM_API  pldm_platform_api
#define PLDM_PLATFORM_ELEM pldm_platform_elem

#define PLDM_PDR_API  pldm_pdr_api
#define PLDM_PDR_ELEM pldm_pdr_elem

#define PLDM_FRU_API  pldm_fru_api
#define PLDM_FRU_ELEM pldm_fru_elem

#define PLDM_UTILS_API  pldm_utils_api
#define PLDM_UTILS_ELEM pldm_utils_elem

#define PLDM_FILE_TRANSFER_API  pldm_file_transfer_api
#define PLDM_FILE_TRANSFER_ELEM pldm_file_transfer_elem

#define MCTP_FW_API  mctp_fw_api
#define MCTP_FW_ELEM mctp_fw_elem

#define TELEMETRY_AGENT_API  telemetry_agent_api
#define TELEMETRY_AGENT_ELEM telemetry_agent_elem

#define PLDM_FW_ELEM pldm_fw_elem

#define GET_PLDM_PDR_API(ctx) ctx->PLDM_FW_ELEM.PLDM_PDR_ELEM.PLDM_PDR_API

#define GET_PLDM_PLATFORM_API(ctx) \
    ctx->PLDM_FW_ELEM.PLDM_PLATFORM_ELEM.PLDM_PLATFORM_API

#define GET_PLDM_BASE_API(ctx) ctx->PLDM_FW_ELEM.PLDM_BASE_ELEM.PLDM_BASE_API

#define GET_PLDM_FRU_API(ctx) ctx->PLDM_FW_ELEM.PLDM_FRU_ELEM.PLDM_FRU_API

#define GET_PLDM_UTILS_API(ctx) ctx->PLDM_FW_ELEM.PLDM_UTILS_ELEM.PLDM_UTILS_API

#define GET_PLDM_FILE_TRANSFER_API(ctx) \
    ctx->PLDM_FW_ELEM.PLDM_FILE_TRANSFER_ELEM.PLDM_FILE_TRANSFER_API

#define GET_MCTP_FW_API(ctx) ctx->PLDM_FW_ELEM.MCTP_FW_ELEM.MCTP_FW_API

#define GET_TELEMETRY_AGENT_API(ctx) \
    ctx->PLDM_FW_ELEM.TELEMETRY_AGENT_ELEM.TELEMETRY_AGENT_API

/*
 * wrapper macro around assert to be used for checking if a pldm command was
 * successfully processed
 */
#define PLDM_ASSERT(x) assert(PLDM_SUCCESS == (x))

/* commonly used pldm struct sizes */
#define PLDM_MSG_HDR_T_SIZE (sizeof(pldm_msg_hdr_t))
#define PLDM_MSG_T_SIZE     (sizeof(pldm_msg_t))

/* utility macros */
#define BITS_PER_BYTE    (8U)
#define PLDM_INSTANCE_ID (0U)
#define PLDM_TYPES_COUNT (8U)

/*
 * pldm_fw uses quite a bit of memory allocations throughout its lifecycle. This
 * macro helps in checking for allocation failures.
 */
#define MM_ASSERT(x) assert(NULL != x)

#define PLDM_MAX_PDR 5U

#define EVENT_MAX_SIZE        256
#define EVENT_QUEUE_SIZE      5
#define EVENT_MAX_BUFFER_SIZE 32

#define MAX_FD 32

#define MULTIPART_RECEIVE_MAX_BTYES 256
typedef enum {
    PLDM_FILE_IDENTIFIER_TELEMETRY = 1,
    PLDM_FILE_IDENTIFIER_CRASHDUMP,
} pldm_file_identifier_t;

/* type for pldm_base element */
typedef struct pldm_base_elem {
    pldm_base_api_t *pldm_base_api;
} pldm_base_elem_t;

/* type for telemetry_agent element */
typedef struct telemetry_agent_elem {
    telemetry_agent_api_t *telemetry_agent_api;
} telemetry_agent_elem_t;

/* type for mctp_fw element */
typedef struct mctp_fw_elem {
    mctp_fw_api_t *mctp_fw_api;
} mctp_fw_elem_t;

/* type for pldm_platform element */
typedef struct pldm_platform_elem {
    pldm_platform_api_t *pldm_platform_api;
} pldm_platform_elem_t;

/* type for pldm_pdr element */
typedef struct pldm_pdr_elem {
    pldm_pdr_api_t *pldm_pdr_api;
} pldm_pdr_elem_t;

/* type for pldm_fru element */
typedef struct pldm_fru_elem {
    pldm_fru_api_t *pldm_fru_api;
} pldm_fru_elem_t;

/* type for pldm utils element */
typedef struct pldm_utils_elem {
    pldm_utils_api_t *pldm_utils_api;
} pldm_utils_elem_t;

/* type for pldm utils element */
typedef struct pldm_file_transfer_elem {
    pldm_file_transfer_api_t *pldm_file_transfer_api;
} pldm_file_transfer_elem_t;

/* File Information */
typedef struct file {
    bool file_used;
    uint16_t file_identifier;
    uint8_t transfer_flag;
    uint32_t next_data_transfer_handle;
    uint32_t sendingBytes;
} file_t;

/* Platform Event Message Data */
struct event {
    uint32_t size;
    uint16_t id;
    uint8_t class;
    uint32_t checksum;
    uint8_t data[EVENT_MAX_SIZE];
};

struct pldm_event_queue {
    int head;
    int tail;
    int length;
    struct event events[EVENT_QUEUE_SIZE];
};

struct _pldm_cper_event_data_firmware_error_record_reference {
    uint8_t format_version;
    uint8_t format_type;
    uint16_t event_data_length;
    EFI_COMMON_ERROR_RECORD_HEADER header;
    EFI_ERROR_SECTION_DESCRIPTOR section_descriptor;
    EFI_FIRMWARE_ERROR_DATA section_data;
} __attribute__((packed));

struct _pldm_event_data_numeric_sensor_state_uint8 {
    uint16_t sensor_id;
    uint8_t sensor_event_class;
    uint8_t event_state;
    uint8_t previous_event_state;
    uint8_t sensor_data_size;
    uint8_t presentReading;
} __attribute__((packed));

struct _pldm_event_data_state_sensor_state {
    uint16_t sensor_id;
    uint8_t sensor_event_class;
    uint8_t sensor_offset;
    uint8_t event_state;
    uint8_t previous_event_state;
} __attribute__((packed));

typedef struct _pldm_cper_event_data_firmware_error_record_reference
    pldm_cper_event_data_firmware_error_record_reference;

typedef struct _pldm_event_data_numeric_sensor_state_uint8
    pldm_event_data_numeric_sensor_state_uint8;

typedef struct _pldm_event_data_state_sensor_state
    pldm_event_data_state_sensor_state;

/* each pdr would be represented by a pointer to hold the base address and a
 * size_t object to hold the size of that pdr */
typedef struct pdr {
    uint8_t *p;
    size_t sz;
} pdr_t;

/* representation of a pldm pdr object */
typedef struct pdr_info {
    /* if the owner this object is a pdr owner, set this flag to true */
    bool pdr_owner;
    /* if pdr owner, initialize repo with proper pdr repo address. If the holder
     * of this object is not the pdr owner, this pointer holds garbage and
     * should not be accessed. For safety it is recommended that the owner of
     * such an object should set this pointer to zero */
    pldm_pdr_t *repo;
    /* index to keep track of pdr updates */
    uint8_t idx;
    /* an array of pdr elements pointers. For simplicity, the maximum pdrs have
     * been limited to PLDM_MAX_PDR */
    pdr_t pdr[PLDM_MAX_PDR];
    /**/
} pdr_info_t;

/*
 * each pldm type can support multiple versions. Each version can again support
 * n number of commands. This type is held as an aggregate within pldm_info
 * struct to store the aforementioned information.
 */
typedef struct version {
    uint8_t idx;
    uint8_t commands_count;
    uint8_t *commands;
    ver32_t version;
} version_t;

/*
 * pldm info type holds a pointer to version type. It is a map of one pldm type
 * obejct (represented by type field) to n number of version object.
 */
typedef struct pldm_info {
    uint8_t type;
    uint8_t idx;
    uint8_t version_count;
    version_t *version;
} pldm_info_t;

/*
 * terminals which have the capability to send events can be configured with the
 * address and other information of terminals that would require those events.
 * In pldm specs these receivers are called event receiver. ctx for terminals in
 * case of this framework holds an object of the below type.
 */
typedef struct receiver_ev_state {
    uint8_t global_enable;
    uint8_t receiver_addr;
    uint8_t heartbeat_timer;
    uint8_t transport_protocol_type;
} receiver_ev_state_t;

/*
 * Any pldm terminus which supports pldm_base type should use the following type
 * to define basic pldm_base params supported by that terminus.
 */
typedef struct pldm_fw_terminus_ctx {
    uint8_t tid;
    uint8_t types_count;
    uint8_t idx;
    pldm_info_t *pldm_info;
    receiver_ev_state_t receiver_ev_state;
    pdr_info_t pdr_info;

    struct pldm_event_queue event_queue;
    uint16_t event_terminus_max_buffer_size;
    uint16_t event_receiver_max_buffer_size;
} pldm_fw_terminus_ctx_t;

/* different handshakes/sequences supported by the firmware */
typedef enum {
    PLDM_FW_DISCOVERY,
} pldm_fw_state_t;

/* Generic type for pldm_fw elements */
typedef struct pldm_fw_elem_ctx_t {
    fwk_id_t id;
    pldm_fw_elem_config_t *pldm_fw_config;
    fwk_id_t driver_id;

    union {
        pldm_base_elem_t pldm_base_elem;
        telemetry_agent_elem_t telemetry_agent_elem;
        mctp_fw_elem_t mctp_fw_elem;
        pldm_platform_elem_t pldm_platform_elem;
        pldm_pdr_elem_t pldm_pdr_elem;
        pldm_fru_elem_t pldm_fru_elem;
        pldm_utils_elem_t pldm_utils_elem;
        pldm_file_transfer_elem_t pldm_file_transfer_elem;
    } pldm_fw_elem;
} pldm_fw_elem_ctx_t;

/* pldm_fw_ctx type */
typedef struct pldm_fw_ctx {
    /* PLDM config*/
    pldm_fw_data_t *data;

    /* Channel config */
    pldm_fw_elem_ctx_t *elem_ctx_table;

    /* Number of channels */
    unsigned int elem_count;
} pldm_fw_ctx_t;

int send_pldm_packet(
    uint32_t bus,
    bool tag_owner,
    uint8_t msg_tag,
    pldm_msg_t *pkt,
    size_t size);

/*
 * pldm_fw would call into mcp_init to pass control to mcp routines to have bmc
 * initialiazed.
 */
void mcp_init(pldm_pdr_api_t *api);

/* Prints the ctx object onto the terminal */
void pldm_fw_terminus_info(pldm_fw_terminus_ctx_t *ctx);

/* returns the elements ctx */
pldm_fw_elem_ctx_t *pldm_fw_get_elem_ctx(unsigned int elem_id);

int event_queue_put(
    uint8_t *event_data,
    uint32_t event_size,
    uint8_t event_class,
    uint32_t checksum);

int event_queue_get(
    uint8_t *event_data,
    uint32_t *event_size,
    uint16_t *event_id,
    uint8_t *event_class,
    uint32_t *checksum);

int get_fru_record_table_size();
const uint8_t *get_fru_record_table_data();

int get_available_file_table();

/* Debug Command Line */
int send_pldm_platform_event_message(
    uint16_t tid,
    uint32_t data_transfer_handle);
int send_pldm_platform_event_message_cper(
    uint16_t tid,
    uint32_t data_transfer_handle);
int send_pldm_platform_event_message_state_sensor(
    uint16_t tid,
    uint32_t data_transfer_handle,
    uint16_t sensor_id,
    uint8_t sensor_offset,
    uint8_t sensor_state);
int send_pldm_platform_event_message_pdr_change(
    uint16_t tid,
    uint32_t data_transfer_handle);

#define OBJECT_ID_BASE 1
typedef enum {
    PLDM_NUMERIC_SENSOR_ID_DIMM0_TEMP = OBJECT_ID_BASE,
    PLDM_NUMERIC_SENSOR_ID_CPU0_TEMP,
    PLDM_COMPACT_NUMERIC_SENSOR_ID_TELEMETRY_FILE_SIZE,
    PLDM_COMPACT_NUMERIC_SENSOR_ID_CRASHDUMP_FILE_SIZE,
    PLDM_NUMERIC_SENSOR_ID_MAX_PLUS_ONE, /* sentinel */
} sensor_id_t;
#define PLDM_NUMERIC_SENSOR_COUNT \
    (PLDM_NUMERIC_SENSOR_ID_MAX_PLUS_ONE - OBJECT_ID_BASE)

typedef enum {
    PLDM_STATE_EFFECTER_ID_TELEMETRY = OBJECT_ID_BASE,
    PLDM_STATE_EFFECTER_ID_MAX_PLUS_ONE, /* sentinel */
} state_effecter_id_t;
#define PLDM_STATE_EFFECTER_COUNT \
    (PLDM_STATE_EFFECTER_ID_MAX_PLUS_ONE - OBJECT_ID_BASE)

typedef enum {
    PLDM_STATE_SENSOR_ID_HEALTH = OBJECT_ID_BASE,
    PLDM_STATE_SENSOR_ID_MAX_PLUS_ONE, /* sentinel */
} state_sensor_id_t;
#define PLDM_STATE_SENSOR_COUNT \
    (PLDM_STATE_SENSOR_ID_MAX_PLUS_ONE - OBJECT_ID_BASE)

typedef enum {
    SENSOR_HANDLE_OPERATION_GET,
    SENSOR_HANDLE_OPERATION_SET,
} sensor_handle_operation_t;

typedef int (*sensor_handle_t)(void *data, uint32_t *size);
typedef struct {
    uint32_t data_size;
    sensor_handle_t get_sensor_reading;
    sensor_handle_t set_sensor_reading;
} sensor_t;

// Numeric Sensor
int get_sensor_cpu_temp(void *data, uint32_t *size);
int get_sensor_dimm_temp(void *data, uint32_t *size);
int get_sensor_telemetry_file_size(void *data, uint32_t *size);
int get_sensor_crashdump_file_size(void *data, uint32_t *size);

int numeric_sensor_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    uint64_t *result,
    uint32_t *size);

// State Sensor
int get_sensor_cpu_health_state(void *data, uint32_t *size);

int state_sensor_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    void *result,
    uint32_t *size);

// State Effecter
int get_effecter_telemetry_status(void *data, uint32_t *size);
int set_effecter_telemetry_status(void *data, uint32_t *size);

int state_effecter_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    void *result,
    uint32_t *size);
#endif
