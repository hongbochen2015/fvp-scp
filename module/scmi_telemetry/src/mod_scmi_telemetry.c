/*
 * Arm SCP/MCP Software
 * Copyright (c) 2015-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCMI telemetry protocol support.
 */

#include <internal/scmi_telemetry.h>

#include <mod_scmi.h>
#include <mod_scmi_telemetry.h>
#include <mod_sensor.h>
#include <mod_timer.h>

#include <fwk_assert.h>
#include <fwk_core.h>
#include <fwk_event.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_status.h>
#include <fwk_string.h>
#include <fwk_telemetry.h>
#include <fwk_telemetry_evt.h>

#include <stdbool.h>
#include <stdint.h>

#define MOD_SCMI_TELEMETRY_NOTIFICATION_COUNT 1
#define NOT_ALLOC                             255
#define MIN_SIZE                              16
#define MAX_SIZE                              256

struct telemetry_operations {
    /*
     * Service identifier currently requesting operation from this telemetry.
     * A 'none' value means that there is no pending request.
     */
    fwk_id_t service_id;
};

struct mod_scmi_telemetry_ctx {
    /* Number of shared memory regions */
    unsigned int region_count;

    /* Number of event IDs */
    unsigned int event_count;

    /* SCMI protocol module to SCMI module API */
    const struct mod_scmi_from_protocol_api *scmi_api;

    /* Telemetry module API */
    const struct mod_telemetry_api *telemetry_api;

    /* Telemetry module configuration data */
    const struct mod_scmi_telemetry_config *config;

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    /* Number of active agents */
    unsigned int agent_count;

    /* SCMI notification API */
    const struct mod_scmi_notification_api *scmi_notification_api;
#endif
    struct mod_tele_info *info;

    /* Alarm API for telemetry*/
    const struct mod_timer_alarm_api *tele_alarm_api;

    /* Sensor count */
    unsigned int sensor_count;

    /* Sensor API */
    const struct mod_sensor_api *sensor_api;

    /* Array of sensor values -- mimic scmi_sensor*/
    struct mod_sensor_data *sensor_values;

    /* Per agent telemetry descriptionconfig (CONFIG_SET/GET) */
    struct tele_config_data *config_data;

    /* Update interval count */
    unsigned int interval_count;

    // for DE_ENABLED_LIST -- hack-ish, needs more thought
    /* Enabled DE array */
    unsigned int **de_enabled_array;

    /* Enabled group array */
    unsigned int **group_enabled_array;

    /* Number of enabled events */
    unsigned int *num_de_enabled;

    /* Number of enabled events */
    unsigned int *num_group_enabled;

    /* Max index in de_enabled_array */
    unsigned int *de_enabled_max_index;

    /* Max index in group_enabled_array */
    unsigned int *group_enabled_max_index;

    struct scmi_telemetry_update *notif;

    unsigned int *agent_idx_to_id;

    bool *tele_enabled;

    unsigned int group_count;

    uint8_t de_rev_uuid[16];
};

static int scmi_telemetry_protocol_version_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_protocol_attributes_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_protocol_msg_attributes_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_list_mmtdcr_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_de_description_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_list_update_intervals_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_de_configure_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_de_enabled_list_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
static int scmi_telemetry_enable_notify_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
#endif
static int scmi_telemetry_config_set_handler(
    fwk_id_t service_id,
    const uint32_t *payload);
static int scmi_telemetry_config_get_handler(
    fwk_id_t service_id,
    const uint32_t *payload);

/*
 * Internal variables.
 */
static struct mod_scmi_telemetry_ctx scmi_telemetry_ctx;

static int (*handler_table[MOD_SCMI_TELEMETRY_COMMAND_COUNT])(
    fwk_id_t,
    const uint32_t *) = {
    [MOD_SCMI_PROTOCOL_VERSION] = scmi_telemetry_protocol_version_handler,
    [MOD_SCMI_PROTOCOL_ATTRIBUTES] = scmi_telemetry_protocol_attributes_handler,
    [MOD_SCMI_PROTOCOL_MESSAGE_ATTRIBUTES] =
        scmi_telemetry_protocol_msg_attributes_handler,
    [MOD_SCMI_TELEMETRY_LIST_MMTDCR] = scmi_telemetry_list_mmtdcr_handler,
    [MOD_SCMI_TELEMETRY_DE_DESCRIPTION] = scmi_telemetry_de_description_handler,
    [MOD_SCMI_TELEMETRY_LIST_UPDATE_INTERVALS] =
        scmi_telemetry_list_update_intervals_handler,
    [MOD_SCMI_TELEMETRY_DE_CONFIGURE] = scmi_telemetry_de_configure_handler,
    [MOD_SCMI_TELEMETRY_DE_ENABLED_LIST] =
        scmi_telemetry_de_enabled_list_handler,
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    [MOD_SCMI_TELEMETRY_ENABLE_NOTIFY] = scmi_telemetry_enable_notify_handler,
#endif
    [MOD_SCMI_TELEMETRY_CONFIG_SET] = scmi_telemetry_config_set_handler,

    [MOD_SCMI_TELEMETRY_CONFIG_GET] = scmi_telemetry_config_get_handler,
};

static unsigned int payload_size_table[MOD_SCMI_TELEMETRY_COMMAND_COUNT] = {
    [MOD_SCMI_PROTOCOL_VERSION] = 0,
    [MOD_SCMI_PROTOCOL_ATTRIBUTES] = 0,
    [MOD_SCMI_PROTOCOL_MESSAGE_ATTRIBUTES] =
        (unsigned int)sizeof(struct scmi_protocol_message_attributes_a2p),
    [MOD_SCMI_TELEMETRY_LIST_MMTDCR] =
        (unsigned int)sizeof(struct scmi_telemetry_list_mmtdcr_a2p),
    [MOD_SCMI_TELEMETRY_DE_DESCRIPTION] =
        (unsigned int)sizeof(struct scmi_telemetry_de_description_a2p),
    [MOD_SCMI_TELEMETRY_LIST_UPDATE_INTERVALS] =
        (unsigned int)sizeof(struct scmi_telemetry_list_update_intervals_a2p),
    [MOD_SCMI_TELEMETRY_DE_CONFIGURE] =
        (unsigned int)sizeof(struct scmi_telemetry_de_configure_a2p),
    [MOD_SCMI_TELEMETRY_DE_ENABLED_LIST] =
        (unsigned int)sizeof(struct scmi_telemetry_de_enabled_list_a2p),
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    [MOD_SCMI_TELEMETRY_ENABLE_NOTIFY] =
        (unsigned int)sizeof(struct scmi_telemetry_protocol_enable_notify_a2p),
#endif
    [MOD_SCMI_TELEMETRY_CONFIG_SET] =
        (unsigned int)sizeof(struct scmi_telemetry_protocol_config_set_a2p),
    [MOD_SCMI_TELEMETRY_CONFIG_GET] =
        (unsigned int)sizeof(struct scmi_telemetry_protocol_config_get_a2p),
};

/* Helper function to get agent_idx from agent_id */
static int agent_id_to_idx(unsigned int agent_id, unsigned int *agent_idx)
{
    unsigned i = 0;

    for (i = 0; i < scmi_telemetry_ctx.agent_count; i++) {
        if (scmi_telemetry_ctx.agent_idx_to_id[i] == agent_id) {
            *agent_idx = i;
            return FWK_SUCCESS;
        }
    }

    return FWK_E_PARAM;
}

/*
 * Telemetry protocol implementation
 */
static int scmi_telemetry_protocol_version_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    static int count = 0;
    struct scmi_protocol_version_p2a return_values = {
        .status = (int32_t)SCMI_SUCCESS,
        .version = SCMI_PROTOCOL_VERSION_TELEMETRY,
    };
    count++;

    return scmi_telemetry_ctx.scmi_api->respond(
        service_id, &return_values, sizeof(return_values));
}

