/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for accessing CCG RA register.
 */

#include <internal/cmn_cyprus_ccg_ra_reg.h>
#include <internal/cmn_cyprus_reg.h>

#include <fwk_assert.h>
#include <fwk_math.h>

#include <stdint.h>

/* RA SAM region configuration */
#define CCG_RA_SAM_ADDR_TARGET_HAID_SHIFT 52
#define CCG_RA_SAM_ADDR_REG_VALID_MASK    UINT64_C(0x8000000000000000)

/* CCG RA node LDID to RAID LUT */
#define CCG_RA_NUM_BITS_RESERVED_FOR_RAID 16
#define CCG_RA_EXP_RAID_VALID_BIT_OFFSET  15

/* SMP Mode related */
#define CCG_RA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL 16

/* Link Control */
#define CCG_LINK_CTRL_EN_MASK              UINT64_C(0x0000000000000001)
#define CCG_LINK_CTRL_REQ_MASK             UINT64_C(0x0000000000000002)
#define CCG_LINK_CTRL_UP_MASK              UINT64_C(0x0000000000000004)
#define CCG_LINK_STATUS_ACK_MASK           UINT64_C(0x0000000000000001)
#define CCG_LINK_STATUS_DOWN_MASK          UINT64_C(0x0000000000000002)
#define CCG_LINK_CTRL_DVMDOMAIN_REQ_MASK   UINT64_C(0x0000000000000008)
#define CCG_LINK_STATUS_DVMDOMAIN_ACK_MASK UINT64_C(0x0000000000000004)

void ccg_ra_configure_region(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx,
    uint64_t base,
    uint64_t size)
{
    uint64_t blocks;

    /* Size must be a multiple of SAM_GRANULARITY */
    fwk_assert((size % (64 * FWK_KIB)) == 0);

    /* Size also must be a power of two */
    fwk_assert((size & (size - 1)) == 0);

    /*
     * To-Do: Check if base is naturally aligned to the size of
     * the partition.
     */

    blocks = size / (64 * FWK_KIB);
    size = fwk_math_log2(blocks);

    /* Configure the base and the size of the remote memory region */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] = size | base;
}

void ccg_ra_configure_target_haid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx,
    unsigned int target_haid)
{
    /* Configure the target HAID */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] |=
        ((uint64_t)target_haid << CCG_RA_SAM_ADDR_TARGET_HAID_SHIFT);
}

void ccg_ra_set_region_valid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx)
{
    /* Mark the region as valid */
    ccg_ra_reg->CCG_RA_SAM_ADDR_REGION_REG[region_idx] |=
        CCG_RA_SAM_ADDR_REG_VALID_MASK;
}

void ccg_ra_set_linkid_valid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    unsigned int agentid)
{
    /* Mark the AgentID to LinkID mapping as valid */
    ccg_ra_reg->CCG_RA_AGENTID_TO_LINKID_VAL |= (UINT64_C(0x1) << agentid);
}

void ccg_ra_configure_rnf_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rnf_ldid,
    uint16_t raid)
{
    uint8_t register_idx;
    uint8_t bit_pos;

    /* Each 64-bit RA RNF LDID-to-RAID register holds 4 LDIDs */
    register_idx = rnf_ldid / 4;
    bit_pos = (rnf_ldid % 4) * CCG_RA_NUM_BITS_RESERVED_FOR_RAID;

    fwk_assert(register_idx < 128);

    /* Configure raid_value in LDID-to-RAID register */
    ccg_ra_reg->CCG_RA_RNF_LDID_TO_EXP_RAID_REG[register_idx] |=
        ((uint64_t)raid << bit_pos);

    /* Set corresponding valid bit */
    ccg_ra_reg->CCG_RA_RNF_LDID_TO_EXP_RAID_REG[register_idx] |= 0x1
        << (bit_pos + CCG_RA_EXP_RAID_VALID_BIT_OFFSET);
}

