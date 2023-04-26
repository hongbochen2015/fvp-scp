/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      CMN Cyprus driver module context structure
 */

#ifndef INTERNAL_CMN_CYPRUS_CTX_H
#define INTERNAL_CMN_CYPRUS_CTX_H

#include <cmn_cyprus.h>

#include <mod_cmn_cyprus.h>

#include <stdbool.h>
#include <stdint.h>

struct cmn_cyprus_device_ctx {
    /* CMN Cyprus driver configuration data */
    const struct mod_cmn_cyprus_config *config;

    /* Base address of the CMN Cyprus configuration register */
    struct cmn_cyprus_cfgm_reg *root;

    /* Count of HN-S (system cache) nodes in the system */
    unsigned int hns_count;

    /* Pointer to the table of HN-S nodes */
    struct hns_info *hns_table;

    /*
     * Internal RN-SAMs. The driver keeps a list of RN-SAM pointers to
     * configure them once the system has been fully discovered and all
     * parameters are known.
     */
    unsigned int internal_rnsam_count;

    /* List of internal RN-SAM node pointers */
    struct cmn_cyprus_rnsam_reg **internal_rnsam_table;

    /* Count of RN-D nodes */
    unsigned int rnd_count;

    /* Count of RN-F nodes */
    unsigned int rnf_count;

    /* Count of RN-I nodes */
    unsigned int rni_count;

    /* Count of IO regions programmed in SAM table */
    unsigned int region_io_count;

    /* Count of system cache regions programmed in SAM table */
    unsigned int region_sys_count;

    /* Flags to indicate scg region init status. */
    uint32_t scg_regions_enabled[MAX_SCG_COUNT];

    /* CCG specific members */

    /* Node count of CCG_RA, CCG_HA, CCLA nodes each. */
    size_t ccg_node_count;

    /*
     * CCG_RA register and node_id pairs. The driver keeps a list of tuples of
     * pointers to the CCG_RA registers.
     */
    struct ccg_ra_reg_tuple *ccg_ra_reg_table;

    /*
     * CCG_HA register and node_id pairs. The driver keeps a list of tuples of
     * pointers to the CCG_HA registers.
     */
    struct ccg_ha_reg_tuple *ccg_ha_reg_table;

    /*
     * CCLA register and node_id pairs. The driver keeps a list of tuples of
     * pointers to the CXLA registers.
     */
    struct ccla_reg_tuple *ccla_reg_table;

    /*
     * remote_rnf_ldid_value keeps track of the ldid of the remote RNF agents
     * which are to be programmed on the HNS's RN_PHYS_ID registers.
     */
    unsigned int remote_rnf_ldid_value;

    /* Timer module API */
    struct mod_timer_api *timer_api;

    /*
     * Flag to indicate if the interconnect has been discovered and configured
     * by the CMN Cyrpus driver.
     */
    bool initialized;
};

#endif /* INTERNAL_CMN_CYPRUS_CTX_H */