static int scmi_telemetry_protocol_attributes_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    struct scmi_telemetry_protocol_attributes_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
        // TODO: Per agent view of events/groups
        .de_num = scmi_telemetry_ctx.event_count,
        .groups_num = scmi_telemetry_ctx.group_count,
        // TODO: Add support for async read + continuous update
    };
    int status;
    unsigned int agent_id, agent_idx = 0;

    FWK_LOG_CRIT("Checking agent\n");
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;
    FWK_LOG_CRIT("agent id %u\n", agent_id);

    status = agent_id_to_idx(agent_id, &agent_idx);
    if (status != FWK_SUCCESS)
        goto exit;

    // Fetch agent view
    // No agent view for FCs in this prototype
    return_values.attributes_1 = SCMI_TELE_PROTOCOL_ATTRIBUTES1(
        0, // Single read
        1, // Continuous Update
        (((*scmi_telemetry_ctx.config->info)[agent_idx]).alarms_count >
         1), // Group specific sampling rate
        1, // Reset support
        !!scmi_telemetry_ctx.config->fch_count,
        ((*scmi_telemetry_ctx.config->info)[agent_idx]).shmti_count);

    return_values.status = (int32_t)SCMI_SUCCESS;

    // Need to also populate the uuid from somewhere
    fwk_str_memcpy(
        &return_values.de_implementation_rev_dword0,
        &scmi_telemetry_ctx.de_rev_uuid,
        16);

exit:
    return scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        &return_values,
        (return_values.status == SCMI_SUCCESS) ? sizeof(return_values) :
                                                 sizeof(return_values.status));
}

static int scmi_telemetry_protocol_msg_attributes_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    const struct scmi_protocol_message_attributes_a2p *parameters;
    struct scmi_protocol_message_attributes_p2a return_values;

    parameters = (const struct scmi_protocol_message_attributes_a2p *)payload;

    if ((parameters->message_id < FWK_ARRAY_SIZE(handler_table)) &&
        (handler_table[parameters->message_id] != NULL)) {
        return_values = (struct scmi_protocol_message_attributes_p2a){
            .status = SCMI_SUCCESS,
            /* All commands have an attributes value of 0 */
            .attributes = 0,
        };
    } else {
        return_values.status = (int32_t)SCMI_NOT_FOUND;
    }

    return scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        &return_values,
        (return_values.status == SCMI_SUCCESS) ? sizeof(return_values) :
                                                 sizeof(return_values.status));
}

static int scmi_telemetry_list_mmtdcr_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    // Code almost 1:1 to scmi_perf_describe_levels
    int status, respond_status;
    size_t max_payload_size;
    const struct scmi_telemetry_list_mmtdcr_a2p *parameters;
    const struct mod_scmi_telemetry_shmti_config *shmti_config;
    struct scmi_telemetry_region tdcr;
    unsigned int num_tdcr, index, index_max;
    size_t payload_size;
    size_t region_count = 0;
    // Maybe differentiate region count based on service_id? unsure
    struct scmi_telemetry_list_mmtdcr_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };
    unsigned int agent_id, agent_idx = 0;

    payload_size = sizeof(return_values);

    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;

    status = agent_id_to_idx(agent_id, &agent_idx);
    if (status != FWK_SUCCESS)
        goto exit;

    // Fetch agent view
    region_count = ((*scmi_telemetry_ctx.config->info)[agent_idx]).shmti_count;

    status = scmi_telemetry_ctx.scmi_api->get_max_payload_size(
        service_id, &max_payload_size);
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    status =
        (SCMI_TELE_TDCR_MAX(max_payload_size) > 0) ? FWK_SUCCESS : FWK_E_SIZE;
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    parameters = (const struct scmi_telemetry_list_mmtdcr_a2p *)payload;

    /* Validate level index */
    index = parameters->index;
    if (index >= region_count) {
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;

        goto exit;
    }

    /* Identify the maximum number of TDCRs we can send at once */
    if (SCMI_TELE_TDCR_MAX(max_payload_size) < (region_count - index)) {
        num_tdcr = (unsigned int)SCMI_TELE_TDCR_MAX(max_payload_size);
    } else {
        num_tdcr = (unsigned int)(region_count - index);
    }

    index_max = (index + num_tdcr - 1);

    /* Copy region data into returned data structure */
    for (; index <= index_max; index++, payload_size += sizeof(tdcr)) {
        shmti_config =
            &((*(*scmi_telemetry_ctx.config->info)[agent_idx].shmti)[index]);
        tdcr.id = index;
        /* How to handle System Access Port? */
        tdcr.address_low =
            (uint32_t)((shmti_config->address - 0xA0000000) & ~0UL);
        tdcr.address_high = (uint32_t)(shmti_config->address >> 32);
        tdcr.length = shmti_config->length;

        status = scmi_telemetry_ctx.scmi_api->write_payload(
            service_id, payload_size, &tdcr, sizeof(tdcr));
        if (status != FWK_SUCCESS) {
            goto exit;
        }
    }

    return_values = (struct scmi_telemetry_list_mmtdcr_p2a){
        .status = SCMI_SUCCESS,
        .num_tdcr = SCMI_TELE_NUM_TDCR(num_tdcr, (region_count - index_max - 1))
    };

    status = scmi_telemetry_ctx.scmi_api->write_payload(
        service_id, 0, &return_values, sizeof(return_values));

exit:
    respond_status = scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        (return_values.status == SCMI_SUCCESS) ? NULL : &return_values.status,
        (return_values.status == SCMI_SUCCESS) ? payload_size :
                                                 sizeof(return_values.status));
    if (respond_status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }

    return status;
}

