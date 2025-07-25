/*
 * Arm SCP/MCP Software
 * Copyright (c) 2025, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mcp_cfgd_mhu3.h"
#include "mcp_css_mmap.h"

#include <mod_mcp_platform.h>
#include <mod_mctp_pcc.h>
#include <mod_mhu3.h>
#include <mod_transport.h>

#include <fwk_element.h>
#include <fwk_id.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

#include <stdint.h>

/* Subsystem initialized notification id (platform notification) */
#define PLATFORM_MCP_NOTIFICATION_ID \
    FWK_ID_NOTIFICATION_INIT( \
        FWK_MODULE_IDX_MCP_PLATFORM, \
        MOD_MCP_PLATFORM_NOTIFICATION_IDX_SUBSYS_INITIALIZED)

static const struct fwk_element transport_element_table[] = {
    [0] = {
        .name = "MCTP_PCC",
        .data = &((
            struct mod_transport_channel_config) {
            .transport_type = MOD_TRANSPORT_CHANNEL_TRANSPORT_TYPE_OUT_BAND,
            .policies = MOD_TRANSPORT_POLICY_INIT_MAILBOX,
            .channel_type = MOD_TRANSPORT_CHANNEL_TYPE_COMPLETER,
            .out_band_mailbox_address = (uintptr_t) MCTP_PCC_PAYLOAD_NS_A2P_BASE,
            .out_band_mailbox_size = MCTP_PCC_PAYLOAD_SIZE,
            .signal_api_id =
                FWK_ID_API_INIT(
                    FWK_MODULE_IDX_MCTP_PCC,
                    MCTP_PCC_BIND_REQ_TRANSPORT_API_IDX),
            .driver_id =
                FWK_ID_SUB_ELEMENT_INIT(
                    FWK_MODULE_IDX_MHU3,
                    MCP_CFGD_MOD_MHU3_EIDX_MCP_AP_NS,
                    0),
            .driver_api_id =
                FWK_ID_API_INIT(
                    FWK_MODULE_IDX_MHU3,
                    MOD_MHU3_API_IDX_TRANSPORT_DRIVER),
            .platform_notification = {
                .notification_id = PLATFORM_MCP_NOTIFICATION_ID,
                .source_id = FWK_ID_MODULE_INIT(
                    FWK_MODULE_IDX_MCP_PLATFORM),
            },
        }),
    },
    [1] = { 0 },
};

static const struct fwk_element *transport_get_element_table(fwk_id_t module_id)
{
    return transport_element_table;
}

const struct fwk_module_config config_transport = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(transport_get_element_table),
};
