/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for the ATU driver module
 */

#include <internal/atu.h>
#include <internal/atu_utils.h>

#include <mod_atu.h>

#include <fwk_log.h>
#include <fwk_status.h>

#include <inttypes.h>

/* Output bus attribute names - used for printing debug info */
const char *atu_roba_name[MOD_ATU_ROBA_COUNT] = {
    [0] = "NSE",    [1] = "CACHE3", [2] = "CACHE2", [3] = "CACHE1",
    [4] = "CACHE0", [5] = "PROT2",  [6] = "PROT1",  [7] = "PROT0",
};

/* Output bus attribute value names - used for printing debug info */
const char *atu_roba_value_name[MOD_ATU_ROBA_VALUE_COUNT] = {
    [0] = "PASSTHROUGH",
    [1] = "RESERVED",
    [2] = "0",
    [3] = "1",
};

/* ATU module context */
extern struct mod_atu_ctx atu_ctx;

int atu_find_tw_for_mapping(struct atu_mapping *map, int8_t *tw_idx)
{
    const struct atu_tw_config *tw_config;

    /*
     * Iterate through config data to find the translation window in which
     * the requested translation region can be mapped.
     */
    for (uint8_t idx = 0; idx < atu_ctx.config->num_addr_trans_window; idx++) {
        tw_config = &(atu_ctx.config->tw_config[idx]);

        if ((map->l_start >= tw_config->base) &&
            (map->l_end <= (tw_config->base + tw_config->size - 1))) {
            /* The requested mapping fits within this translation window */
            *tw_idx = idx;
            return FWK_SUCCESS;
        }
    }

    /* Valid translation window was not found */
    return FWK_E_RANGE;
}

int atu_find_tw_of_region(uint8_t region_idx, int8_t *tw_idx)
{
    const struct atu_window *t_w;

    /*
     * Iterate through each active mapping within the the translation windows
     * to find the index of the translation window in which the requested
     * translation region has been mapped.
     */
    for (uint8_t i = 0; i < atu_ctx.config->num_addr_trans_window; i++) {
        t_w = &(atu_ctx.tr_window[i]);

        /* Iterate through all enabled mappings in the current window */
        for (int8_t j = 0; j < t_w->map_idx; j++) {
            if (t_w->mapping[j].region_idx == region_idx) {
                /* Requested region is present in this translation window */
                *tw_idx = i;
                return FWK_SUCCESS;
            }
        }
    }

    /* The translation region was not found */
    return FWK_E_RANGE;
}

int atu_enable_region(uint8_t region_idx, uint8_t window_idx)
{
    /* Check if the translation region is available */
    if (region_idx >= atu_ctx.ntr) {
        return FWK_E_SUPPORT;
    }

    /* Enable the translation region */
    atu_ctx.atu->ATUC |= (1u << region_idx);

    /* Update the total number of active mappings in the context */
    atu_ctx.total_map_count++;
    atu_ctx.tr_window[window_idx].map_idx += 1;

    return FWK_SUCCESS;
}

int atu_disable_region(uint8_t region_idx, uint8_t window_idx)
{
    /* Check if the translation region is available */
    if (region_idx >= atu_ctx.ntr) {
        return FWK_E_SUPPORT;
    }

    /* Disable the translation region */
    atu_ctx.atu->ATUC &= ~(1u << region_idx);

    /* Update the total number of active mappings in the context */
    atu_ctx.total_map_count--;
    atu_ctx.tr_window[window_idx].map_idx -= 1;

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
    /* Print all the active translation regions */
    atu_debug_info();
#endif
    return FWK_SUCCESS;
}

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
void atu_print_mappings(struct atu_window *t_w)
{
    /*
     * Iterate through all the active mappings in the given translation
     * window and print the logical and physical addresses.
     */
    for (uint8_t idx = 0; idx < t_w->map_idx; idx++) {
        struct atu_mapping map = t_w->mapping[idx];
        FWK_LOG_INFO("[ATU] REGION : %u\n", map.region_idx);
        FWK_LOG_INFO(
            "[ATU] [0x%" PRIX32 " - 0x%" PRIX32 "]-->[0x%" PRIX64
            " - 0x%" PRIX64 "]\n",
            map.l_start,
            map.l_end,
            map.p_start,
            map.p_end);
    }
}

void atu_debug_info(void)
{
    /*
     * Print all the active mappings in all the available address translation
     * windows.
     */
    FWK_LOG_INFO("-------------------[ATU]------------------\n");
    for (uint8_t idx = 0; idx < atu_ctx.config->num_addr_trans_window; idx++) {
        struct atu_window t_w = atu_ctx.tr_window[idx];
        FWK_LOG_INFO("          [TRANSLATION WINDOW %u]       \n", idx);
        atu_print_mappings(&t_w);
        FWK_LOG_INFO("\n");
    }
    FWK_LOG_INFO("------------------------------------------\n");
}
#endif

