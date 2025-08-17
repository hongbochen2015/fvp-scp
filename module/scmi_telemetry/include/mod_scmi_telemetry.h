/*
 * Arm SCP/MCP Software
 * Copyright (c) 2020-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      SCMI telemetry management protocol support.
 */

#ifndef MOD_SCMI_TELEMETRY_H
#define MOD_SCMI_TELEMETRY_H

#include <mod_sensor.h>

#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_telemetry.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \defgroup GroupSCMI_TELEMETRY SCMI Sensor Protocol
 * \{
 */

enum mod_scmi_telemetry_de_type {
    MOD_SCMI_TELEMETRY_TYPE_UNSPECIFIED = 0,
    MOD_SCMI_TELEMETRY_TYPE_ACCUMULATING_RESIDENCY,
    MOD_SCMI_TELEMETRY_TYPE_ACCUMULATING_COUNT,
    MOD_SCMI_TELEMETRY_TYPE_ACCUMULATING_OTHERS,
    MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_STATE,
    MOD_SCMI_TELEMETRY_TYPE_INSTANTANEOUS_OTHERS,
    MOD_SCMI_TELEMETRY_TYPE_AVERAGING,
    MOD_SCMI_TELEMETRY_TYPE_STATUS,
    MOD_SCMI_TELEMETRY_TYPE_OEM_SPECIFIED = 0xF0,
    MOD_SCMI_TELEMETRY_TYPE_COUNT
};

enum mod_scmi_telemetry_comp_type {
    TELE_COMP_TYPE_UNSPECIFIED = 0,
    TELE_COMP_TYPE_CPU,
    TELE_COMP_TYPE_CLUSTER,
    TELE_COMP_TYPE_GPU,
    TELE_COMP_TYPE_NPU,
    TELE_COMP_TYPE_INTERCONNECT,
    TELE_COMP_TYPE_MEMORY_CONTROLLER,
    TELE_COMP_TYPE_L1_CACHE,
    TELE_COMP_TYPE_L2_CACHE,
    TELE_COMP_TYPE_L3_CACHE,
    TELE_COMP_TYPE_LLC_CACHE,
    TELE_COMP_TYPE_SYSTEM_CACHE,
    TELE_COMP_TYPE_DISPLAY_CONTROLLER,
    TELE_COMP_TYPE_IMAGE_PROCESSING_UNIT,
    TELE_COMP_TYPE_CHIPLET,
    TELE_COMP_TYPE_PACKAGE,
    TELE_COMP_TYPE_SOC,
    TELE_COMP_TYPE_SYSTEM,
    TELE_COMP_TYPE_SMCU,
    TELE_COMP_TYPE_ACCELERATOR,
    TELE_COMP_TYPE_BATTERY,
    TELE_COMP_TYPE_BATTERY_CHARGER,
    TELE_COMP_TYPE_PMIC,
    TELE_COMP_TYPE_BOARD,
    TELE_COMP_TYPE_MEMORY,
    TELE_COMP_TYPE_DEVICE_OR_PERIPHERAL,
    TELE_COMP_TYPE_SUBCOMPONENT,
    TELE_COMP_TYPE_LID,
    TELE_COMP_TYPE_DISPLAY,
    TELE_COMP_TYPE_OEM_SPECIFIED = 0xE0,
    TELE_COMP_TYPE_COUNT
};

// Need also Data Event ID Reservation?

/*!
 * \brief Telemetry shared memory region configuration data.
 */
struct mod_scmi_telemetry_shmti_config {
    /*!
     * \brief Shared Memory Address.
     *
     * \details Telemetry region shared memory address
     *
     */
    uint64_t address;

    /*!
     * \brief Shared Memory Length
     *
     * \details Length of the shared memory region
     */
    uint32_t length;
};

/*!
 * \brief Telemetry Sensor configuration data.
 */
struct mod_scmi_telemetry_sensor_config {
    /*!
     * \brief Sensor ID.
     *
     * \details Sensor ID from which we get the data
     *
     */
    fwk_id_t sensor_id;

    /*!
     * \brief Telemetry attribute structure, the same as normal events have
     *
     * \details Hold information about event ID, size, timestamps,
     * type and name
     *
     */
    struct tele_attr attr;
};

struct mod_scmi_telemetry_agent_config {
    uint32_t agent_id;
    // For now, flags for the preconfigured events
    // 0 to enable without timestamp, 1 for enabled timestamps
    // same size as preconfigured_de
    const bool (*flags)[];
    const struct mod_scmi_telemetry_shmti_config (*shmti)[];
    size_t shmti_count;
    const fwk_id_t (*alarm_ids)[];
    size_t alarms_count;
    const uint32_t (*preconfigured_de)[];
    size_t num_preconfigured_de;
    // to add fastchannels
};

// Hopefully I'll get all the info in here out of fwk_telemetry_evt.h
/*!
 * \brief Structure containing additional info for events, mainly for
 * TELEMETRY_DE_DESCRIPTION
 *
 * \details Data event type information.
 */
struct mod_scmi_telemetry_event_info_config {
    // Add it as a key since we dont necessarily have sequential events
    uint32_t event_id;

    /*! Data Event Type */
    enum mod_scmi_telemetry_de_type de_type;

    /*! SCMI sensor type for telemetry DE Unit type */
    enum mod_sensor_type unit_type;

    /*! Power of 10 multiplier for data event value */
    int8_t unit_exponent;

    /*! Power of 10 multiplier for data event timestamp */
    int8_t time_exponent;

    uint8_t de_instance_id;

    uint16_t comp_instance;

    enum mod_scmi_telemetry_comp_type comp_type;
};

// Bypass transport module to hackily implement fastchannels
struct mod_scmi_telemetry_fch_config {
    // Add it as a key since we dont necessarily have sequential events
    uint32_t event_id;

    /*! Base Address */
    uint64_t address;

    /*! Size */
    uint32_t size;
};

/*!
 * \brief Telemetry module configuration data.
 */
struct mod_scmi_telemetry_config {
    /*! Per-region configuration data */
    const struct mod_scmi_telemetry_agent_config (*info)[];

    /*!
     * \brief Telemetry region count
     *
     * \details This is the number of telemetry regions exposed via SCMI.
     */
    size_t info_count;

    /*! Additional info for each data_event */
    const struct mod_scmi_telemetry_event_info_config (*event_info)[];

    size_t event_info_count;

    /*!
     * \brief Telemetry Alarm ID
     *
     * \details The telemetry alarm triggers the callback which
     *    updates the shared memory region with the new telemetry data.
     */
    fwk_id_t telemetry_alarm_id;

    /*!
     * \brief Telemetry Alarm ID
     *
     * \details The telemetry alarm triggers the callback which
     *    updates the shared memory region with the new telemetry data.
     */

    const struct mod_scmi_telemetry_sensor_config (*sensors)[];

    /*!
     * \brief Sensor count
     *
     * \details This is the number of sensors exposed via SCMI.
     */
    size_t sensor_count;

    /*!
     * \brief Telemetry Sensor Alarm ID
     *
     * \details The telemetry sensor alarm triggers the callback which
     *    updates the values of the enabled sensors.
     */
    fwk_id_t sensor_alarm_id;

    /*!
     * \brief Are update intervals enumerated
     *
     * \details If false, the intervals are presented in the form of
     * min/max/step_size. Size of intervals[] is 3.
     */
    bool enumerate_intervals;

    /*!
     * \brief Update intervals
     *
     * \details This is the list of update intervals supported by the protocol.
     */
    const uint32_t (*intervals)[];

    size_t intervals_count;

    /*!
     * \brief Groups list
     *
     * \details This is the list of group events supported by the protocol.
     */
    const uint32_t *(*groups)[];

    size_t groups_count;

    /*!
     * \brief Fastchannels list
     *
     * \details This is the list of fastchannels supported by the protocol.
     */
    const struct mod_scmi_telemetry_fch_config (*fch_info)[];

    size_t fch_count;
};

/*!
 * \brief SCMI Sensor APIs.
 *
 * \details APIs exported by SCMI Sensor Protocol.
 */
enum scmi_telemetry_api_idx {
    /*! Index for the SCMI Protocol API */
    SCMI_TELEMETRY_API_IDX_PROTOCOL,

    /*! Number of APIs */
    SCMI_TELEMETRY_API_IDX_COUNT,
};

/*!
 * \brief Telemetry memory region structure
 */
struct mod_tele_region {
    /*! Signature */
    uint32_t signature;

    /*! Match sequence like in statistics shared memory */
    uint32_t match;

    /*! Data inside the memory region */
    uint32_t data[];
};

/*!
 * \brief Per Telemetry Region Context
 */
struct mod_tele_info {
    /*! Match sequence value */
    uint32_t match;

    /*! Max allocated size of the index_map */
    uint32_t max_size;

    /*! Number of event entries used currently */
    uint32_t entries;

    /*! Biggest index currently allocated */
    uint32_t max_index;

    /*! Index map from telemetry ID to location within memory data[] */
    uint32_t *index_map;

    /*! Array which holds empty spots in shared meory due to disabled events */
    uint32_t *empty_map;

    /* Size of the empty map array */
    uint32_t empty_size;
};

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* MOD_SCMI_TELEMETRY_H */
