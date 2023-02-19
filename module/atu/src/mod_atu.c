/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      Address Translation Unit (ATU) device driver.
 */

#if defined(BUILD_HAS_ATU_PERMS)
#    include <internal/atu_utils.h>
#else
#    include <internal/atu_transport.h>

#    include <mod_timer.h>
#    include <mod_transport.h>
#endif
#include <internal/atu.h>

#include <mod_atu.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_status.h>
#include <fwk_string.h>

/* ATU module context */
struct mod_atu_ctx atu_ctx;

#if !defined(BUILD_HAS_ATU_PERMS)
/* Signal API for transport module */
extern const struct mod_transport_firmware_signal_api signal_api;

/* Buffer to store the recently received response message */
struct atu_msg_buffer recv_msg_buffer;

/* Buffer to store the payload to be sent */
void *payload_buffer;

/* Size of the payload buffer */
size_t payload_buffer_size;
#endif

/*
 * ATU API implementation
 */
int atu_set_region(
    struct atu_mapping *map,
    uint8_t *idx,
    uint8_t *roba_list,
    unsigned int roba_count)
{
    if ((roba_count != 0) && (roba_list == NULL)) {
        return FWK_E_PARAM;
    }

    if ((map == NULL) || (idx == NULL)) {
        return FWK_E_PARAM;
    }
#if defined(BUILD_HAS_ATU_PERMS)
    int status;
    uint8_t remap_idx, region_idx;
    int8_t tw_idx;

    /* Find a translation window for the requested region */
    status = atu_find_tw_for_mapping(map, &tw_idx);

    if (status != FWK_SUCCESS) {
        /* Valid address translation window was not found */
        return status;
    }

    /*
     * Check if the translation region overlaps(logical address) any existing
     * translation regions mapped within the translation window.
     */
    status = atu_validate_mapping(map, tw_idx, &remap_idx);

    if (status == FWK_SUCCESS) {
        /* Save the region index */
        region_idx = atu_ctx.total_map_count;

        /* Map the requested translation region */
        status = atu_map_region(map, atu_ctx.total_map_count, tw_idx);
    } else if (status == FWK_E_STATE) {
        /*
         * An existing translation region with overlapping logical address
         * exists within the translation window. So, the requested translation
         * region should be added after removing the existing translation
         * region.
         */
        struct atu_mapping *old_map = atu_ctx.tr_window[tw_idx].mapping;

        /* Read the region index of the translation region to be remapped */
        region_idx = old_map[remap_idx].region_idx;

        /* Save the region index */
        *idx = region_idx;

        /* Remap the existing translation region with the requested mapping */
        status = atu_remap_region(map, region_idx, tw_idx);
    } else {
        /* Return the error */
        return status;
    }

    /* Return error if the translation region map/remap is not successful */
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Save the region index of the mapped region */
    *idx = region_idx;

    /*
     * Iterate through the attributes array. Decode the attribute-value
     * pair and configure the output bus attributes for the region.
     */
    for (unsigned int i = 0; i < roba_count; i++) {
        enum mod_atu_roba roba;
        enum mod_atu_roba_value value;

        roba = (enum mod_atu_roba)ATU_DECODE_ROBA_ATTR(roba_list[i]);
        value = (enum mod_atu_roba_value)ATU_DECODE_ROBA_VALUE(roba_list[i]);

        FWK_LOG_INFO("[ATU] Modify attribute for region %u\n", region_idx);

        /* Clear the existing output bus attribute */
        status = atu_clear_roba(roba, region_idx);
        if (status != FWK_SUCCESS) {
            return status;
        }

        /* Configure the requested output bus attribute */
        status = atu_set_roba(roba, value, region_idx);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }
    return status;
#else
    /*
     * If the MSCP firmware does not have permissions to access to the ATU
     * registers, then send message to the security subsystem firmware with
     * the requested translation region info as the payload.
     */
    return atu_send_msg_set_region(map, idx, roba_list, roba_count);
#endif
}