static int scmi_telemetry_de_description_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    // Code almost 1:1 to scmi_perf_describe_levels
    int status, respond_status;
    size_t max_payload_size;
    const struct scmi_telemetry_de_description_a2p *parameters;
    struct scmi_tele_de_desc de_desc;
    struct scmi_tele_de_desc_fc dfc;
    char name[16];
    unsigned int num_desc, index, index_max;
    size_t payload_size;
    size_t event_count = scmi_telemetry_ctx.event_count;
    // Maybe differentiate event count based on service_id? unsure
    const struct tele_attr *event_info;
    uint32_t unused_value;
    struct scmi_telemetry_de_description_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };
    unsigned int agent_id, aidx;
    unsigned int i = 0;
    unsigned int events_per_msg = 0;

    payload_size = sizeof(return_values);

    // Don't really need agent view, but we updated get_info() to use it.
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;

    FWK_LOG_CRIT("found agent\n");
    status = agent_id_to_idx(agent_id, &aidx);
    if (status != FWK_SUCCESS)
        goto exit;

    FWK_LOG_CRIT("found agent idx\n");
    status = scmi_telemetry_ctx.scmi_api->get_max_payload_size(
        service_id, &max_payload_size);
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    // How do we handle variable size in SCMI_TELE_DESC_MAX
    // Assume worst case, calculate manually
    // 1 full desc is 9 uint32_t + 16 bytes -> 52 bytes
    // We need to fit at least 1 event in
    FWK_LOG_CRIT("max payload size is %d\n", max_payload_size);
    status = (max_payload_size > 52 + 8) ? FWK_SUCCESS : FWK_E_SIZE;
    //    (SCMI_TELE_DESC_MAX(max_payload_size) > 0) ? FWK_SUCCESS : FWK_E_SIZE;
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    parameters = (const struct scmi_telemetry_de_description_a2p *)payload;

    // At the moment, indexes in prototype start from 0 ascending, so event_id =
    // = index ; that might not be the case in actual systems ...
    // need to handle get_info() differently I guess?

    /* Validate level index */
    index = parameters->index;
    FWK_LOG_CRIT("index is %d\n", index);
    if (index >= event_count) {
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;

        goto exit;
    }

    /* Identify the maximum number of DEs we can send at once -- manually */
    events_per_msg = (max_payload_size - 8) / 52;
    /* if (SCMI_TELE_DESC_MAX(max_payload_size) < (event_count - index)) { */
    /*     num_desc = (unsigned int)SCMI_TELE_DESC_MAX(max_payload_size); */
    if (events_per_msg < (event_count - index)) {
        num_desc = (unsigned int)events_per_msg;
    } else {
        num_desc = (unsigned int)(event_count - index);
    }

    FWK_LOG_CRIT("we can send %d events\n", num_desc);
    index_max = (index + num_desc - 1);

    /* Copy region data into returned data structure */
    for (; index <= index_max; index++) {
        const struct mod_scmi_telemetry_event_info_config *de_config =
            &((*scmi_telemetry_ctx.config->event_info)[index]);
        bool fch_support = false;

        fwk_telemetry_get_info(aidx, index, &event_info, &unused_value);
        de_desc.de_id = index; // only for our prototype?
        de_desc.group_id = event_info->group_id;
        // Min size is 8 for SHMTI
        // Need to handle fastchannel ...
        // Search in fch_info -- not efficient but ...
        for (i = 0; i < scmi_telemetry_ctx.config->fch_count; i++) {
            if ((*scmi_telemetry_ctx.config->fch_info)[i].event_id ==
                de_desc.de_id) {
                fch_support = true;
                break;
            }
        }

        if (fch_support) // Multiples of 4
            de_desc.de_data_size =
                (event_info->size >= 4) ? event_info->size : 4;
        else // Multiples of 8
            de_desc.de_data_size =
                (event_info->size >= 8) ? event_info->size : 8;
        FWK_LOG_CRIT("size is %lu\n", de_desc.de_data_size);
        FWK_LOG_CRIT("Is named %d\n", strlen(event_info->event_name) != 0);
        // We should consolidate where info for events is found ...
        de_desc.de_attributes_1 = SCMI_TELE_DE_DESC_ATTRIBUTES1(
            (uint32_t)(strlen(event_info->event_name) != 0),
            (uint32_t)fch_support,
            (uint32_t)de_config->de_type,
            (uint32_t)1, // Persistent?
            (uint32_t)de_config->unit_exponent,
            (uint32_t)de_config->unit_type,
            (uint32_t)de_config->time_exponent,
            (uint32_t)event_info->timestamp);
        de_desc.de_attributes_2 = SCMI_TELE_DE_DESC_ATTRIBUTES2(
            de_config->de_instance_id,
            de_config->comp_instance,
            de_config->comp_type);
        de_desc.de_attributes_3 = 0;

        FWK_LOG_CRIT("Writing de_desc at %u\n", payload_size);
        status = scmi_telemetry_ctx.scmi_api->write_payload(
            service_id, payload_size, &de_desc, sizeof(de_desc));
        if (status != FWK_SUCCESS) {
            goto exit;
        }

        payload_size += sizeof(de_desc);

        if (fch_support) {
            // HACK: Manually remove SAP so linux can ioremap ...
            dfc.de_attributes_4 =
                ((*scmi_telemetry_ctx.config->fch_info)[i].address -
                 0xA0000000) &
                0xFFFFFFFF;
            dfc.de_attributes_5 =
                ((*scmi_telemetry_ctx.config->fch_info)[i].address >> 32) &
                0xFFFFFFFF;
            dfc.de_attributes_6 =
                (*scmi_telemetry_ctx.config->fch_info)[i].size;

            FWK_LOG_CRIT("Writing dfc at %u\n", payload_size);
            status = scmi_telemetry_ctx.scmi_api->write_payload(
                service_id, payload_size, &dfc, sizeof(dfc));
            if (status != FWK_SUCCESS) {
                goto exit;
            }
            payload_size += sizeof(dfc);
        }

        if (strlen(event_info->event_name) != 0) {
            fwk_str_strncpy(name, event_info->event_name, 16);
            name[15] = '\0'; // Unsure if we need to

            FWK_LOG_CRIT("sizeof name is %d\n", sizeof(name));
            FWK_LOG_CRIT("Writing name at %u\n", payload_size);
            status = scmi_telemetry_ctx.scmi_api->write_payload(
                service_id, payload_size, name, sizeof(name));
            if (status != FWK_SUCCESS) {
                goto exit;
            }
            payload_size += sizeof(name);
        }
    }

    return_values = (struct scmi_telemetry_de_description_p2a){
        .status = SCMI_SUCCESS,
        .num_desc = SCMI_TELE_NUM_DESC(num_desc, (event_count - index_max - 1))
    };

    FWK_LOG_CRIT("writing SCMI success num desc %lx\n", return_values.num_desc);
    status = scmi_telemetry_ctx.scmi_api->write_payload(
        service_id, 0, &return_values, sizeof(return_values));

    FWK_LOG_CRIT("payload_size is %u\n", payload_size);
exit:
    respond_status = scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        (return_values.status == SCMI_SUCCESS) ? NULL : &return_values.status,
        (return_values.status == SCMI_SUCCESS) ? payload_size :
                                                 sizeof(return_values.status));
    if (respond_status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }

    return status;
}

static int scmi_telemetry_list_update_intervals_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    // Code almost 1:1 to scmi_perf_describe_levels
    int status, respond_status;
    size_t max_payload_size;
    const struct scmi_telemetry_list_update_intervals_a2p *parameters;
    struct scmi_tele_update_interval interval;
    unsigned int num_intervals, index, index_max;
    size_t payload_size;
    size_t interval_count = scmi_telemetry_ctx.config->intervals_count;
    // Maybe differentiate event count based on service_id? unsure
    struct scmi_telemetry_list_update_intervals_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };

    payload_size = sizeof(return_values);

    status = scmi_telemetry_ctx.scmi_api->get_max_payload_size(
        service_id, &max_payload_size);
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    status = (SCMI_TELE_INTERVALS_MAX(max_payload_size) > 0) ? FWK_SUCCESS :
                                                               FWK_E_SIZE;
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    parameters =
        (const struct scmi_telemetry_list_update_intervals_a2p *)payload;

    // At the moment, indexes in prototype start from 0 ascending, so event_id =
    // = index ; that might not be the case in actual systems ...
    // need to handle get_info() differently I guess?

    /* Validate level index */
    index = parameters->index;
    if (index >= interval_count) {
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;

        goto exit;
    }

    /* Identify the maximum number of intervals we can send at once
     * Only if we enumerate intervals
     */

    if (scmi_telemetry_ctx.config->enumerate_intervals) {
        if (SCMI_TELE_INTERVALS_MAX(max_payload_size) <
            (interval_count - index)) {
            num_intervals =
                (unsigned int)SCMI_TELE_INTERVALS_MAX(max_payload_size);
        } else {
            num_intervals = (unsigned int)(interval_count - index);
        }
    } else
        num_intervals = 3; // min/max/step_size

    index_max = (index + num_intervals - 1);

    /* Copy region data into returned data structure */
    for (; index <= index_max; index++, payload_size += sizeof(interval)) {
        interval.interval = (*scmi_telemetry_ctx.config->intervals)[index];

        FWK_LOG_CRIT("Sending interval %lu\n", interval.interval);
        status = scmi_telemetry_ctx.scmi_api->write_payload(
            service_id, payload_size, &interval, sizeof(interval));
        if (status != FWK_SUCCESS) {
            goto exit;
        }
    }

    return_values = (struct scmi_telemetry_list_update_intervals_p2a){
        .status = SCMI_SUCCESS,
        .flags = SCMI_TELE_NUM_INTERVALS(
            num_intervals,
            (interval_count - index_max - 1),
            !scmi_telemetry_ctx.config->enumerate_intervals)
    };

    status = scmi_telemetry_ctx.scmi_api->write_payload(
        service_id, 0, &return_values, sizeof(return_values));

