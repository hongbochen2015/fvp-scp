/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for programming CCG.
 */

#include <internal/cmn_cyprus_ccg.h>
#include <internal/cmn_cyprus_ctx.h>
#include <internal/cmn_cyprus_reg.h>
#include <internal/cmn_cyprus_utils.h>

#include <mod_cmn_cyprus.h>

#include <fwk_assert.h>
#include <fwk_log.h>
#include <fwk_math.h>
#include <fwk_status.h>

#include <inttypes.h>
#include <stdint.h>

#define SAM_ADDR_TARGET_HAID_SHIFT (52)
#define SAM_ADDR_REG_VALID_MASK    UINT64_C(0x8000000000000000)

/* Shared driver context pointer */
static struct cmn_cyprus_ctx *shared_ctx;

static void configure_ra_sam_region(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx,
    uint64_t base,
    uint64_t size,
    unsigned int target_haid)
{
    uint64_t blocks;

    /* Size must be a multiple of SAM_GRANULARITY */
    fwk_assert((size % (64 * FWK_KIB)) == 0);

    /* Size also must be a power of two */
    fwk_assert((size & (size - 1)) == 0);

    /*
     * TO-DO: Check if base is naturally aligned to the size of
     * the partition.
     */

    blocks = size / (64 * FWK_KIB);
    size = fwk_math_log2(blocks);

    /* Configure the base and the size of the remote memory region */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] = size | base;

    /* Configure the target HAID */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] |=
        ((uint64_t)target_haid << SAM_ADDR_TARGET_HAID_SHIFT);

    /* Mark the region as valid */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] |=
        SAM_ADDR_REG_VALID_MASK;
}

static void program_ra_sam(const struct mod_cmn_cyprus_ccg_config *ccg_config)
{
    unsigned int ccg_ldid;
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg;
    uint8_t region_idx;

    /* Get the CCG RA logical ID */
    ccg_ldid = ccg_config->ldid;
    ccg_ra_reg = shared_ctx->ccg_ra_reg_table[ccg_ldid].ccg_ra_reg;

    FWK_LOG_INFO(MOD_NAME "Programming CCG %u RA SAM...", ccg_ldid);

    for (region_idx = 0; region_idx < CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION;
         region_idx++) {
        const struct mod_cmn_cyprus_ra_mem_region_map *ra_mmap =
            &ccg_config->ra_mmap_table[region_idx];

        ra_mmap = &ccg_config->ra_mmap_table[region_idx];

        /* Skip empty entries */
        if (ra_mmap->size == 0) {
            continue;
        }

        FWK_LOG_INFO(
            MOD_NAME "  [0x%llx - 0x%llx] -> HAID %d",
            ra_mmap->base,
            (ra_mmap->base + (ra_mmap->size - 1)),
            ra_mmap->remote_haid);

        /* Configure the remote region in RA SAM register */
        configure_ra_sam_region(
            ccg_ra_reg,
            region_idx,
            ra_mmap->base,
            ra_mmap->size,
            ra_mmap->remote_haid);
    }
    FWK_LOG_INFO(MOD_NAME "Programming CCG %u RA SAM...Done", ccg_ldid);
}

void cmn_cyprus_setup_cml(struct cmn_cyprus_ctx *ctx)
{
    unsigned int ccg_idx;
    const struct mod_cmn_cyprus_ccg_config *ccg_config;

    /* Initialize the shared context pointer */
    shared_ctx = ctx;

    /* Iterate through each CCG configuration */
    for (ccg_idx = 0; ccg_idx < shared_ctx->config->ccg_table_count;
         ccg_idx++) {
        ccg_config = &shared_ctx->config->ccg_config_table[ccg_idx];

        /* Program the RA SAM */
        program_ra_sam(ccg_config);
    }
}
