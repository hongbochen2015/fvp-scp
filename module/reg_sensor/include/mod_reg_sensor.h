/*
 * Arm SCP/MCP Software
 * Copyright (c) 2017-2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_REG_SENSOR_H
#define MOD_REG_SENSOR_H

#include <mod_sensor.h>

#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \defgroup GroupModuleRegSensor Register Sensor Driver
 *
 * \brief Driver for simple, register-based sensors.
 * \{
 */

#define FAKE_SOC0_USAGE_SENSOR_REG       UINT64_C(0x1)
#define FAKE_SOC0_FREQUENCY_SENSOR_REG   UINT64_C(0x2)
#define FAKE_SOC0_TEMPERATURE_SENSOR_REG UINT64_C(0x3)
#define FAKE_SOC0_POWER_SENSOR_REG       UINT64_C(0x4)
#define FAKE_SOC0_VOLTAGE_SENSOR_REG     UINT64_C(0x5)
#define FAKE_SOC1_USAGE_SENSOR_REG       UINT64_C(0x6)
#define FAKE_SOC1_FREQUENCY_SENSOR_REG   UINT64_C(0x7)
#define FAKE_SOC1_TEMPERATURE_SENSOR_REG UINT64_C(0x8)
#define FAKE_SOC1_POWER_SENSOR_REG       UINT64_C(0x9)
#define FAKE_SOC1_VOLTAGE_SENSOR_REG     UINT64_C(0xa)

/*! \brief Element configuration */
struct mod_reg_sensor_dev_config {
    /*! Address of the sensor register */
    uintptr_t reg;

    /*! Auxiliary sensor information */
    struct mod_sensor_info *info;
};

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* MOD_REG_SENSOR_H */
