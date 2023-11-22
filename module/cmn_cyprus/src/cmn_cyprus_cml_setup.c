/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for the programming CML.
 */

#include <internal/cmn_cyprus_ccg_ha_reg.h>
#include <internal/cmn_cyprus_ccg_ra_reg.h>
#include <internal/cmn_cyprus_cml_setup.h>
#include <internal/cmn_cyprus_ctx.h>
#include <internal/cmn_cyprus_reg.h>

#include <mod_cmn_cyprus.h>

#include <fwk_assert.h>
#include <fwk_log.h>
#include <fwk_status.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Maximum Agent ID in AgentID-to-LinkID mapping in CCG nodes */
#define MAX_AGENT_ID 63

/* Shared driver context pointer */
static const struct cmn_cyprus_ctx *shared_ctx;

static void program_ra_sam(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    const struct mod_cmn_cyprus_remote_region *remote_mmap_table)
{
    uint8_t region_idx;
    const struct mod_cmn_cyprus_remote_region *region;

    for (region_idx = 0; region_idx < CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION;
         region_idx++) {
        region = &remote_mmap_table[region_idx];

        /* If the size is zero, skip that entry */
        if (region->region_mmap.size == 0) {
            continue;
        }

        FWK_LOG_INFO(
            MOD_NAME "  [0x%llx - 0x%llx] --> HAID:%u",
            region->region_mmap.base,
            (region->region_mmap.base + region->region_mmap.size - 1),
            region->target_haid);

        ccg_ra_configure_region(
            ccg_ra,
            region_idx,
            region->region_mmap.base,
            region->region_mmap.size);

        ccg_ra_configure_target_haid(ccg_ra, region_idx, region->target_haid);

        ccg_ra_set_region_valid(ccg_ra, region_idx);
    }
}

static void program_agentid_to_linkid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    uint8_t agent_id;

    FWK_LOG_INFO(MOD_NAME "Program AgentID-to-LinkID LUT");

    for (agent_id = 0; agent_id <= MAX_AGENT_ID; agent_id++) {
        /*
         * Set the AgentID-to-LinkID mapping as valid.
         *
         * Note: CCG nodes only support LinkID 0 which is the reset value in the
         * CCG node AgentID-to-LinkID LUT registers. Hence, just set the LinkID
         * mapping as valid, skipping the configuration.
         */
        ccg_ra_set_linkid_valid(ccg_ra, agent_id);
        ccg_ha_set_linkid_valid(ccg_ha, agent_id);
    }
}

int cmn_cyprus_setup_cml(struct cmn_cyprus_ctx *ctx)
{
    uint8_t idx;
    const struct mod_cmn_cyprus_cml_config *cml_config;
    struct ccg_ra_info *ccg_ra_info_table;
    struct ccg_ha_info *ccg_ha_info_table; 
    struct cmn_cyprus_ccg_ra_reg *ccg_ra;
    struct cmn_cyprus_ccg_ha_reg *ccg_ha;

    if (ctx == NULL) {
        return FWK_E_PARAM;
    }

    shared_ctx = ctx;
    ccg_ra_info_table = shared_ctx->ccg_ra_info_table;
    ccg_ha_info_table = shared_ctx->ccg_ha_info_table;

    /* Iterate through each CML configuration */
    for (idx = 0; idx < shared_ctx->config->cml_table_count; idx++) {
        cml_config = &shared_ctx->config->cml_config_table[idx];

        ccg_ra = ccg_ra_info_table[cml_config->ccg_ldid].ccg_ra;

        /* Program the RA SAM */
        program_ra_sam(ccg_ra, cml_config->remote_mmap_table);

        ccg_ha =
            ccg_ha_info_table[cml_config->ccg_ldid].ccg_ha;

         /* Assign LinkIDs to remote CML protocol links */
        program_agentid_to_linkid(ccg_ra, ccg_ha);

        ccg_ha_configure_haid(ccg_ha, cml_config->haid);
    }

    FWK_LOG_INFO(MOD_NAME "CML setup complete");

    return FWK_SUCCESS;
}
