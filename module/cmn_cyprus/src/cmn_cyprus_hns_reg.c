/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for accessing HN-S node.
 */

#include <internal/cmn_cyprus_common.h>
#include <internal/cmn_cyprus_hns_reg.h>
#include <internal/cmn_cyprus_reg.h>
#include <internal/cmn_cyprus_rnsam_reg.h>

#include <fwk_assert.h>

#include <stdint.h>

/* HN-S SAM_CONTROL */
#define HNS_SAM_CONTROL_SN_MODE_POS(sn_mode)   (36 + sn_mode)
#define HNS_SAM_CONTROL_SN_NODE_ID_POS(sn_idx) (sn_idx * 12)
#define HNS_SAM_CONTROL_SN_NODE_ID_MASK        (0x7FF)

/* Only 3 target SN node IDs can be programmed in a HN-S node */
#define HNS_SAM_CONTROL_SN_IDX_COUNT 3

/* HN-S SAM Top Address Bit */
#define HNS_SAM_CONTROL_TOP_ADDR_BIT_POS(x) (40 + (x * 8))

/* HN-S SAM */
#define HNS_UNIT_INFO_HNSAM_RCOMP_EN_MASK (0x10000000)
#define HNS_UNIT_INFO_HNSAM_RCOMP_EN_POS  28
#define HNS_SAM_MEMREGION_SIZE_POS        12
#define HNS_SAM_MEMREGION_BASE_POS        20
#define HNS_SAM_MEMREGION_VALID           UINT64_C(0x8000000000000000)
#define HNS_SAM_MEMREGION_SN_NODE_ID_MASK (0x7FF)

/* HN-S Power Policy */
#define HNS_PWPR_DYN_EN_POS  8
#define HNS_PWPR_OP_MODE_POS 4
#define HNS_PWPR_POLICY_POS  0

/* HN-S RN_CLUSTER_PHYSID */
#define HNS_RN_PHYS_RN_ID_VALID_SHIFT_VAL     31
#define HNS_RN_PHYS_RN_LOCAL_REMOTE_SHIFT_VAL 16
/*
 * HN-S CPA Programming.
 *
 * CPA - CCIX Port Aggregation
 * PAG - Port Aggregation Group
 * GRPID - Group ID
 */
#define HNS_RN_PHYS_CPA_GRP_RA_SHIFT_VAL            17
#define HNS_RN_PHYS_CPA_EN_RA_SHIFT_VAL             30
#define CML_PORT_AGGR_GRP_PAG_TGTID_PER_GROUP       5
#define CML_PORT_AGGR_GRP_PAG_TGTID_WIDTH           12
#define CML_PORT_AGGR_GRP_PAG_TGTID_WIDTH_PER_GROUP 60

/*
 * LCN Programming.
 */
#define LCN_HASHED_TGT_GRP_TGT_TYPE_POS 2

/*!
 * LCN SAM programming context structure.
 */
struct cmn_cyprus_lcnsam_ctx {
    /*! Hashed regions range comparison mode status flag */
    bool htg_range_comp_en_mode;

    /*!
     * LSB address mask for programming hashed target group region base address
     * and end address.
     */
    uint64_t htg_lsb_addr_mask;

    /*! Flag to indicate that the RNSAM context has been initialized */
    bool is_initialized;
};

static struct cmn_cyprus_lcnsam_ctx lcnsam_ctx;

void hns_enable_sn_mode(
    struct cmn_cyprus_hns_reg *hns,
    enum mod_cmn_cyprus_hnf_sam_hashed_mode sn_mode)
{
    /* Enable HN-F to SN-F memory striping mode */
    hns->SAM_CONTROL |= (UINT64_C(1) << HNS_SAM_CONTROL_SN_MODE_POS(sn_mode));
}

void hns_configure_top_address_bit(
    struct cmn_cyprus_hns_reg *hns,
    enum mod_cmn_cyprus_hns_sam_top_address_bit top_address_bit,
    unsigned int top_address_bit_value)
{
    /* Configure bit position of top_address_bit0 */
    hns->SAM_CONTROL |=
        ((uint64_t)top_address_bit_value
         << HNS_SAM_CONTROL_TOP_ADDR_BIT_POS(top_address_bit));
}

