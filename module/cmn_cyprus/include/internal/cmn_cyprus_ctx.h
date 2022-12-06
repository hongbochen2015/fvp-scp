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

    /*
     * Flag to indicate if the interconnect has been discovered and configured
     * by the CMN Cyrpus driver.
     */
    bool initialized;
};

#endif /* INTERNAL_CMN_CYPRUS_CTX_H */
