/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef ATU_TRANSPORT_INTERNAL_H
#define ATU_TRANSPORT_INTERNAL_H

#include <mod_atu.h>

#include <stddef.h>
#include <stdint.h>

/*! Timeout value for response message wait in microseconds */
#define ATU_RESPONSE_WAIT_TIMEOUT_US (100 * 1000u)

/*! Bit field offset for encoding output bus attribute in the payload */
#define ATU_PAYLOAD_ATTRIBUTE_OFFSET (2u)

/*! Bit field offset for encoding region index in the payload */
#define ATU_PAYLOAD_REGION_IDX_OFFSET (5u)

/*! Array index used to locate the region number in the response payload */
#define ATU_RESPONSE_PAYLOAD_REGION_IDX (1u)

/*! Reserved bytes in the payload buffer */
#define ATU_PAYLOAD_BUFFER_RESERVED_BYTES (2u)

/*! \brief ATU message identifiers */
enum atu_msg_id {
    /*! Request to configure a translation region */
    ATU_MSG_ID_REQ_SET_REGION = 0x1,
    /*! Request to disable a translation region */
    ATU_MSG_ID_REQ_REMOVE_REGION,
    /*! ATU message identifier count */
    ATU_MSG_ID_COUNT,
};

/*! \brief ATU message response */
enum atu_msg_response {
    /*! Requested operation succeeded */
    ATU_MSG_RESPONSE_SUCCESS = 0x1,
    /*! Requested operation failed */
    ATU_MSG_RESPONSE_ERROR,
    /*! ATU message response count */
    ATU_MSG_RESPONSE_COUNT,
};

/*!
 * \brief Buffer to hold the most recently received message
 */
struct atu_msg_buffer {
    /*! \brief Message header */
    uint32_t header;
    /*! \brief Message payload */
    uint32_t *payload;
    /*! \brief Size of the message payload */
    size_t payload_size;
};

/*!
 * \brief Send message to configure a translation region.
 *
 * \param map Pointer to the translation region map info.
 * \param[out] idx Index of the translation region that has been mapped.
 * \param roba_list An array of encoded attribute-value pairs.
 * \param roba_count Number of attributes in the roba_list array.
 *
 * \retval ::FWK_SUCCESS The operation succeeded.
 * \return One of the standard error codes for implementation-defined
 *      errors.
 */
int atu_send_msg_set_region(
    struct atu_mapping *map,
    uint8_t *idx,
    uint8_t *roba_list,
    unsigned int roba_count);

/*!
 * \brief Send message to remove a translation region.
 *
 * \param region_idx Index of the translation region to be removed.
 *
 * \retval ::FWK_SUCCESS The operation succeeded.
 * \return One of the standard error codes for implementation-defined
 *      errors.
 */
int atu_send_msg_remove_region(uint8_t region_idx);

/*!
 * \brief Send the message using transport module and wait till a response
 *        is received.
 *
 * \param msg_id Message identifier to be used as message header.
 * \param payload Pointer to the payload to be sent.
 * \param payload_size Size of the payload to be sent.
 *
 * \retval ::FWK_SUCCESS The operation succeeded.
 * \return One of the standard error codes for implementation-defined
 *      errors.
 */
int atu_send_msg(enum atu_msg_id msg_id, void *payload, size_t payload_size);

#endif /* ATU_TRANSPORT_INTERNAL_H */