exit:
    respond_status = scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        (return_values.status == SCMI_SUCCESS) ? NULL : &return_values.status,
        (return_values.status == SCMI_SUCCESS) ? payload_size :
                                                 sizeof(return_values.status));
    if (respond_status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }

    return status;
}

// Helper functions for de_enablid_array and group_enabled_array
// Naive implementation, probably better with double linked list
static void update_de_enabled_array(
    uint32_t event_id,
    unsigned int agent_idx,
    bool remove)
{
    unsigned int *de_array = scmi_telemetry_ctx.de_enabled_array[agent_idx];
    unsigned int max_idx = scmi_telemetry_ctx.de_enabled_max_index[agent_idx];
    unsigned int i = 0;
    unsigned int *realloc_tmp;

    if (remove) {
        // Search for index of event_id
        for (i = 0; i < max_idx; i++) {
            if (de_array[i] == event_id)
                break;
        }
        // i should always be valid here?
        de_array[i] = 0xFFFFFFFF; // Mark as invalid

        scmi_telemetry_ctx.num_de_enabled[agent_idx]--;
        if (i == max_idx - 1) // We can remove last element
            scmi_telemetry_ctx.de_enabled_max_index[agent_idx]--;
    } else {
        // Find a spot for new event_id
        // We need to check prior to this function if we have enabled twice
        // We assume that event_id is not present
        for (i = 0; i < max_idx; i++) {
            if (de_array[i] == 0xFFFFFFFF)
                break;
        }

        if (i < max_idx) {
            de_array[i] = event_id;
            scmi_telemetry_ctx.num_de_enabled[agent_idx]++;
        } else { // i == max_idx, we need to add to end of array

            // CHECK realloc if we exceed 128 events...
            // Not really necessary for prototype...
            if (scmi_telemetry_ctx.num_de_enabled[agent_idx] == 127) {
                realloc_tmp = fwk_mm_realloc(
                    scmi_telemetry_ctx.de_enabled_array[agent_idx],
                    256,
                    sizeof(unsigned int));
                if (realloc_tmp)
                    scmi_telemetry_ctx.de_enabled_array[agent_idx] =
                        realloc_tmp;
            }

            // Reinitialise de_array in case of realloc...
            de_array = scmi_telemetry_ctx.de_enabled_array[agent_idx];
            de_array[i] = event_id;
            scmi_telemetry_ctx.num_de_enabled[agent_idx]++;
            scmi_telemetry_ctx.de_enabled_max_index[agent_idx]++;
        }
    }
}

static void update_group_enabled_array(
    uint32_t group_id,
    unsigned int agent_idx,
    bool remove)
{
    unsigned int *group_array =
        scmi_telemetry_ctx.group_enabled_array[agent_idx];
    unsigned int max_idx =
        scmi_telemetry_ctx.group_enabled_max_index[agent_idx];
    unsigned int i = 0;
    unsigned int *realloc_tmp;

    if (remove) {
        // Search for index of group_id
        for (i = 0; i < max_idx; i++) {
            if (group_array[i] == group_id)
                break;
        }
        // i should always be valid here?
        group_array[i] = 0xFFFFFFFF; // Mark as invalid

        scmi_telemetry_ctx.num_group_enabled[agent_idx]--;
        if (i == max_idx - 1) // We can remove last element
            scmi_telemetry_ctx.group_enabled_max_index[agent_idx]--;
    } else {
        // Find a spot for new group_id
        // We need to check prior to this function if we have enabled twice
        // We assume that group_id is not present
        for (i = 0; i < max_idx; i++) {
            if (group_array[i] == 0xFFFFFFFF)
                break;
        }

        if (i < max_idx) {
            group_array[i] = group_id;
            scmi_telemetry_ctx.num_group_enabled[agent_idx]++;
        } else { // i == max_idx, we need to add to end of array

            // CHECK realloc if we exceed 64 groups...
            // Not really necessary for prototype...
            if (scmi_telemetry_ctx.num_group_enabled[agent_idx] == 63) {
                realloc_tmp = fwk_mm_realloc(
                    scmi_telemetry_ctx.group_enabled_array[agent_idx],
                    128,
                    sizeof(unsigned int));
                if (realloc_tmp)
                    scmi_telemetry_ctx.group_enabled_array[agent_idx] =
                        realloc_tmp;
            }

            // Reinitialise group_array in case of realloc...
            group_array = scmi_telemetry_ctx.group_enabled_array[agent_idx];
            group_array[i] = group_id;
            scmi_telemetry_ctx.num_group_enabled[agent_idx]++;
            scmi_telemetry_ctx.group_enabled_max_index[agent_idx]++;
        }
    }
}

static int scmi_telemetry_de_configure_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    const struct scmi_telemetry_de_configure_a2p *parameters;
    struct scmi_telemetry_de_configure_p2a return_values = {
        .status = (int32_t)SCMI_SUCCESS,
        .tdcr_id = 0xFFFFFFFF,
        .tdcr_de_offset = 0xFFFFFFFF,
    };
    unsigned int agent_id, aidx;
    unsigned int i;
    int status;
    bool selector;

    // Need to add agent view?
    FWK_LOG_CRIT("Checking agent\n");
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;
    FWK_LOG_CRIT("agent id %u\n", agent_id);

    status = agent_id_to_idx(agent_id, &aidx);
    if (status != FWK_SUCCESS)
        goto exit;

    parameters = (const struct scmi_telemetry_de_configure_a2p *)payload;
    selector = parameters->flags & 0x8; // DE or Group

    if (parameters->flags & 0x4) { // Bit 2, disable ALL
        // If we disable all event groups, do we disable events without groups?
        // CHECK add group selector
        if ((parameters->flags & 0x3) == 0) {
            for (i = 0; i < scmi_telemetry_ctx.event_count; i++)
                fwk_telemetry_disable_event(aidx, i);

            // No need to mark invalid, just reset the counters
            scmi_telemetry_ctx.num_de_enabled[aidx] = 0;
            scmi_telemetry_ctx.de_enabled_max_index[aidx] = 0;
        } else { // Invalid
            return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;
            goto exit;
        }
    }

    FWK_LOG_CRIT("Configuring DE %lu\n", parameters->identifier);
    if (((!selector) &&
         (parameters->identifier >= scmi_telemetry_ctx.event_count)) ||
        ((selector) &&
         (parameters->identifier >= scmi_telemetry_ctx.group_count))) {
        /* Invalid identifier */
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;
        goto exit;
    }

    // Need to add good name for the bit flags
    // CHECK handle num_de_enabled/num_group_enabled better!
    // CHECK we write TDCF offset of earliest event
    // CHECK same SHMTI
    switch (parameters->flags & 0x3) {
    case 0:
        FWK_LOG_CRIT("Disable DE\n");
        if (selector) {
            for (i = 1; i <= (*scmi_telemetry_ctx.config
                                   ->groups)[parameters->identifier][0];
                 i++) {
                uint32_t event_id = (*scmi_telemetry_ctx.config
                                          ->groups)[parameters->identifier][i];

                return_values.debug =
                    fwk_telemetry_disable_event(aidx, event_id);
                update_de_enabled_array(event_id, aidx, true);
            }
            update_group_enabled_array(parameters->identifier, aidx, true);
        } else {
            return_values.debug =
                fwk_telemetry_disable_event(aidx, parameters->identifier);
            update_de_enabled_array(parameters->identifier, aidx, true);
        }
        break;
    case 1:
        FWK_LOG_CRIT("Enable DE no ts\n");
        if (selector) {
            for (i = 1; i <= (*scmi_telemetry_ctx.config
                                   ->groups)[parameters->identifier][0];
                 i++) {
                uint32_t event_id = (*scmi_telemetry_ctx.config
                                          ->groups)[parameters->identifier][i];
                return_values.debug = fwk_telemetry_enable_event(
                    aidx,
                    event_id,
                    false, // Timestamps disabled
                    &return_values.tdcr_de_offset,
                    &return_values.tdcr_id);

                update_de_enabled_array(event_id, aidx, false);
            }
            update_group_enabled_array(parameters->identifier, aidx, false);
        } else {
            return_values.debug = fwk_telemetry_enable_event(
                aidx,
                parameters->identifier,
                false, // Timestamps disabled
                &return_values.tdcr_de_offset,
                &return_values.tdcr_id);

            update_de_enabled_array(parameters->identifier, aidx, false);
        }
        break;
    case 2:
        FWK_LOG_CRIT("Enable DE ts\n");
        if (selector) {
            for (i = 1; i <= (*scmi_telemetry_ctx.config
                                   ->groups)[parameters->identifier][0];
                 i++) {
                uint32_t event_id = (*scmi_telemetry_ctx.config
                                          ->groups)[parameters->identifier][i];
                return_values.debug = fwk_telemetry_enable_event(
                    aidx,
                    event_id,
                    true, // Timestamps enabled
                    &return_values.tdcr_de_offset,
                    &return_values.tdcr_id);

                update_de_enabled_array(event_id, aidx, false);
            }
            update_group_enabled_array(parameters->identifier, aidx, false);
        } else {
            return_values.debug = fwk_telemetry_enable_event(
                aidx,
                parameters->identifier,
                true, // Timestamps enabled
                &return_values.tdcr_de_offset,
                &return_values.tdcr_id);

            update_de_enabled_array(parameters->identifier, aidx, false);
        }
        break;
    default:
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;
        break;
    }

    FWK_LOG_CRIT(
        "offset %lx id %lx\n",
        return_values.tdcr_de_offset,
        return_values.tdcr_id);
