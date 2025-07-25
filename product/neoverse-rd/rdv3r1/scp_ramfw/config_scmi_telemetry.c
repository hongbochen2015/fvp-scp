
/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "scp_fw_mmap.h"

#include <scp_cfgd_scmi.h>
#include <scp_cfgd_timer.h>

#include <mod_scmi_telemetry.h>

#include <fwk_module.h>
#include <fwk_telemetry.h>

#include <stdint.h>

#define REGION_INIT(ADDR, LEN) \
    { \
        .address = (uint64_t)ADDR, .length = (uint32_t)LEN, \
    }
#define DEFINE_TELEMETRY_SENSOR_EVT(idx, sz, time, gr_id, ev_name) \
    { \
        .id = idx, .size = sz, .timestamp = (time) ? 1 : 0, \
        .event_name = #ev_name, .group_id = gr_id \
    }

/* static const struct mod_scmi_telemetry_shmti_config */
/*     shmti_MCP[1] = { */
/*         [0] = REGION_INIT(SCP_MCP_TELEMETRY_REGION0_BASE, */
/* 			SCP_MCP_TELEMETRY_REGION0_SIZE), */
/*     }; */

// Sensor [0] is Event ID 21, 0 - 20 are used in fwk_telemetry_evt.h
static const struct mod_scmi_telemetry_sensor_config sensors[10] = {
    [0] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 0),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                0,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu0_usage) },
    [1] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 1),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                1,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu0_freq) },
    [2] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 2),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                2,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu0_temp) },
    [3] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 3),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                3,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu0_watt) },
    [4] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 4),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                4,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu0_voltage) },
    [5] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 5),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                5,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu1_usage) },
    [6] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 6),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                6,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu1_freq) },
    [7] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 7),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                7,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu1_temp) },
    [8] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 8),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                8,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu1_watt) },
    [9] = { .sensor_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_SENSOR, 9),
            .attr = DEFINE_TELEMETRY_SENSOR_EVT(
                9,
                sizeof(uint64_t),
                1,
                MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
                sensor_cpu1_voltage) }
};

// 20 is a random temperature non-sensor event
// Rest are the sensors initialised above
static const uint32_t de_MCP[] = { 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30 };
static const bool de_flags[] = { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

// Macro to initialise the info
#define EVENT_INFO_INIT( \
    EV_ID, \
    DE_TYPE, \
    UNIT_TYPE, \
    UNIT_EXP, \
    TIME_EXP, \
    DE_INST_ID, \
    COMP_INST, \
    COMP_TYPE) \
    { \
        .event_id = (uint32_t)EV_ID, .de_type = DE_TYPE, \
        .unit_type = UNIT_TYPE, .unit_exponent = UNIT_EXP, \
        .time_exponent = TIME_EXP, .de_instance_id = DE_INST_ID, \
        .comp_instance = COMP_INST, .comp_type = COMP_TYPE, \
    }

static const struct mod_scmi_telemetry_event_info_config event_info[] = {
    [0] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        0,
        0,
        TELE_COMP_TYPE_CPU),
    [1] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        1,
        0,
        TELE_COMP_TYPE_CPU),
    [2] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        2,
        0,
        TELE_COMP_TYPE_CPU),
    [3] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        3,
        0,
        TELE_COMP_TYPE_CPU),
    [4] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        4,
        0,
        TELE_COMP_TYPE_CPU),
    [5] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        5,
        0,
        TELE_COMP_TYPE_CPU),
    [6] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        6,
        0,
        TELE_COMP_TYPE_CPU),
    [7] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        7,
        0,
        TELE_COMP_TYPE_CPU),
    [8] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        8,
        0,
        TELE_COMP_TYPE_CPU),
    [9] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        9,
        0,
        TELE_COMP_TYPE_CPU),
    [10] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        10,
        0,
        TELE_COMP_TYPE_CPU),
    [11] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        11,
        0,
        TELE_COMP_TYPE_CPU),
    [12] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        12,
        0,
        TELE_COMP_TYPE_CPU),
    [13] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        13,
        0,
        TELE_COMP_TYPE_CPU),
    [14] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        14,
        0,
        TELE_COMP_TYPE_CPU),
    [15] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        15,
        0,
        TELE_COMP_TYPE_CPU),
    [16] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        16,
        0,
        TELE_COMP_TYPE_CPU),
    [17] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        17,
        0,
        TELE_COMP_TYPE_CPU),
    [18] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        18,
        0,
        TELE_COMP_TYPE_CPU),
    [19] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        19,
        0,
        TELE_COMP_TYPE_CPU),
    [20] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        20,
        0,
        TELE_COMP_TYPE_CPU),
    [21] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        21,
        0,
        TELE_COMP_TYPE_CPU),
    [22] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        22,
        0,
        TELE_COMP_TYPE_CPU),
    [23] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        23,
        0,
        TELE_COMP_TYPE_CPU),
    [24] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        24,
        0,
        TELE_COMP_TYPE_CPU),
    [25] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        25,
        0,
        TELE_COMP_TYPE_CPU),
    [26] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        26,
        0,
        TELE_COMP_TYPE_CPU),
    [27] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        27,
        0,
        TELE_COMP_TYPE_CPU),
    [28] = EVENT_INFO_INIT(
        0,
        MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
        MOD_SENSOR_TYPE_WATTS,
        0,
        0, /* Exponents */
        28,
        0,
        TELE_COMP_TYPE_CPU),
};

