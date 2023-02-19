/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      ATU<-->Transport module interface implementation
 */

#include <internal/atu.h>
#include <internal/atu_transport.h>

#include <mod_atu.h>
#include <mod_timer.h>
#include <mod_transport.h>

#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_status.h>
#include <fwk_string.h>

/* ATU module context */
extern struct mod_atu_ctx atu_ctx;

/* Variable to hold the most recently received response message */
extern struct atu_msg_buffer recv_msg_buffer;

/* Pointer to payload buffer */
extern void *payload_buffer;

/* Pointer to payload buffer_size */
extern size_t payload_buffer_size;

static inline bool check_response_msg(void *unused)
{
    /* Return the flag */
    return atu_ctx.msg_received;
}

int atu_send_msg_set_region(
    struct atu_mapping *map,
    uint8_t *idx,
    uint8_t *roba_list,
    unsigned int roba_count)
{
    enum atu_msg_id msg_id = ATU_MSG_ID_REQ_SET_REGION;
    int status;
    uintptr_t roba_count_offset, roba_list_offset;
    size_t payload_size;

    /*
     * The payload size is calculated based on the size of the translation
     * region info, attributes count and the attributes list.
     *
     * The payload_buffer layout is as follows:
     * |-------------------------------------------------|
     * | map |x| attributes_count |x| list of attributes |
     * |-------------------------------------------------|
     */
    payload_size =
        (sizeof(struct atu_mapping) + (roba_count * sizeof(roba_list[0])) +
         sizeof(roba_count) + ATU_PAYLOAD_BUFFER_RESERVED_BYTES);

    /*
     * Return error if the size of the payload to be sent exceeds the size of
     * the allocated payload buffer.
     */
    if (payload_size > payload_buffer_size) {
        return FWK_E_PARAM;
    }

    /* Copy the requested map info */
    fwk_str_memcpy(payload_buffer, map, sizeof(struct atu_mapping));

    /*
     * Calculate the offset in the payload buffer where the attribute count
     * should be copied to.
     */
    roba_count_offset =
        (uintptr_t)(payload_buffer + sizeof(struct atu_mapping) + 1);

    /* Copy the attribute count */
    fwk_str_memcpy((void *)roba_count_offset, &roba_count, sizeof(roba_count));

    /*
     * Calculate the offset in the payload buffer where the attribute list
     * should be copied to.
     */
    roba_list_offset =
        (uintptr_t)(roba_count_offset + sizeof(unsigned int) + 1);

    /* Iterate through the attribute list and copy it to payload_buffer */
    for (uint8_t i = 0; i < roba_count; i++) {
        fwk_str_memcpy((void *)(roba_list_offset + i), &roba_list[i], 1);
    }

    FWK_LOG_INFO("[ATU] Requesting to configure translation region...\n");

    /*
     * Send the message to the security subsystem firmware and wait
     * for the response message.
     */
    status = atu_send_msg(msg_id, payload_buffer, payload_size);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Clear the flag since the response message is being processed. */
    atu_ctx.msg_received = false;

    /*
     * The requested operation was unsuccessful, if the expected response is
     * not received.
     */
    if (recv_msg_buffer.header != ATU_MSG_ID_REQ_SET_REGION) {
        FWK_LOG_ERR("[ATU] ERROR! Invalid response msg header\n");
        return FWK_E_DATA;
    }

    if ((recv_msg_buffer.payload_size == 0) ||
        (recv_msg_buffer.payload[0] != ATU_MSG_RESPONSE_SUCCESS)) {
        FWK_LOG_ERR("[ATU] ERROR! Invalid response msg payload\n");
        return FWK_E_DATA;
    }

    /*
     * The security subsystem firmware returns the response and the region
     * index for the requested translation region, upon successful mapping.
     * Return this back to the caller.
     */
    fwk_str_memcpy(
        idx,
        &recv_msg_buffer.payload[ATU_RESPONSE_PAYLOAD_REGION_IDX],
        sizeof(uint8_t));

    return status;
}

int atu_send_msg_remove_region(uint8_t region_idx)
{
    enum atu_msg_id msg_id = ATU_MSG_ID_REQ_REMOVE_REGION;
    void *payload = NULL;
    size_t payload_size;
    int status;

    /* Only the region index needs to be sent as the paylod */
    payload = &region_idx;

    payload_size = sizeof(region_idx);

    FWK_LOG_INFO("[ATU] Requesting to remove translation region...\n");

    /*
     * Send message to the security subsystem firmware and wait for the
     * response message.
     */
    status = atu_send_msg(msg_id, payload, payload_size);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Clear the flag since the response message is being processed. */
    atu_ctx.msg_received = false;

    /* Check if the requested operation was successful */
    if ((recv_msg_buffer.header != ATU_MSG_ID_REQ_REMOVE_REGION) ||
        (*recv_msg_buffer.payload != ATU_MSG_RESPONSE_SUCCESS)) {
        return FWK_E_DATA;
    }

    return FWK_SUCCESS;
}

int atu_send_msg(enum atu_msg_id msg_id, void *payload, size_t payload_size)
{
    fwk_id_t ch_id = atu_ctx.config->transport_id;
    uint32_t header = (uint32_t)msg_id;
    bool request_ack = false;
    int status;

    /* Send the request message using transport API */
    status = atu_ctx.transport_api->transmit(
        ch_id, header, payload, payload_size, request_ack);

    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("[ATU] ERROR! Unable to send the request message\n");
        return status;
    }

    /* Wait till a response message is received */
    status = atu_ctx.timer_api->wait(
        atu_ctx.config->timer_id,
        ATU_RESPONSE_WAIT_TIMEOUT_US,
        check_response_msg,
        NULL);

    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("[ATU] ERROR! ATU request timed out\n");
        return FWK_E_TIMEOUT;
    }

    return FWK_SUCCESS;
}

/*
 * Firmware signal API implementation
 */
int signal_error(fwk_id_t unused)
{
    FWK_LOG_ERR("[ATU] ERROR in the received message\n");

    /* Release the transport channel context lock */
    atu_ctx.transport_api->release_transport_channel_lock(
        atu_ctx.config->transport_id);
    return FWK_SUCCESS;
}

int signal_message(fwk_id_t unused)
{
    int status;
    fwk_id_t ch_id = atu_ctx.config->transport_id;

    FWK_LOG_INFO("[ATU] Response received from security subsystem firmware!\n");

    /* Get the message header from transport module */
    status = atu_ctx.transport_api->get_message_header(
        ch_id, &recv_msg_buffer.header);

    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            "[ATU] ERROR! unable to read response: %s\n",
            fwk_status_str(status));
    }

    /* Get the message payload from transport module */
    status = atu_ctx.transport_api->get_payload(
        ch_id, (void *)&recv_msg_buffer.payload, &recv_msg_buffer.payload_size);

    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            "[ATU] ERROR! unable to read response payload: %s\n",
            fwk_status_str(status));
    }

    /*
     * Release the transport channel context lock so that the next message
     * can be processed.
     */
    atu_ctx.transport_api->release_transport_channel_lock(ch_id);

    if (status == FWK_SUCCESS) {
        /* Set the flag to indicate that a new response has been received */
        atu_ctx.msg_received = true;
    }

    return FWK_SUCCESS;
}

const struct mod_transport_firmware_signal_api signal_api = {
    .signal_error = signal_error,
    .signal_message = signal_message,
};