exit:
    return scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        &return_values,
        (return_values.status == SCMI_SUCCESS) ? sizeof(return_values) :
                                                 sizeof(return_values.status));
}

static int scmi_telemetry_de_enabled_list_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    // Code almost 1:1 to scmi_perf_describe_levels
    int status, respond_status;
    size_t max_payload_size;
    const struct scmi_telemetry_de_enabled_list_a2p *parameters;
    struct scmi_tele_de_enabled entry;
    unsigned int num_enabled, index, index_max;
    size_t payload_size;
    // Where to take enabled count from?
    size_t enabled_count;
    // Maybe differentiate event count based on service_id? unsure
    const struct tele_attr *event_info;
    struct scmi_telemetry_de_enabled_list_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };
    unsigned int agent_id;
    unsigned int aidx;
    bool selector;

    payload_size = sizeof(return_values);

    // Need to add agent view?
    FWK_LOG_CRIT("Checking agent\n");
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;
    FWK_LOG_CRIT("agent id %u\n", agent_id);

    status = agent_id_to_idx(agent_id, &aidx);
    if (status != FWK_SUCCESS)
        goto exit;

    parameters = (const struct scmi_telemetry_de_enabled_list_a2p *)payload;
    selector = (parameters->flags & 0x1);
    if (selector)
        enabled_count = (size_t)scmi_telemetry_ctx.num_de_enabled[aidx];
    else
        enabled_count = (size_t)scmi_telemetry_ctx.num_group_enabled[aidx];

    status = scmi_telemetry_ctx.scmi_api->get_max_payload_size(
        service_id, &max_payload_size);
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    FWK_LOG_CRIT("max payload size is %d\n", max_payload_size);
    status = (SCMI_TELE_ENABLED_MAX(max_payload_size) > 0) ? FWK_SUCCESS :
                                                             FWK_E_SIZE;
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    // At the moment, indexes in prototype start from 0 ascending, so event_id =
    // = index ; that might not be the case in actual systems ...
    // need to handle get_info() differently I guess?

    /* Validate level index */
    index = parameters->index;
    FWK_LOG_CRIT("index is %d\n", index);
    if (index >= enabled_count) {
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;

        goto exit;
    }

    /* Identify the maximum number of enabled DEs we can send at once */
    if (SCMI_TELE_ENABLED_MAX(max_payload_size) < (enabled_count - index)) {
        num_enabled = (unsigned int)SCMI_TELE_ENABLED_MAX(max_payload_size);
    } else {
        num_enabled = (unsigned int)(enabled_count - index);
    }

    FWK_LOG_CRIT("we can send %d enabled events\n", num_enabled);
    index_max = (index + num_enabled - 1);

    /* Copy region data into returned data structure */
    for (; index <= index_max; index++, payload_size += sizeof(entry)) {
        if (selector)
            entry.id = scmi_telemetry_ctx.group_enabled_array[aidx][index];
        else
            entry.id = scmi_telemetry_ctx.de_enabled_array[aidx][index];

        // CHECK -- handle group too
        // HACK: check first event in group for timestamp mode
        if (selector) {
            unsigned int group_event =
                (*scmi_telemetry_ctx.config->groups)[entry.id][1];
            fwk_telemetry_get_info(aidx, group_event, &event_info, &entry.attr);
        } else
            fwk_telemetry_get_info(aidx, entry.id, &event_info, &entry.attr);

        status = scmi_telemetry_ctx.scmi_api->write_payload(
            service_id, payload_size, &entry, sizeof(entry));
        if (status != FWK_SUCCESS) {
            goto exit;
        }
    }

    return_values = (struct scmi_telemetry_de_enabled_list_p2a){
        .status = SCMI_SUCCESS,
        .flags =
            SCMI_TELE_NUM_ENABLED(num_enabled, (enabled_count - index_max - 1))
    };

    status = scmi_telemetry_ctx.scmi_api->write_payload(
        service_id, 0, &return_values, sizeof(return_values));

exit:
    respond_status = scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        (return_values.status == SCMI_SUCCESS) ? NULL : &return_values.status,
        (return_values.status == SCMI_SUCCESS) ? payload_size :
                                                 sizeof(return_values.status));
    if (respond_status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }

    return status;
}

static int scmi_telemetry_config_get_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    struct scmi_telemetry_protocol_config_get_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };
    int status;
    unsigned int agent_id, aidx;

    // Need to add agent view
    FWK_LOG_CRIT("Checking agent\n");
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;
    FWK_LOG_CRIT("agent id %u\n", agent_id);

    status = agent_id_to_idx(agent_id, &aidx);
    if (status != FWK_SUCCESS)
        goto exit;

    // Ignore group identifier and flags for now ...
    return_values.control = scmi_telemetry_ctx.config_data[aidx].control;
    return_values.sampling_rate =
        scmi_telemetry_ctx.config_data[aidx].sampling_rate;

    return_values.status = (int32_t)SCMI_SUCCESS;
exit:
    return scmi_telemetry_ctx.scmi_api->respond(
        service_id, &return_values, sizeof(return_values));
}

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
static int scmi_telemetry_enable_notify_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    unsigned int agent_id;
    int status, respond_status;
    const struct scmi_telemetry_protocol_enable_notify_a2p *parameters;
    struct scmi_telemetry_protocol_enable_notify_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };

    parameters =
        (const struct scmi_telemetry_protocol_enable_notify_a2p *)payload;

    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;

    if (parameters->enable_notify) {
        status = scmi_telemetry_ctx.scmi_notification_api
                     ->scmi_notification_add_subscriber(
                         MOD_SCMI_PROTOCOL_ID_TELEMETRY,
                         0, // Which element of the module??
                         MOD_SCMI_TELEMETRY_CONFIG_SET,
                         service_id);
    } else {
        status = scmi_telemetry_ctx.scmi_notification_api
                     ->scmi_notification_remove_subscriber(
                         MOD_SCMI_PROTOCOL_ID_TELEMETRY,
                         agent_id,
                         0, // Which element of the module??
                         MOD_SCMI_TELEMETRY_CONFIG_SET);
    }
    if (status != FWK_SUCCESS) {
        goto exit;
    }

    return_values.status = (int32_t)SCMI_SUCCESS;