#define FCH_INFO_INIT(EV_ID, ADDR, SIZE) \
    { \
        .event_id = (uint32_t)EV_ID, .address = ADDR, .size = SIZE, \
    }
/*
struct mod_scmi_telemetry_fch_config fch_info[] = {
    [0] = FCH_INFO_INIT(21, SCP_SCMI_TELEMETRY_FCH_BASE, 12),

    [1] = FCH_INFO_INIT(22, SCP_SCMI_TELEMETRY_FCH_BASE + 12, 12),
};
*/

// 1 Alarm ID per Group
// Last element is Alarm ID for all events without groups
// (or all events if there are no groups, so theoretically there would be
// only 1 element)
static const fwk_id_t mcp_alarm_ids[] = {
    [0] = FWK_ID_SUB_ELEMENT_INIT(
        FWK_MODULE_IDX_TIMER,
        0,
        RD_CONFIG_TIMER_TELEMETRY_MCP_0),
    [1] = FWK_ID_SUB_ELEMENT_INIT(
        FWK_MODULE_IDX_TIMER,
        0,
        RD_CONFIG_TIMER_TELEMETRY_MCP_1),
    [2] = FWK_ID_SUB_ELEMENT_INIT(
        FWK_MODULE_IDX_TIMER,
        0,
        RD_CONFIG_TIMER_TELEMETRY_MCP_2),
    [3] = FWK_ID_SUB_ELEMENT_INIT(
        FWK_MODULE_IDX_TIMER,
        0,
        RD_CONFIG_TIMER_TELEMETRY_MCP_ALL),
};

static const struct mod_scmi_telemetry_agent_config
    info[1] = { [0] = {
                    .agent_id = SCP_SCMI_AGENT_ID_MCP,
                    .flags = &de_flags,
                    .alarm_ids = &mcp_alarm_ids,
                    .alarms_count = FWK_ARRAY_SIZE(mcp_alarm_ids),
                    .preconfigured_de = &de_MCP,
                    .num_preconfigured_de = FWK_ARRAY_SIZE(de_MCP),
                    /* .shmti = &shmti_MCP, */
                    /* .shmti_count = FWK_ARRAY_SIZE(shmti_MCP), */
                } };

static const uint32_t intervals[] = {
    (20 << 5) | 0x1D, // 20 ms
    (200 << 5) | 0x1D, // 200 ms
    (500 << 5) | 0x1D, // 500 ms
    (1000 << 5) | 0x1D, // 1000 ms
    (1500 << 5) | 0x1D, // 1500 ms
    (2000 << 5) | 0x1D, // 2000 ms
};

// [Group ID] = {number_of_events_in_group, de1, de2, de3 etc...}
// Unsure if best syntax...
// Info like this is also in tele_attr in fwk_telemetry_evt.h just for ease
// of use
// Normally it should be in 1 place only -- either you parse the arrays below to
// get info per DE.
// Or you parse all DEs in fwk_telemetry_evt.h to build the arrays below
// Potentially agent-specific info, with some groups available only for some
// agents
static const uint32_t *groups[] = {
    [0] = (const uint32_t[]){ 2, 0, 1 },
    [1] = (const uint32_t[]){ 1, 2 },
    [2] = (const uint32_t[]){ 1, 3 },
};

const struct fwk_module_config config_scmi_telemetry = {
    .data = &((struct mod_scmi_telemetry_config){
        .info = &info,
        .info_count = FWK_ARRAY_SIZE(info),
        .event_info = &event_info,
        .event_info_count = FWK_ARRAY_SIZE(event_info),
        .telemetry_alarm_id = FWK_ID_SUB_ELEMENT_INIT(
            FWK_MODULE_IDX_TIMER,
            0,
            RD_CONFIG_TIMER_TELEMETRY_TDR),
        .sensors = &sensors,
        .sensor_count = FWK_ARRAY_SIZE(sensors),
        .sensor_alarm_id = FWK_ID_SUB_ELEMENT_INIT(
            FWK_MODULE_IDX_TIMER,
            0,
            RD_CONFIG_TIMER_TELEMETRY_SENSOR),
        .enumerate_intervals = true,
        .intervals = &intervals,
        .intervals_count = FWK_ARRAY_SIZE(intervals),
        .groups = &groups,
        .groups_count = FWK_ARRAY_SIZE(groups),
        /* .fch_info = &fch_info, */
        /* .fch_count = FWK_ARRAY_SIZE(fch_info), */
    }),
};
