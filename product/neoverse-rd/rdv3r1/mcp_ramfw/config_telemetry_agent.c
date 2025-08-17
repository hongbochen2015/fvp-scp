
/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mcp_css_mmap.h>

#include <mod_telemetry_agent.h>

#include <fwk_id.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

#include <fmw_cmsis.h>

#define MHU_SCP_NONSEC_IRQ 84

const struct fwk_module_config config_telemetry_agent = {
    .data =
        &(struct mod_telemetry_agent_config){
            .irq = MHU_SCP_NONSEC_IRQ,
            .recv = MCP_MHU_MCP_SCP_RCV_NS_CLUS0,
            .send = MCP_MHU_MCP_SCP_SND_NS_CLUS0,
        },
};
