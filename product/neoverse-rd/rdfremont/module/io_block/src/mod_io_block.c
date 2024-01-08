/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     PCIe Integration Control module.
 */

#include <mod_atu.h>
#include <mod_io_block.h>
#include <mod_system_info.h>
#include <mod_tower_nci.h>

#include <interface_io_block.h>

#include <fwk_assert.h>
#include <fwk_event.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_notification.h>
#include <fwk_status.h>

#define MOD_NAME "[IO_BLOCK] "

struct io_block_context {
    const struct mod_io_block_config *config;
    const struct mod_io_block_element_config **element_config;
    struct mod_tower_nci_memmap_api *nci_memmap_api;
    struct mod_atu_api *atu_api;
    struct mod_system_info_get_info_api *system_info_api;
    const struct mod_system_info *system_info;
};

static struct io_block_context ctx;

static int map_region_in_nci(
    uint64_t base,
    uint32_t target_id,
    uint32_t source_id,
    uint64_t address,
    uint64_t size)
{
    struct atu_region_map atu_map = {
        .region_owner_id = FWK_ID_MODULE(FWK_MODULE_IDX_IO_BLOCK),
        .attributes = ATU_ENCODE_ATTRIBUTES_ROOT_PAS,
        .log_addr_base = ctx.config->logical_region_base,
        .region_size = ctx.config->logical_region_size,
        .phy_addr_base = base
    };
    struct tower_nci_psam_region psam_regions = {
        .node_id = target_id,
        .base_address = address,
        .size = size,
    };
    struct tower_nci_asni_config ansi_map = {
        .id = source_id,
        .region = &psam_regions,
        .region_count = 1,
    };
    uint8_t region_idx;
    int status;

    status = ctx.atu_api->add_region(
        &atu_map, FWK_ID_ELEMENT(FWK_MODULE_IDX_ATU, 0), &region_idx);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = ctx.nci_memmap_api->map_region_in_psam(
        ctx.config->logical_region_base, &ansi_map);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = ctx.atu_api->remove_region(
        region_idx,
        FWK_ID_ELEMENT(FWK_MODULE_IDX_ATU, 0),
        atu_map.region_owner_id);
    return status;
}

static int map_region(struct interface_io_block_setup_mmap *mmap)
{
    size_t idx;
    int status;

    for (idx = 0; idx < mmap->region_count; idx++) {
        status = map_region_in_nci(
            mmap->block_address,
            mmap->carveout_info[idx].target_id,
            mmap->source_id,
            mmap->carveout_info[idx].start,
            mmap->carveout_info[idx].size);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }
    return FWK_SUCCESS;
}

static struct interface_io_block_memmap_api memmap_api = { .map_region =
                                                               map_region };

static int map_static_mappings(unsigned int element)
{
    const struct mod_io_block_element_config *element_config;
    struct mod_io_block_mem_map *mapping;
    uint32_t mapping_idx;
    uint32_t region_idx;
    int status;

    element_config = ctx.element_config[element];

    for (mapping_idx = 0; mapping_idx < element_config->mapping_count;
         mapping_idx++) {
        mapping = &element_config->mappings[mapping_idx];
        for (region_idx = 0; region_idx < mapping->count; region_idx++) {
            status = map_region_in_nci(
                element_config->base,
                mapping->dst_id,
                mapping->src_id,
                mapping->regions[region_idx].base,
                mapping->regions[region_idx].size);
            if (status != FWK_SUCCESS) {
                return status;
            }
        }
    }

    return FWK_SUCCESS;
}

static int mod_io_block_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *config)
{
    if (element_count == 0) {
        return FWK_SUCCESS;
    }

    ctx.element_config = fwk_mm_calloc(
        element_count, sizeof(struct mod_io_block_element_config));

    ctx.config = config;
    return FWK_SUCCESS;
}

static int mod_io_block_element_init(
    fwk_id_t element_id,
    unsigned int unused,
    const void *data)
{
    const struct mod_io_block_element_config *element_config;

    element_config = (struct mod_io_block_element_config *)data;
    if ((element_config == NULL) || (element_config->base == 0)) {
        fwk_unexpected();
        return FWK_E_DATA;
    }

    ctx.element_config[fwk_id_get_element_idx(element_id)] = element_config;

    return FWK_SUCCESS;
}

static int mod_io_block_bind(fwk_id_t id, unsigned int round)
{
    int status;

    status = fwk_module_bind(
            FWK_ID_MODULE(FWK_MODULE_IDX_SYSTEM_INFO),
            FWK_ID_API(FWK_MODULE_IDX_SYSTEM_INFO, MOD_SYSTEM_INFO_GET_API_IDX),
            &ctx.system_info_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        ctx.config->atu_id, ctx.config->atu_api_id, &ctx.atu_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return fwk_module_bind(
        ctx.config->nci_id, ctx.config->nci_api_id, &ctx.nci_memmap_api);
}

static int mod_io_block_start(fwk_id_t id)
{
    int status;

    /* Nothing to be done for module start call */
    if (fwk_id_get_type(id) == FWK_ID_TYPE_MODULE) {
        return FWK_SUCCESS;
    }

    status = ctx.system_info_api->get_system_info(&ctx.system_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    if (ctx.system_info->chip_id != 0) {
        return FWK_SUCCESS;
    }

    if (fwk_id_type_is_valid(ctx.config->plat_notification.source_id)) {
        /* Bind to the platform notification that is needed to start module
         * configuration. */
        return fwk_notification_subscribe(
            ctx.config->plat_notification.notification_id,
            ctx.config->plat_notification.source_id,
            id);
    } else {
        return map_static_mappings(fwk_id_get_element_idx(id));
    }

    return FWK_SUCCESS;
}

static int mod_io_block_process_bind_request(
    fwk_id_t requester_id,
    fwk_id_t id,
    fwk_id_t api_id,
    const void **api)
{
    int status;
    enum mod_io_block_api_idx api_idx;

    if (api == NULL) {
        return FWK_E_PARAM;
    }

    if (!fwk_module_is_valid_module_id(id)) {
        return FWK_E_PARAM;
    }

    status = FWK_SUCCESS;
    api_idx = (enum mod_io_block_api_idx)fwk_id_get_api_idx(api_id);
    switch (api_idx) {
    case MOD_IO_BLOCK_API_IDX_MAP_REGION:
        *api = &memmap_api;
        break;
    default:
        status = FWK_E_PARAM;
        break;
    };

    return status;
}

static int mod_io_block_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    unsigned int element;
    int status;

    fwk_assert(!fwk_id_is_type(event->target_id, FWK_ID_TYPE_MODULE));

    if (fwk_id_is_equal(
            event->id, ctx.config->plat_notification.notification_id)) {
        status = fwk_notification_unsubscribe(
            event->id, event->source_id, event->target_id);
        if (status != FWK_SUCCESS) {
            return status;
        }

        element = fwk_id_get_element_idx(event->target_id);
        status = map_static_mappings(element);
    }

    return FWK_SUCCESS;
}

const struct fwk_module module_io_block = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = mod_io_block_init,
    .api_count = MOD_IO_BLOCK_API_IDX_MAX,
    .element_init = mod_io_block_element_init,
    .bind = mod_io_block_bind,
    .start = mod_io_block_start,
    .process_bind_request = mod_io_block_process_bind_request,
    .process_notification = mod_io_block_process_notification,
};