int atu_check_addr_overlap(
    uint64_t start_addr,
    uint64_t end_addr,
    uint64_t map_start,
    uint64_t map_end)
{
    /* Check if the start address falls within the acive mapping */
    if ((start_addr >= map_start) && (start_addr <= map_end)) {
        /*
         * Check if an existing translation region completely
         * overlaps the requested region. In this case, the
         * existing translation region should be remapped.
         */
        if (end_addr <= map_end) {
            return FWK_E_STATE;
        } else {
            /*
             * Partial overlap i.e. the requested translation region's
             * end address does not fall within the existing translation
             * region.
             */
            return FWK_E_SUPPORT;
        }
    }
    /*
     * The requested tranlation region does not overlap the existing
     * translation region.
     */
    return FWK_SUCCESS;
}

int atu_check_log_addr_overlap(
    struct atu_mapping *map,
    struct atu_mapping *active_map)
{
    return atu_check_addr_overlap(
        map->l_start, map->l_end, active_map->l_start, active_map->l_end);
}

int atu_check_phy_addr_overlap(
    struct atu_mapping *map,
    struct atu_mapping *active_map)
{
    return atu_check_addr_overlap(
        map->p_start, map->p_end, active_map->p_start, active_map->p_end);
}

int atu_validate_mapping(
    struct atu_mapping *map,
    uint8_t tw_idx,
    uint8_t *remap_idx)
{
    struct atu_mapping active_map;
    int status = FWK_SUCCESS;
    struct atu_window *t_w = &(atu_ctx.tr_window[tw_idx]);
    uint32_t log_map_size, phy_map_size;

    if (remap_idx == NULL) {
        return FWK_E_PARAM;
    }

    log_map_size = (map->l_end - map->l_start + 1);
    phy_map_size = (map->p_end - map->p_start + 1);

    /* Check if the logical and physical mapping size matches */
    if (log_map_size != phy_map_size) {
        return FWK_E_PARAM;
    }

    /* Iterate through each active mapping inside the translation window */
    for (uint8_t idx = 0; idx < t_w->map_idx; idx++) {
        active_map = t_w->mapping[idx];
        status = atu_check_log_addr_overlap(map, &active_map);
        /*
         * If the logical address overlaps an existing translation region, then
         * that region has to be disabled and the requested region will be
         * mapped.
         */
        if (status == FWK_E_STATE) {
            *remap_idx = idx;
            FWK_LOG_ERR("[ATU] Region %u will be remapped\n", idx);
        }
    }

    return status;
}

int atu_map_region(
    struct atu_mapping *map,
    uint8_t region_idx,
    uint8_t window_idx)
{
    int status;
    /* Right shift the logical address by the page size to compute RSLA */
    uint64_t rsla = map->l_start >> atu_ctx.page_size;
    /* Right shift the physical address by the page size to compute RSPA */
    uint64_t rspa = map->p_start >> atu_ctx.page_size;
    /* Calculate the add value */
    uint64_t add_value = rspa - rsla;
    uint8_t map_idx;

    /* Configure the right shifted start logical address(RSSLA) of the region */
    atu_ctx.atu->ATURSSLA[region_idx] = rsla;
    /* Configure the right shifted end logical address(RSELA) of the region */
    atu_ctx.atu->ATURSELA[region_idx] = (map->l_end >> atu_ctx.page_size);
    /* Configure the add value register of the region */
    atu_ctx.atu->ATURAV_L[region_idx] = add_value & 0xFFFFFFFF;
    atu_ctx.atu->ATURAV_H[region_idx] =
        (uint32_t)((add_value >> 32) & 0xFFFFFFFF);

    /* Get the available map index in the translation window */
    map_idx = atu_ctx.tr_window[window_idx].map_idx;

    /* Enable the region*/
    status = atu_enable_region(region_idx, window_idx);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /*
     * Update the context data by adding info about the mapping.
     */
    atu_ctx.tr_window[window_idx].mapping[map_idx].l_start = map->l_start;
    atu_ctx.tr_window[window_idx].mapping[map_idx].l_end = map->l_end;
    atu_ctx.tr_window[window_idx].mapping[map_idx].p_start = map->p_start;
    atu_ctx.tr_window[window_idx].mapping[map_idx].p_end = map->p_end;
    atu_ctx.tr_window[window_idx].mapping[map_idx].region_idx = region_idx;

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
    /* Print all the active translation regions */
    atu_debug_info();
#endif
    return FWK_SUCCESS;
}

