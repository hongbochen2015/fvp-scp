/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#include <fwk_assert.h>
#include <fwk_attributes.h>
#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_status.h>
#include <fwk_string.h>
#include <fwk_time.h>

#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TELEMETRY_DEFINE_EVT
#include <fwk_telemetry_evt.h>

/* Maybe there is a way to get it from fwk_telemetry_evt.h ... without
 * including the whole header */

#define EMPTY_MIN_SIZE (16)
/* NOT_ALLOC mostly used for debugging purposes
 * When printing the values in TDR a value of 255 means the 32 bit space
 * was not used.
 * Internally, an event is disabled if its offset is NOT_ALLOC, so it can be
 * changed to a more reasonable value like 0xFFFFFFFF or something
 */
#define NOT_ALLOC 255
#define MAX_SIZE  256

struct fwk_telemetry_ctx {
    /* Number of shared memory regions */
    unsigned int region_count;

    /* Number of event ids */
    unsigned int event_count;

    /* Holds a map[event_id] = byte_offset + metadata for all events */
    struct event_info *event_map;

    /* Number of agents */
    unsigned int agent_count;

    /* We need per agent info, which will hold SHMTI, enabled events, offsets,
     * fastchannels etc */
    struct agent_info *agent_info;

    /* Number of sensor event ids */
    unsigned int sensor_count;

    /* Telemetry Enable Flag */
    // Is it global or is it per agent??
    bool telemetry_enable;
};

struct block_line {
    uint32_t metadata;
    uint32_t id;
    uint32_t block_ts_low;
    uint32_t block_ts_high;
};

struct data_line {
    uint32_t metadata;
    uint32_t id;
    uint32_t data_low;
    uint32_t data_high;
};

struct ts_line {
    uint32_t metadata;
    uint32_t id;
    uint32_t data_low;
    uint32_t data_high;
    uint32_t ts_low;
    uint32_t ts_high;
};

static struct fwk_telemetry_ctx fwk_telemetry_ctx;

static void write_32(void *addr, uint32_t value)
{
    fwk_str_memcpy((void *)(uintptr_t)addr, &value, sizeof(value));
}
static void write_64(void *addr, uint64_t value)
{
    fwk_str_memcpy((void *)(uintptr_t)addr, &value, sizeof(value));
}

