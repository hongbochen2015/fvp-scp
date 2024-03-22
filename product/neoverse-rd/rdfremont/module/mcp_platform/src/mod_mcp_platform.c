/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_status.h>

#include <mod_timer.h>

#include "mcp_cfgd_timer.h"
#include "mod_mcp_platform.h"

#define MOD_NAME "[MCP_PLATFORM] "

/* Module context */
struct mcp_platform_ctx {
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    /* Module config data */
    const struct mod_mcp_platform_config *config;

    /* Alarm API */
    struct mod_timer_alarm_api *alarm_api;
#endif
};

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
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    const struct mod_mcp_platform_config *config;

    config = (struct mod_mcp_platform_config *)data;
    if (!fwk_id_type_is_valid(config->timer_id)) {
        return FWK_E_DATA;
    }

    /* Save the config data in the module context */
    mcp_platform_ctx.config = config;
#endif

    return FWK_SUCCESS;
}

static int mod_mcp_platform_bind(fwk_id_t id, unsigned int round)
{
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    int status;

    if (round == 0) {
        /* Bind to timer module for SCP boot complete timeout */
        if (!fwk_id_is_equal(mcp_platform_ctx.config->timer_id, FWK_ID_NONE)) {
            status = fwk_module_bind(
                mcp_platform_ctx.config->timer_id,
                FWK_ID_API(FWK_MODULE_IDX_TIMER, MOD_TIMER_API_IDX_ALARM),
                &mcp_platform_ctx.alarm_api);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(MOD_NAME "Failed to bind to timer module: %s",
                    fwk_status_str(status));
                return status;
            }
        }
    }
#endif

    return FWK_SUCCESS;
}

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
static void scp_boot_complete_timeout_callback(uintptr_t param)
{
}
#endif

static int mod_mcp_platform_start(fwk_id_t id)
{
    int status = FWK_SUCCESS;

#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    /* Start the Alarm */
    if (mcp_platform_ctx.alarm_api != NULL) {
        status = mcp_platform_ctx.alarm_api->start(
            mcp_platform_ctx.config->timer_id,
            mcp_platform_ctx.config->scp_boot_complete_timeout_ms,
            MOD_TIMER_ALARM_TYPE_ONCE,
            scp_boot_complete_timeout_callback,
            0);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "Failed to configure timer alarm: %s",
                fwk_status_str(status));
        }
    }
#endif

    FWK_LOG_INFO(MOD_NAME "MCP RAM firmware initialized");
    return status;
}

const struct fwk_module module_mcp_platform = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .api_count = MOD_MCP_PLATFORM_API_COUNT,
    .init = mod_mcp_platform_init,
    .process_bind_request = mod_mcp_platform_process_bind,
    .start = mod_mcp_platform_start,
};