exit:
    respond_status = scmi_telemetry_ctx.scmi_api->respond(
        service_id,
        &return_values,
        (return_values.status == SCMI_SUCCESS) ? sizeof(return_values) :
                                                 sizeof(return_values.status));
    if (respond_status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }

    return status;
}
#endif

static void __attribute__((unused)) scmi_telemetry_notify_sample(void)
{
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    struct scmi_telemetry_sample_event sample_event;
    int status;

    sample_event.ready = 1;

    status = scmi_telemetry_ctx.scmi_notification_api->scmi_notification_notify(
        MOD_SCMI_PROTOCOL_ID_TELEMETRY,
        MOD_SCMI_TELEMETRY_ENABLE_NOTIFY,
        SCMI_TELEMETRY_SAMPLE_EVENT,
        &sample_event,
        sizeof(sample_event));
    if (status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }
#endif
}

static void __attribute__((unused))
scmi_telemetry_update(unsigned int agent_idx)
{
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    struct scmi_telemetry_update *update = scmi_telemetry_ctx.notif;
    int status;
    size_t tdcr_size = 0;

    update->agent_id = 0;
    fwk_telemetry_tdcr_copy(agent_idx, &update->num_dwords, update->array);
    update->status = (int32_t)SCMI_SUCCESS;

    // FWK_LOG_CRIT("num_dwords %lu\n", update->num_dwords);
    tdcr_size = (update->num_dwords + 3) *
        sizeof(uint32_t); // agent_id + status + num_dwords

    status = scmi_telemetry_ctx.scmi_notification_api->scmi_notification_notify(
        MOD_SCMI_PROTOCOL_ID_TELEMETRY,
        MOD_SCMI_TELEMETRY_CONFIG_SET,
        SCMI_TELEMETRY_UPDATE,
        update,
        tdcr_size);
    if (status != FWK_SUCCESS) {
        FWK_LOG_CRIT("[SCMI-TELE] %s @%d", __func__, __LINE__);
    }
    // fwk_mm_free(update.array);
#endif
}

static void telemetry_region_callback(uintptr_t param)
{
    // Param will be agent_idx, not agent_id
    unsigned int aidx = param;
    static uint32_t tz_temp = 0;
    /* FWK_LOG_CRIT("tele alarm callback %lu\n", (uint32_t)param); */
    tz_temp = rand() % 90;
    tele_event_tz_temp(tz_temp);
    /* FWK_LOG_CRIT("tele alarm callback temp %lu\n", tz_temp); */

    fwk_telemetry_data_flush(aidx);
    // Would need to add a notification push here
    /* scmi_telemetry_notify_sample(); */
    scmi_telemetry_update(aidx);
}

static inline struct mod_sensor_data *get_sensor_data(fwk_id_t sensor_id)
{
    // need link between fwk_id_t sensor_id and events from telemetry
    // Are they 1:1?
    return &scmi_telemetry_ctx.sensor_values[fwk_id_get_element_idx(sensor_id)];
}

static void telemetry_sensor_callback(uintptr_t param)
{
    struct fwk_event_light event = (struct fwk_event_light){
        .id = FWK_ID_EVENT(FWK_MODULE_IDX_SCMI_TELEMETRY, 0),
        .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_SCMI_TELEMETRY),
        .target_id = FWK_ID_MODULE(FWK_MODULE_IDX_SCMI_TELEMETRY),
    };

    fwk_put_event(&event);
}

// Took function from Linux /lib/math/int_pow.c
/**
 * int_pow - computes the exponentiation of the given base and exponent
 * @base: base which will be raised to the given power
 * @exp: power to be raised to
 *
 * Computes: pow(base, exp), i.e. @base raised to the @exp power
 */
static uint64_t int_pow(uint64_t base, unsigned int exp)
{
    uint64_t result = 1;

    while (exp) {
        if (exp & 1)
            result *= base;
        exp >>= 1;
        base *= base;
    }

    return result;
}

static unsigned int rate_to_msec(uint32_t rate)
{
    int8_t exp = 0;
    uint16_t sec = 0;
    unsigned int msec = 0;
    // Bits [31:21] Reserved.
    // Bits [20:5] Seconds.
    // Bits [4:0] Two's completent, power of 10 applied to Seconds.

    // Simpler version? 5th Bit is Sign bit, rest make up a positive number
    exp = (rate & 0xF) - (rate & (1 << 4));
    sec = (rate >> 5) & 0xFFFF;

    if (exp >= -3)
        msec = sec * int_pow(10, exp + 3);
    else if (exp < -3)
        msec = sec / int_pow(10, (unsigned int)(-3 - exp));

    FWK_LOG_CRIT("Exponent simple is %d\n", exp);
    FWK_LOG_CRIT("Millisec are %u\n", msec);

    return msec;
}

static int scmi_telemetry_config_set_handler(
    fwk_id_t service_id,
    const uint32_t *payload)
{
    const struct scmi_telemetry_protocol_config_set_a2p *parameters;
    struct scmi_telemetry_protocol_config_set_p2a return_values = {
        .status = (int32_t)SCMI_GENERIC_ERROR,
    };
    int status;
    unsigned int msec;
    unsigned int agent_id, aidx;
    unsigned int i = 0;
    bool valid_interval = false;

    // Need to add agent view?
    FWK_LOG_CRIT("Checking agent\n");
    status = scmi_telemetry_ctx.scmi_api->get_agent_id(service_id, &agent_id);
    if (status != FWK_SUCCESS)
        goto exit;
    FWK_LOG_CRIT("agent id %u\n", agent_id);

    status = agent_id_to_idx(agent_id, &aidx);
    if (status != FWK_SUCCESS)
        goto exit;

    parameters = (const struct scmi_telemetry_protocol_config_set_a2p *)payload;

    msec = rate_to_msec(parameters->sampling_interval);
    FWK_LOG_CRIT("msec %u\n", msec);

    // Check against valid intervals
    for (i = 0; i < scmi_telemetry_ctx.config->intervals_count; i++) {
        uint32_t interval = (*scmi_telemetry_ctx.config->intervals)[i];

        if (rate_to_msec(interval) == msec) { // Found interval
            valid_interval = true;
            break;
        }
    }

    if (!valid_interval) {
        return_values.status = (int32_t)SCMI_INVALID_PARAMETERS;
        goto exit;
    }

    // We should save agent view msec/control values per agent...
    // What does Telemetry Enable mean for each agent?

    FWK_LOG_CRIT("control %lu\n", parameters->control & 0x1);

    if (parameters->control & 0x1) {
        // Enable notifs only if tele was previously disabled
        if (!scmi_telemetry_ctx.tele_enabled[aidx]) {
            if (((parameters->control >> 1) & 0xF) == 0x1) { // Notification
                status = scmi_telemetry_ctx.scmi_notification_api
                             ->scmi_notification_add_subscriber(
                                 MOD_SCMI_PROTOCOL_ID_TELEMETRY,
                                 0, // Which element of the module??
                                 MOD_SCMI_TELEMETRY_CONFIG_SET,
                                 service_id);
                if (status != FWK_SUCCESS) {
                    goto exit;
                }

                scmi_telemetry_ctx.notif =
                    fwk_mm_calloc(128 + 2, sizeof(uint32_t));
                if (!scmi_telemetry_ctx.notif)
                    goto exit;
            }
        }
        // We update sampling rate every time
        status = scmi_telemetry_ctx.tele_alarm_api->start(
            (*((*scmi_telemetry_ctx.config->info)[aidx]).alarm_ids)[0],
            msec, // in milliseconds
            MOD_TIMER_ALARM_TYPE_PERIODIC,
            telemetry_region_callback,
            (uintptr_t)aidx);

        // Should we return here? How should the error be handled actually?
        if (status != FWK_SUCCESS) {
            return status;
        }
        scmi_telemetry_ctx.tele_enabled[aidx] = true;
    }
    // Control is 0, disable notification if we were previously enabled
    else if (scmi_telemetry_ctx.tele_enabled[aidx]) {
        status = scmi_telemetry_ctx.scmi_notification_api
                     ->scmi_notification_remove_subscriber(
                         MOD_SCMI_PROTOCOL_ID_TELEMETRY,
                         agent_id,
                         0, // Which element of the module??
                         MOD_SCMI_TELEMETRY_CONFIG_SET);
        if (status != FWK_SUCCESS) {
            goto exit;
        }
        status = scmi_telemetry_ctx.tele_alarm_api->stop(
            (*((*scmi_telemetry_ctx.config->info)[aidx]).alarm_ids)[0]);
        if (status != FWK_SUCCESS)
            return status;

        fwk_mm_free(scmi_telemetry_ctx.notif);
        scmi_telemetry_ctx.tele_enabled[aidx] = false;
    }

    scmi_telemetry_ctx.config_data[aidx].control = parameters->control;
    scmi_telemetry_ctx.config_data[aidx].sampling_rate =
        parameters->sampling_interval;
    /* Maybe do the same for sensor sampling? double frequency? */
    /* CHECK There should be a smarter way to sample sensors less often but
     * still have them available at every sampling interval... */
    status = scmi_telemetry_ctx.tele_alarm_api->start(
        scmi_telemetry_ctx.config->sensor_alarm_id,
        msec / 2, // in ms
        MOD_TIMER_ALARM_TYPE_PERIODIC,
        telemetry_sensor_callback,
        (uintptr_t)0);
    if (status != FWK_SUCCESS) {
        return status;
        // Should we return here? How should the error be handled actually?
    }

    return_values.status = (int32_t)SCMI_SUCCESS;
exit:
    return scmi_telemetry_ctx.scmi_api->respond(
        service_id, &return_values, sizeof(return_values));
}