void hns_configure_sn_node_id(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int sn_node_id,
    uint8_t sn_idx)
{
    /* Only 3 target SN node IDs can be programmed in a HN-S node */
    fwk_assert(sn_idx < HNS_SAM_CONTROL_SN_IDX_COUNT);

    /* Configure the SN node ID */
    hns->SAM_CONTROL |=
        ((uint64_t)sn_node_id << HNS_SAM_CONTROL_SN_NODE_ID_POS(sn_idx));
}

bool hns_is_range_comparison_mode_enabled(struct cmn_cyprus_hns_reg *hns)
{
    return (hns->UNIT_INFO[1] & HNS_UNIT_INFO_HNSAM_RCOMP_EN_MASK) >>
        HNS_UNIT_INFO_HNSAM_RCOMP_EN_POS;
}

void hns_configure_non_hashed_region_addr_range(
    struct cmn_cyprus_hns_reg *hns,
    bool hnsam_range_comp_en_mode,
    uint64_t base,
    uint64_t size,
    unsigned int non_hashed_region_idx)
{
    /* Only 2 SAM_MEMREGION registers have been defined in the driver */
    fwk_assert(non_hashed_region_idx < 2);

    /* Configure non-hashed region based on address range comparison mode */
    if (hnsam_range_comp_en_mode) {
        /* Configure end address of the region */
        hns->SAM_MEMREGION_END_ADDR[non_hashed_region_idx] =
            ((base + size - 1));

        /* Configure base address of the region */
        hns->SAM_MEMREGION[non_hashed_region_idx] |=
            ((base / SAM_GRANULARITY) << HNS_SAM_MEMREGION_BASE_POS);
    } else {
        /* Configure region size */
        hns->SAM_MEMREGION[non_hashed_region_idx] |=
            (sam_encode_region_size(size) << HNS_SAM_MEMREGION_SIZE_POS);

        /* Configure region base */
        hns->SAM_MEMREGION[non_hashed_region_idx] |=
            ((base / SAM_GRANULARITY) << HNS_SAM_MEMREGION_BASE_POS);
    }
}

void hns_configure_non_hashed_region_sn_node_id(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int sn_node_id,
    unsigned int non_hashed_region_idx)
{
    /*
     * Only 2 registers have been defined in the driver for configuring
     * non-hashed memory regions.
     */
    fwk_assert(non_hashed_region_idx < 2);

    /* Clear the SN node ID */
    hns->SAM_MEMREGION[non_hashed_region_idx] &=
        ~(HNS_SAM_MEMREGION_SN_NODE_ID_MASK);

    /* Configure target node ID */
    hns->SAM_MEMREGION[non_hashed_region_idx] |= sn_node_id;
}

void hns_set_non_hashed_region_valid(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int non_hashed_region_idx)
{
    /* Only 2 SAM_MEMREGION registers have been defined in the driver */
    fwk_assert(non_hashed_region_idx < 2);

    /* Set the region as valid */
    hns->SAM_MEMREGION[non_hashed_region_idx] |= HNS_SAM_MEMREGION_VALID;
}

void hns_set_pwpr_dynamic_enable(struct cmn_cyprus_hns_reg *hns)
{
    /* Clear the dyn_en bit */
    hns->PPU_PWPR &= ~(0x1 << HNS_PWPR_DYN_EN_POS);

    /* Enable dynamic transition for system cache RAM PPU */
    hns->PPU_PWPR |= (0x1 << HNS_PWPR_DYN_EN_POS);
}

void hns_set_pwpr_op_mode(
    struct cmn_cyprus_hns_reg *hns,
    enum mod_cmn_cyprus_hns_pwpr_op_mode op_mode)
{
    /* Clear the bit op_mode bits */
    hns->PPU_PWPR &= ~(0xF << HNS_PWPR_OP_MODE_POS);

    /* Configure HN-F operational power mode */
    hns->PPU_PWPR |= (op_mode << HNS_PWPR_OP_MODE_POS);
}

void hns_set_pwpr_policy(struct cmn_cyprus_hns_reg *hns, uint8_t policy)
{
    /* Clear the power policy bits */
    hns->PPU_PWPR &= ~(0xF << HNS_PWPR_POLICY_POS);

    /* Configure HN-F power policy */
    hns->PPU_PWPR |= (policy << HNS_PWPR_POLICY_POS);
}

