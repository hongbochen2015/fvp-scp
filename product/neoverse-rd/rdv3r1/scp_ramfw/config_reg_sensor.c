
/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <mod_reg_sensor.h>
#include <mod_sensor.h>

#include <fwk_element.h>
#include <fwk_id.h>
#include <fwk_module.h>

#include <stddef.h>
#include <stdint.h>
static uint64_t fake_sensor_register[] = {
    UINT64_C(0x0),
    FAKE_SOC0_USAGE_SENSOR_REG,
    FAKE_SOC0_FREQUENCY_SENSOR_REG,
    FAKE_SOC0_TEMPERATURE_SENSOR_REG,
    FAKE_SOC0_POWER_SENSOR_REG,
    FAKE_SOC0_VOLTAGE_SENSOR_REG,
    FAKE_SOC1_USAGE_SENSOR_REG,
    FAKE_SOC1_FREQUENCY_SENSOR_REG,
    FAKE_SOC1_TEMPERATURE_SENSOR_REG,
    FAKE_SOC1_POWER_SENSOR_REG,
    FAKE_SOC1_VOLTAGE_SENSOR_REG,
};
/*
 * Register Sensor driver config
 */
static struct mod_sensor_info info_fake_sensor[] = {
    [0] = {
        .type = MOD_SENSOR_TYPE_PERCENTAGE,
        .update_interval = 0,
        .update_interval_multiplier = 0,
        .unit_multiplier = 0,
    },

    [1] = {
        .type = MOD_SENSOR_TYPE_HERTZ,
        .update_interval = 0,
        .update_interval_multiplier = 0,
        .unit_multiplier = 0,
    },

    [2] = {
        .type = MOD_SENSOR_TYPE_DEGREES_C,
        .update_interval = 0,
        .update_interval_multiplier = 0,
        .unit_multiplier = 0,
    },

    [3] = {
        .type = MOD_SENSOR_TYPE_WATTS,
        .update_interval = 0,
        .update_interval_multiplier = 0,
        .unit_multiplier = 0,
    },

    [4] = {
        .type = MOD_SENSOR_TYPE_VOLTS,
        .update_interval = 0,
        .update_interval_multiplier = 0,
        .unit_multiplier = 0,
    },
};

static const struct fwk_element reg_sensor_element_table[] = {
    [0] = {
        .name = "RDV3R1 Fake SoC0 Usage",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[1]),
            .info = &info_fake_sensor[0],
        }),
    },

    [1] = {
        .name = "RDV3R1 Fake SoC0 Frequency",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[2]),
            .info = &info_fake_sensor[1],
        }),
    },

    [2] = {
        .name = "RDV3R1 Fake SoC0 Temperature",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[3]),
            .info = &info_fake_sensor[2],
        }),
    },

    [3] = {
        .name = "RDV3R1 Fake SoC0 Power",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[4]),
            .info = &info_fake_sensor[3],
        }),
    },

    [4] = {
        .name = "RDV3R1 Fake SoC0 Voltage",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[5]),
            .info = &info_fake_sensor[4],
        }),
    },

    [5] = {
        .name = "RDV3R1 Fake SoC1 Usage",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[6]),
            .info = &info_fake_sensor[0],
        }),
    },

    [6] = {
        .name = "RDV3R1 Fake SoC1 Frequency",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[7]),
            .info = &info_fake_sensor[1],
        }),
    },

    [7] = {
        .name = "RDV3R1 Fake SoC1 Temperature",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[8]),
            .info = &info_fake_sensor[2],
        }),
    },

    [8] = {
        .name = "RDV3R1 Fake SoC1 Power",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[9]),
            .info = &info_fake_sensor[3],
        }),
    },

    [9] = {
        .name = "RDV3R1 Fake SoC1 Voltage",
        .data = &((struct mod_reg_sensor_dev_config) {
            .reg = (uintptr_t)(&fake_sensor_register[10]),
            .info = &info_fake_sensor[4],
        }),
    },

    [10] = { 0 }, /* Termination description */
};
static const struct fwk_element *get_reg_sensor_element_table(fwk_id_t id)
{
    return reg_sensor_element_table;
}
struct fwk_module_config config_reg_sensor = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(get_reg_sensor_element_table),
};
