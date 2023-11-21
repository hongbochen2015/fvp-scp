/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for accessing CCG HA register.
 */

#ifndef CMN_CYPRUS_CCG_HA_REG_INTERNAL_H
#define CMN_CYPRUS_CCG_HA_REG_INTERNAL_H

#include <internal/cmn_cyprus_reg.h>

/*
 * CCG HA Protocol Link control register operations.
 */
enum CCG_HA_LINK_CTL {
    /* Enable link */
    CCG_HA_LINK_CTL_LINK_EN,

    /* Enable SMP */
    CCG_HA_LINK_CTL_SMP_EN,

    /* Request link up */
    CCG_HA_LINK_CTL_LINK_REQ,

    /* Set Link up status */
    CCG_HA_LINK_CTL_LINK_UP,

    /* Enable Snoop/DVM Domain */
    CCG_HA_LINK_CTL_DVMDOMAIN_REQ,

    /* CCG HA protocol link control ops count */
    CCG_HA_LINK_CTL_COUNT,
};

/*
 * CCG HA link status bitfields.
 */
enum CCG_HA_LINK_STATUS {
    /* Link down status */
    CCG_HA_LINK_STATUS_DOWN,

    /* Link Up/Down Acknowledge status */
    CCG_HA_LINK_STATUS_ACK,

    /* Snoop/DVM Domain status */
    CCG_HA_LINK_STATUS_DVMDOMAIN_ACK,

    /* CCG HA link status bitfield count */
    CCG_HA_LINK_STATUS_COUNT,
};

/*
 * Set the AgentID to LinkID mapping as valid.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param agentid AgentID.
 *
 * \return None.
 */
void ccg_ha_set_linkid_valid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    unsigned int agentid);

/*
 * Configure Home Agent ID(HAID).
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param haid Home Agent ID.
 *
 * \return None.
 */
void ccg_ha_configure_haid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    unsigned int haid);

/*
 * Configure the LDID for the given RAID.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param raid RAID value for which the LDID must be set.
 * \param ldid LDID value which must be set.
 *
 * \return None.
 */
void ccg_ha_configure_raid_to_ldid(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint16_t raid,
    uint16_t ldid);

/*
 * Set the given RAID as RN-F.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param raid RAID value for which the RN-F bit must be set.
 *
 * \return None.
 */
void ccg_ha_set_raid_as_rnf(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint16_t raid);

/*
 * Enable SMP mode.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param link Link for which SMP mode must be enabled.
 *      \pre Only link 0 is supported.
 *
 * \return None.
 */
void ccg_ha_enable_smp_mode(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link);

/*
 * Enable CCG protocol link.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param link Link to enable.
 *      \pre Only link 0 is supported.
 *
 * \return None.
 */
void ccg_ha_enable_link(struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg, uint8_t link);

/*
 * Set CCG protocol link control register bitfield.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param link Link to be configured.
 *      \pre Only link 0 is supported.
 * \param bitfield Link control register bitfield.
 *      \pre Link control register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ha_set_cml_link_ctl(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_CTL bitfield);

/*
 * Get CCG protocol link control register bitfield.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param link Link id.
 *      \pre Only link 0 is supported.
 * \param bitfield Link control register bitfield.
 *      \pre Link control register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ha_get_cml_link_ctl(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_CTL bitfield,
    uint8_t *value);

/*
 * Get CCG protocol link status register bitfield.
 *
 * \param ccg_ha_reg Pointer to the CCG HA node.
 *      \pre The CCG HA node pointer must be valid.
 * \param link Link id.
 *      \pre Only link 0 is supported.
 * \param bitfield Link status register bitfield.
 *      \pre Link status register bitfield must be valid.
 *
 * \return None.
 */
void ccg_ha_get_cml_link_status(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg,
    uint8_t link,
    enum CCG_HA_LINK_STATUS bitfield,
    uint8_t *value);

#endif /* CMN_CYPRUS_CCG_HA_REG_INTERNAL_H */
