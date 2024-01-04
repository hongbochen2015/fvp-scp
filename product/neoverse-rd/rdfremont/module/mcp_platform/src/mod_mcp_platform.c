/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mcp_cfgd_transport.h"
#include "mcp_platform.h"

#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_status.h>

#include <fmw_cmsis.h>

#include <mod_mcp_platform.h>
#include <mod_transport.h>

#define MOD_NAME "[MCP_PLATFORM] "

struct mcp_platform_ctx mcp_platform_ctx;

/* Transport channel identifier. Used for receiving events from SCP */
fwk_id_t transport_id = FWK_ID_ELEMENT_INIT(
    FWK_MODULE_IDX_TRANSPORT,
    MCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN);

/*
 * Framework handlers.
 */
static int mod_mcp_platform_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *unused)
{
    return FWK_SUCCESS;
}

static int mcp_platform_bind(fwk_id_t id, unsigned int round)
{
    int status;

    if (round > 0) {
        return FWK_SUCCESS;
    }

    /* Bind to transport shutdown channel */
    status = fwk_module_bind(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
            MCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN),
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE),
        &mcp_platform_ctx.transport_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return FWK_SUCCESS;
}

/*
 * Transport signal API implementation
 */
static int signal_error(fwk_id_t unused)
{
    FWK_LOG_INFO(MOD_NAME "Error: message to secure agent undelivered!\n");

    mcp_platform_ctx.transport_api->release_transport_channel_lock(
        transport_id);

    return FWK_SUCCESS;
}

static int signal_message(fwk_id_t unused)
{
    uint32_t msg_header, *payload, payload_size;
    int status;

    status = mcp_platform_ctx.transport_api->get_message_header(transport_id,
        &msg_header);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error: Unable to read response message header");
        FWK_LOG_ERR(MOD_NAME "status: %s", fwk_status_str(status));
        return status;
    }

    if (msg_header != 0x4803) {
        FWK_LOG_ERR(MOD_NAME "Error: unrecognised message header");
        return FWK_E_PARAM;
    }

    payload_size = sizeof (payload);
    status = mcp_platform_ctx.transport_api->get_payload(transport_id,
        (void *)&payload, (void *)&payload_size);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error: Unable to read response message");
        FWK_LOG_ERR(MOD_NAME "status: %s", fwk_status_str(status));
        return status;
    }

    mcp_platform_ctx.transport_api->release_transport_channel_lock(
        transport_id);

    switch (*payload) {
    case 0:
        FWK_LOG_INFO(MOD_NAME "System shutting down!");
        break;

    case 1:
        FWK_LOG_INFO(MOD_NAME "System rebooting!");
        break;

    default:
        FWK_LOG_ERR(MOD_NAME "Invalid power mode");
    }

    __WFI();

    return FWK_SUCCESS;
}

const struct mod_transport_firmware_signal_api transport_signal_api = {
    .signal_error = signal_error,
    .signal_message = signal_message,
};

static int mcp_platform_process_bind_request(
    fwk_id_t requester_id,
    fwk_id_t pd_id,
    fwk_id_t api_id,
    const void **api)
{
    enum mod_mcp_platform_api_idx api_id_type;

    api_id_type = (enum mod_mcp_platform_api_idx)fwk_id_get_api_idx(api_id);

    switch (api_id_type) {
    case MOD_MCP_PLATFORM_API_IDX_TRANSPORT_SIGNAL:
        *api = &transport_signal_api;
        break;
    default:
        return FWK_E_PARAM;
    }

    return FWK_SUCCESS;
}

static int mod_mcp_platform_start(fwk_id_t id)
{
    FWK_LOG_INFO(MOD_NAME "MCP RAM firmware initialized");
    return FWK_SUCCESS;
}

const struct fwk_module module_mcp_platform = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .api_count = MOD_MCP_PLATFORM_API_COUNT,
    .init = mod_mcp_platform_init,
    .bind = mcp_platform_bind,
    .process_bind_request = mcp_platform_process_bind_request,
    .start = mod_mcp_platform_start,
};

const struct fwk_module_config config_mcp_platform = { 0 };