/*
 * SCMI module -> SCMI telemetry module interface
 */
static int scmi_telemetry_get_scmi_protocol_id(
    fwk_id_t protocol_id,
    uint8_t *scmi_protocol_id)
{
    *scmi_protocol_id = (uint8_t)MOD_SCMI_PROTOCOL_ID_TELEMETRY;

    return FWK_SUCCESS;
}

static int scmi_telemetry_message_handler(
    fwk_id_t protocol_id,
    fwk_id_t service_id,
    const uint32_t *payload,
    size_t payload_size,
    unsigned int message_id)
{
    int32_t return_value;

    FWK_LOG_CRIT("telemetry_message_handler\n");
    static_assert(
        FWK_ARRAY_SIZE(handler_table) == FWK_ARRAY_SIZE(payload_size_table),
        "[SCMI] Telemetry protocol table sizes not consistent");
    fwk_assert(payload != NULL);

    if (message_id >= FWK_ARRAY_SIZE(handler_table)) {
        return_value = (int32_t)SCMI_NOT_FOUND;
        goto error;
    }

    if (payload_size != payload_size_table[message_id]) {
        /* Incorrect payload size or message is not supported */
        return_value = (int32_t)SCMI_PROTOCOL_ERROR;
        goto error;
    }

    return handler_table[message_id](service_id, payload);

error:
    return scmi_telemetry_ctx.scmi_api->respond(
        service_id, &return_value, sizeof(return_value));
}

static struct mod_scmi_to_protocol_api
    scmi_telemetry_mod_scmi_to_protocol_api = {
        .get_scmi_protocol_id = scmi_telemetry_get_scmi_protocol_id,
        .message_handler = scmi_telemetry_message_handler
    };

/*
 * Framework interface
 */
static int scmi_telemetry_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *data)
{
    const struct mod_scmi_telemetry_config *config =
        (const struct mod_scmi_telemetry_config *)data;
    const struct tele_attr *attr;
    unsigned int i = 0;

    if ((config == NULL) || (config->info == NULL)) {
        return FWK_E_PARAM;
    }

    scmi_telemetry_ctx.config = config;
    // Need to call fwk_telemetry_init without region_count, as it just
    // initialises the event_map
    // Afterwards, go through SHMTIs and pass them to fwk_telemetry.
    // scmi_telemetry_ctx.region_count = (uint32_t)config->region_count;
    scmi_telemetry_ctx.sensor_count = (uint32_t)config->sensor_count;
    scmi_telemetry_ctx.agent_count = config->info_count;
    scmi_telemetry_ctx.agent_idx_to_id =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int));
    scmi_telemetry_ctx.tele_enabled =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(bool));

    fwk_telemetry_init(
        &scmi_telemetry_ctx.event_count,
        scmi_telemetry_ctx.sensor_count,
        scmi_telemetry_ctx.agent_count);

    // We still need to pass the sensor tele_attr pointers to the event_map
    // inside fwk_telemetry.c ... do it manually
    for (i = 0; i < scmi_telemetry_ctx.sensor_count; i++) {
        attr = &(((*config->sensors)[i]).attr);
        fwk_telemetry_sensor_attr_init(i, attr);
    }

    scmi_telemetry_ctx.sensor_values = fwk_mm_calloc(
        scmi_telemetry_ctx.sensor_count, sizeof(struct mod_sensor_data));

    /* SCMI protocol uses a 16 bit number to store the number of telemetrys.
     * So expose no more than 0xFFFF number of telemetrys.
     * Taken from SCMI Sensor, might make sense here?
     */
    if (scmi_telemetry_ctx.event_count > UINT16_MAX) {
        scmi_telemetry_ctx.event_count = UINT16_MAX;
    }

    // Dummy variable for now
    scmi_telemetry_ctx.interval_count = config->intervals_count;
    scmi_telemetry_ctx.group_count = config->groups_count;

    scmi_telemetry_ctx.config_data = fwk_mm_calloc(
        scmi_telemetry_ctx.agent_count, sizeof(struct tele_config_data));
    // DE_ENABLED_LIST
    // Start with 16 elements for now, if we need more realloc?
    scmi_telemetry_ctx.de_enabled_array =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int *));
    scmi_telemetry_ctx.num_de_enabled =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int));
    scmi_telemetry_ctx.de_enabled_max_index =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int));

    scmi_telemetry_ctx.group_enabled_array =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int *));
    scmi_telemetry_ctx.num_group_enabled =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int));
    scmi_telemetry_ctx.group_enabled_max_index =
        fwk_mm_calloc(scmi_telemetry_ctx.agent_count, sizeof(unsigned int *));

    // How many total SHMTIs are there
    for (i = 0; i < scmi_telemetry_ctx.agent_count; i++) {
        /* Initialise agent view */
        fwk_telemetry_agent_init(
            i,
            (*config->info)[i].shmti_count,
            (void *)(*config->info)[i].shmti,
            config->fch_count,
            (void *)config->fch_info); // No agent view for FCH yet
        scmi_telemetry_ctx.agent_idx_to_id[i] = (*config->info)[i].agent_id;
        scmi_telemetry_ctx.de_enabled_array[i] =
            fwk_mm_calloc(128, sizeof(unsigned int));
        scmi_telemetry_ctx.group_enabled_array[i] =
            fwk_mm_calloc(64, sizeof(unsigned int));

        //	if (config->info[i].num_configured_de)
        //		fwk_telemetry_agent_preconfigure(i,
        //config->info[i].num_preconfigured_de,
        //				config->info[i].preconfigured_de);
    }

    return FWK_SUCCESS;
}

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
static int scmi_init_notifications(void)
{
    int status;

    status = scmi_telemetry_ctx.scmi_api->get_agent_count(
        &scmi_telemetry_ctx.agent_count);
    if (status != FWK_SUCCESS) {
        return status;
    }

    fwk_assert(scmi_telemetry_ctx.agent_count != 0u);

    status = scmi_telemetry_ctx.scmi_notification_api->scmi_notification_init(
        MOD_SCMI_PROTOCOL_ID_TELEMETRY,
        scmi_telemetry_ctx.agent_count,
        1, // Element count is 1, we notify only to announce sampling
        MOD_SCMI_TELEMETRY_NOTIFICATION_COUNT);

    return status;
}
#endif