int atu_remap_region(
    struct atu_mapping *map,
    uint8_t region_idx,
    uint8_t window_idx)
{
    int status;

    /* Disable the region */
    status = atu_disable_region(region_idx, window_idx);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Map the new region */
    return atu_map_region(map, region_idx, window_idx);
}

int atu_get_roba_mask_offset(
    enum mod_atu_roba roba,
    uint32_t *mask,
    uint8_t *offset)
{
    uint32_t roba_mask;
    uint8_t roba_offset;

    if ((mask == NULL) && (offset == NULL)) {
        return FWK_E_PARAM;
    }

    switch (roba) {
    case MOD_ATU_ROBA_AXNSE:
        roba_mask = ATU_ATUROBA_AXNSE_MASK;
        roba_offset = ATU_ATUROBA_AXNSE_OFFSET;
        break;

    case MOD_ATU_ROBA_AXCACHE3:
        roba_mask = ATU_ATUROBA_AXCACHE3_MASK;
        roba_offset = ATU_ATUROBA_AXCACHE3_OFFSET;
        break;

    case MOD_ATU_ROBA_AXCACHE2:
        roba_mask = ATU_ATUROBA_AXCACHE2_MASK;
        roba_offset = ATU_ATUROBA_AXCACHE2_OFFSET;
        break;

    case MOD_ATU_ROBA_AXCACHE1:
        roba_mask = ATU_ATUROBA_AXCACHE1_MASK;
        roba_offset = ATU_ATUROBA_AXCACHE1_OFFSET;
        break;

    case MOD_ATU_ROBA_AXCACHE0:
        roba_mask = ATU_ATUROBA_AXCACHE0_MASK;
        roba_offset = ATU_ATUROBA_AXCACHE0_OFFSET;
        break;

    case MOD_ATU_ROBA_AXPROT2:
        roba_mask = ATU_ATUROBA_AXPROT2_MASK;
        roba_offset = ATU_ATUROBA_AXPROT2_OFFSET;
        break;

    case MOD_ATU_ROBA_AXPROT1:
        roba_mask = ATU_ATUROBA_AXPROT1_MASK;
        roba_offset = ATU_ATUROBA_AXPROT1_OFFSET;
        break;

    case MOD_ATU_ROBA_AXPROT0:
        roba_mask = ATU_ATUROBA_AXPROT0_MASK;
        roba_offset = ATU_ATUROBA_AXPROT0_OFFSET;
        break;

    default:
        return FWK_E_PARAM;
    };

    /* Store the requested mask/offset value */
    if (mask != NULL) {
        *mask = roba_mask;
    }

    if (offset != NULL) {
        *offset = roba_offset;
    }

    return FWK_SUCCESS;
}

int atu_clear_roba(enum mod_atu_roba roba, uint8_t region_idx)
{
    uint32_t roba_mask;
    int status;
    int8_t tw_idx;

    /*
     * Find the index of the translation window in which the requested region
     * has been mapped.
     */
    if (atu_find_tw_of_region(region_idx, &tw_idx) == FWK_E_RANGE) {
        /* Requested region was not found */
        return FWK_E_RANGE;
    }

    /* Validate the attribute to be cleared */
    if (roba >= MOD_ATU_ROBA_COUNT) {
        return FWK_E_PARAM;
    }

    /* Get the mask for the required output bus attribute */
    status = atu_get_roba_mask_offset(roba, &roba_mask, NULL);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Clear the attribute */
    atu_ctx.atu->ATUROBA[region_idx] &= ~(roba_mask);

    FWK_LOG_INFO("[ATU] Ax%s cleared.\n", atu_roba_name[roba]);

    return FWK_SUCCESS;
}

int atu_set_roba(
    enum mod_atu_roba roba,
    enum mod_atu_roba_value value,
    uint8_t region_idx)
{
    uint8_t roba_offset;
    int status;
    int8_t tw_idx;

    /*
     * Find the index of the translation window in which the requested region
     * has been mapped.
     */
    if (atu_find_tw_of_region(region_idx, &tw_idx) == FWK_E_RANGE) {
        /* Requested region was not found or not mapped yet */
        return FWK_E_RANGE;
    }

    /* Validate the attribute and value to be set */
    if ((value >= MOD_ATU_ROBA_VALUE_COUNT) || (roba >= MOD_ATU_ROBA_COUNT)) {
        return FWK_E_PARAM;
    }

    /* Get the offset for the required output bus attribute */
    status = atu_get_roba_mask_offset(roba, NULL, &roba_offset);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Modify the attribute */
    atu_ctx.atu->ATUROBA[region_idx] |= (value << roba_offset);

    FWK_LOG_INFO(
        "[ATU] Ax%s set to %s\n",
        atu_roba_name[roba],
        atu_roba_value_name[value]);

    return FWK_SUCCESS;
}
