/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for the programming LCN SAM.
 */

#include <internal/cmn_cyprus_ctx.h>
#include <internal/cmn_cyprus_hns_reg.h>
#include <internal/cmn_cyprus_lcnsam_setup.h>
#include <internal/cmn_cyprus_reg.h>

#include <mod_cmn_cyprus.h>

#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_status.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Shared driver context pointer */
static const struct cmn_cyprus_ctx *shared_ctx;

static int program_lcn_htg_region(
    const struct mod_cmn_cyprus_remote_region *remote_mmap_table,
    const struct mod_cmn_cyprus_cpag_config *cpag_config,
    uint8_t region_idx)
{
    int status;
    uint8_t idx;
    uint8_t cpag_id;
    unsigned int hns_idx;
    unsigned int scg_hns_count;
    const struct mod_cmn_cyprus_remote_region *region;
    struct cmn_cyprus_hns_reg *hns;

    cpag_id = cpag_config->cpag_id;

    for (idx = 0; idx < CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION; idx++) {
        region = &remote_mmap_table[idx];

        if ((region->region_mmap.size == 0) ||
            (region->region_mmap.type !=
             MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE)) {
            continue;
        }

        /*
         * HACK: It is assumed that all the SCGs have equal number of HN-S.
         */
        scg_hns_count = shared_ctx->scg_hns_count[0];

        /* Iterate through each HN-S node and configure the LCN SAM region */
        for (hns_idx = 0; hns_idx < shared_ctx->hns_count; hns_idx++) {
            hns = shared_ctx->hns_info_table[hns_idx].hns;

            /* Skip isolated HN-S nodes */
            if (hns == 0) {
                continue;
            }

            /* Configure address range */
            status = hns_configure_lcn_htg_region_addr_range(
                hns,
                region->region_mmap.base,
                region->region_mmap.size,
                region->region_mmap.sec_region_base,
                region->region_mmap.sec_region_size,
                region_idx);
            if (status != FWK_SUCCESS) {
                return status;
            }

            /* Configure target type */
            hns_set_lcn_htg_region_target_type(
                hns, LCN_SAM_NODE_TYPE_CXRA, region_idx);

            /* Configure number of HN-S nodes in the SCG/HTG */
            hns_set_lcn_htg_region_hn_count(hns, scg_hns_count, region_idx);

            /* Set CAL mode */
            hns_enable_lcn_htg_cal_mode(hns, region_idx);

            /* Enable CPA mode */
            hns_enable_lcn_htg_cpa_mode(hns, region_idx, scg_hns_count);

            /* Configure CPAG ID for each HN-S node in the SCG/HTG */
            hns_set_lcn_htg_cpag_id(hns, region_idx, scg_hns_count, cpag_id);

            /* Mark the region as valid */
            hns_set_lcn_htg_region_valid(hns, region_idx);
        }
    }

    return FWK_SUCCESS;
}

int cmn_cyprus_setup_lcn_sam(struct cmn_cyprus_ctx *ctx)
{
    int status;
    uint8_t idx;
    const struct mod_cmn_cyprus_cml_config *cml_config;
    const struct mod_cmn_cyprus_cpag_config *cpag_config;

    if (ctx == NULL) {
        return FWK_E_PARAM;
    }

    FWK_LOG_INFO(MOD_NAME "LCN SAM setup start...");

    /* Initialize the shared context pointer */
    shared_ctx = (const struct cmn_cyprus_ctx *)ctx;

    /* Setup LCN SAM programming context */
    status = setup_lcnsam_ctx(shared_ctx->rnsam_table[0]);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Iterate through each CML configuration */
    for (idx = 0; idx < shared_ctx->config->cml_table_count; idx++) {
        cml_config = &shared_ctx->config->cml_config_table[idx];
        cpag_config = &cml_config->cpag_config;

        status = program_lcn_htg_region(
            cml_config->remote_mmap_table, cpag_config, idx);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    FWK_LOG_INFO(MOD_NAME "LCN SAM setup complete");

    return FWK_SUCCESS;
}
