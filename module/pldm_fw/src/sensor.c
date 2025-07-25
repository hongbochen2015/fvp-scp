/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <internal/mod_pldm_fw_int.h>

#include <mod_pldm.h>
#include <mod_pldm_fw.h>

#include <fwk_core.h>
#include <fwk_log.h>

extern uint8_t crashdump_ptr[];
extern size_t crashdump_size;

const sensor_t sensor_handle[PLDM_NUMERIC_SENSOR_COUNT] = {
    {
        .data_size = sizeof(uint32_t),
        .get_sensor_reading = get_sensor_dimm_temp,
        .set_sensor_reading = NULL,
    },
    {
        .data_size = sizeof(uint32_t),
        .get_sensor_reading = get_sensor_cpu_temp,
        .set_sensor_reading = NULL,
    },
    {
        .data_size = sizeof(uint32_t),
        .get_sensor_reading = get_sensor_telemetry_file_size,
        .set_sensor_reading = NULL,
    },
    {
        .data_size = sizeof(uint32_t),
        .get_sensor_reading = get_sensor_crashdump_file_size,
        .set_sensor_reading = NULL,
    },
};

const sensor_t state_sensor_handle[PLDM_STATE_SENSOR_COUNT] = {
    {
        .data_size = 1, // compose sensor count
        .get_sensor_reading = get_sensor_cpu_health_state,
        .set_sensor_reading = NULL,
    },
};

const sensor_t state_effecter_handle[PLDM_STATE_EFFECTER_COUNT] = {
    {
        .data_size = 1, // compose sensor count
        .get_sensor_reading = get_effecter_telemetry_status,
        .set_sensor_reading = set_effecter_telemetry_status,
    },
};

/* Numeric Sensor */
int get_sensor_cpu_temp(void *data, uint32_t *size)
{
    int rc;
    uint64_t *sensor_value;
    uint16_t sensor_id;
    telemetry_agent_api_t *telemetry_agent_api;

    if (data == NULL || size == NULL) {
        return -1;
    }

    telemetry_agent_api = GET_TELEMETRY_AGENT_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX));
    sensor_id = PLDM_NUMERIC_SENSOR_ID_CPU0_TEMP;
    sensor_value = (uint64_t *)data;

    rc = telemetry_agent_api->telemetry_agent_process_get_sensor(
        &sensor_id, sensor_value);
    if (rc != 0) {
        FWK_LOG_CRIT("telemetry_agent_process_get_sensor error.\n");
    }

    *size = sizeof(uint32_t);

    return 0;
}

int get_sensor_dimm_temp(void *data, uint32_t *size)
{
    if (data == NULL || size == NULL) {
        return -1;
    }

    int *value = (int *)data;

    *value = 27;
    *size = sizeof(int);

    return 0;
}

int get_sensor_telemetry_file_size(void *data, uint32_t *size)
{
    int rc;
    telemetry_agent_api_t *telemetry_agent_api;

    if (data == NULL || size == NULL) {
        return -1;
    }

    telemetry_agent_api = GET_TELEMETRY_AGENT_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX));

    size_t *value = (size_t *)data;
    rc = telemetry_agent_api->get_telemetry_payload_length(value);
    if (rc != 0) {
        FWK_LOG_CRIT("telemetry_agent_get_telemetry_length error.\n");
        return rc;
    }

    *size = sizeof(size_t);
    return rc;
}

int get_sensor_crashdump_file_size(void *data, uint32_t *size)
{
    if (data == NULL || size == NULL) {
        return -1;
    }

    size_t *value = (size_t *)data;

    *value = crashdump_size;
    *size = sizeof(crashdump_size);

    return 0;
}

int numeric_sensor_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    uint64_t *result,
    uint32_t *size)
{
    if (result == NULL || size == NULL) {
        return -1;
    }

    size_t idx = (size_t)(sensor_id - OBJECT_ID_BASE);
    if (idx >= PLDM_NUMERIC_SENSOR_COUNT) {
        return -1;
    }

    const sensor_t *info = &sensor_handle[idx];
    int rc = -1;

    switch (operation) {
    case SENSOR_HANDLE_OPERATION_GET:
        if (info->get_sensor_reading == NULL) {
            return -1;
        }

        rc = info->get_sensor_reading(result, size);
        break;
    case SENSOR_HANDLE_OPERATION_SET:
        if (info->set_sensor_reading == NULL) {
            return -1;
        }

        rc = info->set_sensor_reading(result, size);
        break;
    default:
        rc = -1;
        break;
    }

    return rc;
}

