/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions for timer module configuration data in SCP firmware.
 */

#ifndef SCP_CFGD_TIMER_H
#define SCP_CFGD_TIMER_H

/* Sub-element indexes (alarms) for SCP timer device */
enum scp_cfgd_mod_timer_alarm_idx {
#ifdef BUILD_HAS_SCMI_NOTIFICATIONS
    SCP_CFGD_SCMI_NOTIFICATION_ALARM_IDX,
#endif
    RD_CONFIG_TIMER_TELEMETRY_TDR,
    RD_CONFIG_TIMER_TELEMETRY_MCP_0,
    RD_CONFIG_TIMER_TELEMETRY_MCP_1,
    RD_CONFIG_TIMER_TELEMETRY_MCP_2,
    RD_CONFIG_TIMER_TELEMETRY_MCP_ALL,
    RD_CONFIG_TIMER_TELEMETRY_SENSOR,
    RD_CONFIG_TIMER_TELEMETRY_AGENT,
    SCP_CFGD_MOD_TIMER_SEIDX_ALARM_COUNT,
};

#endif /* SCP_CFGD_TIMER_H */