int atu_remove_region(uint8_t region_idx)
{
#if defined(BUILD_HAS_ATU_PERMS)
    int status;
    int8_t tw_idx;

    /*
     * Find the index of the translation window in which the requested region
     * has been mapped.
     */
    status = atu_find_tw_of_region(region_idx, &tw_idx);

    if (status != FWK_SUCCESS) {
        /* Requested region was not enabled/mapped */
        return status;
    }

    /* Disable the translation region */
    return atu_disable_region(region_idx, tw_idx);
#else
    /*
     * If the MSCP firmware does not have access to the configure the ATU
     * registers, then send message to the security subsystem firmware with
     * the index of the translation region to be removed as the payload.
     */
    return atu_send_msg_remove_region(region_idx);
#endif
}

static const struct mod_atu_api atu_api = {
    .set_region = atu_set_region,
    .remove_region = atu_remove_region,
};

/*
 * Framework handlers
 */
static int atu_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *data)
{
    struct mod_atu_config *config = (struct mod_atu_config *)data;

    if (config == NULL) {
        return FWK_E_DATA;
    }

#if defined(BUILD_HAS_ATU_PERMS)
    /*
     * If the MSCP firmware has access to configure the ATU registers, then
     * allocate memory for the module context tables and store the config data
     * from ATU build configuration registers.
     */
    if ((config->atu_base == 0) || (config->num_addr_trans_window == 0)) {
        return FWK_E_PARAM;
    }

    /* Store the number of elements in the config data */
    atu_ctx.element_count = element_count;

    atu_ctx.region_ctx_table =
        fwk_mm_calloc(element_count, sizeof(atu_ctx.region_ctx_table[0]));

    atu_ctx.tr_window =
        fwk_mm_calloc(config->num_addr_trans_window, sizeof(struct atu_window));

    atu_ctx.atu = (struct atu_reg *)config->atu_base;

    /*
     * Read the ATU configuration using the ATUBC register.
     */
    atu_ctx.ntr = (1u << (atu_ctx.atu->ATUBC & ATU_BC_NTR_MASK));
    atu_ctx.page_size =
        ((atu_ctx.atu->ATUBC & ATU_BC_PS_MASK) >> ATU_BC_PS_OFFSET);
    atu_ctx.phy_addr_width =
        ((atu_ctx.atu->ATUBC & ATU_BC_PAW_MASK) >> ATU_BC_PAW_OFFSET);
#endif
    atu_ctx.config = config;

    return FWK_SUCCESS;
}

/*
 * Setup each translation region configured in the ATU config data.
 *
 * NOTE: This is applicable only if the MSCP firmware has access to the ATU
 * registers.
 */
#if defined(BUILD_HAS_ATU_PERMS)
static int atu_element_init(
    fwk_id_t region_id,
    unsigned int unused,
    const void *data)
{
    struct atu_region_ctx *region_ctx;
    struct atu_mapping map;
    uint8_t region_idx;
    uint32_t region_size;
    unsigned int roba_count;
    uint8_t *roba_list;

    region_ctx = &atu_ctx.region_ctx_table[fwk_id_get_element_idx(region_id)];

    if (data == NULL) {
        return FWK_E_DATA;
    }

    /* Store the config data of the requested translation region */
    region_ctx->config = (struct mod_atu_region_config *)data;

    region_size = region_ctx->config->size;

    /* Store the translation region details in atu mapping */
    map.l_start = region_ctx->config->log_addr;
    map.l_end = (map.l_start + region_size - 1);
    map.p_start = region_ctx->config->phy_addr;
    map.p_end = (map.p_start + region_size - 1);

    /* Get the attribute config data for the translation region */
    roba_list = region_ctx->config->attributes_list;
    roba_count = region_ctx->config->attributes_count;

    /* Configure the translation region */
    return atu_set_region(&map, &region_idx, roba_list, roba_count);
}
#else
/*
 * Bind to transport module and timer module. The transport API is used to
 * send/receive messages. The timer API is used when waiting for response
 * messages.
 *
 * NOTE: This is applicable only when the MSCP firmware does not have access
 * to the ATU registers. In this case, the atu driver will relay the requests
 * to the security subsystem firmware.
 */
