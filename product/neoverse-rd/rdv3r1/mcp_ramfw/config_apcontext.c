/*
 * Arm SCP/MCP Software
 * Copyright (c) 2025, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mcp_css_mmap.h"

#include <mod_apcontext.h>
#include <mod_mcp_platform.h>

#include <fwk_id.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

/*
 * AP Context module configuration
 */
static const struct mod_apcontext_config apcontext_data = {
    .base = MCP_AP_SHARED_NONSECURE_RAM,
    .size = AP_SHARED_SRAM_SIZE,
    .clock_id = FWK_ID_NONE_INIT,
    .platform_notification = {
        .notification_id = FWK_ID_NOTIFICATION_INIT(
            FWK_MODULE_IDX_MCP_PLATFORM,
            MOD_MCP_PLATFORM_NOTIFICATION_IDX_SUBSYS_INITIALIZED),
        .source_id = FWK_ID_MODULE_INIT(
            FWK_MODULE_IDX_MCP_PLATFORM),
    },
};

struct fwk_module_config config_apcontext = {
    .data = &apcontext_data,
};
