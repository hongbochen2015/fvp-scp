/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      CMN_CYPRUS Context structure Interface
 */

#ifndef INTERNAL_CMN_CYPRUS_CTX_H
#define INTERNAL_CMN_CYPRUS_CTX_H

#include <cmn_cyprus.h>

#include <mod_cmn_cyprus.h>

#include <stdbool.h>
#include <stdint.h>

struct cmn_cyprus_device_ctx {
    const struct mod_cmn_cyprus_config *config;

    struct cmn_cyprus_cfgm_reg *root;

    /* Number of HN-S (system cache) nodes in the system */
    unsigned int hns_count;

    /* Pointer to list of HN-S nodes for use in CCIX programming */
    uintptr_t *hns_node;

    uint64_t *hns_cache_group;

    /*
     * Internal RN-SAMs. The driver keeps a list of RN-SAM pointers to
     * configure them once the system has been fully discovered and all
     * parameters are known
     */
    unsigned int internal_rnsam_count;
    struct cmn_cyprus_rnsam_reg **internal_rnsam_table;

    /* Count of RN Nodes for the use in CCIX programming */
    unsigned int rnd_count;
    unsigned int rnf_count;
    unsigned int rni_count;

    /* Timer module API */
    struct mod_timer_api *timer_api;

    bool initialized;
};

#endif /* INTERNAL_CMN_CYPRUS_CTX_H */