static void update_data(struct agent_info *ainfo, uint32_t event_id)
{
    /* Do we need any locks? */
    struct event_info *evt = &(fwk_telemetry_ctx.event_map[event_id]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    struct fwk_tele_info *info = &(ainfo->shmti_info[cfg->shmti_idx]);
    struct fwk_tele_region *shmem = info->shmem;
    unsigned int data_idx = cfg->offset / sizeof(uint32_t);
    uint64_t value = evt->value;
    uint64_t ts = evt->timestamp;

    write_64(&(shmem->data[data_idx + 2]), value); // 32 or 64 bit value
    if (cfg->enabled == 2) // Timestamps enabled
        write_64(&shmem->data[data_idx + 4], ts);
}

static void update_fch_data(struct agent_info *ainfo, unsigned int fch_index)
{
    /* Do we need any locks? */
    uint32_t event_id = ainfo->fch_info[fch_index].event_id;
    struct event_info *evt = &(fwk_telemetry_ctx.event_map[event_id]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    uintptr_t addr = ainfo->fch_info[fch_index].address;
    uint64_t value = evt->value;
    uint64_t ts = evt->timestamp;

    if (evt->attr->size == 4)
        write_32((void *)(uintptr_t)addr, value);
    else if (evt->attr->size == 8)
        write_64((void *)(uintptr_t)addr, value);

    if (cfg->enabled == 2)
        write_64((void *)(uintptr_t)addr + evt->attr->size, ts);
}

static void enable_data(struct agent_info *ainfo, uint32_t event_id)
{
    /* Do we need any locks? */
    struct event_info *evt = &(fwk_telemetry_ctx.event_map[event_id]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    struct fwk_tele_info *info = &(ainfo->shmti_info[cfg->shmti_idx]);
    struct fwk_tele_region *shmem = info->shmem;
    /* Offset is in bytes, index for ->data is in u32 */
    unsigned int data_idx = cfg->offset / sizeof(uint32_t);
    // We hope that we have a previous value in here from
    // fwk_telemetry_update in order for PMUs to work
    uint64_t value = evt->value;
    uint64_t ts = evt->timestamp;
    // Header should contain how many QWORDS (64 bit) there are in payload,
    // excluding epilogue Subject to change; should be exact multiple ...
    uint64_t header = info->max_bytes / sizeof(uint64_t);
    unsigned int i = 0;

    // Handle fastchannel first
    if (evt->attr->fch_support) {
        // Naive search for fch_info
        for (i = 0; i < ainfo->fch_count; i++)
            if (ainfo->fch_info[i].event_id == event_id)
                break;

        if (evt->attr->size == 4)
            write_32((void *)(uintptr_t)ainfo->fch_info[i].address, value);
        else if (evt->attr->size == 8)
            write_64((void *)(uintptr_t)ainfo->fch_info[i].address, value);

        if (cfg->enabled == 2)
            write_64(
                (void *)(uintptr_t)ainfo->fch_info[i].address + evt->attr->size,
                ts);

        return;
    }

    // If we want PMU to work with the region updating every X sec, we need to
    // write the initial value of the event ASAP, otherwise the kernel will
    // read an uninitialised value ...
    // There will probably be the need for stricter locking/time checking here,
    // as we do not want to write the memory region while the flush_data is
    // already happening -- maybe some fancy locking on match?
    // How do we separate the data_flush and enable_event calls? or how do we
    // prioritise them
    info->match++;
    write_64(&shmem->match, info->match);
    // Epilogue match is at end of shmti
    write_64(&(shmem->data[info->max_size]), info->match); // data[] is uint32_t
    write_64(&shmem->header, header);

    if (cfg->enabled == 2)
        write_32(&(shmem->data[data_idx]), 0x6); // 011 Line Timestamp for now
    else if (cfg->enabled == 1)
        write_32(&(shmem->data[data_idx]), 0x0); // No Line Timestamp
    write_32(&(shmem->data[data_idx + 1]), event_id); // Event ID
    write_64(&(shmem->data[data_idx + 2]), value); // 32 or 64 bit value
    if (cfg->enabled == 2)
        write_64(&(shmem->data[data_idx + 4]), ts);

    info->match++;
    write_64(&shmem->match, info->match);
    write_64(&(info->shmem->data[info->max_size]), info->match);
}

static void disable_data(struct agent_info *ainfo, uint32_t event_id)
{
    /* Do we need any locks? */
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    struct fwk_tele_info *info = &(ainfo->shmti_info[cfg->shmti_idx]);
    struct fwk_tele_region *shmem = info->shmem;
    /* Offset is in bytes, index for ->data is in u32 */
    unsigned int data_idx = cfg->offset / sizeof(uint32_t);

    /* Do we care about match? Assume we don't disable when we are
     * inside callback... otherwise we might need locks? */
    info->match++;
    write_64(&shmem->match, info->match);
    write_64(&(shmem->data[info->max_size]), info->match);

    /* Disabling is just a matter of marking line invalid */
    write_32(&(shmem->data[data_idx]), 0x1); // Line Invalid

    info->match++;
    write_64(&shmem->match, info->match);
    write_64(&(shmem->data[info->max_size]), info->match);
}

int fwk_telemetry_init(
    unsigned int *event_count,
    unsigned int sensor_count,
    unsigned int agent_count)
{
    uintptr_t start, end;
    struct tele_attr *attr;
    unsigned int i = 0;
    struct event_info *ptr;

    fwk_telemetry_ctx.event_map =
        fwk_mm_calloc(MAX_EVENT_ID, sizeof(struct event_info));
    /* Initialise event_map and link with event attributes*/
    start = (uintptr_t)__tele_section_attr_start__;
    end = (uintptr_t)__tele_section_attr_end__;

    /* Unsure if we can infer without traveling through section how many id's
     * there are */
    while (start < end) {
        attr = (struct tele_attr *)start;

        /* Save pointer to attributes data */
        fwk_telemetry_ctx.event_map[attr->id].attr = attr;
        fwk_telemetry_ctx.event_map[attr->id].offset = NOT_ALLOC;
        start += sizeof(struct tele_attr);
        i++;
    }

    // Keep event_count as total count of sensors;
    // When dealing with non sensors, start from event_count - sensor_count
    fwk_telemetry_ctx.sensor_count = sensor_count;
    fwk_telemetry_ctx.event_count = *event_count = i + sensor_count;

    /* Can do realloc to save a bit of memory */
    ptr = fwk_mm_realloc(
        fwk_telemetry_ctx.event_map,
        fwk_telemetry_ctx.event_count,
        sizeof(struct event_info));
    if (!ptr) {
        return FWK_E_NOMEM;
    } else
        fwk_telemetry_ctx.event_map = ptr;

    fwk_telemetry_ctx.agent_count = agent_count;
    fwk_telemetry_ctx.agent_info =
        fwk_mm_calloc(fwk_telemetry_ctx.agent_count, sizeof(struct agent_info));

    return FWK_SUCCESS;
}

int fwk_telemetry_sensor_attr_init(
    uint32_t event_id,
    const struct tele_attr *attr)
{
    unsigned int start_id =
        fwk_telemetry_ctx.event_count - fwk_telemetry_ctx.sensor_count;

    // We don't even need event_id as argument, we could get it from attr
    fwk_telemetry_ctx.event_map[start_id + event_id].attr = attr;
    fwk_telemetry_ctx.event_map[start_id + event_id].offset = NOT_ALLOC;

    return FWK_SUCCESS;
}

int fwk_telemetry_agent_init(
    uint32_t agent_idx,
    uint32_t shmti_count,
    void *shmtis,
    uint32_t fch_count,
    void *fch_info)
{
    unsigned int i = 0, j = 0;
    struct agent_info *ainfo = &fwk_telemetry_ctx.agent_info[agent_idx];

    struct fwk_shmti_data *shmti = shmtis;
    struct fwk_tele_info *info;

    ainfo->de_config = fwk_mm_calloc(
        (size_t)fwk_telemetry_ctx.event_count, sizeof(struct de_config));

    ainfo->shmti_count = shmti_count;
    if (!ainfo->shmti_count)
        return FWK_SUCCESS;

    ainfo->shmti_info =
        fwk_mm_calloc((size_t)shmti_count, sizeof(struct fwk_tele_info));

    /* Initialise per-shmti data for this agent */
    for (i = 0; i < shmti_count; i++) {
        info = &(ainfo->shmti_info[i]);
        info->shmem =
            (struct fwk_tele_region *)(uintptr_t)(shmti[i].base_address);
        info->length = shmti[i].length;
        info->index_map = fwk_mm_calloc(
            shmti[i].length / sizeof(uint32_t),
            sizeof(uint32_t)); // granularity of u32

        /* Subtract match (start and end) + header */
        /* max_size is how many u32 we have available */
        info->max_size = shmti[i].length / sizeof(uint32_t) - 6;

        info->empty_map =
            fwk_mm_calloc(EMPTY_MIN_SIZE, sizeof(struct empty_spot));
        /* Initialise shared memory and index maps */
        /* Do it line by line, assume simple data lines in the beginning */
        /* If the last line is smaller than 4 bytes... handle it later TODO */
        for (j = 0; j < info->max_size / 4; j++) {
            info->index_map[j] = NOT_ALLOC;
            //      write_32(&(info->shmem->data[4 * j]), 0x1); // Invalid Line
        }

        /* Match at beginning and at end of TDCR */
        //        write_64(&(info->shmem->match), 0);
        //	write_64(&(info->shmem->data[info->max_size]), 0);
    }

    ainfo->fch_count = fch_count;
    ainfo->fch_info = (struct fwk_tele_fch_info *)fch_info;

    return FWK_SUCCESS;
}

// Will use this in event_enable too
void disable_data_and_update_info(
    struct agent_info *ainfo,
    uint32_t event_id,
    size_t size)
{
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    struct fwk_tele_info *info = &(ainfo->shmti_info[cfg->shmti_idx]);

    disable_data(ainfo, event_id);
    info->entries--;

    // If entries becomes 0 -- empty TDR -- it means we can reset the
    // empty_map and allow the program to place new events from the start of
    // the TDR.
    // Easiest way to reset is just to set info->empty_size to 0, don't bother
    // with updating the values of the struct empty_spot values since they won't
    // be used anyway (and will be overwritten when new disables come in)

    if (!info->entries) {
        info->empty_size = 0;
        info->max_bytes = 0;
        // evt->offset = NOT_ALLOC;
    }

    /* Remove the element at the end of the memory region */
    if (info->max_bytes == (cfg->offset + size))
        info->max_bytes -= size;
    /* Otherwise, add opened spot into empty_map -- atm only append*/
    else {
        info->empty_map[info->empty_size].offset = cfg->offset;
        info->empty_map[info->empty_size++].size = size;
    }
}

/* Return the empty_map index to be used for the next enable_event */
static int find_empty_spot(struct fwk_tele_info *info, unsigned int size)
{
    unsigned int i;

    /* First check whether empty_map is empty */
    if (!info->empty_size) {
        /* Check whether we exceed region size */
        if ((info->max_bytes + size) <= info->max_size * sizeof(uint32_t))
            return info->max_bytes;
        else
            return -1; // go to next region
    }

    /* If we are here, we need to handle the empty_map array */
    /* A few alternatives:
     * 1. Simplest one, go through array until you find first suitable
     * empty spot. Go from the end, so that removing the element leads to a
     * smaller memset (on average).
     * 2. Sort the array based on starting offset -> always use the elements
     * that are closest to the beginning of the shared memory region.
     * Requires sorting and moving elements.
     * 3 (?) Maybe combine empty spots to create higher size spots ->
     * will require the shmem to be reordered.
     * Go with 1 first, and then see later ... */
    for (i = info->empty_size - 1; i > 0; i--) {
        if (info->empty_map[i].size == size) {
            /* Remove element from array -- not very efficient ... */
            uint32_t offset = info->empty_map[i].offset;
            fwk_str_memcpy(
                (void *)(uintptr_t)(&(info->empty_map[i])),
                &(info->empty_map[i + 1]),
                sizeof(struct empty_spot) * (info->empty_size - i - 1));
            info->empty_size--;
            return offset;
        }
    }
    /* If we reach here, i = 0 and we need to check it too */
    if (info->empty_map[i].size == size) {
        uint32_t offset = info->empty_map[i].offset;
        fwk_str_memcpy(
            (void *)(uintptr_t)(&(info->empty_map[i])),
            &(info->empty_map[i + 1]),
            sizeof(struct empty_spot) * (info->empty_size - i - 1));
        info->empty_size--;
        return offset;
    }
    /* If we are still here, no empty spot matches, so place at the end
     * of the memory region */
    if ((info->max_bytes + size) <= info->max_size * sizeof(uint32_t))
        return info->max_bytes;
    else
        return -1; // go to next region
}

int fwk_telemetry_enable_event(
    uint32_t agent_idx,
    uint32_t event_id,
    bool ts,
    uint32_t *offset,
    uint32_t *region)
{
    struct event_info *evt = &(fwk_telemetry_ctx.event_map[event_id]);
    struct agent_info *ainfo = &(fwk_telemetry_ctx.agent_info[agent_idx]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    struct fwk_tele_info *info;
    int status = 0xFFFFFFFF; // default error?
    unsigned int i = 0, size;
    int j = 0;
    bool remove_prev = false;

    // Handle fastchannels
    if (evt->attr->fch_support) {
        if (!ts)
            cfg->enabled = 1;
        else {
            if (evt->attr->timestamp) // Allows timestamps
                cfg->enabled = 2;
            else
                return 0xFFFFFFFF; // Illegal
        }

        enable_data(ainfo, event_id);
        *offset = 0xFFFFFFFF;
        *region = 0xFFFFFFFF;

        return 0; // Success
    }

    // No SHMTI, we just mark event as enabled
    if (!ainfo->shmti_count) {
        if (!ts)
            cfg->enabled = 1;
        else {
            if (evt->attr->timestamp) // Allows timestamps
                cfg->enabled = 2;
            else
                return 0xFFFFFFFF; // Illegal
        }

        return 0; // Success
    }

    // We have SHMTI here, so we need to check allocation and enabled state
    if (ts && !evt->attr->timestamp) // Illegal combination, bail early
        return 0xFFFFFFFF;

    if (cfg->enabled == 1) { // Already Enabled without timestamps
        if (!ts) {
            *offset = cfg->offset;
            *region = cfg->shmti_idx;
            return FWK_SUCCESS;
        } else {
            // Need to enable timestamps
            // Remove previous entry and add new
            size = 4 * sizeof(uint32_t);
            remove_prev = true;
        }

    } else if (cfg->enabled == 2) {
        if (ts) {
            *offset = cfg->offset;
            *region = cfg->shmti_idx;
            return FWK_SUCCESS;
        } else {
            // Need to disable timestamps
            // Remove previous entry and add new
            size = 6 * sizeof(uint32_t);
            remove_prev = true;
        }
    }
    if (remove_prev)
        disable_data_and_update_info(ainfo, event_id, size);

    // 4 u32 for a simple line
    size = 2 * sizeof(uint64_t);
    /* Check whether we use a timestamp */
    if (ts) /* Timestamp + Data */
        size += sizeof(uint64_t);

    /* Need to iterate through our regions ... first one which has
     * an empty spot will get the event? */

    for (i = 0; i < ainfo->shmti_count; i++) {
        info = &(ainfo->shmti_info[i]);
        /* Theoretically, we need to include the required size in the search.
         * This means we need to know the size of the event id and if it has
         * a timestamp ... Where is the best place to get the info from?
         * Either as an argument passed from SCMI module or somewhere internal
         * like fwk_telemetry_evt.h */

        j = find_empty_spot(info, size);
        FWK_LOG_CRIT("find_empty_spot returned offset %u\n", j);
        /* If j = -1 -> error, move on to next region, otherwise
         * j indicates the uint32_t offset where the data should be placed */
        if (j == -1)
            continue;
        if (j ==
            (int)(info->max_bytes)) /* Full array, we will insert at the end */
            info->max_bytes += size;
        /* Otherwise, we inserted into a previously opened spot */
        cfg->offset = j;
        cfg->shmti_idx = i;
        FWK_LOG_CRIT(
            "place event %lu at offset %u region %u\n", event_id, j, i);
        *offset = j;
        *region = i;
        if (ts)
            cfg->enabled = 2;
        else
            cfg->enabled = 1;
        status = FWK_SUCCESS;

        enable_data(ainfo, event_id);
        info->entries++;
        break;
    }

    return status;
}

int fwk_telemetry_disable_event(uint32_t agent_idx, uint32_t event_id)
{
    struct event_info *evt = &(fwk_telemetry_ctx.event_map[event_id]);
    struct agent_info *ainfo = &(fwk_telemetry_ctx.agent_info[agent_idx]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);
    int status = 0;
    unsigned int size = 0;

    /* Event was not previously enabled */
    if (!cfg->enabled) {
        status |= 1;
        return status;
    }

    // Handle fastchannels -- don't need to do anything
    if (evt->attr->fch_support) {
        cfg->enabled = 0;
        return status;
    }

    size = 2 * sizeof(uint64_t); // assume 1 line, so 2 x 64 bit;
                                 // need to tackle higher values + block
    /* Check whether we use a timestamp */
    if (cfg->enabled == 2) /* Timestamp + Data */
        size += sizeof(uint64_t);

    /* If we are here, it means we need to disable the element.
     * First, update the memory with NOT_ALLOC. Then update entries and, if
     * required, max_index. Can also try to realloc.
     * Take care with mismatch between max_index and actual size.
     */

    disable_data_and_update_info(ainfo, event_id, size);
    cfg->enabled = 0;
    status |= 2;

    return status;
}

int fwk_telemetry_get_info(
    uint32_t agent_idx,
    uint32_t event_id,
    const struct tele_attr **info,
    uint32_t *timestamp)
{
    struct agent_info *ainfo = &(fwk_telemetry_ctx.agent_info[agent_idx]);
    struct de_config *cfg = &(ainfo->de_config[event_id]);

    /* No need to parse memory, we already have stored attr in event_map. And
     * we also have the sensor events there!
     */

    *info = fwk_telemetry_ctx.event_map[event_id].attr;

    // Also pass info as to whether timestamps were enabled for this event
    *timestamp = cfg->enabled;

    return FWK_SUCCESS;
}
int fwk_telemetry_tdcr_copy(
    uint32_t agent_idx,
    uint32_t *num_dwords,
    uint32_t *array)
{
    unsigned int i = 0;
    unsigned int index = 0;
    struct agent_info *ainfo = &fwk_telemetry_ctx.agent_info[agent_idx];

    if (ainfo->shmti_count /* || fastchannels */) {
        *num_dwords = 0;
        return FWK_SUCCESS;
    }

    // Iterate through all the events enabled for agent
    // Manually create the payload line by line
    // Potential for a cached payload in the future?

    for (i = 0; i < fwk_telemetry_ctx.event_count; i++) {
        struct de_config *cfg = &(ainfo->de_config[i]);
        struct event_info *evt = &(fwk_telemetry_ctx.event_map[i]);

        if (cfg->enabled == 0)
            continue;
        write_32(&(array[index + 1]), i); // Event ID
        // Note, in prototype we have id starting sequentially from 0
        // We probably need to have a map for IDs for the real thing
        write_64(&(array[index + 2]), evt->value); // 32 or 64 bit value
        if (cfg->enabled == 2) {
            write_32(&(array[index]), 0x6); // 011 Line Timestamp for now
            write_64(&(array[index + 4]), evt->timestamp);
            index += 6;
        } else if (cfg->enabled == 1) {
            write_32(&(array[index]), 0x0); // No Line Timestamp
            index += 4;
        }
    }

    *num_dwords = index;

    return FWK_SUCCESS; // Could return *size instead
}

int fwk_telemetry_update(uint32_t event_id, uint64_t timestamp, uint64_t value)
{
    //  We can store the value to be written for event_id, and then we update
    //  the regions during data_flush which is called via alarm callback?
    //  Could maybe use a hash map or something more efficient than just
    //  storing value for all unallocated events in event_map... in C?
    //
    //  Potentially (it makes more sense I think) we can also get the timestamp
    //  directly from the fwk_telemetry_update, so it is more "accurate"
    //  compared to getting fwk_current_time when writing to the region
    //
    //  May be a bit iffy if values is uint128_t or higher... how do we store?

    // Probably need to check Telemetry Enable with enable/disable/update_data()
    fwk_telemetry_ctx.event_map[event_id].value = value;
    fwk_telemetry_ctx.event_map[event_id].timestamp = timestamp;

    return 0;
}

void fwk_telemetry_data_flush(uint32_t agent_idx)
{
    struct agent_info *ainfo = &fwk_telemetry_ctx.agent_info[agent_idx];
    struct fwk_tele_info *info;
    struct fwk_tele_region *shmem;
    unsigned int i = 0;
    unsigned int shmti_idx = 0, shmti_bitfield = 0;
    /* uint32_t *wordz; */

    // Handle fastchannels
    for (i = 0; i < ainfo->fch_count; i++)
        if (ainfo->de_config[ainfo->fch_info[i].event_id].enabled != 0)
            update_fch_data(ainfo, i);

    if (!ainfo->shmti_count) // No SHMTI, nowhere to write
        return;

    for (i = 0; i < fwk_telemetry_ctx.event_count; i++) {
        struct de_config *cfg = &(ainfo->de_config[i]);
        bool fch_support = fwk_telemetry_ctx.event_map[i].attr->fch_support;
        shmti_idx = ainfo->de_config[i].shmti_idx;
        // Check for enabled event, maybe check for new value? so we don't
        // overwrite the same value all the time? -- unsure
        //
        // In order to handle match value of each region_id, hold the regions we
        // modify inside a region_bitfield variable -> bit X means region id X
        // needs updated match --> max 32 regions, can change definition of
        // variable if needed?
        //
        // We could *potentially* check for a new event value, otherwise we
        // increase match for no reason -- we do that by setting value to
        // 0xFFFFFFF...FFF ->u64 MAX (or any invalid value) after we do
        // update_data; if there is a new fwk_telemetry_update in the meantime,
        // we will update the value; otherwise, skip writing to the region --
        // minimises writes

        // Skip over fastchannels since we handled them
        if ((cfg->enabled != 0) && !fch_support) { // Enabled
            if (!(shmti_bitfield & (1 << shmti_idx))) { // Update Match
                shmti_bitfield |= 1 << shmti_idx; // Set bit field
                info = &(ainfo->shmti_info[shmti_idx]);
                shmem = info->shmem;
                // place epilogue at end of shmti, at max_size
                write_64(&shmem->match, ++info->match);
                write_64(&(shmem->data[info->max_size]), info->match);
            }
            update_data(ainfo, i);
        }
    }
    // At this point we updated theoretically all the data, need to update the
    // match to be even again
    while (shmti_bitfield != 0) {
        shmti_idx = __builtin_ctz(shmti_bitfield);

        info = &(ainfo->shmti_info[shmti_idx]);
        shmem = info->shmem;

        write_64(&shmem->match, ++info->match);
        write_64(&(shmem->data[info->max_size]), info->match);

        shmti_bitfield &= ~(1 << shmti_idx); // Clear bit field
    }
}
