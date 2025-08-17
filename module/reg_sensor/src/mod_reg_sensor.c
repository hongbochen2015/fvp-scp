/*
 * Arm SCP/MCP Software
 * Copyright (c) 2017-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mod_reg_sensor.h>
#include <mod_sensor.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_status.h>
#include <fwk_time.h>

#include <math.h>
#include <stddef.h>
#include <stdint.h>

static struct mod_reg_sensor_dev_config **config_table;

// Time function
static uint64_t get_time_ms(void)
{
    fwk_timestamp_t timestamp = 0;
    fwk_duration_ns_t duration = 0;
    uint64_t ts_ms;

    timestamp = fwk_time_current();
    duration = fwk_time_stamp_duration(timestamp);
    ts_ms = fwk_time_duration_us(duration);

    return ts_ms;
}

// ChatGPT random functions
// Need to link math.h for sin() somewhere in build-scripts ...
// time is in ms
static int generate_voltage_data(uint64_t t)
{
    int base_voltage = 5;
    float ripple = 0.2 * sin(0.2 * t); // small sine ripple
    // float ripple = 0;
    float noise = 0.005 * (rand() % 100); // light random noise

    // Multiply by 1000 to mimic mV and use integers
    return (int)(1000 * (base_voltage + ripple + noise));
}

static int generate_temperature_data(uint64_t t)
{
    float trend = 25 + 0.0000005 * t; // slow warming trend
    // float fluctuation = 2 * sin(0.1 * t);
    float fluctuation = 0;
    float noise = 0.02 * (rand() % 100);

    // Multiply by 1000 to have better accuracy
    return (int)(1000 * (trend + fluctuation + noise));
}

static int generate_current_data(uint64_t t)
{
    // float base = 1.5 + 0.5 * sin(0.3 * t); // current varying with load
    float base = 2.0;
    float noise = 0.01 * (rand() % 100);

    // Multiply by 1000 to mimic mA and use integers
    return (int)(1000 * (base + noise));
}

static int generate_power_data(uint64_t t)
{
    return generate_voltage_data(t) * generate_current_data(t) /
        1000; // keep in mW
}

static int (*fake_data_func_table[4])(uint64_t) = {
    [0] = generate_voltage_data,
    [1] = generate_temperature_data,
    [2] = generate_current_data,
    [3] = generate_power_data,
};

/*
 * Module API
 */
static int get_value(fwk_id_t id, mod_sensor_value_t *value)
{
    struct mod_reg_sensor_dev_config *config;
    uint64_t t = get_time_ms();

    // FWK_LOG_CRIT("get value %u\n", fwk_id_get_element_idx(id));

    config = config_table[fwk_id_get_element_idx(id)];
    fwk_assert(config != NULL);

    if (value == NULL) {
        return FWK_E_PARAM;
    }

    // Use fake data function
    *value =
        fwk_id_get_element_idx(
            id) + // Need to differentiate between sensor 1 and 5 for example
        fake_data_func_table[fwk_id_get_element_idx(id) % 4](t);
    // FWK_LOG_CRIT("Sensor %u has value %llu\n", fwk_id_get_element_idx(id),
    // *value); *value = *(mod_sensor_value_t *)config->reg;

    return FWK_SUCCESS;
}

static int get_info(fwk_id_t id, struct mod_sensor_info *info)
{
    struct mod_reg_sensor_dev_config *config;

    config = config_table[fwk_id_get_element_idx(id)];
    fwk_assert(config != NULL);

    if (info == NULL) {
        return FWK_E_PARAM;
    }

    *info = *(config->info);

    return FWK_SUCCESS;
}

static const struct mod_sensor_driver_api reg_sensor_api = {
    .get_value = get_value,
    .get_info = get_info,
};

/*
 * Framework handlers
 */
static int reg_sensor_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *unused)
{
    config_table = fwk_mm_alloc(element_count, sizeof(*config_table));

    return FWK_SUCCESS;
}

static int reg_sensor_element_init(
    fwk_id_t element_id,
    unsigned int sub_element_count,
    const void *data)
{
    struct mod_reg_sensor_dev_config *config =
        (struct mod_reg_sensor_dev_config *)data;

    if (config->reg == 0) {
        return FWK_E_DATA;
    }

    config_table[fwk_id_get_element_idx(element_id)] = config;

    return FWK_SUCCESS;
}

static int reg_sensor_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_type,
    const void **api)
{
    *api = &reg_sensor_api;
    return FWK_SUCCESS;
}

const struct fwk_module module_reg_sensor = {
    .api_count = 1,
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = reg_sensor_init,
    .element_init = reg_sensor_element_init,
    .process_bind_request = reg_sensor_process_bind_request,
};
