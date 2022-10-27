/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mod_pcid.h>

#include <fwk_module.h>

const struct fwk_module_config config_pcid = {
    .data = &((struct mod_pcid_config) {
        .enabled_pcid_registers = MOD_PCID_REGISTER_PID0
                               | MOD_PCID_REGISTER_PID1
                               | MOD_PCID_REGISTER_PID2
                               | MOD_PCID_REGISTER_PID3
                               | MOD_PCID_REGISTER_PID4
                               | MOD_PCID_REGISTER_CID0
                               | MOD_PCID_REGISTER_CID1
                               | MOD_PCID_REGISTER_CID2
                               | MOD_PCID_REGISTER_CID3,
    })
};