/* State Sensor */
int get_sensor_cpu_health_state(void *data, uint32_t *size)
{
    if (data == NULL || size == NULL) {
        return -1;
    }

    FWK_LOG_CRIT("GET_STATE_HEALTH\n");
    get_sensor_state_field *field = (get_sensor_state_field *)data;

    field->sensor_op_state = PLDM_SENSOR_ENABLED;
    field->present_state = PLDM_STATE_SET_HEALTH_STATE_NORMAL;
    field->previous_state = PLDM_STATE_SET_HEALTH_STATE_NON_CRITICAL;
    field->event_state = PLDM_SENSOR_NORMAL;

    *size = 1;
    return 0;
}

int state_sensor_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    void *result,
    uint32_t *size)
{
    if (result == NULL || size == NULL) {
        return -1;
    }

    size_t idx = (size_t)(sensor_id - OBJECT_ID_BASE);
    if (idx >= PLDM_STATE_SENSOR_COUNT) {
        return -1;
    }

    const sensor_t *info = &state_sensor_handle[idx];
    int rc = -1;

    switch (operation) {
    case SENSOR_HANDLE_OPERATION_GET:
        if (info->get_sensor_reading == NULL) {
            return -1;
        }

        rc = info->get_sensor_reading(result, size);
        break;
    case SENSOR_HANDLE_OPERATION_SET:
        if (info->set_sensor_reading == NULL) {
            return -1;
        }

        rc = info->set_sensor_reading(result, size);
        break;
    default:
        rc = -1;
        break;
    }

    return rc;
}

/* State Effecter */
int set_effecter_telemetry_status(void *data, uint32_t *size)
{
    if (data == NULL || size == NULL) {
        return -1;
    }

    struct fwk_event event;
    int rc;
    uint32_t composite_effecter_count = *size;
    set_effecter_state_field *fields = (set_effecter_state_field *)data;

    for (uint32_t idx = 0; idx < composite_effecter_count; idx++) {
        if (fields[idx].set_request == PLDM_REQUEST_SET) {
            uint8_t event_id = fields[idx].effecter_state == 1 ?
                TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_ENABLE :
                TELEMETRY_AGENT_EVENT_SEND_SCMI_INBAND_DISABLE;

            // Send a PLDM event to notify receiver
            event = (struct fwk_event){
                .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_TELEMETRY_AGENT),
                .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_PLDM_FW),
                .id =
                    FWK_ID_EVENT_INIT(FWK_MODULE_IDX_TELEMETRY_AGENT, event_id),
            };

            rc = fwk_put_event(&event);
            if (rc != FWK_SUCCESS) {
                FWK_LOG_CRIT(
                    "Event Failed - "
                    "telemetry_agent_EVENT_SEND_SCMI_INBAND");
            }
        }
    }
    return 0;
}

int get_effecter_telemetry_status(void *data, uint32_t *size)
{
    if (data == NULL || size == NULL) {
        return -1;
    }

    pldm_get_state_effecter_states_resp_t *resp_fields =
        (pldm_get_state_effecter_states_resp_t *)data;
    telemetry_agent_api_t *telemetry_agent_api;

    /* get telemetry_agent api to access required api*/
    telemetry_agent_api = GET_TELEMETRY_AGENT_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX));

    resp_fields->completion_code = PLDM_SUCCESS;
    resp_fields->comp_effecter_count = 1;
    *size = 1;

    resp_fields->field[0].effecter_op_state =
        EFFECTER_OPER_STATE_ENABLED_NOUPDATEPENDING;
    resp_fields->field[0].pending_state = 0;
    resp_fields->field[0].present_state =
        telemetry_agent_api->get_telemetry_state();

    return 0;
}

int state_effecter_dispatch_call(
    sensor_handle_operation_t operation,
    uint16_t sensor_id,
    void *result,
    uint32_t *size)
{
    if (result == NULL || size == NULL) {
        return -1;
    }

    size_t idx = (size_t)(sensor_id - OBJECT_ID_BASE);
    if (idx >= PLDM_STATE_EFFECTER_COUNT) {
        return -1;
    }

    const sensor_t *info = &state_effecter_handle[idx];
    int rc = -1;

    switch (operation) {
    case SENSOR_HANDLE_OPERATION_GET:
        if (info->get_sensor_reading == NULL) {
            return -1;
        }

        rc = info->get_sensor_reading(result, size);
        break;
    case SENSOR_HANDLE_OPERATION_SET:
        if (info->set_sensor_reading == NULL) {
            return -1;
        }

        rc = info->set_sensor_reading(result, size);
        break;
    default:
        rc = -1;
        break;
    }

    return rc;
}