static int scmi_telemetry_bind(fwk_id_t id, unsigned int round)
{
    int status;
    unsigned int i = 0, j = 0;

    if (round == 1) {
        return FWK_SUCCESS;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_SCMI),
        FWK_ID_API(FWK_MODULE_IDX_SCMI, MOD_SCMI_API_IDX_PROTOCOL),
        &scmi_telemetry_ctx.scmi_api);
    if (status != FWK_SUCCESS) {
        /* Failed to bind to SCMI module */
        fwk_unexpected();
        return status;
    }

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_SCMI),
        FWK_ID_API(FWK_MODULE_IDX_SCMI, MOD_SCMI_API_IDX_NOTIFICATION),
        &scmi_telemetry_ctx.scmi_notification_api);
    if (status != FWK_SUCCESS) {
        return status;
    }
#endif

    // A bit hacky, bind all alarms to the same API
    if (!fwk_id_is_equal(
            scmi_telemetry_ctx.config->telemetry_alarm_id, FWK_ID_NONE)) {
        status = fwk_module_bind(
            scmi_telemetry_ctx.config->telemetry_alarm_id,
            MOD_TIMER_API_ID_ALARM,
            &scmi_telemetry_ctx.tele_alarm_api);
        if (status != FWK_SUCCESS) {
            return FWK_E_PANIC;
        }
    }

    for (i = 0; i < scmi_telemetry_ctx.agent_count; i++) {
        const struct mod_scmi_telemetry_agent_config *ainfo =
            &(*scmi_telemetry_ctx.config->info)[i];
        // Bind all alarm_ids for each agent
        for (j = 0; j < ainfo->alarms_count; j++)
            if (!fwk_id_is_equal((*ainfo->alarm_ids)[j], FWK_ID_NONE)) {
                status = fwk_module_bind(
                    (*ainfo->alarm_ids)[j],
                    MOD_TIMER_API_ID_ALARM,
                    &scmi_telemetry_ctx.tele_alarm_api);
                if (status != FWK_SUCCESS) {
                    return FWK_E_PANIC;
                }
            }
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_SENSOR),
        mod_sensor_api_id_sensor,
        &scmi_telemetry_ctx.sensor_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return FWK_SUCCESS;
}

static int scmi_telemetry_start(fwk_id_t id)
{
    const struct mod_scmi_telemetry_config *config = scmi_telemetry_ctx.config;
    unsigned int i = 0, j = 0;
    uint32_t offset, shmti_id; // UNUSED

    int status = FWK_SUCCESS;

    // Preconfigure DE in _start
    // Keep track of enabled events in de_enabled_array per agent
    // And count how many
    for (i = 0; i < scmi_telemetry_ctx.agent_count; i++) {
        if ((*config->info)[i].num_preconfigured_de) {
            for (j = 0; j < (*config->info)[i].num_preconfigured_de; j++) {
                fwk_telemetry_enable_event(
                    i,
                    (*(*config->info)[i].preconfigured_de)[j],
                    (*(*config->info)[i].flags)[j],
                    &offset,
                    &shmti_id);
                FWK_LOG_CRIT(
                    "Enabling event %lu\n",
                    (*(*config->info)[i].preconfigured_de)[j]);

                update_de_enabled_array(
                    (*(*config->info)[i].preconfigured_de)[j], i, false);
            }
        }
    }

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    status = scmi_init_notifications();
    if (status != FWK_SUCCESS) {
        return status;
    }
#endif

    return FWK_SUCCESS;
}

static int scmi_telemetry_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    enum scmi_telemetry_api_idx api_id_type =
        (enum scmi_telemetry_api_idx)fwk_id_get_api_idx(api_id);

    switch (api_id_type) {
    case SCMI_TELEMETRY_API_IDX_PROTOCOL:
        if (!fwk_id_is_equal(source_id, FWK_ID_MODULE(FWK_MODULE_IDX_SCMI))) {
            return FWK_E_ACCESS;
        }
        *api = &scmi_telemetry_mod_scmi_to_protocol_api;
        break;

    default:
        return FWK_E_ACCESS;
    }
    return FWK_SUCCESS;
}

static int scmi_telemetry_process_event(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    const struct tele_attr *attr;
    unsigned int i = 0;
    struct mod_sensor_data *sensor_data;
    fwk_id_t sensor_id;

    // What do we need to do here?
    //  Make all sensors (maybe only enabled ones?) request a value
    //  and then do fwk_telemetry_update for them
    for (i = 0; i < scmi_telemetry_ctx.sensor_count; i++) {
        attr = &(((*scmi_telemetry_ctx.config->sensors)[i]).attr);
        sensor_id = (*scmi_telemetry_ctx.config->sensors)[i].sensor_id;
        sensor_data = get_sensor_data(sensor_id);

        /* It may make more sense for the callback to create events like
         * SCMI sensor in order to get the data, rather than call get_data
         * in callback context (IRQ?).
         */
        scmi_telemetry_ctx.sensor_api->get_data(sensor_id, sensor_data);

        /* sensor_data actually has timestamp! but only for some
         * build defines? */
        fwk_telemetry_update(
            attr->id + scmi_telemetry_ctx.event_count -
                scmi_telemetry_ctx.sensor_count,
            fwk_time_current() /* sensor_data->timestamp ? */,
            sensor_data->value);

        // FWK_LOG_CRIT("sensor callback event_id %u value %llu\n", attr->id +
        //     scmi_telemetry_ctx.event_count - scmi_telemetry_ctx.sensor_count,
        //     sensor_data->value);
    }

    /* Not implemented. The code would be very similar to the SCMI Sensor
     * code for processing events */
#if 0
    struct mod_sensor_data *sensor_data;

    /* Request event to sensor HAL */
    if (fwk_id_is_equal(event->id, mod_scmi_sensor_event_id_get_request)) {
        scmi_params = (struct scmi_sensor_event_parameters *)event->params;
        sensor_data = get_sensor_data(scmi_params->sensor_id);
        status = scmi_sensor_ctx.sensor_api->get_data(
            scmi_params->sensor_id, sensor_data);
        if (status != FWK_PENDING) {
            /* Sensor value is ready (successfully or not) */
            return scmi_sensor_reading_respond(
                scmi_params->sensor_id, sensor_data);

        } else {
            /* Sensor value will be provided through a response event */
            return FWK_SUCCESS;
        }
    }

    /* Response event from sensor HAL */
    if (fwk_id_is_equal(event->id, mod_sensor_event_id_read_request)) {
        sensor_data = get_sensor_data(event->source_id);
	(void)sensor_data;
    }

#endif
    return FWK_SUCCESS;
}

const struct fwk_module module_scmi_telemetry = {
    .api_count = (unsigned int)SCMI_TELEMETRY_API_IDX_COUNT,
    .event_count = (unsigned int)SCMI_TELEMETRY_EVENT_IDX_COUNT,
    .type = FWK_MODULE_TYPE_PROTOCOL,
    .init = scmi_telemetry_init,
    .bind = scmi_telemetry_bind,
    .start = scmi_telemetry_start,
    .process_bind_request = scmi_telemetry_process_bind_request,
    .process_event = scmi_telemetry_process_event,
};
