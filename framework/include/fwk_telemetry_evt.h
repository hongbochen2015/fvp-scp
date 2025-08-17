/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef FWK_TELEMETRY_EVT_H
#define FWK_TELEMETRY_EVT_H

#include <fwk_telemetry.h>

DEFINE_TELEMETRY_EVT(
    num_scmi_messages,
    TELEMETRY_PROTO(unsigned int message_id),
    TELEMETRY_ARGS(message_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    0,
    0,
    cpu_energy_tot);

DEFINE_TELEMETRY_EVT(
    scmi_process_protocol,
    TELEMETRY_PROTO(unsigned int protocol_id),
    TELEMETRY_ARGS(protocol_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    1,
    0,
    cpu0_droop_tot);

DEFINE_TELEMETRY_EVT(
    level_cpu0,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    2,
    1,
    cpu0_freq);

DEFINE_TELEMETRY_EVT(
    level_cpu1,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    3,
    2,
    cpu1_freq);
DEFINE_TELEMETRY_EVT(
    level_cpu2,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    4,
    TELEMETRY_NO_GROUP,
    cpu2_freq);
DEFINE_TELEMETRY_EVT(
    level_cpu3,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    5,
    TELEMETRY_NO_GROUP,
    cpu0_temp);
DEFINE_TELEMETRY_EVT(
    level_cpu4,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    6,
    TELEMETRY_NO_GROUP,
    cpu1_temp);

DEFINE_TELEMETRY_EVT(
    level_cpu5,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    7,
    TELEMETRY_NO_GROUP,
    cpu2_temp);
DEFINE_TELEMETRY_EVT(
    level_cpu6,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    8,
    TELEMETRY_NO_GROUP,
    cpu0_power);
DEFINE_TELEMETRY_EVT(
    level_cpu7,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    9,
    TELEMETRY_NO_GROUP,
    cpu1_power);

DEFINE_TELEMETRY_EVT(
    level_cpu8,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    10,
    TELEMETRY_NO_GROUP,
    gpu_power);
DEFINE_TELEMETRY_EVT(
    level_cpu9,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    11,
    TELEMETRY_NO_GROUP,
    gpu_freq);
DEFINE_TELEMETRY_EVT(
    level_cpu10,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    12,
    TELEMETRY_NO_GROUP,
    gpu_temp);

DEFINE_TELEMETRY_EVT(
    level_cpu11,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    13,
    TELEMETRY_NO_GROUP,
    ddr_power);
DEFINE_TELEMETRY_EVT(
    level_cpu12,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    14,
    TELEMETRY_NO_GROUP,
    ddr_freq);
DEFINE_TELEMETRY_EVT(
    level_cpu13,
    TELEMETRY_PROTO(uint32_t level),
    TELEMETRY_ARGS(level),
    TELEMETRY_SIZE(uint32_t),
    false,
    false,
    15,
    TELEMETRY_NO_GROUP,
    ddr_temp);

DEFINE_TELEMETRY_EVT(
    cpu1droop,
    TELEMETRY_PROTO(unsigned int protocol_id),
    TELEMETRY_ARGS(protocol_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    16,
    TELEMETRY_NO_GROUP,
    cpu1_droop_tot);

DEFINE_TELEMETRY_EVT(
    ddrselfrefresh,
    TELEMETRY_PROTO(unsigned int protocol_id),
    TELEMETRY_ARGS(protocol_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    17,
    TELEMETRY_NO_GROUP,
    ddr_tot_time_in_selfrefresh);

DEFINE_TELEMETRY_EVT(
    cpu1throttle,
    TELEMETRY_PROTO(unsigned int protocol_id),
    TELEMETRY_ARGS(protocol_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    18,
    TELEMETRY_NO_GROUP,
    cpu0_throttled_count);

DEFINE_TELEMETRY_EVT(
    cpu2throttle,
    TELEMETRY_PROTO(unsigned int protocol_id),
    TELEMETRY_ARGS(protocol_id),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    19,
    TELEMETRY_NO_GROUP,
    cpu1_throttled_count);
DEFINE_TELEMETRY_EVT(
    tz_temp,
    TELEMETRY_PROTO(unsigned int temp),
    TELEMETRY_ARGS(temp),
    TELEMETRY_SIZE(uint32_t),
    true,
    false,
    20,
    TELEMETRY_NO_GROUP,
    tz_temp);
#endif