void ccg_ra_configure_rnd_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rnd_ldid,
    uint16_t raid)
{
    uint8_t register_idx;
    uint8_t bit_pos;

    /* Each 64-bit RA RND LDID-to-RAID register holds 4 LDIDs */
    register_idx = rnd_ldid / 4;
    bit_pos = (rnd_ldid % 4) * CCG_RA_NUM_BITS_RESERVED_FOR_RAID;

    fwk_assert(register_idx < 10);

    /* Configure raid_value in LDID-to-RAID register */
    ccg_ra_reg->CCG_RA_RND_LDID_TO_EXP_RAID_REG[register_idx] |=
        ((uint64_t)raid << bit_pos);

    /* Set corresponding valid bit */
    ccg_ra_reg->CCG_RA_RND_LDID_TO_EXP_RAID_REG[register_idx] |= 0x1
        << (bit_pos + CCG_RA_EXP_RAID_VALID_BIT_OFFSET);
}

void ccg_ra_configure_rni_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rni_ldid,
    uint16_t raid)
{
    uint8_t register_idx;
    uint8_t bit_pos;

    /* Each 64-bit RA RND LDID-to-RAID register holds 4 LDIDs */
    register_idx = rni_ldid / 4;
    bit_pos = (rni_ldid % 4) * CCG_RA_NUM_BITS_RESERVED_FOR_RAID;

    fwk_assert(register_idx < 10);

    /* Configure raid_value in LDID-to-RAID register */
    ccg_ra_reg->CCG_RA_RNI_LDID_TO_EXP_RAID_REG[register_idx] |=
        ((uint64_t)raid << bit_pos);

    /* Set corresponding valid bit */
    ccg_ra_reg->CCG_RA_RNI_LDID_TO_EXP_RAID_REG[register_idx] |= 0x1
        << (bit_pos + CCG_RA_EXP_RAID_VALID_BIT_OFFSET);
}

void ccg_ra_enable_smp_mode(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link)
{
    ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
        (0x1 << CCG_RA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL);
}

void ccg_ra_enable_link(struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg, uint8_t link)
{
    /* Set link enable bit to enable the CCG link */
    ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |= CCG_LINK_CTRL_EN_MASK;
}

void ccg_ra_set_cml_link_ctl(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_CTL bitfield)
{
    switch (bitfield) {
    case CCG_RA_LINK_CTL_LINK_EN:
        /* Set link enable bit to enable the CCG link */
        ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_EN_MASK;
        break;

    case CCG_RA_LINK_CTL_SMP_EN:
        ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            (0x1 << CCG_RA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL);
        break;

    case CCG_RA_LINK_CTL_LINK_REQ:
        /* Bring up link using link request bit */
        ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_REQ_MASK;
        break;

    case CCG_RA_LINK_CTL_LINK_UP:
        ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_UP_MASK;
        break;

    case CCG_RA_LINK_CTL_DVMDOMAIN_REQ:
        ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_DVMDOMAIN_REQ_MASK;
        break;

    default:
        fwk_unexpected();
    };
}

void ccg_ra_get_cml_link_ctl(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_CTL bitfield,
    uint8_t *value)
{
    switch (bitfield) {
    case CCG_RA_LINK_CTL_LINK_EN:
        *value =
            (ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL &
             CCG_LINK_CTRL_EN_MASK);
        break;

    case CCG_RA_LINK_CTL_LINK_UP:
        *value =
            (ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL &
             CCG_LINK_CTRL_UP_MASK);
        break;

    default:
        fwk_unexpected();
    };
}

void ccg_ra_get_cml_link_status(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_STATUS bitfield,
    uint8_t *value)
{
    switch (bitfield) {
    case CCG_RA_LINK_STATUS_DOWN:
        *value =
            (ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_DOWN_MASK);
        break;

    case CCG_RA_LINK_STATUS_ACK:
        *value =
            (ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_ACK_MASK);
        break;

    case CCG_RA_LINK_STATUS_DVMDOMAIN_ACK:
        *value =
            (ccg_ra_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_DVMDOMAIN_ACK_MASK);
        break;

    default:
        fwk_unexpected();
    };
}

void ccg_ra_configure_hns_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint16_t raid)
{
    /* Configure raid_value in LDID-to-RAID register */
    ccg_ra_reg->CCG_RA_HNS_LDID_TO_EXP_RAID_REG |= raid;

    /* Set corresponding valid bit */
    ccg_ra_reg->CCG_RA_HNS_LDID_TO_EXP_RAID_REG |=
        (0x1 << CCG_RA_EXP_RAID_VALID_BIT_OFFSET);
}
