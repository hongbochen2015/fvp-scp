/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifdef BUILD_HAS_DEBUGGER
#    include <cli.h>
#endif

#include <internal/mod_pldm_fw_int.h>

#include <mod_mctp_fw.h>
#include <mod_pldm.h>
#include <mod_pldm_fw.h>

#include <fwk_core.h>
#include <fwk_log.h>
#include <fwk_mm.h>

#ifdef BUILD_HAS_DEBUGGER
static const char pldm_call[] = "pldm";
static const char pldm_help[] =
    "  Test pldm send platform event message request\n"
    "    Usage: pldm event\n";

static int32_t pldm_f(int32_t argc, char **argv)
{
    uint32_t i = 0;

    if (argc == 1) {
        cli_printf(NONE, "%s\n", pldm_help);
        return FWK_SUCCESS;
    } else if (argc != 2) {
        return FWK_E_PARAM;
    }

    if (cli_strncmp(argv[1], "event", 5) == 0) {
        cli_print("[PLDM FW] Send Platform Event Message Request ... \n");

        return send_pldm_platform_event_message(1, 0);
    } else if (cli_strncmp(argv[1], "cper", 4) == 0) {
        cli_print("[PLDM FW] Send Platform Event Message - CPER ... \n");

        return send_pldm_platform_event_message_cper(1, 0);
    } else if (cli_strncmp(argv[1], "state", 4) == 0) {
        cli_print(
            "[PLDM FW] Send Platform Event Message - State Sensor ... \n");

        return send_pldm_platform_event_message_state_sensor(
            1, 0, PLDM_STATE_SENSOR_ID_HEALTH, 0, 2);
    } else if (cli_strncmp(argv[1], "pdr", 4) == 0) {
        cli_print("[PLDM FW] Send Platform Event Message - PDR change ... \n");

        return send_pldm_platform_event_message_pdr_change(1, 0);
    }

    cli_print("CLI: Invalid command received:\n");
    for (i = 0; i < (uint32_t)argc; i++) {
        cli_printf(NONE, "Parameter %d is %s\n", i, argv[i]);
    }

    return FWK_E_PARAM;
}

cli_command_st pldm_commands[] = { { pldm_call, pldm_help, &pldm_f, false },
                                   { 0, 0, 0, 0 } };
#endif

int send_pldm_platform_event_message(
    uint16_t tid,
    uint32_t data_transfer_handle)
{
    size_t size = 0;
    int rc = 0;
    pldm_platform_api_t *api = NULL;
    pldm_msg_t *request = NULL;
    pldm_message_poll_event_data_t event_data;

    size =
        PLDM_PLATFORM_EVENT_MESSAGE_MIN_REQ_BYTES + PLDM_MSG_POLL_EVENT_LENGTH;
    request = (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + size);

    api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    event_data.format_version = 0x1;
    event_data.event_id = tid;
    event_data.data_transfer_handle = data_transfer_handle;

    rc = api->encode_platform_event_message_req(
        PLDM_INSTANCE_ID,
        0x1,
        tid,
        PLDM_MESSAGE_POLL_EVENT,
        (uint8_t *)&event_data,
        sizeof(pldm_message_poll_event_data_t),
        request,
        size);

    PLDM_ASSERT(rc);

    send_pldm_packet(
        MCTP_FW_BIND_SERIAL_API_IDX, 1, 0, request, PLDM_MSG_HDR_T_SIZE + size);
    fwk_mm_free(request);

    return FWK_SUCCESS;
}

