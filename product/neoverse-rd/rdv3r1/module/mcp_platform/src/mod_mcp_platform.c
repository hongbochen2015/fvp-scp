/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mcp_fw_mmap.h"

#include <mod_mcp_platform.h>
#include <mod_timer.h>

#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_notification.h>
#include <fwk_status.h>

#define MOD_NAME "[MCP_PLATFORM] "

static const fwk_id_t mod_mcp_platform_notification_subsys_init =
    FWK_ID_NOTIFICATION_INIT(
        FWK_MODULE_IDX_MCP_PLATFORM,
        MOD_MCP_PLATFORM_NOTIFICATION_IDX_SUBSYS_INITIALIZED);

/* Module context data */
struct mcp_platform_ctx mcp_platform_ctx;

/*
 * Framework handlers.
 */
static int mod_mcp_platform_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *data)
{
    const struct mod_mcp_platform_config *config;

    config = (struct mod_mcp_platform_config *)data;
    if (!fwk_id_type_is_valid(config->timer_id)) {
        return FWK_E_DATA;
    }

    /* Save the config data in the module context */
    mcp_platform_ctx.config = config;

    return FWK_SUCCESS;
}

static int mod_mcp_platform_bind(fwk_id_t id, unsigned int round)
{
    int status = FWK_SUCCESS;

    if (round == 0) {
        /* Bind to timer module for SCP boot complete timeout */
        if (!fwk_id_is_equal(mcp_platform_ctx.config->timer_id, FWK_ID_NONE)) {
            status = fwk_module_bind(
                mcp_platform_ctx.config->timer_id,
                FWK_ID_API(FWK_MODULE_IDX_TIMER, MOD_TIMER_API_IDX_ALARM),
                &mcp_platform_ctx.alarm_api);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(
                    MOD_NAME "Failed to bind to timer module: %s",
                    fwk_status_str(status));
                return status;
            }
        }
    }

    return status;
}

static void scp_boot_complete_timeout_callback(uintptr_t module_idx)
{
    struct fwk_event event = { 0 };
    unsigned int event_count;
    int status;

    event.id = mod_mcp_platform_notification_subsys_init;
    event.source_id = FWK_ID_MODULE(module_idx);

    status = fwk_notification_notify(&event, &event_count);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Subsystem init notification failed");
    }
}

static int mod_mcp_platform_start(fwk_id_t id)
{
    uint8_t chip_id = platform_get_chip_id();
    int status;

    /* Start the Alarm */
    if (mcp_platform_ctx.alarm_api != NULL) {
        status = mcp_platform_ctx.alarm_api->start(
            mcp_platform_ctx.config->timer_id,
            mcp_platform_ctx.config->scp_boot_complete_timeout_ms,
            MOD_TIMER_ALARM_TYPE_ONCE,
            scp_boot_complete_timeout_callback,
            fwk_id_get_module_idx(id));

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(
                MOD_NAME "Failed to configure timer alarm: %s",
                fwk_status_str(status));
        }
    }

    FWK_LOG_INFO(MOD_NAME "MCP RAM firmware initialized");
    FWK_LOG_INFO(MOD_NAME "Running on Chip ID : %d", chip_id);

    return FWK_SUCCESS;
}

const struct fwk_module module_mcp_platform = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .init = mod_mcp_platform_init,
    .start = mod_mcp_platform_start,
    .bind = mod_mcp_platform_bind,
    .notification_count = MOD_MCP_PLATFORM_NOTIFICATION_COUNT,
};
