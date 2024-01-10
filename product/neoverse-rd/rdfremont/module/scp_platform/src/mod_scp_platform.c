/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP platform sub-system initialization support.
 */

#include "core_manager.h"
#include "platform_core.h"

#include <internal/scp_platform.h>


#include <mod_pcie_setup.h>
#include <mod_scp_platform.h>
#include <mod_system_info.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_notification.h>
#include <fwk_status.h>

/* Module context */
struct scp_platform_ctx {
    /* Module config data */
    const struct mod_scp_platform_config *config;

    /* System Information HAL API pointer */
    struct mod_system_info_get_info_api *system_info_api;
};

struct {
    /*! Identifier of the notification id */
    const fwk_id_t notification_id;

    /*! Identifier of the module sending the notification */
    const fwk_id_t source_id;
} pcie_notification = { .notification_id = FWK_ID_NOTIFICATION_INIT(
                            FWK_MODULE_IDX_PCIE_SETUP,
                            MOD_PCIE_SETUP_NOTIFICATION_IDX_PCIE_INITIALIZED),
                        .source_id =
                            FWK_ID_MODULE_INIT(FWK_MODULE_IDX_PCIE_SETUP) };

/* Module context data */
struct scp_platform_ctx scp_platform_ctx;

static void platform_update_gpt_size(void)
{
    unsigned int n;
    volatile uint32_t *pe_static_config;

    /* Update L0GPTSZ for all cores */
    for (n = 0; n < platform_get_core_count(); n++) {
        pe_static_config =
            (volatile uint32_t *)(&SCP_CLUSTER_UTILITY_CORE_MANAGER_PTR(n)
                                       ->PE_STATIC_CONFIG);
        *pe_static_config |= (0x4 << 9);
    }
}

/*
 * Framework handlers
 */
static int scp_platform_mod_init(
    fwk_id_t module_id,
    unsigned int unused,
    const void *data)
{
    const struct mod_scp_platform_config *config;

    config = (struct mod_scp_platform_config *)data;

    if (!fwk_id_type_is_valid(config->timer_id) ||
        !fwk_id_type_is_valid(config->transport_id)) {
        return FWK_E_DATA;
    }

    /* Save the config data in the module context */
    scp_platform_ctx.config = config;

    return FWK_SUCCESS;
}

static int scp_platform_bind(fwk_id_t id, unsigned int round)
{
    int status;
    fwk_id_t mod_system_info_api_id_get_info;

    if (round > 0) {
        return FWK_SUCCESS;
    }

    /* Bind to modules required to handshake with RSS */
    status = platform_rss_bind(scp_platform_ctx.config);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Bind to modules required for power management */
    status = platform_power_mgmt_bind();
    if (status != FWK_SUCCESS) {
        return status;
    }

    mod_system_info_api_id_get_info =
        FWK_ID_API(FWK_MODULE_IDX_SYSTEM_INFO, MOD_SYSTEM_INFO_GET_API_IDX);

    /* Bind to System Info HAL API */
    return fwk_module_bind(
        fwk_module_id_system_info,
        mod_system_info_api_id_get_info,
        &scp_platform_ctx.system_info_api);
}

static int scp_platform_process_bind_request(
    fwk_id_t requester_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    int status;
    enum mod_scp_platform_api_idx api_id_type;

    api_id_type = (enum mod_scp_platform_api_idx)fwk_id_get_api_idx(api_id);

    switch (api_id_type) {
    case MOD_SCP_PLATFORM_API_IDX_SYSTEM_POWER_DRIVER:
        *api = get_platform_system_power_driver_api();
        status = FWK_SUCCESS;
        break;

    case MOD_SCP_PLATFORM_API_IDX_TRANSPORT_SIGNAL:
        *api = get_platform_transport_signal_api();
        status = FWK_SUCCESS;
        break;

    default:
        status = FWK_E_PARAM;
    }

    return status;
}

