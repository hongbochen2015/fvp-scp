/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for accessing CCG RA register.
 */

#include <internal/cmn_cyprus_ccg_ha_reg.h>
#include <internal/cmn_cyprus_reg.h>

#include <fwk_assert.h>
#include <fwk_math.h>

#include <stdint.h>

/* HAID is configured in the bits [9:0] in ccg_ha_id register */
#define CCG_HA_HAID_MASK (0x3FF)

/* LDID for Expanded RAID assigned to RN-F in CCG HA node */
#define CCG_HA_RNF_LDID_POS       16
#define CCG_HA_RNF_LDID_MASK      (0x1FF)
#define RNF_LDID_VALID_BIT_OFFSET 15

/* SMP Mode */
#define CCG_HA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL 16

/* Link Control */
#define CCG_LINK_CTRL_EN_MASK              UINT64_C(0x0000000000000001)
#define CCG_LINK_CTRL_REQ_MASK             UINT64_C(0x0000000000000002)
#define CCG_LINK_CTRL_UP_MASK              UINT64_C(0x0000000000000004)
#define CCG_LINK_STATUS_ACK_MASK           UINT64_C(0x0000000000000001)
#define CCG_LINK_STATUS_DOWN_MASK          UINT64_C(0x0000000000000002)
#define CCG_LINK_CTRL_DVMDOMAIN_REQ_MASK   UINT64_C(0x0000000000000008)
#define CCG_LINK_STATUS_DVMDOMAIN_ACK_MASK UINT64_C(0x0000000000000004)

void ccg_ha_set_linkid_valid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    unsigned int agentid)
{
    /* Mark the AgentID to LinkID mapping as valid */
    ccg_ha_reg->CCG_HA_AGENTID_TO_LINKID_VAL |= (UINT64_C(0x1) << agentid);
}

void ccg_ha_configure_haid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    unsigned int haid)
{
    ccg_ha_reg->CCG_HA_ID |= (haid & CCG_HA_HAID_MASK);
}

/* Configure the LDID for the expanded RAID assigned to an RN-F */
void ccg_ha_configure_raid_to_ldid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint16_t raid,
    uint16_t ldid)
{
    uint8_t register_idx;
    uint8_t bit_pos;

    /* Each 64-bit RAID-to-LDID register holds 4 mappings, 16 bits each. */
    register_idx = raid / 4;
    bit_pos = ((raid % 4) * CCG_HA_RNF_LDID_POS);

    ccg_ha_reg->CCG_HA_RNF_EXP_RAID_TO_LDID_REG[register_idx] |=
        (ldid & CCG_HA_RNF_LDID_MASK) << bit_pos;

    /* Set valid bit */
    ccg_ha_reg->CCG_HA_RNF_EXP_RAID_TO_LDID_REG[register_idx] |= 0x1
        << (bit_pos - 1);
}

/* Set the expanded RAID as RN-F */
void ccg_ha_set_raid_as_rnf(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint16_t raid)
{
    uint8_t register_idx;
    uint8_t bit_pos;

    /* Each 64-bit RAID-to-LDID register holds 4 mappings, 16 bits each. */
    register_idx = raid / 4;
    bit_pos = ((raid % 4) * CCG_HA_RNF_LDID_POS - 1);

    ccg_ha_reg->CCG_HA_RNF_EXP_RAID_TO_LDID_REG[register_idx] |=
        (0x1 << bit_pos);
}

void ccg_ha_enable_smp_mode(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link)
{
    ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
        (0x1 << CCG_HA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL);
}

void ccg_ha_enable_link(struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg, uint8_t link)
{
    /* Set link enable bit to enable the CCG link */
    ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |= CCG_LINK_CTRL_EN_MASK;
}

void ccg_ha_set_cml_link_ctl(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_CTL bitfield)
{
    switch (bitfield) {
    case CCG_HA_LINK_CTL_LINK_EN:
        /* Enable the CCG link */
        ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_EN_MASK;
        break;

    case CCG_HA_LINK_CTL_SMP_EN:
        /* Enable SMP mode */
        ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            (0x1 << CCG_HA_CCPRTCL_LINK_CTRL_SMP_MODE_EN_SHIFT_VAL);
        break;

    case CCG_HA_LINK_CTL_LINK_REQ:
        /* Bring up link using link request bit */
        ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_REQ_MASK;
        break;

    case CCG_HA_LINK_CTL_LINK_UP:
        ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_UP_MASK;
        break;

    case CCG_HA_LINK_CTL_DVMDOMAIN_REQ:
        ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL |=
            CCG_LINK_CTRL_DVMDOMAIN_REQ_MASK;
        break;

    default:
        fwk_unexpected();
    };
}

void ccg_ha_get_cml_link_ctl(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_CTL bitfield,
    uint8_t *value)
{
    switch (bitfield) {
    case CCG_HA_LINK_CTL_LINK_EN:
        *value =
            (ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL &
             CCG_LINK_CTRL_EN_MASK);
        break;

    case CCG_HA_LINK_CTL_LINK_UP:
        *value =
            (ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_CTRL &
             CCG_LINK_CTRL_UP_MASK);
        break;

    default:
        fwk_unexpected();
    };
}

void ccg_ha_get_cml_link_status(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_STATUS bitfield,
    uint8_t *value)
{
    switch (bitfield) {
    case CCG_HA_LINK_STATUS_DOWN:
        *value =
            (ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_DOWN_MASK);
        break;

    case CCG_HA_LINK_STATUS_ACK:
        *value =
            (ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_ACK_MASK);
        break;

    case CCG_HA_LINK_STATUS_DVMDOMAIN_ACK:
        *value =
            (ccg_ha_reg->LINK_REGS[link].CCG_CCPRTCL_LINK_STATUS &
             CCG_LINK_STATUS_DVMDOMAIN_ACK_MASK);
        break;

    default:
        fwk_unexpected();
    };
}