static int atu_bind(fwk_id_t id, unsigned int round)
{
    int status;
    fwk_id_t timer_api_id, transport_api_id;

    if (round == 0 && fwk_id_is_type(id, FWK_ID_TYPE_MODULE)) {
        timer_api_id =
            FWK_ID_API(FWK_MODULE_IDX_TIMER, MOD_TIMER_API_IDX_TIMER);

        transport_api_id = FWK_ID_API(
            FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE);

        /* Bind to transport module firmware api */
        status = fwk_module_bind(
            atu_ctx.config->transport_id,
            transport_api_id,
            &atu_ctx.transport_api);
        if (status != FWK_SUCCESS) {
            return status;
        }

        if ((atu_ctx.transport_api->get_secure == NULL) ||
            (atu_ctx.transport_api->get_max_payload_size == NULL) ||
            (atu_ctx.transport_api->get_message_header == NULL) ||
            (atu_ctx.transport_api->get_payload == NULL) ||
            (atu_ctx.transport_api->write_payload == NULL)) {
            return FWK_E_DATA;
        }

        /* Bind to timer API */
        status = fwk_module_bind(
            atu_ctx.config->timer_id, timer_api_id, &atu_ctx.timer_api);
        if (status != FWK_SUCCESS) {
            return status;
        }

        if (atu_ctx.timer_api->wait == NULL) {
            return FWK_E_DATA;
        }
    }

    return FWK_SUCCESS;
}
#endif

static int atu_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    enum mod_atu_api_idx api_id_type;

    /* Only allow binding to module */
    if (!fwk_id_is_type(target_id, FWK_ID_TYPE_MODULE)) {
        return FWK_E_PARAM;
    }

    api_id_type = (enum mod_atu_api_idx)fwk_id_get_api_idx(api_id);

    switch (api_id_type) {
    case MOD_ATU_API_IDX_ATU:
        *api = &atu_api;
        break;

#if !defined(BUILD_HAS_ATU_PERMS)
    /*
     * Process bind request from transport module to return signal API.
     *
     * NOTE: This is applicable only when the MSCP firmware does not have access
     * to the ATU registers. In this case, the atu driver would receive
     * responses from the security subsystem firmware via the transport module.
     */
    case MOD_ATU_API_IDX_TRANSPORT_SIGNAL:
        if (!fwk_id_is_equal(source_id, atu_ctx.config->transport_id)) {
            return FWK_E_ACCESS;
        }

        *api = &signal_api;
        break;
#endif
    default:
        return FWK_E_PARAM;
    }

    return FWK_SUCCESS;
}

static int atu_start(fwk_id_t id)
{
    if (!fwk_id_is_type(id, FWK_ID_TYPE_MODULE)) {
        return FWK_SUCCESS;
    }
#if !defined(BUILD_HAS_ATU_PERMS)
    size_t size;
    fwk_id_t ch_id = atu_ctx.config->transport_id;

    /* Get mailbox size from transport module */
    atu_ctx.transport_api->get_max_payload_size(ch_id, &size);

    /*
     * Allocate memory for the buffer area used for storing the response
     * messages.
     */
    recv_msg_buffer.payload = fwk_mm_calloc(1, size);

    /*
     * The payload_buffer consists of the translation region info, attributes
     * count and the attributes list.
     *
     * The payload_buffer layout is as follows:
     * |-------------------------------------------------|
     * | map |x| attributes_count |x| list of attributes |
     * |-------------------------------------------------|
     */
    payload_buffer_size =
        (sizeof(struct atu_mapping) + (MOD_ATU_ROBA_COUNT * sizeof(uint8_t)) +
         sizeof(unsigned int) + ATU_PAYLOAD_BUFFER_RESERVED_BYTES);

    /* Allocate memory for payload buffer */
    payload_buffer = fwk_mm_alloc(1, payload_buffer_size);
#endif
    return FWK_SUCCESS;
}

/* ATU module definition */
const struct fwk_module module_atu = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .api_count = MOD_ATU_API_IDX_COUNT,
    .init = atu_init,
#if defined(BUILD_HAS_ATU_PERMS)
    .element_init = atu_element_init,
#else
    .bind = atu_bind,
#endif
    .process_bind_request = atu_process_bind_request,
    .start = atu_start,
};