static int scp_platform_start(fwk_id_t id)
{
    int status;
    struct fwk_event event;
    unsigned int event_count;

    /* Notify RSS that SYSTOP is powered up and wait for RSS doorbell */
    status = notify_rss_and_wait_for_response();
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! SCP-RSS handshake failed");
        return FWK_E_PANIC;
    }

    /* SCP subsystem initialization completion notification */
    event.id = mod_scp_platform_notification_subsys_init;
    event.source_id = id;

    /*
     * RSS has now setup GPC bypass in the system control block. Notify other
     * modules that are waiting to access memory regions outside the SCP
     * subsystem (which otherwise would have generated a fault).
     */
    status = fwk_notification_notify(&event, &event_count);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Subsystem init notification failed");
        return FWK_E_PANIC;
    }

    if (fwk_id_is_type(id, FWK_ID_TYPE_MODULE)) {
        status = fwk_notification_subscribe(
                pcie_notification.notification_id, pcie_notification.source_id, id);
    }

    /* Subscribe to warm reset notifications */
    status = fwk_notification_subscribe(
        mod_pd_notification_id_pre_warm_reset,
        FWK_ID_MODULE(FWK_MODULE_IDX_POWER_DOMAIN),
        id);
    if (status != FWK_SUCCESS) {
        FWK_LOG_WARN(MOD_NAME "failed to subscribe to warm reset notification");
    }

    /* Configure LCP0 UART access and release all LCPs */
    status = platform_setup_lcp();
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! LCP setup failed");
        return FWK_E_PANIC;
    }

    /* Update L0GPTSZ for all cores */
    platform_update_gpt_size();

    return status;
}

static int scp_platform_process_event(
    const struct fwk_event *event,
    struct fwk_event *resp)
{
    switch (fwk_id_get_event_idx(event->id)) {
    case MOD_SCP_PLATFORM_CHECK_PD_OFF:
        check_core_power_domain_state();
        break;
    default:
        FWK_LOG_WARN(MOD_NAME "unrecognized event received, event ignored\n");
        return FWK_E_PARAM;
    }

    return FWK_SUCCESS;
}

static int scp_platform_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    const struct mod_system_info *system_info;
    int status;

    fwk_assert(fwk_id_is_type(event->target_id, FWK_ID_TYPE_MODULE));

    /* Notification handler for warm reset. */
    if (fwk_id_is_equal(event->id, mod_pd_notification_id_pre_warm_reset)) {
        status = init_warm_reboot();
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "Error! Failed to initiate AP warm reboot");
            return status;
        }
    } 

    if (!fwk_id_is_equal(event->id, pcie_notification.notification_id)) {
        /* Do nothing if notification is not from pcie */
        return FWK_SUCCESS;
    }

    /* Determine the chip information */
    status = scp_platform_ctx.system_info_api->get_system_info(&system_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Failed to obtain system info");
        return FWK_E_PANIC;
    }

    if (system_info->chip_id != 0) {
        /* Nothing to be done for secondary chips */
        return FWK_SUCCESS;
    }

    FWK_LOG_INFO(MOD_NAME "Initializing the primary core...");

    status = init_ap_core(0);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Failed to initialize primary core");
        fwk_trap();
    }

    status = fwk_notification_unsubscribe(
        event->id, event->source_id, event->target_id);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return FWK_SUCCESS;
}

const struct fwk_module module_scp_platform = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .api_count = MOD_SCP_PLATFORM_API_COUNT,
    .event_count = (unsigned int)MOD_SCP_PLATFORM_EVENT_COUNT,
    .notification_count = MOD_SCP_PLATFORM_NOTIFICATION_COUNT,
    .init = scp_platform_mod_init,
    .bind = scp_platform_bind,
    .process_bind_request = scp_platform_process_bind_request,
    .start = scp_platform_start,
    .process_event = scp_platform_process_event,
    .process_notification = scp_platform_process_notification,
};
