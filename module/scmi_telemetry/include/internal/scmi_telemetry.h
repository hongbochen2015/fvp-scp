/*
 * Arm SCP/MCP Software
 * Copyright (c) 2015-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      System Control and Management Interface (SCMI) support.
 */

#ifndef INTERNAL_SCMI_TELEMETRY_H
#define INTERNAL_SCMI_TELEMETRY_H

#include <fwk_id.h>
#include <fwk_macros.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \defgroup GroupSCMI_TELEMETRY SCMI Telemetry Protocol
 * \{
 */
#define SCMI_PROTOCOL_VERSION_TELEMETRY UINT32_C(0x10000)
#define SCMI_TELEMETRY_NAME_LEN         32

/* SCMI telemetry notifications indices */
enum scmi_telemetry_notification_id {
    SCMI_TELEMETRY_UPDATE = 0x0,
    SCMI_TELEMETRY_SAMPLE_EVENT = 0x1
};

/*
 * PROTOCOL_ATTRIBUTES
 */

#define SCMI_TELE_PROTOCOL_ATTRIBUTES_SINGLE_READ_POS    31U
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_CONT_UPDATE_POS    30U
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_GROUP_SAMPLING_POS 18U
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_RESET_SUPPORT_POS  17U
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_FCH_SUPPORT_POS    16U
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_NUM_SHMTI_POS      0

#define SCMI_TELE_PROTOCOL_ATTRIBUTES_SINGLE_READ_MASK \
    (UINT32_C(0x1) << SCMI_TELE_PROTOCOL_ATTRIBUTES_SINGLE_READ_POS)
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_CONT_UPDATE_MASK \
    (UINT32_C(0x1) << SCMI_TELE_PROTOCOL_ATTRIBUTES_CONT_UPDATE_POS)
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_GROUP_SAMPLING_MASK \
    (UINT32_C(0x1) << SCMI_TELE_PROTOCOL_ATTRIBUTES_GROUP_SAMPLING_POS)
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_RESET_SUPPORT_MASK \
    (UINT32_C(0x1) << SCMI_TELE_PROTOCOL_ATTRIBUTES_RESET_SUPPORT_POS)
#define SCMI_TELE_PROTOCOL_ATTRIBUTES_FCH_SUPPORT_MASK \
    (UINT32_C(0x1) << SCMI_TELE_PROTOCOL_ATTRIBUTES_FCH_SUPPORT_POS)

#define SCMI_TELE_PROTOCOL_ATTRIBUTES_NUM_SHMTI_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_PROTOCOL_ATTRIBUTES_NUM_SHMTI_POS)

#define SCMI_TELE_PROTOCOL_ATTRIBUTES1( \
    SINGLE, CONT, GROUP, RESET, FCH, NUM_SHMTI) \
    ((((SINGLE) << SCMI_TELE_PROTOCOL_ATTRIBUTES_SINGLE_READ_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_SINGLE_READ_MASK) | \
     (((CONT) << SCMI_TELE_PROTOCOL_ATTRIBUTES_CONT_UPDATE_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_CONT_UPDATE_MASK) | \
     (((GROUP) << SCMI_TELE_PROTOCOL_ATTRIBUTES_GROUP_SAMPLING_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_GROUP_SAMPLING_MASK) | \
     (((RESET) << SCMI_TELE_PROTOCOL_ATTRIBUTES_RESET_SUPPORT_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_RESET_SUPPORT_MASK) | \
     (((FCH) << SCMI_TELE_PROTOCOL_ATTRIBUTES_FCH_SUPPORT_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_FCH_SUPPORT_MASK) | \
     (((NUM_SHMTI) << SCMI_TELE_PROTOCOL_ATTRIBUTES_NUM_SHMTI_POS) & \
      SCMI_TELE_PROTOCOL_ATTRIBUTES_NUM_SHMTI_MASK))

struct scmi_telemetry_protocol_attributes_p2a {
    int32_t status;
    uint32_t de_num;
    uint32_t groups_num;
    uint32_t de_implementation_rev_dword0;
    uint32_t de_implementation_rev_dword1;
    uint32_t de_implementation_rev_dword2;
    uint32_t de_implementation_rev_dword3;
    uint32_t attributes_1;
};

/*
 * LIST_MMTDCR
 */

#define SCMI_TELE_TDCR_MAX(MAILBOX_SIZE) \
    ((sizeof(struct scmi_telemetry_list_mmtdcr_p2a) < MAILBOX_SIZE) ? \
         ((MAILBOX_SIZE - sizeof(struct scmi_telemetry_list_mmtdcr_p2a)) / \
          sizeof(struct scmi_telemetry_region)) : \
         0)

struct scmi_telemetry_region {
    uint32_t id;
    uint32_t address_low;
    uint32_t address_high;
    uint32_t length;
};

struct scmi_telemetry_list_mmtdcr_a2p {
    uint32_t index;
};

#define SCMI_TELE_NUM_TDCR_REMAINING_TDCR_POS 16
#define SCMI_TELE_NUM_TDCR_NUM_TDCR_POS       0

#define SCMI_TELE_NUM_TDCR_REMAINING_TDCR_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_TDCR_REMAINING_TDCR_POS)
#define SCMI_TELE_NUM_TDCR_NUM_TDCR_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_TDCR_NUM_TDCR_POS)

#define SCMI_TELE_NUM_TDCR(NUM_TDCR, REMAINING_TDCR) \
    ((((NUM_TDCR) << SCMI_TELE_NUM_TDCR_NUM_TDCR_POS) & \
      SCMI_TELE_NUM_TDCR_NUM_TDCR_MASK) | \
     (((REMAINING_TDCR) << SCMI_TELE_NUM_TDCR_REMAINING_TDCR_POS) & \
      SCMI_TELE_NUM_TDCR_REMAINING_TDCR_MASK))

struct scmi_telemetry_list_mmtdcr_p2a {
    int32_t status;
    uint32_t num_tdcr;

    struct scmi_telemetry_region regions[];
};

/*
 * DE_DESCRIPTION
 */

// Unused
#define SCMI_TELE_DESC_MAX(MAILBOX_SIZE) \
    ((sizeof(struct scmi_telemetry_de_description_p2a) < MAILBOX_SIZE) ? \
         ((MAILBOX_SIZE - sizeof(struct scmi_telemetry_de_description_p2a)) / \
          sizeof(struct scmi_tele_de_desc)) : \
         0)

#define SCMI_TELE_DE_DESC_NAMED_POS         31U
#define SCMI_TELE_DE_DESC_FAST_CHANNEL_POS  30U
#define SCMI_TELE_DE_DESC_DE_TYPE_POS       22U
#define SCMI_TELE_DE_DESC_PERSISTENT_POS    21U
#define SCMI_TELE_DE_DESC_UNIT_EXPONENT_POS 13U
#define SCMI_TELE_DE_DESC_UNIT_POS          5U
#define SCMI_TELE_DE_DESC_TIME_EXPONENT_POS 1U
#define SCMI_TELE_DE_DESC_TIME_SUPPORT_POS  0U

#define SCMI_TELE_DE_DESC_NAMED_MASK \
    (UINT32_C(0x1) << SCMI_TELE_DE_DESC_NAMED_POS)
#define SCMI_TELE_DE_DESC_FAST_CHANNEL_MASK \
    (UINT32_C(0x1) << SCMI_TELE_DE_DESC_FAST_CHANNEL_POS)
#define SCMI_TELE_DE_DESC_DE_TYPE_MASK \
    (UINT32_C(0xFF) << SCMI_TELE_DE_DESC_DE_TYPE_POS)
#define SCMI_TELE_DE_DESC_PERSISTENT_MASK \
    (UINT32_C(0x1) << SCMI_TELE_DE_DESC_PERSISTENT_POS)
#define SCMI_TELE_DE_DESC_UNIT_EXPONENT_MASK \
    (UINT32_C(0xFF) << SCMI_TELE_DE_DESC_UNIT_EXPONENT_POS)
#define SCMI_TELE_DE_DESC_UNIT_MASK \
    (UINT32_C(0xFF) << SCMI_TELE_DE_DESC_UNIT_POS)
#define SCMI_TELE_DE_DESC_TIME_EXPONENT_MASK \
    (UINT32_C(0xF) << SCMI_TELE_DE_DESC_TIME_EXPONENT_POS)
#define SCMI_TELE_DE_DESC_TIME_SUPPORT_MASK \
    (UINT32_C(0x1) << SCMI_TELE_DE_DESC_TIME_SUPPORT_POS)

#define SCMI_TELE_DE_DESC_ATTRIBUTES1( \
    NAMED, \
    FAST_CHANNEL, \
    DE_TYPE, \
    PERSISTENT, \
    UNIT_EXPONENT, \
    UNIT, \
    TIME_EXPONENT, \
    TIME_SUPPORT) \
    ((((NAMED) << SCMI_TELE_DE_DESC_NAMED_POS) & \
      SCMI_TELE_DE_DESC_NAMED_MASK) | \
     (((FAST_CHANNEL) << SCMI_TELE_DE_DESC_FAST_CHANNEL_POS) & \
      SCMI_TELE_DE_DESC_FAST_CHANNEL_MASK) | \
     (((DE_TYPE) << SCMI_TELE_DE_DESC_DE_TYPE_POS) & \
      SCMI_TELE_DE_DESC_DE_TYPE_MASK) | \
     (((PERSISTENT) << SCMI_TELE_DE_DESC_PERSISTENT_POS) & \
      SCMI_TELE_DE_DESC_PERSISTENT_MASK) | \
     (((UNIT_EXPONENT) << SCMI_TELE_DE_DESC_UNIT_EXPONENT_POS) & \
      SCMI_TELE_DE_DESC_UNIT_EXPONENT_MASK) | \
     (((UNIT) << SCMI_TELE_DE_DESC_UNIT_POS) & SCMI_TELE_DE_DESC_UNIT_MASK) | \
     (((TIME_EXPONENT) << SCMI_TELE_DE_DESC_TIME_EXPONENT_POS) & \
      SCMI_TELE_DE_DESC_TIME_EXPONENT_MASK) | \
     (((TIME_SUPPORT) << SCMI_TELE_DE_DESC_TIME_SUPPORT_POS) & \
      SCMI_TELE_DE_DESC_TIME_SUPPORT_MASK))

#define SCMI_TELE_DE_DESC_DE_INSTANCE_ID_POS 24U
#define SCMI_TELE_DE_DESC_COMP_INSTANCE_POS  8U
#define SCMI_TELE_DE_DESC_COMP_TYPE_POS      0U

#define SCMI_TELE_DE_DESC_DE_INSTANCE_ID_MASK \
    (UINT32_C(0xFF) << SCMI_TELE_DE_DESC_DE_INSTANCE_ID_POS)
#define SCMI_TELE_DE_DESC_COMP_INSTANCE_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_DE_DESC_COMP_INSTANCE_POS)
#define SCMI_TELE_DE_DESC_COMP_TYPE_MASK \
    (UINT32_C(0xFF) << SCMI_TELE_DE_DESC_COMP_TYPE_POS)

#define SCMI_TELE_DE_DESC_ATTRIBUTES2( \
    DE_INSTANCE_ID, COMP_INSTANCE, COMP_TYPE) \
    ((((DE_INSTANCE_ID) << SCMI_TELE_DE_DESC_DE_INSTANCE_ID_POS) & \
      SCMI_TELE_DE_DESC_DE_INSTANCE_ID_MASK) | \
     (((COMP_INSTANCE) << SCMI_TELE_DE_DESC_COMP_INSTANCE_POS) & \
      SCMI_TELE_DE_DESC_COMP_INSTANCE_MASK) | \
     (((COMP_TYPE) << SCMI_TELE_DE_DESC_COMP_TYPE_POS) & \
      SCMI_TELE_DE_DESC_COMP_TYPE_MASK))

struct scmi_tele_de_desc {
    uint32_t de_id;
    uint32_t group_id;
    uint32_t de_data_size;
    uint32_t de_attributes_1;
    uint32_t de_attributes_2;
    uint32_t de_attributes_3; // reserved
    /* uint32_t de_attributes_4; */
    /* uint32_t de_attributes_5; */
    /* uint32_t de_attributes_6; */
};

struct scmi_tele_de_desc_fc {
    uint32_t de_attributes_4;
    uint32_t de_attributes_5;
    uint32_t de_attributes_6;
};

struct scmi_telemetry_de_description_a2p {
    uint32_t index;
};

#define SCMI_TELE_NUM_DESC_REMAINING_DESC_POS 16
#define SCMI_TELE_NUM_DESC_NUM_DESC_POS       0

#define SCMI_TELE_NUM_DESC_REMAINING_DESC_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_DESC_REMAINING_DESC_POS)
#define SCMI_TELE_NUM_DESC_NUM_DESC_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_DESC_NUM_DESC_POS)

#define SCMI_TELE_NUM_DESC(NUM_DESC, REMAINING_DESC) \
    ((((NUM_DESC) << SCMI_TELE_NUM_DESC_NUM_DESC_POS) & \
      SCMI_TELE_NUM_DESC_NUM_DESC_MASK) | \
     (((REMAINING_DESC) << SCMI_TELE_NUM_DESC_REMAINING_DESC_POS) & \
      SCMI_TELE_NUM_DESC_REMAINING_DESC_MASK))

struct scmi_telemetry_de_description_p2a {
    int32_t status;
    uint32_t num_desc;

    uint8_t desc[]; // Variable length ...
};

/*
 * LIST_UPDATE_INTERVALS
 */

#define SCMI_TELE_INTERVALS_MAX(MAILBOX_SIZE) \
    ((sizeof(struct scmi_telemetry_list_update_intervals_p2a) < \
      MAILBOX_SIZE) ? \
         ((MAILBOX_SIZE - \
           sizeof(struct scmi_telemetry_list_update_intervals_p2a)) / \
          sizeof(struct scmi_tele_update_interval)) : \
         0)

struct scmi_tele_update_interval {
    uint32_t interval;
};

struct scmi_telemetry_list_update_intervals_a2p {
    uint32_t index;
    uint32_t group_identifier;
    uint32_t flags;
};

#define SCMI_TELE_NUM_INTERVALS_REMAINING_INTERVALS_POS 16
#define SCMI_TELE_NUM_INTERVALS_NUM_INTERVALS_POS       0
#define SCMI_TELE_NUM_INTERVALS_FLAGS_POS               12

#define SCMI_TELE_NUM_INTERVALS_REMAINING_INTERVALS_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_INTERVALS_REMAINING_INTERVALS_POS)
#define SCMI_TELE_NUM_INTERVALS_NUM_INTERVALS_MASK \
    (UINT32_C(0xFFF) << SCMI_TELE_NUM_INTERVALS_NUM_INTERVALS_POS)
#define SCMI_TELE_NUM_INTERVALS_FLAGS_MASK \
    (UINT32_C(0x1) << SCMI_TELE_NUM_INTERVALS_FLAGS_POS)

#define SCMI_TELE_NUM_INTERVALS(NUM_INTERVALS, REMAINING_INTERVALS, FORMAT) \
    ((((NUM_INTERVALS) << SCMI_TELE_NUM_INTERVALS_NUM_INTERVALS_POS) & \
      SCMI_TELE_NUM_INTERVALS_NUM_INTERVALS_MASK) | \
     (((REMAINING_INTERVALS) \
       << SCMI_TELE_NUM_INTERVALS_REMAINING_INTERVALS_POS) & \
      SCMI_TELE_NUM_INTERVALS_REMAINING_INTERVALS_MASK) | \
     (((FORMAT) << SCMI_TELE_NUM_INTERVALS_FLAGS_POS) & \
      SCMI_TELE_NUM_INTERVALS_FLAGS_MASK))

struct scmi_telemetry_list_update_intervals_p2a {
    int32_t status;
    uint32_t flags;

    struct scmi_tele_update_interval intervals[];
};

/* Put the reserved one for u32 alignment, easier on linux side */
/* Later edit, change reserved to sampling_interval */
struct scmi_telemetry_protocol_description_get_p2a {
    int32_t status;
    uint8_t size;
    uint8_t timestamp;
    uint8_t type;
    uint8_t sampling_interval;
    char event_name[SCMI_TELEMETRY_NAME_LEN];
};

struct scmi_telemetry_de_configure_a2p {
    uint32_t identifier;
    uint32_t flags;
};

struct scmi_telemetry_de_configure_p2a {
    int32_t status;
    uint32_t tdcr_id;
    uint32_t tdcr_de_offset;
    uint32_t debug; // for prototype
};

/*
 * DE_ENABLED_LIST
 */

#define SCMI_TELE_ENABLED_MAX(MAILBOX_SIZE) \
    ((sizeof(struct scmi_telemetry_de_enabled_list_p2a) < MAILBOX_SIZE) ? \
         ((MAILBOX_SIZE - sizeof(struct scmi_telemetry_de_enabled_list_p2a)) / \
          sizeof(struct scmi_tele_de_enabled)) : \
         0)

struct scmi_tele_de_enabled {
    uint32_t id;
    uint32_t attr;
};

struct scmi_telemetry_de_enabled_list_a2p {
    uint32_t index;
    uint32_t flags;
};

#define SCMI_TELE_NUM_ENABLED_REMAINING_ENABLED_POS 16
#define SCMI_TELE_NUM_ENABLED_NUM_ENABLED_POS       0

#define SCMI_TELE_NUM_ENABLED_REMAINING_ENABLED_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_ENABLED_REMAINING_ENABLED_POS)
#define SCMI_TELE_NUM_ENABLED_NUM_ENABLED_MASK \
    (UINT32_C(0xFFFF) << SCMI_TELE_NUM_ENABLED_NUM_ENABLED_POS)

#define SCMI_TELE_NUM_ENABLED(NUM_ENABLED, REMAINING_ENABLED) \
    ((((NUM_ENABLED) << SCMI_TELE_NUM_ENABLED_NUM_ENABLED_POS) & \
      SCMI_TELE_NUM_ENABLED_NUM_ENABLED_MASK) | \
     (((REMAINING_ENABLED) << SCMI_TELE_NUM_ENABLED_REMAINING_ENABLED_POS) & \
      SCMI_TELE_NUM_ENABLED_REMAINING_ENABLED_MASK))

struct scmi_telemetry_de_enabled_list_p2a {
    int32_t status;
    uint32_t flags;

    struct scmi_tele_de_enabled array[];
};

struct scmi_telemetry_protocol_toggle_timestamps_a2p {
    int32_t enable;
};

struct scmi_telemetry_protocol_toggle_timestamps_p2a {
    int32_t status;
};

struct scmi_telemetry_protocol_enable_notify_a2p {
    uint32_t enable_notify;
};

struct scmi_telemetry_protocol_enable_notify_p2a {
    int32_t status;
};

#define SCMI_TELE_CONFIG_SET_MASK UINT32_C(0x1F)

struct scmi_telemetry_protocol_config_set_a2p {
    uint32_t group_identifier;
    uint32_t control;
    uint32_t sampling_interval;
};

struct scmi_telemetry_protocol_config_set_p2a {
    int32_t status;
};

struct scmi_telemetry_protocol_config_get_a2p {
    uint32_t group_identifier;
    uint32_t flags;
};

struct scmi_telemetry_protocol_config_get_p2a {
    int32_t status;
    uint32_t control;
    uint32_t sampling_rate;
};

/*
 * SAMPLE_EVENT
 */
struct scmi_telemetry_sample_event {
    uint32_t ready;
};

/*
 * UPDATE
 */
struct scmi_telemetry_update {
    uint32_t agent_id;
    int32_t status;
    uint32_t num_dwords;

    uint32_t array[];
};

struct tele_config_data {
    uint32_t control;
    uint32_t sampling_rate;
};

/* Event indices */
enum scmi_telemetry_event_idx {
    SCMI_TELEMETRY_EVENT_IDX_REQUEST,
    SCMI_TELEMETRY_EVENT_IDX_COUNT,
};

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* INTERNAL_SCMI_TELEMETRY_H */