void hns_configure_rn_node_id(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int ldid,
    unsigned int node_id)
{
    /*
     * Configure the RN node ID in non-clustered mode.
     *
     * Note: Each entry in the RN‑F vector index is associated with a single
     * RN‑F. In this mode, CMN‑Cyprus is limited to a maximum of 128 RN‑Fs.
     * This limitation is because the SF can only track cache lines from a
     * maximum of 128 RN‑Fs. This limitation also applies to CML
     * configurations.
     *
     */
    hns->HNS_RN_CLUSTER_PHYSID[ldid][0] |= (uint64_t)node_id;

    /* Mark the mapping as valid */
    hns->HNS_RN_CLUSTER_PHYSID[ldid][0] |=
        (uint64_t)(UINT64_C(0x1) << HNS_RN_PHYS_RN_ID_VALID_SHIFT_VAL);
}

void hns_set_rn_node_remote(struct cmn_cyprus_hns_reg *hns, unsigned int ldid)
{
    hns->HNS_RN_CLUSTER_PHYSID[ldid][0] |=
        ((uint64_t)0x1 << HNS_RN_PHYS_RN_LOCAL_REMOTE_SHIFT_VAL);
}

void hns_enable_rn_cpa(struct cmn_cyprus_hns_reg *hns, unsigned int ldid)
{
    hns->HNS_RN_CLUSTER_PHYSID[ldid][0] |=
        ((uint64_t)0x1 << HNS_RN_PHYS_CPA_EN_RA_SHIFT_VAL);
}

void hns_configure_rn_cpag_id(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int ldid,
    uint8_t cpag_id)
{
    hns->HNS_RN_CLUSTER_PHYSID[ldid][0] |=
        (cpag_id << HNS_RN_PHYS_CPA_GRP_RA_SHIFT_VAL);
}

void hns_configure_rn_cpag_node_id(
    struct cmn_cyprus_hns_reg *hns,
    uint8_t cpag_id,
    uint8_t cpag_ccg_count,
    uint8_t ccg_idx_in_cpag,
    unsigned int ccg_ha_node_id)
{
    uint32_t register_idx;
    uint8_t bit_pos;

    /* Calculate the register index */
    register_idx = ((cpag_id * cpag_ccg_count) + ccg_idx_in_cpag) /
        CML_PORT_AGGR_GRP_PAG_TGTID_PER_GROUP;

    /* Calculate the bit position */
    bit_pos =
        ((((cpag_id * cpag_ccg_count) + ccg_idx_in_cpag) *
          CML_PORT_AGGR_GRP_PAG_TGTID_WIDTH) %
         CML_PORT_AGGR_GRP_PAG_TGTID_WIDTH_PER_GROUP);

    /* Only 0-1 CML_PORT_AGGR_GRP registers are defined */
    fwk_assert(register_idx < 2);

    /* Configure the target node ID */
    hns->CML_PORT_AGGR_GRP_REG[register_idx] |= ((uint64_t)ccg_ha_node_id)
        << bit_pos;
}

int hns_configure_lcn_htg_region_addr_range(
    struct cmn_cyprus_hns_reg *hns,
    uint64_t base,
    uint64_t size,
    uint64_t sec_region_base,
    uint64_t sec_region_size,
    unsigned int region_idx)
{
    uint64_t lsb_addr_mask;

    if (lcnsam_ctx.htg_range_comp_en_mode == false) {
        // TO-DO: add support for base address and size configuration.
        return FWK_E_SUPPORT;
    }

    lsb_addr_mask = lcnsam_ctx.htg_lsb_addr_mask;

    /* Configure end address of the region */
    hns->LCN_HASHED_TGT_GRP_CFG2_REGION[region_idx] =
        (((base + size - 1) & ~lsb_addr_mask) << 16);

    /* Configure base address of the region */
    hns->LCN_HASHED_TGT_GRP_CFG1_REGION[region_idx] =
        ((base & ~lsb_addr_mask) << 16);

    if (sec_region_size != 0) {
        /*
         * Configure bits [51:16] of the base address of the secondary
         * region.
         */
        hns->LCN_HASHED_TGT_GRP_SEC_CFG1_REGION[region_idx] =
            (sec_region_base & ~lsb_addr_mask);

        /*
         * Configure bits [51:16] of the end address of the secondary
         * region.
         */
        hns->LCN_HASHED_TGT_GRP_SEC_CFG2_REGION[region_idx] =
            ((sec_region_base + sec_region_size - 1) & ~lsb_addr_mask);
    }

    return FWK_SUCCESS;
}

void hns_set_lcn_htg_region_target_type(
    struct cmn_cyprus_hns_reg *hns,
    enum lcn_sam_node_type target_type,
    unsigned int region_idx)
{
    /* Configure the target type as CXRA */
    hns->LCN_HASHED_TGT_GRP_CFG1_REGION[region_idx] |=
        (target_type << LCN_HASHED_TGT_GRP_TGT_TYPE_POS);
}

