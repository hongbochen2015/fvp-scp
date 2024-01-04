/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP Platform Support - Power Management
 */

#include "scp_cfgd_transport.h"
#include "scp_fw_mmap.h"

#include <internal/scp_platform.h>

#include <mod_power_domain.h>
#include <mod_system_power.h>
#include <mod_transport.h>

#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_status.h>

#include <fmw_cmsis.h>

/* SCMI message header format bit field */
#define SCMI_MSG_ID_SHIFT               0
#define SCMI_MSG_ID_WIDTH               8
#define SCMI_MSG_ID_MASK                ((1 << SCMI_MSG_ID_WIDTH) - 1)

#define SCMI_MSG_PROTO_ID_SHIFT         10
#define SCMI_MSG_PROTO_ID_WIDTH         8
#define SCMI_MSG_PROTO_ID_MASK          ((1 << SCMI_MSG_PROTO_ID_WIDTH) - 1)

#define SCMI_MSG_TOKEN_SHIFT            18
#define SCMI_MSG_TOKEN_WIDTH            10
#define SCMI_MSG_TOKEN_MASK             ((1 << SCMI_MSG_TOKEN_WIDTH) - 1)

#define SCMI_MSG_CREATE(_protocol, _msg_id, _token)                            \
        ((((_protocol) & SCMI_MSG_PROTO_ID_MASK) << SCMI_MSG_PROTO_ID_SHIFT) | \
        (((_msg_id) & SCMI_MSG_ID_MASK) << SCMI_MSG_ID_SHIFT) |                \
        (((_token) & SCMI_MSG_TOKEN_MASK) << SCMI_MSG_TOKEN_SHIFT))

#define SCMI_SYS_PWR_PROTO_ID                   0x12
#define SCMI_SYS_PWR_STATE_SET_MSG              0x3

/*! Transport API to send/respond to a message */
const struct mod_transport_firmware_api *transport_api;

/* Module 'power_domain' restricted API pointer */
static struct mod_pd_restricted_api *pd_restricted_api;

/* System shutdown function */
static int platform_shutdown(enum mod_pd_system_shutdown system_shutdown)
{
    int status;
    fwk_id_t rss_transport_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_SCP_PLATFORM,
        SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_RSS);
    fwk_id_t mcp_transport_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
        SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_MCP);
    uint32_t msg_header = SCMI_MSG_CREATE(SCMI_SYS_PWR_PROTO_ID,
        SCMI_SYS_PWR_STATE_SET_MSG, 0);
    uint32_t power_down_mode = (uint32_t)system_shutdown;

    /* Inform RSS prior to MCP in case of shutdown. And for reboot, inform MCP first */
    if (power_down_mode == MOD_PD_SYSTEM_SHUTDOWN) {
        status = transport_api->transmit(rss_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to RSS");
            return status;
        }
	/* TODO: Expect a response from RSS */

        status = transport_api->transmit(mcp_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to MCP");
            return status;
        }
    } else {
        status = transport_api->transmit(mcp_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to MCP");
            return status;
        }
	/* TODO: Expect a response from MCP */

        status = transport_api->transmit(rss_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to RSS");
            return status;
        }
	/* TODO: Expect a response from RSS */
    }

    while (1) {
        __WFI();
    }

    return FWK_E_DEVICE;
}

/* Module 'system_power' driver interface */
const struct mod_system_power_driver_api platform_system_pwr_drv_api = {
    .system_shutdown = platform_shutdown,
};

const void *get_platform_system_power_driver_api(void)
{
    return &platform_system_pwr_drv_api;
}

int platform_power_mgmt_bind(void)
{
    int status;

    /* Bind to RSS transport shutdown channel */
    status = fwk_module_bind(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
            SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_RSS),
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE),
        &transport_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Bind to MCP transport shutdown channel */
    status = fwk_module_bind(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
            SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_MCP),
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE),
        &transport_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return fwk_module_bind(
        fwk_module_id_power_domain,
        mod_pd_api_id_restricted,
        &pd_restricted_api);
}

int init_ap_core(uint8_t core_idx)
{
    bool resp_requested;
    uint32_t pd_state;
    fwk_id_t pd_id;

    pd_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, core_idx);

    /* Notification event at the end of request processing is not required */
    resp_requested = false;

    /* Composite Power Domain state to be set for the AP */
    pd_state = MOD_PD_COMPOSITE_STATE(
        MOD_PD_LEVEL_2, 0, MOD_PD_STATE_ON, MOD_PD_STATE_ON, MOD_PD_STATE_ON);

    return pd_restricted_api->set_state(pd_id, resp_requested, pd_state);
}
