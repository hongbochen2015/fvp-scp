/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for accessing CCG RA register.
 */

#ifndef CMN_CYPRUS_CCG_RA_REG_INTERNAL_H
#define CMN_CYPRUS_CCG_RA_REG_INTERNAL_H

#include <internal/cmn_cyprus_reg.h>

/*
 * CCG RA Protocol Link control register operations.
 */
enum CCG_RA_LINK_CTL {
    /* Enable link */
    CCG_RA_LINK_CTL_LINK_EN,

    /* Enable SMP */
    CCG_RA_LINK_CTL_SMP_EN,

    /* Request link up*/
    CCG_RA_LINK_CTL_LINK_REQ,

    /* Set link up status */
    CCG_RA_LINK_CTL_LINK_UP,

    /* Enable Snoop/DVM Domain */
    CCG_RA_LINK_CTL_DVMDOMAIN_REQ,

    /* CCG RA protocol link control ops count */
    CCG_RA_LINK_CTL_COUNT,
};

/*
 * CCG RA link status bitfields.
 */
enum CCG_RA_LINK_STATUS {
    /* Link down status */
    CCG_RA_LINK_STATUS_DOWN,

    /* Link Up/Down Acknowledge status */
    CCG_RA_LINK_STATUS_ACK,

    /* Snoop/DVM Domain status */
    CCG_RA_LINK_STATUS_DVMDOMAIN_ACK,

    /* CCG RA link status bitfield count */
    CCG_RA_LINK_STATUS_COUNT,
};

/*
 * Configure RA SAM region address range.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param region_idx Region index.
 * \param base Region base address.
 * \param size Region size.
 *
 * \return nothing.
 */
void ccg_ra_configure_region(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx,
    uint64_t base,
    uint64_t size);

/*
 * Configure RA SAM region target HAID.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param region_idx Region index.
 * \param target_haid Target HAID.
 *
 * \return nothing.
 */
void ccg_ra_configure_target_haid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx,
    unsigned int target_haid);

/*
 * Set RA SAM region as valid.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param region_idx Region index.
 *
 * \return nothing.
 */
void ccg_ra_set_region_valid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t region_idx);

/*
 * Set AgentID-to-LinkID mapping as valid.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param agentid Agent ID.
 *
 * \return nothing.
 */
void ccg_ra_set_linkid_valid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    unsigned int agentid);

/*
 * Configure expanded RAID for RN-F LDID.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param rnf_ldid RN-F LDID.
 * \param raid Expanded RAID.
 *
 * \return nothing.
 */
void ccg_ra_configure_rnf_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rnf_ldid,
    uint16_t raid);

/*
 * Configure expanded RAID for RN-D LDID.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param rnf_ldid RN-D LDID.
 * \param raid Expanded RAID.
 *
 * \return nothing.
 */
void ccg_ra_configure_rnd_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rnd_ldid,
    uint16_t raid);

/*
 * Configure expanded RAID for RN-I LDID.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param rnf_ldid RN-D LDID.
 * \param raid Expanded RAID.
 *
 * \return nothing.
 */
void ccg_ra_configure_rni_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t rni_ldid,
    uint16_t raid);

/*
 * Enable SMP mode.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param link Link for which SMP mode must be enabled.
 *      \pre Only link 0 is supported.
 *
 * \return None.
 */
void ccg_ra_enable_smp_mode(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link);

/*
 * Enable CCG protocol link.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param link Link to enable.
 *      \pre Only link 0 is supported.
 *
 * \return None.
 */
void ccg_ra_enable_link(struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg, uint8_t link);

/*
 * Set CCG protocol link control register bitfield.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param link Link to be configured.
 *      \pre Only link 0 is supported.
 * \param bitfield Link control register bitfield.
 *      \pre Link control register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ra_set_cml_link_ctl(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_CTL bitfield);

/*
 * Get CCG protocol link control register bitfield.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param link Link id.
 *      \pre Only link 0 is supported.
 * \param bitfield Link control register bitfield.
 *      \pre Link control register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ra_get_cml_link_ctl(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_CTL bitfield,
    uint8_t *value);

/*
 * Get CCG protocol link status register bitfield.
 *
 * \param ccg_ra_reg Pointer to the CCG RA node.
 *      \pre The CCG RA node pointer must be valid.
 * \param link Link id.
 *      \pre Only link 0 is supported.
 * \param bitfield Link status register bitfield.
 *      \pre Link status register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ra_get_cml_link_status(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint8_t link,
    enum CCG_RA_LINK_STATUS bitfield,
    uint8_t *value);

void ccg_ra_configure_hns_ldid_to_exp_raid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg,
    uint16_t raid);

#endif /* CMN_CYPRUS_CCG_RA_REG_INTERNAL_H */