void hns_set_lcn_htg_region_hn_count(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int hn_count,
    unsigned int region_idx)
{
    uint32_t register_idx;
    uint8_t bit_pos;

    register_idx = region_idx / 8;

    fwk_assert(register_idx < 4);

    /* HN count for each SCG/HTG is offset by 8 bits in the register */
    bit_pos = (region_idx * 8);

    hns->LCN_HASHED_TARGET_GROUP_HN_COUNT_REG[register_idx] |=
        (hn_count << bit_pos);
}

void hns_enable_lcn_htg_cal_mode(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int region_idx)
{
    uint32_t register_idx;
    uint8_t bit_pos;

    register_idx = region_idx / 4;

    fwk_assert(register_idx < 8);

    /* CAL mode for each SCG/HTG is offset by 8 bits in the register */
    bit_pos = (region_idx * 16);

    /* Enable CAL mode for the corresponding SCG/HTG */
    hns->LCN_HASHED_TARGET_GRP_CAL_MODE_REG[register_idx] |= (0x1 << bit_pos);
}

void hns_enable_lcn_htg_cpa_mode(
    struct cmn_cyprus_hns_reg *hns,
    unsigned int region_idx,
    unsigned int hns_count)
{
    uint32_t register_idx;
    uint64_t mask;
    uint8_t start_bit_pos, end_bit_pos;

    // TO-DO: use helper functions to calculate and validate the mask.

    /* Calculate the bit position that denotes the remote SCG HN-S nodes */
    start_bit_pos = ((region_idx * hns_count) % 64);

    end_bit_pos = ((start_bit_pos + hns_count) - 1);

    /* Check if the mask fits within the register width */
    fwk_assert(end_bit_pos < 64);

    /* Each register holds 64 HN-S CPA confiurations */
    register_idx = ((region_idx * hns_count) / 64);

    /* Only 2 registers are supported currently */
    fwk_assert(register_idx < 2);

    /* Create a mask for enabling the CPA for each HN in the SCG */
    mask = ((1 << hns_count) - 1);

    /* Enable CPA mode for remote HN-S */
    hns->LCN_HASHED_TARGET_GRP_HNF_CPA_EN_REG[register_idx] |=
        (mask << start_bit_pos);
}

void hns_set_lcn_htg_cpag_id(
    struct cmn_cyprus_hns_reg *hns,
    uint8_t region_idx,
    unsigned int hns_count,
    uint8_t cpag_id)
{
    unsigned int hns_idx;
    unsigned int hns_idx_start;
    uint32_t register_idx;
    uint8_t bit_pos;

    hns_idx_start = region_idx * hns_count;

    for (hns_idx = hns_idx_start; hns_idx < (hns_idx_start + hns_count);
         hns_idx++) {
        /* Each register holds CPAG ID for 8 HN-F nodes */
        register_idx = (hns_idx / 8);

        fwk_assert(register_idx < 16);

        bit_pos = ((hns_idx % 8) * 8);

        /* Configure the CPAG ID */
        hns->LCN_HASHED_TARGET_GRP_CPAG_PERHNF_REG[register_idx] |=
            (cpag_id << bit_pos);
    }
}

void hns_set_lcn_htg_region_valid(
    struct cmn_cyprus_hns_reg *hns,
    uint8_t region_idx)
{
    /* Mark the region as valid for memory region comparision */
    hns->LCN_HASHED_TGT_GRP_CFG1_REGION[region_idx] |= 0x1;
}

int setup_lcnsam_ctx(struct cmn_cyprus_rnsam_reg *rnsam)
{
    /* Return if initialized already */
    if (lcnsam_ctx.is_initialized) {
        return FWK_SUCCESS;
    }

    if (rnsam == NULL) {
        return FWK_E_PARAM;
    }

    /*
     * Check if the start and end address has to be programmed for
     * hashed target group regions.
     */
    lcnsam_ctx.htg_range_comp_en_mode =
        rnsam_is_htg_range_comparison_mode_enabled(rnsam);

    /* Get the LSB mask from LSB bit position defining minimum region size */
    lcnsam_ctx.htg_lsb_addr_mask = rnsam_get_htg_lsb_addr_mask(rnsam);

    lcnsam_ctx.is_initialized = true;

    return FWK_SUCCESS;
}
