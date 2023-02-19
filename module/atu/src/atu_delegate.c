/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      Delegated ATU management - ATU driver does not manage the ATU directly.
 */

#include <internal/atu.h>
#include <internal/atu_transport.h>

#include <mod_atu.h>
#include <mod_timer.h>
#include <mod_transport.h>

#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_status.h>

/*
 * ATU API implementation
 */
static int atu_add_region(
    const struct atu_region_map *region,
    fwk_id_t atu_device_id,
    uint8_t *region_idx)
{
    uint32_t attributes;
    enum mod_atu_roba_value attribute_value;
    struct atu_device_ctx *device_ctx;
    uint8_t offset;

    /* Return error if region or region index parameters are null pointers */
    if ((region == NULL) || (region_idx == NULL)) {
        return FWK_E_PARAM;
    }

    attributes = region->attributes;

    /* Validate output bus attributes */
    for (int i = MOD_ATU_ROBA_AXPROT0; i < MOD_ATU_ROBA_COUNT; i++) {
        /*
         * Increment offset value by 2 as each attribute is represented by 2
         * bits in the ATUROBA register.
         */
        offset = (i * 2);
        attribute_value = (attributes >> offset) & ATU_ROBA_ATTRIBUTE_MASK;

        /* Check if the attribute is being set to reserved value */
        if (attribute_value == MOD_ATU_ROBA_RESERVED) {
            FWK_LOG_ERR("[ATU] Error! %s cannot be set to reserved"
                "value", atu_roba_name[i]);
            return FWK_E_PARAM;
        }

        /* Check if AxNSE is being set to passthrough */
        if ((offset == ATU_ATUROBA_AXNSE_OFFSET) && (attribute_value ==
            MOD_ATU_ROBA_PASSTHROUGH)) {
            FWK_LOG_ERR("[ATU] Error! AxNSE attribute cannot be set to"
                "passthrough");
            return FWK_E_PARAM;
        }
    }

    device_ctx =
        &atu_ctx.device_ctx_table[fwk_id_get_element_idx(atu_device_id)];

    return atu_send_msg_add_region(region, device_ctx, region_idx);
}

static int atu_remove_region(
    uint8_t region_idx,
    fwk_id_t atu_device_id,
    fwk_id_t requester_id)
{
    struct atu_device_ctx *device_ctx;

    device_ctx =
        &atu_ctx.device_ctx_table[fwk_id_get_element_idx(atu_device_id)];

    return atu_send_msg_remove_region(region_idx, device_ctx, requester_id);
}

const struct mod_atu_api atu_delegate_api = {
    .add_region = atu_add_region,
    .remove_region = atu_remove_region,
};

/*
 * Framework helper functions
 */
static int atu_device_init(fwk_id_t device_id)
{
    struct atu_device_ctx *device_ctx;

    device_ctx =
        &atu_ctx.device_ctx_table[fwk_id_get_element_idx(device_id)];

    device_ctx->atu_api = &atu_delegate_api;

    return FWK_SUCCESS;
}

static int atu_bind(struct atu_device_ctx *device_ctx)
{
    int status;
    fwk_id_t timer_api_id, transport_api_id;

    timer_api_id = FWK_ID_API(FWK_MODULE_IDX_TIMER, MOD_TIMER_API_IDX_TIMER);

    transport_api_id =
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE);

    /* Bind to transport module firmware api */
    status = fwk_module_bind(
        device_ctx->config->transport_id,
        transport_api_id,
        &device_ctx->transport_api);

    if (status != FWK_SUCCESS) {
        return status;
    }

    if ((device_ctx->transport_api->get_secure == NULL) ||
        (device_ctx->transport_api->get_max_payload_size == NULL) ||
        (device_ctx->transport_api->get_message_header == NULL) ||
        (device_ctx->transport_api->get_payload == NULL) ||
        (device_ctx->transport_api->transmit == NULL) ||
        (device_ctx->transport_api->release_transport_channel_lock == NULL)) {
        return FWK_E_DATA;
    }

    /* Bind to timer API */
    status = fwk_module_bind(
        device_ctx->config->timer_id, timer_api_id, &device_ctx->timer_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    if (device_ctx->timer_api->wait == NULL) {
        return FWK_E_DATA;
    }

    return FWK_SUCCESS;
}

static int atu_start(struct atu_device_ctx *device_ctx)
{
    /* Get mailbox size from transport module */
    device_ctx->transport_api->get_max_payload_size(
        device_ctx->config->transport_id, &device_ctx->payload_buffer_size);

    /* Allocate memory for response message buffer */
    device_ctx->recv_msg_buffer.payload =
        fwk_mm_calloc(1, device_ctx->payload_buffer_size);

    return FWK_SUCCESS;
}

/* Pointers to ATU driver module framework handlers */
struct mod_atu_ops mod_atu_delegate_ops = {
    .atu_device_init = atu_device_init,
    .atu_bind = atu_bind,
    .atu_start = atu_start,
};
