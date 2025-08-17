/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef FWK_TELEMETRY_H
#define FWK_TELEMETRY_H

#include <fwk_time.h>
// Is it even appropriate to include fwk_time in here??
#include <stddef.h>

#define TELEMETRY_PROTO(args...) args
#define TELEMETRY_ARGS(args...)  , args
#define TELEMETRY_SIZE(args)     sizeof(args)
#define MAX_EVENT_ID             (512)
#define TELEMETRY_NO_NAME        ""
#define TELEMETRY_NO_GROUP       0xFFFFFFFF
#define SCMI_TELEMETRY_NAME_LEN  32
// Name should be 16 but it restricts debugging

struct fwk_shmti_data {
    uint64_t base_address;
    uint32_t length;
};

struct fwk_tele_region {
    /*! Match sequence like in statistics shared memory */
    uint64_t match;

    uint64_t header;
    /*! Data inside the memory region */
    // Contains all lines + end match
    uint32_t data[];
};

struct empty_spot {
    uint32_t offset;
    uint32_t size;
};

/* Will need to clear up metadata packing etc -> might be more efficient;
 * atm only use u32 even if it's wasteful */
/* if I make uint8_t id instead of uint16_t packing goes well somehow...
 * with 16 sizeof was 22, with 8 sizeof is 20 and it reads well? maybe some
 * byte alignment issue or smth, multiple of 2?? i can't imagine...
 * limited to 256 events in this prototype, but we can combine other fields to
 * allow more ids so no big issue I think? */
__attribute__((__packed__)) struct tele_attr {
    uint8_t id;
    uint8_t size;
    uint8_t timestamp;
    uint8_t fch_support;
    uint32_t group_id;
    const char event_name[SCMI_TELEMETRY_NAME_LEN];
};

// Can pack this info if the struct is too large maybe?
// offset/region_idx/ref_count should be low values... each 1 byte

/* This struct will hold common info to all agents
 * Stuff like value, most recent timestamp
 */
struct event_info {
    uint32_t region_idx;
    uint32_t offset;
    uint64_t value;
    uint64_t timestamp;
    uint32_t ref_count;
    const struct tele_attr *attr;
};

struct fwk_tele_info {
    /*! Match sequence value */
    uint64_t match;

    /*! Length of TDCR */
    uint32_t length;

    /*! Max allocated size of the index_map, i.e. how many u32 fit in */
    /* Excludes prologue + epilogue, purely payload */
    uint32_t max_size;

    /*! Number of event entries used currently */
    uint32_t entries;

    /*! Biggest index currently allocated */
    uint32_t max_index;

    /*! Biggest byte offset which is currently used */
    uint32_t max_bytes;

    /*! Pointer to start of shared memory region */
    struct fwk_tele_region *shmem;

    /*! Index map from telemetry ID to location within memory data[] */
    uint32_t *index_map;

    /*! Array which holds empty spots in shared memory due to disabled events */
    struct empty_spot *empty_map;

    /* Size of the empty map array */
    uint32_t empty_size;

    /* Number of lines in TDCR */
    uint32_t num_lines;
};

// Same as mod_scmi_telemetry_fch_config
struct fwk_tele_fch_info {
    /*! Event ID */
    uint32_t event_id;

    /*! Base Address */
    uint64_t address;

    /*! Size */
    uint32_t size;
};

struct de_config {
    uint32_t enabled; // Disabled / Enabled / Timestamps
    uint32_t shmti_idx;
    uint32_t offset;
    uint32_t ref_count;
};

struct agent_info {
    /* How many SHMTIs does this agent have */
    uint32_t shmti_count;

    /* Per SHMTI info */
    struct fwk_tele_info *shmti_info;

    /* How many fastchannel events do we have */
    uint32_t fch_count;

    /* Per FCH info */
    struct fwk_tele_fch_info *fch_info;

    /* Event configuration data */
    /* Use as array for now, most likely will need linked list
     * since we'd ideally only want data for enabled events */
    struct de_config *de_config;

    bool telemetry_enable;
};

int fwk_telemetry_init(
    unsigned int *event_count,
    unsigned int sensor_count,
    unsigned int agent_count);
int fwk_telemetry_sensor_attr_init(
    uint32_t event_id,
    const struct tele_attr *attr);
int fwk_telemetry_agent_init(
    uint32_t agent_idx,
    uint32_t shmti_count,
    void *shmtis,
    uint32_t fch_count,
    void *fch_info);
int fwk_telemetry_enable_event(
    uint32_t agent_idx,
    uint32_t event_id,
    bool ts,
    uint32_t *offset,
    uint32_t *region);
int fwk_telemetry_disable_event(uint32_t agent_idx, uint32_t event_id);
int fwk_telemetry_update(uint32_t event_id, uint64_t timestamp, uint64_t value);
int fwk_telemetry_get_info(
    uint32_t agent_idx,
    uint32_t event_id,
    const struct tele_attr **info,
    uint32_t *timestamp);
void fwk_telemetry_data_flush(uint32_t agent_idx);
int fwk_telemetry_toggle_timestamps(bool enable);
// Will probably need a TDCR ID input...
int fwk_telemetry_tdcr_copy(
    uint32_t agent_idx,
    uint32_t *num_dwords,
    uint32_t *array);

/* Start/end symbols containing the telemetry event metadata.
 * During the initialization, an id is given to each event.
 */
extern struct tele_attr __tele_section_attr_start__[];
extern struct tele_attr __tele_section_attr_end__[];

#ifdef TELEMETRY_DEFINE_EVT

#    define DEFINE_TELEMETRY_EVT( \
        name, prototype, arguments, sz, time, fch, idx, gr_id, ev_name) \
        __attribute__((section( \
            ".tele_section_attr"))) struct tele_attr tele_attr_##name = { \
            .id = idx, \
            .group_id = gr_id, \
            .size = sz, \
            .timestamp = (time) ? 1 : 0, \
            .fch_support = (fch) ? 1 : 0, \
            .event_name = #ev_name \
        }; \
        static inline int tele_event_##name(prototype) \
        { \
            fwk_telemetry_update(idx, fwk_time_current() arguments); \
            return 0; \
        };

#else // !TELEMETRY_DEFINE_EVT

#    define DEFINE_TELEMETRY_EVT( \
        name, prototype, arguments, sz, time, fch, idx, gr_id, ev_name) \
        extern __attribute__(( \
            section(".tele_section_attr"))) struct tele_attr tele_attr_##name; \
        static inline int tele_event_##name(prototype) \
        { \
            fwk_telemetry_update(idx, fwk_time_current() arguments); \
            return 0; \
        };

#endif // TELEMETRY_DEFINE_EVT

#endif
