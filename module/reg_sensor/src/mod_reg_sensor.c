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

#include <stddef.h>
#include <stdint.h>

const int f_min = 1000; // GHz
const int f_max = 3000; // GHz
const double V_min = 1; // Volts at idle
const double V_max = 2; // Volts at full load (derived)
const double C = 50.0; // Scaling constant for power calculation
const double T_min = 20.0; // °C at idle (P = 32W)
                           // Compute R_th so that T(u=1) becomes 70 °C:
                           // 70 = 20 + R_th*(650 - 32)  ==>  R_th = 50/618
const double R_th = 50.0 / 618.0;

double soc0_usage = 0;
double soc0_frequency;
double soc0_voltage;
double soc0_power;
double soc0_temperature;
double soc1_usage = 0;
double soc1_frequency;
double soc1_voltage;
double soc1_power;
double soc1_temperature;

// Function that adds noise in the range [-amplitude, amplitude]
double addNoise(double amplitude)
{
    return ((double)rand() / RAND_MAX) * 2 * amplitude - amplitude;
}

void calculate_sensor(uint8_t soc, uint64_t timestamp)
{
    srand(timestamp);

    switch (soc) {
    case 0:
        soc0_usage = (rand() % 100) / 100.0; // re-new soc usage
        soc0_frequency = f_min + rand() % (f_max - f_min);
        soc0_voltage =
            V_min + (V_max - V_min) * (soc0_frequency / f_max) + addNoise(0.5);
        soc0_power = 100 + soc0_usage * 550;
        soc0_temperature =
            T_min * (soc0_frequency / f_max) + R_th * (soc0_power - 32.0);
        break;
    case 1:
        soc1_usage = (rand() % 100) / 100.0; // re-new soc usage
        soc1_frequency = f_min + rand() % (f_max - f_min);
        soc1_voltage =
            V_min + (V_max - V_min) * (soc1_frequency / f_max) + addNoise(0.5);
        soc1_power = 100 + soc1_usage * 550;
        soc1_temperature =
            T_min * (soc1_frequency / f_max) + R_th * (soc1_power - 32.0);
        break;
    }
}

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

/*
 * Module API
 */
static int get_value(fwk_id_t id, mod_sensor_value_t *value)
{
    struct mod_reg_sensor_dev_config *config;

    // FWK_LOG_CRIT("get value %u\n", fwk_id_get_element_idx(id));

    config = config_table[fwk_id_get_element_idx(id)];
    fwk_assert(config != NULL);

    if (value == NULL) {
        return FWK_E_PARAM;
    }

    calculate_sensor(0, get_time_ms());
    calculate_sensor(1, get_time_ms());
    switch (*(mod_sensor_value_t *)config->reg) {
    case FAKE_SOC0_USAGE_SENSOR_REG:
        *value = (mod_sensor_value_t)(soc0_usage * 100);
        break;
    case FAKE_SOC0_FREQUENCY_SENSOR_REG:
        *value = (mod_sensor_value_t)soc0_frequency;
        break;
    case FAKE_SOC0_TEMPERATURE_SENSOR_REG:
        *value = (mod_sensor_value_t)soc0_temperature;
        break;
    case FAKE_SOC0_POWER_SENSOR_REG:
        *value = (mod_sensor_value_t)soc0_power;
        break;
    case FAKE_SOC0_VOLTAGE_SENSOR_REG:
        *value = (mod_sensor_value_t)(soc0_voltage * 10);
        break;
    case FAKE_SOC1_USAGE_SENSOR_REG:
        *value = (mod_sensor_value_t)(soc1_usage * 100);
        break;
    case FAKE_SOC1_FREQUENCY_SENSOR_REG:
        *value = (mod_sensor_value_t)soc1_frequency;
        break;
    case FAKE_SOC1_TEMPERATURE_SENSOR_REG:
        *value = (mod_sensor_value_t)soc1_temperature;
        break;
    case FAKE_SOC1_POWER_SENSOR_REG:
        *value = (mod_sensor_value_t)soc1_power;
        break;
    case FAKE_SOC1_VOLTAGE_SENSOR_REG:
        *value = (mod_sensor_value_t)(soc1_voltage * 10);
        break;
    default:
        *value = *(mod_sensor_value_t *)config->reg;
        break;
    }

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
