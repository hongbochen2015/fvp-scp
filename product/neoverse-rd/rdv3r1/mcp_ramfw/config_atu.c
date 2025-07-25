/*
 * Arm SCP/MCP Software
 * Copyright (c) 2025, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Configuration data for module 'atu'.
 */

#include "mcp_css_mmap.h"
#include "mcp_fw_mmap.h"

#include <mod_atu.h>

#include <fwk_element.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_module.h>

#define MCP_ATU_BASE              UINT32_C(0x50010000)
#define MOD_MCP_ATU_ELEMENT_COUNT 2

/* Indices for translation regions to be configured in the ATU */
enum atu_regions_idx {
    /* ATU region to access shared AP SRAM */
    ATU_REGION_IDX_SHARED_SRAM_AP,
    /* ATU region count */
    ATU_REGION_IDX_COUNT,
};

struct atu_region_map atu_regions[ATU_REGION_IDX_COUNT] = {
    [ATU_REGION_IDX_SHARED_SRAM_AP] = {
        .region_owner_id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_MCP_PLATFORM),
        .log_addr_base = MCP_AP_SHARED_NONSECURE_RAM,
        .phy_addr_base = AP_SHARED_SRAM_ADDRESS,
        .region_size = AP_SHARED_SRAM_SIZE,
        .attributes = ATU_ENCODE_ATTRIBUTES_NON_SECURE_PAS,
    },
};

static const struct fwk_element element_table[MOD_MCP_ATU_ELEMENT_COUNT] = {
    [0] = {
        .name = "MCP_ATU",
        .data = &(struct mod_atu_device_config) {
            .is_atu_delegated = false,
            .atu_base = MCP_ATU_BASE,
            .atu_region_config_table = atu_regions,
            .atu_region_count = FWK_ARRAY_SIZE(atu_regions),
        },
    },
    [1] = { 0 },
};

static const struct fwk_element *get_element_table(fwk_id_t module_id)
{
    uint8_t chip_id = platform_get_chip_id();

    FWK_LOG_INFO("[ATU] chip_id: %d", chip_id);

    atu_regions[ATU_REGION_IDX_SHARED_SRAM_AP].phy_addr_base +=
        (uint64_t)(chip_id * CHIP_ADDRESS_SPACE);

    return element_table;
}

struct fwk_module_config config_atu = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(get_element_table),
};