int send_pldm_platform_event_message_cper(
    uint16_t tid,
    uint32_t data_transfer_handle)
{
    size_t size = 0;
    int rc = 0;
    pldm_platform_api_t *api = NULL;
    pldm_msg_t *request = NULL;
    pldm_cper_event_data_firmware_error_record_reference cper_event_data = {
        .format_version = 0x01,
        .format_type = 0x00,
        .event_data_length = sizeof(EFI_COMMON_ERROR_RECORD_HEADER) + sizeof(EFI_ERROR_SECTION_DESCRIPTOR) + sizeof(EFI_FIRMWARE_ERROR_DATA),
        .header = {
            .SignatureStart = 0x52455043, //CPER
            .Revision = 0x00,
            .SignatureEnd = 0xFFFFFFFF,
            .SectionCount = 1,
            .ErrorSeverity = 2,
            .ValidationBits = 3,
            .RecordLength = 232,
            .TimeStamp = {0x15, 0x1E, 0x10, 0x00, 0x19, 0x07, 0x25, 0x20},
            .PlatformID = {0x00},
            .PartitionID = {0x00},
            .CreatorID = {0x00},
            .NotificationType = {0x4e292f96, 0xd843, 0x4a55, {0xa8, 0xc2, 0xd4, 0x81, 0xf2, 0x7e, 0xbe, 0xee}},
            .RecordID = 0x6b8b4567,
            .Flags = 0x04,
            .PersistenceInfo = 0x00,
            .Resv1 = {0x00},
        },
        .section_descriptor = {
            .SectionOffset = 200,
            .SectionLength = sizeof(EFI_FIRMWARE_ERROR_DATA),
            .Revision = 0x202c,
            .SecValidMask = 0x3,
            .Resv1 = 0x00,
            .SectionFlags = 0x53,
            .SectionType = {0x81212a96, 0x09ed, 0x4996, {0x94, 0x71, 0x8d, 0x72, 0x9c, 0x8e, 0x69, 0xed}},
            .FruId = { 0xd56bcc48, 0x0f1d, 0x1894, {0x9b, 0x87, 0x56, 0x29, 0x1f, 0x79, 0x62, 0xad}},
            .Severity = 0x01,
            .FruString = "Arm MCP Firmware",
        },
        .section_data = {
            .ErrorType = 2,
            .Revision = 2,
            .RecordIdGuid = {0xc121d261, 0x1f16, 0x4583, {0x88, 0x48, 0xe8, 0x89, 0xd9, 0x03, 0xbd, 0x19}},
        },
    };

    size = PLDM_PLATFORM_EVENT_MESSAGE_MIN_REQ_BYTES +
        sizeof(pldm_cper_event_data_firmware_error_record_reference);
    request = (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + size);

    api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    rc = api->encode_platform_event_message_req(
        PLDM_INSTANCE_ID,
        0x1,
        tid,
        PLDM_CPER_EVENT,
        (uint8_t *)&cper_event_data,
        sizeof(pldm_cper_event_data_firmware_error_record_reference),
        request,
        size);

    PLDM_ASSERT(rc);

    send_pldm_packet(
        MCTP_FW_BIND_SERIAL_API_IDX, 1, 0, request, PLDM_MSG_HDR_T_SIZE + size);
    fwk_mm_free(request);

    return FWK_SUCCESS;
}

int send_pldm_platform_event_message_state_sensor(
    uint16_t tid,
    uint32_t data_transfer_handle,
    uint16_t sensor_id,
    uint8_t sensor_offset,
    uint8_t sensor_state)
{
    size_t size = 0;
    int rc = 0;
    pldm_platform_api_t *api = NULL;
    pldm_msg_t *request = NULL;
    pldm_event_data_state_sensor_state state_sensor_event_data = {
        .sensor_id = sensor_id,
        .sensor_event_class = PLDM_STATE_SENSOR_STATE,
        .sensor_offset = sensor_offset,
        .event_state = sensor_state,
        .previous_event_state = 0,
    };

    size = PLDM_PLATFORM_EVENT_MESSAGE_MIN_REQ_BYTES +
        sizeof(pldm_event_data_state_sensor_state);
    request = (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + size);

    api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    rc = api->encode_platform_event_message_req(
        PLDM_INSTANCE_ID,
        0x1,
        tid,
        PLDM_SENSOR_EVENT,
        (uint8_t *)&state_sensor_event_data,
        sizeof(pldm_event_data_state_sensor_state),
        request,
        size);

    PLDM_ASSERT(rc);

    send_pldm_packet(
        MCTP_FW_BIND_SERIAL_API_IDX, 1, 0, request, PLDM_MSG_HDR_T_SIZE + size);
    fwk_mm_free(request);

    return FWK_SUCCESS;
}

int send_pldm_platform_event_message_pdr_change(
    uint16_t tid,
    uint32_t data_transfer_handle)
{
    size_t size = 0;
    int rc = 0;
    pldm_platform_api_t *api = NULL;
    pldm_msg_t *request = NULL;
    uint8_t pldmPDRRepositoryChgEvent[2] = { 0, 0 };

    size = PLDM_PLATFORM_EVENT_MESSAGE_MIN_REQ_BYTES +
        sizeof(pldmPDRRepositoryChgEvent);
    request = (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + size);

    api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    rc = api->encode_platform_event_message_req(
        PLDM_INSTANCE_ID,
        0x1,
        tid,
        PLDM_PDR_REPOSITORY_CHG_EVENT,
        (uint8_t *)&pldmPDRRepositoryChgEvent,
        sizeof(pldmPDRRepositoryChgEvent),
        request,
        size);

    PLDM_ASSERT(rc);

    send_pldm_packet(
        MCTP_FW_BIND_SERIAL_API_IDX, 1, 0, request, PLDM_MSG_HDR_T_SIZE + size);
    fwk_mm_free(request);

    return FWK_SUCCESS;
}
