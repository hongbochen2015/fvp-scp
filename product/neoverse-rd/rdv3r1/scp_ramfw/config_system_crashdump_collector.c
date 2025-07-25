/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <scp_cfgd_transport.h>

#include <mod_system_crashdump_collector.h>
#include <mod_transport.h>

#include <fwk_interrupt.h>
#include <fwk_module.h>

#include <fmw_cmsis.h>

/*
 * System Crashdump Collector configuration
 */
const struct fwk_module_config config_system_crashdump_collector = {
    .data =
        &(struct mod_system_crashdump_collector_config){
            .transport_api_id = FWK_ID_API_INIT(
                FWK_MODULE_IDX_TRANSPORT,
                MOD_TRANSPORT_API_IDX_FIRMWARE),
            .transport_id = FWK_ID_ELEMENT_INIT(
                FWK_MODULE_IDX_TRANSPORT,
                RDN2_TRANSPORT_SCMI_SERVICE_MCP_A2P),
            .watchdog_irq = WDG_RST_RQST_IRQ,
        }
};
