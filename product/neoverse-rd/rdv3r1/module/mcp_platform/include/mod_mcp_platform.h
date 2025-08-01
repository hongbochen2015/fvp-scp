/*
 * Arm SCP/MCP Software
 * Copyright (c) 2025, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     MCP Platform Support
 */

#ifndef MOD_MCP_PLATFORM_H
#define MOD_MCP_PLATFORM_H

#include <fwk_id.h>

#include <stdint.h>

/*!
 * \brief Notification indices.
 */
enum mod_mcp_platform_notification_idx {
    /*! MCP subsystem initialization completion notification */
    MOD_MCP_PLATFORM_NOTIFICATION_IDX_SUBSYS_INITIALIZED,

    /*! Number of notifications defined by the module */
    MOD_MCP_PLATFORM_NOTIFICATION_COUNT,
};

/*!
 * \brief MCP platform configuration data.
 */
struct mod_mcp_platform_config {
    /*! Timer identifier */
    fwk_id_t timer_id;

    /* Maximum time in milliseconds to wait for SCP boot complete */
    uint32_t scp_boot_complete_timeout_ms;
};

/* Module context */

struct mcp_platform_ctx {
    /* Module config data */
    const struct mod_mcp_platform_config *config;

    /* Alarm API */
    struct mod_timer_alarm_api *alarm_api;
};

/*!
 * @}
 */

#endif /* MOD_MCP_PLATFORM_H */
