/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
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
#include <mod_telemetry_agent.h>

#include <fwk_core.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>

#define MOD_NAME "[PLDM_FW]: "

/*
 * spaces from the left most end of the terminal to the right most end of the
 * terminal for right alignment
 */
#define ALIGN_SIZE 48

/*
 * wrapper macro over FWK_LOG_INFO. Use this macro to align and format spacing
 * __VA_ARGS__ by ALIGN_SIZE. This macro can keep all parameters right aligned
 */
#define FWK_LOG_INFO_ALIGN_P1(fmt, ...) \
    FWK_LOG_INFO(fmt, ALIGN_SIZE - strlen(fmt), __VA_ARGS__)

/*
 * wrapper macro over FWK_LOG_INFO. Use this macro to align and format spacing
 * __VA_ARGS__ by ALIGN_SIZE. This macro can additionally take one parameter to
 * the left and still keep the remaining parameters right aligned
 */
#define FWK_LOG_INFO_ALIGN_P2(fmt, p1, ...) \
    FWK_LOG_INFO(fmt, p1, ALIGN_SIZE - strlen(fmt), __VA_ARGS__)

/*
 * simple hash with 1 byte right shifted pldm_type (at 1'st byte position)
 * followed by command in the 0'th byte position.
 */
#define PLDM_HASH(type, cmd) \
    (uint16_t)((cmd | (type << BITS_PER_BYTE)) & 0xFFFF)

/* global object definitions */
static pldm_fw_ctx_t pldm_fw_ctx;
extern pldm_fw_terminus_ctx_t pldm_fw_mcp_ctx;

extern file_t fd_table[MAX_FD];
extern uint8_t crashdump_ptr[];
uint8_t *telemetry_ptr = NULL;

#ifdef BUILD_HAS_DEBUGGER
extern cli_command_st pldm_commands[];
#endif

/* pldm requests and response needs to travel down the pldm<->mctp stack before
 * it reaches the corresponding terminal for decoding and preocessing. This api
 * helps in pushing packets down the stack.
 */
int send_pldm_packet(
    uint32_t bus,
    bool tag_owner,
    uint8_t msg_tag,
    pldm_msg_t *pkt,
    size_t size)
{
    uint8_t mctp_msg_type = MCTP_MSG_TYPE_PLDM;

    pldm_fw_elem_ctx_t *elem_ctx =
        &pldm_fw_ctx.elem_ctx_table[PLDM_FW_BIND_MCTP_FW_API_IDX];

    /* Call mctp_fw api to send packet */
    GET_MCTP_FW_API(elem_ctx)->mctp_fw_receive_from_app_layer(
        bus, tag_owner, msg_tag, &mctp_msg_type, pkt, size);

    return FWK_SUCCESS;
}

/* returns the elements ctx */
pldm_fw_elem_ctx_t *pldm_fw_get_elem_ctx(unsigned int elem_id)
{
    return &pldm_fw_ctx.elem_ctx_table[elem_id];
}

/*
 * returns pldm request field which indicates if the packet is a request or
 * response
 */
uint8_t get_pldm_request(pldm_msg_t *msg)
{
    return msg->hdr.request;
}

/*
 * Returns a simple hash. This hash would later be used for finding out the
 * proper PLDM command that needs to be handled.
 */
uint16_t pldm_get_hash(pldm_msg_t *pldm_req)
{
    uint8_t command = pldm_req->hdr.command;
    uint8_t type = pldm_req->hdr.type;

    return PLDM_HASH(type, command);
}

/* prints out data received from responder as part of discovery */
void pldm_fw_terminus_info(pldm_fw_terminus_ctx_t *ctx)
{
    pldm_info_t *info = NULL;
    version_t *version = NULL;
    receiver_ev_state_t *ev_state = NULL;
    uint8_t *v = NULL;
    pdr_info_t *pdr_info = NULL;

    ev_state = &ctx->receiver_ev_state;

    FWK_LOG_INFO(MOD_NAME "\n");
    FWK_LOG_INFO_ALIGN_P1(MOD_NAME "pldm tid: %*lu", (uint32_t)ctx->tid);
    FWK_LOG_INFO_ALIGN_P1(
        MOD_NAME "pldm type count: %*lu", (uint32_t)ctx->types_count);

    FWK_LOG_INFO_ALIGN_P1(
        MOD_NAME "global enable: %*lu", (uint32_t)ev_state->global_enable);
    FWK_LOG_INFO_ALIGN_P1(
        MOD_NAME "receiver addr: %*lu", (uint32_t)ev_state->receiver_addr);
    FWK_LOG_INFO_ALIGN_P1(
        MOD_NAME "heartbeat timer: %*lu", (uint32_t)ev_state->heartbeat_timer);
    FWK_LOG_INFO_ALIGN_P1(
        MOD_NAME "transport protocol type: %*lu",
        (uint32_t)ev_state->transport_protocol_type);

    for (size_t i = 0; i < ctx->types_count; i++) {
        info = &ctx->pldm_info[i];
        FWK_LOG_INFO_ALIGN_P1(MOD_NAME "pldm type: %*lu", (uint32_t)info->type);
        FWK_LOG_INFO_ALIGN_P1(
            MOD_NAME "version count: %*lu", (uint32_t)info->version_count);

        for (size_t j = 0; j < info->version_count; j++) {
            version = &info->version[j];
            v = (uint8_t *)&version->version;

            FWK_LOG_INFO_ALIGN_P2(
                MOD_NAME "version[%u] : %*x.%x.%x.%x",
                j,
                (int)v[0],
                (int)v[1],
                (int)v[2],
                (int)v[3]);

            FWK_LOG_INFO_ALIGN_P1(
                MOD_NAME "commands count: %*lu",
                (uint32_t)version->commands_count);

            for (size_t k = 0; k < version->commands_count; k++) {
                FWK_LOG_INFO_ALIGN_P2(
                    MOD_NAME "command[%u]: %*lu",
                    k,
                    (uint32_t)version->commands[k]);
            }
        }
    }

    pdr_info = &ctx->pdr_info;
    for (size_t i = 0; i < pdr_info->idx; i++) {
        FWK_LOG_INFO(MOD_NAME "pdr [%lu]: ", (uint32_t)i);
        for (size_t j = 0; j < pdr_info->pdr[i].sz; j++)
            FWK_LOG_INFO_ALIGN_P1(
                MOD_NAME "%*lu ", (uint32_t)pdr_info->pdr[i].p[j]);
    }
}

/* pldm unsupport packet processing */
/* api to process pldm unsupport request packets */
void pldm_response_unsupport(
    pldm_msg_t *pldm_req,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr)
{
    int rc;

    pldm_base_api_t *pldm_base_api;
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    *resp_len_ptr = PLDM_MSG_T_SIZE;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_cc_only_resp(
        pldm_req->hdr.instance_id,
        pldm_req->hdr.type,
        pldm_req->hdr.command,
        PLDM_ERROR_UNSUPPORTED_PLDM_CMD,
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm set version packet processing */
/* api to process pldm base get tid request packets */
void handle_pldm_set_tid_req(
    pldm_msg_t *pldm_req,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;

    pldm_base_api_t *pldm_base_api;
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    ctx->tid = pldm_req->payload[0];

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE + PLDM_SET_TID_RESP_BYTES;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_cc_only_resp(
        pldm_req->hdr.instance_id,
        pldm_req->hdr.type,
        pldm_req->hdr.command,
        completion_code,
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get version packet processing */
/* api to process pldm base get tid request packets */
void handle_pldm_get_tid_req(
    pldm_msg_t *pldm_req,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t tid = ctx->tid;
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;

    pldm_base_api_t *pldm_base_api;
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_tid_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_get_tid_resp(
        pldm_req->hdr.instance_id, completion_code, tid, *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* api to process pldm base get tid response packets */
void handle_pldm_get_tid_resp(
    pldm_msg_t *pldm_resp,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    pldm_base_api_t *pldm_base_api;
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    /* decode response packet */
    int rc = pldm_base_api->decode_get_tid_resp(
        pldm_resp, sizeof(pldm_get_tid_resp_t), &completion_code, &ctx->tid);

    PLDM_ASSERT(rc);
}

/* pldm set event receiver packet processing */
/* api to process pldm set event receiver request packet */
void handle_pldm_set_event_receiver_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ev_gen_ctx)
{
    uint8_t event_message_global_enable;
    uint8_t transport_protocol_type;
    uint8_t event_receiver_address_info = 0x08;
    uint8_t completion_code = PLDM_SUCCESS;
    uint8_t instance_id = PLDM_INSTANCE_ID;
    uint16_t heartbeat_timer = 0;
    int rc;

    receiver_ev_state_t *ev_state;
    pldm_platform_api_t *pldm_platform_api;

    /* get pldm_base_api type using GET_*_API macro */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    rc = pldm_platform_api->decode_set_event_receiver_req(
        pldm_req,
        PLDM_SET_EVENT_RECEIVER_REQ_BYTES,
        &event_message_global_enable,
        &transport_protocol_type,
        &event_receiver_address_info,
        &heartbeat_timer);

    PLDM_ASSERT(rc);

    /*
     * ctx object passed into this function is that of the event generator.
     * Therefor rather than retrieving information from the context, event
     * receiver ctx is saved into the ev_gen_ctx object.
     */
    ev_state = &ev_gen_ctx->receiver_ev_state;
    ev_state->global_enable = event_message_global_enable;
    ev_state->transport_protocol_type = transport_protocol_type;
    ev_state->receiver_addr = event_receiver_address_info;
    ev_state->heartbeat_timer = heartbeat_timer;

    /* set_event_receiver response packets don't have any additional payload */
    *resp_len_ptr = PLDM_MSG_T_SIZE;
    *pldm_resp_ptr = fwk_mm_calloc(1, *resp_len_ptr);

    rc = pldm_platform_api->encode_set_event_receiver_resp(
        instance_id, completion_code, *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get event receiver packet processing */
/* api to process pldm get event receiver request packet */
void handle_pldm_get_event_receiver_req(
    pldm_msg_t *pldm_req,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ev_gen_ctx)
{
    receiver_ev_state_t *ev_state;
    pldm_platform_api_t *pldm_platform_api;
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;
    struct pldm_get_event_receiver_resp event_receiver_info;
    size_t payload_length = 0;

    /* get pldm_base_api type using GET_*_API macro */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(struct pldm_get_event_receiver_resp);
    *pldm_resp_ptr = fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* get ev_state */
    ev_state = &ev_gen_ctx->receiver_ev_state;
    event_receiver_info.completion_code = completion_code;
    event_receiver_info.transport_protocol_type =
        ev_state->transport_protocol_type;
    event_receiver_info.event_receiver_address.mctp_eid =
        ev_state->receiver_addr;

    /* encode response packet */
    rc = pldm_platform_api->encode_get_event_receiver_resp(
        pldm_req->hdr.instance_id,
        &event_receiver_info,
        *pldm_resp_ptr,
        &payload_length);

    PLDM_ASSERT(rc);
}

/* api to process pldm set event receiver response packet */
void handle_pldm_set_event_receiver_resp(
    pldm_msg_t *pldm_resp,
    size_t resp_len,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code;
    int rc;

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm_base_api type using GET_*_API macro */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    rc = pldm_platform_api->decode_set_event_receiver_resp(
        pldm_resp, resp_len, &completion_code);

    /* Make sure that both rc and completion code are valid */
    PLDM_ASSERT(rc & completion_code);
}

/* pldm get pldm types packet processing */
/* api to process pldm base get pldm types request packets */
void handle_pldm_get_pldm_types_req(
    pldm_msg_t *pldm_req,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_ptr_len,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;

    bitfield8_t types[PLDM_TYPES_COUNT];
    pldm_info_t *info;
    pldm_base_api_t *pldm_base_api;

    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    memset(&types[0], 0, sizeof(types));

    for (size_t i = 0; i < ctx->types_count; i++) {
        /*
         * encode supported types the particular terminus supports to types
         * object
         */
        info = &ctx->pldm_info[i];
        types[info->type / BITS_PER_BYTE].byte |=
            (1 << info->type % BITS_PER_BYTE);
    }

    /* populate size for response packet and allocate memory */
    *resp_ptr_len = PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_types_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_ptr_len);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_get_types_resp(
        pldm_req->hdr.instance_id, completion_code, &types[0], *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* api to process pldm base get pldm types response packets */
void handle_pldm_get_pldm_types_resp(
    pldm_msg_t *pldm_resp,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;

    bitfield8_t types[PLDM_TYPES_COUNT];
    pldm_base_api_t *pldm_base_api;

    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    memset(&types[0], 0, sizeof(types));

    /* decode response packet */
    rc = pldm_base_api->decode_get_types_resp(
        pldm_resp, sizeof(pldm_get_types_resp_t), &completion_code, &types[0]);

    PLDM_ASSERT(rc);

    /* Find out the number of types supported using the first pass */
    int k = 0;
    for (size_t i = 0; i < PLDM_TYPES_COUNT; i++) {
        if (types[i].byte != 0) {
            for (size_t j = 0; j < BITS_PER_BYTE; j++) {
                if (types[i].byte & (1 << j)) {
                    k++;
                }
            }
        }
    }

    /* allocate region according the number of types the responder supports */
    ctx->types_count = k;
    ctx->pldm_info = fwk_mm_calloc(k, sizeof(pldm_info_t));

    MM_ASSERT(ctx->pldm_info);

    /*
     * During the second pass populate the newly allocated region with the types
     * that are supported
     */
    k = 0;
    for (size_t i = 0; i < PLDM_TYPES_COUNT; i++) {
        if (types[i].byte != 0) {
            for (size_t j = 0; j < BITS_PER_BYTE; j++) {
                if (types[i].byte & (1 << j)) {
                    ctx->pldm_info[k++].type = i * PLDM_TYPES_COUNT + j;
                }
            }
        }
    }
}

/* pldm get version packet processing */
/* api to process pldm base get version request packets */
void handle_pldm_get_version_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t transfer_opflag;
    uint8_t type;
    uint8_t transfer_flag = PLDM_START_AND_END;
    uint8_t completion_code = PLDM_SUCCESS;
    uint32_t transfer_handle;
    uint32_t next_transfer_handle = 1;
    int rc;

    pldm_base_api_t *pldm_base_api;
    pldm_info_t *info;

    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    ver32_t *version = NULL;

    /* decode request packet */
    rc = pldm_base_api->decode_get_version_req(
        pldm_req,
        PLDM_GET_VERSION_REQ_BYTES,
        &transfer_handle,
        &transfer_opflag,
        &type);

    PLDM_ASSERT(rc);

    for (size_t i = 0; i < ctx->types_count; i++) {
        if (ctx->pldm_info[i].type == type) {
            info = &ctx->pldm_info[i];
            // TODO add support for multipart versions
            version = &info->version[0].version;
        }
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_version_resp_t) + sizeof(ver32_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_get_version_resp(
        pldm_req->hdr.instance_id,
        completion_code,
        next_transfer_handle,
        transfer_flag,
        version,
        sizeof(ver32_t),
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* api to process pldm base get version response packets */
void handle_pldm_get_version_resp(
    pldm_msg_t *pldm_resp,
    size_t resp_len,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code;
    uint8_t transfer_flag;
    uint32_t next_transfer_handle;
    int rc;

    pldm_info_t *info;
    ver32_t *version;
    pldm_base_api_t *pldm_base_api;

    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    info = &ctx->pldm_info[ctx->idx];

    info->version_count = 1;
    info->version = fwk_mm_calloc(info->version_count, sizeof(version_t));

    MM_ASSERT(info->version);

    info->idx = 0;
    version = &info->version[info->idx].version;

    /* decode response packet */
    rc = pldm_base_api->decode_get_version_resp(
        pldm_resp,
        resp_len,
        &completion_code,
        &next_transfer_handle,
        &transfer_flag,
        version);

    PLDM_ASSERT(rc);
}

/* pldm get commands packet processing */
/* api to process pldm base get commands request packets */
void handle_pldm_get_commands_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t type;
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;

    ver32_t version;
    ver32_t any_version = { 0xFF, 0xFF, 0xFF, 0xFF };
    bitfield8_t commands[32];
    pldm_base_api_t *pldm_base_api;
    pldm_info_t *info;
    version_t *ver;

    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    memset(&commands[0], 0, sizeof(commands));

    /* decode request packet */
    rc = pldm_base_api->decode_get_commands_req(
        pldm_req, PLDM_GET_COMMANDS_REQ_BYTES, &type, &version);

    PLDM_ASSERT(rc);

    /* Fetch the commands supported at ctx */
    for (size_t i = 0; i < ctx->types_count; i++) {
        info = &ctx->pldm_info[i];
        if (info->type == type) {
            // Any version - 0xFF 0xFF 0xFF 0xFF
            if (memcmp(&any_version, &version, sizeof(ver32_t)) == 0) {
                ver = &info->version[0];
                for (size_t k = 0; k < ver->commands_count; k++) {
                    commands[ver->commands[k] / BITS_PER_BYTE].byte |=
                        (1 << ver->commands[k] % BITS_PER_BYTE);
                }
            } else {
                for (size_t j = 0; j < info->version_count; j++) {
                    ver = &info->version[j];
                    if (memcmp(&ver->version, &version, sizeof(ver32_t)) == 0) {
                        for (size_t k = 0; k < ver->commands_count; k++) {
                            commands[ver->commands[k] / BITS_PER_BYTE].byte |=
                                (1 << ver->commands[k] % BITS_PER_BYTE);
                        }
                    }
                }
            }
        }
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_commands_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_base_api->encode_get_commands_resp(
        pldm_req->hdr.instance_id,
        completion_code,
        &commands[0],
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* api to process pldm base get commands response packets */
void handle_pldm_get_commands_resp(
    pldm_msg_t *pldm_resp,
    size_t resp_len,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code;
    uint8_t *commands_ptr = NULL;
    uint8_t *commands_count = NULL;
    uint8_t version_idx;
    int rc;

    bitfield8_t commands[32];
    pldm_base_api_t *pldm_base_api = NULL;
    pldm_info_t *info;

    /* pre-set ctx and related pointers */
    info = &ctx->pldm_info[ctx->idx];
    version_idx = info->idx;

    /* get pldm base api to access required api */
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    memset(&commands[0], 0, sizeof(commands));

    /* decode response packet */
    rc = pldm_base_api->decode_get_commands_resp(
        pldm_resp,
        PLDM_GET_COMMANDS_RESP_BYTES,
        &completion_code,
        &commands[0]);

    /* update ctx with commands count */
    commands_count = &info->version[version_idx].commands_count;

    /*
     * find number of commands that are supported for this particular version of
     * pldm_type
     */
    *commands_count = 0;
    for (size_t i = 0; i < 32; i++) {
        if (commands[i].byte != 0) {
            for (size_t j = 0; j < BITS_PER_BYTE; j++) {
                if (commands[i].byte & (1 << j)) {
                    (*commands_count)++;
                }
            }
        }
    }

    /* allocate memory to hold these commands */
    commands_ptr = fwk_mm_calloc(*commands_count, sizeof(uint8_t));

    MM_ASSERT(commands_ptr);

    /* populate commands to allocated region */
    int k = 0;
    for (size_t i = 0; i < 32; i++) {
        if (commands[i].byte != 0) {
            for (size_t j = 0; j < 8; j++) {
                if (commands[i].byte & (1 << j)) {
                    commands_ptr[k++] = i * PLDM_TYPES_COUNT + j;
                }
            }
        }
    }

    /* assign pointer back to requester ctx */
    info->version[version_idx].commands = commands_ptr;

    PLDM_ASSERT(rc);

    /*
     * increment version idx to indicate that we are done with getting commands
     * for this particular version
     */
    ctx->pldm_info[ctx->idx].idx++;

    if ((ctx->pldm_info[ctx->idx].idx) >=
        ctx->pldm_info[ctx->idx].version_count) {
        /* get commands is the last state/command as part of discovery. It is
         * mandatory to increment the idx if there are no more versions
         * supported under this particular type to indicate that it is safe to
         * proceed to the next pldm type if any.
         */
        ctx->idx++;
    }
}

/* pldm get pdr packet processing */
/* api to process pldm_platform get_pdr request packets */
void handle_pldm_get_pdr_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t *record_data;
    uint8_t transfer_op_flag;
    /* Start and end of transfer */
    uint8_t transfer_flag = PLDM_START_AND_END;
    /* we don't have a CRC engine to do this. Add in a dummy value */
    uint8_t transfer_crc = 0xFF;
    uint16_t request_cnt;
    uint16_t record_chg_num;
    uint32_t record_hndl;
    uint32_t data_transfer_hndl;
    uint32_t next_record_hndl;
    uint32_t next_data_transfer_hndl = 0x0;
    uint32_t resp_cnt;

    int rc;

    pldm_platform_api_t *pldm_platform_api;
    pldm_pdr_api_t *pldm_pdr_api;

    /* get pldm pdr api to access required fps */
    pldm_pdr_api =
        GET_PLDM_PDR_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_PDR_API_IDX));
    /* get pldm platform api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm pdr request */
    rc = pldm_platform_api->decode_get_pdr_req(
        pldm_req,
        PLDM_GET_PDR_REQ_BYTES,
        &record_hndl,
        &data_transfer_hndl,
        &transfer_op_flag,
        &request_cnt,
        &record_chg_num);

    PLDM_ASSERT(rc);

    /* find appropriate pdr from pdr repo */
    pldm_pdr_api->pldm_pdr_find_record(
        ctx->pdr_info.repo,
        record_hndl,
        &record_data,
        &resp_cnt,
        &next_record_hndl);

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + PLDM_GET_PDR_MIN_RESP_BYTES + resp_cnt;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* form get_pdr response to send to the requesting terminus */
    rc = pldm_platform_api->encode_get_pdr_resp(
        pldm_req->hdr.instance_id,
        PLDM_SUCCESS,
        next_record_hndl,
        next_data_transfer_hndl,
        transfer_flag,
        (uint16_t)resp_cnt,
        record_data,
        transfer_crc,
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* api to process pldm_platform get_pdr response packets */
void handle_pldm_get_pdr_resp(
    pldm_msg_t *pldm_resp,
    size_t resp_len,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t idx;
    uint8_t completion_code;
    uint32_t next_record_hndl;
    uint32_t next_data_transfer_hndl;
    uint8_t transfer_flag;
    uint16_t resp_cnt;
    uint8_t transfer_crc;
    int rc;

    pdr_info_t *pdr_info;

    pdr_info = &ctx->pdr_info;
    idx = pdr_info->idx;

    if (idx >= PLDM_MAX_PDR) {
        return;
    }

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm base api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    pdr_info->pdr[idx].sz =
        ((pldm_get_pdr_resp_t *)pldm_resp->payload)->response_count;

    pdr_info->pdr[idx].p = (uint8_t *)fwk_mm_calloc(1, pdr_info->pdr[idx].sz);

    MM_ASSERT(pdr_info->pdr[idx].p);

    /* decode get_pdr response and store in ctx object */
    rc = pldm_platform_api->decode_get_pdr_resp(
        pldm_resp,
        PLDM_GET_PDR_MIN_RESP_BYTES + pdr_info->pdr[idx].sz,
        &completion_code,
        &next_record_hndl,
        &next_data_transfer_hndl,
        &transfer_flag,
        &resp_cnt,
        pdr_info->pdr[idx].p,
        pdr_info->pdr[idx].sz,
        &transfer_crc);

    PLDM_ASSERT(rc);

    ctx->pdr_info.idx++;
}

/* pldm get state sensor reading packet processing */
/* api to process pldm_platform get state sensor reading request packets */
void handle_pldm_get_state_sensor_reading_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint16_t sensor_id = 0;
    bitfield8_t rearm_event_state;
    uint8_t reserved;
    int rc;
    get_sensor_state_field field;
    uint32_t size;

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm platform api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm get sensor reading request */
    rc = pldm_platform_api->decode_get_state_sensor_readings_req(
        pldm_req,
        PLDM_GET_STATE_SENSOR_READINGS_REQ_BYTES,
        &sensor_id,
        &rearm_event_state,
        &reserved);

    PLDM_ASSERT(rc);

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_state_sensor_readings_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* TODO: state sensor reading */
    rc = state_sensor_dispatch_call(
        SENSOR_HANDLE_OPERATION_GET, sensor_id, &field, &size);
    if (rc != 0) {
        PLDM_ASSERT(rc);
    }

    /* form get_state_sensor_reading response to send to the requesting terminus
     */
    rc = pldm_platform_api->encode_get_state_sensor_readings_resp(
        pldm_req->hdr.instance_id, PLDM_SUCCESS, size, &field, *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get state effecter states packet processing */
/* api to process pldm_platform get state effecter states request packets */
void handle_pldm_get_state_effecter_states_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint16_t effecter_id = 0;
    pldm_get_state_effecter_states_resp_t resp_fields;
    int rc;
    uint32_t size;

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm platform api to access required api */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm get state effecter states request */
    rc = pldm_platform_api->decode_get_state_effecter_states_req(
        pldm_req, PLDM_GET_STATE_EFFECTER_STATES_MIN_RESP_BYTES, &effecter_id);

    PLDM_ASSERT(rc);

    /* TODO : Handle State Effecter states */
    memset(&resp_fields, 0, sizeof(resp_fields));

    rc = state_effecter_dispatch_call(
        SENSOR_HANDLE_OPERATION_GET, effecter_id, (void *)&resp_fields, &size);
    if (rc != 0) {
        FWK_LOG_DEBUG("Effecter ID %d not support\n", effecter_id);
        resp_fields.completion_code = PLDM_PLATFORM_INVALID_EFFECTER_ID;
        resp_fields.comp_effecter_count = 1;
        resp_fields.field[0].effecter_op_state =
            EFFECTER_OPER_STATE_UNAVAILABLE;
        resp_fields.field[0].pending_state = 0;
        resp_fields.field[0].present_state = 0;
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE +
        PLDM_GET_STATE_EFFECTER_STATES_MIN_RESP_BYTES +
        PLDM_GET_EFFECTER_STATE_FIELD_SIZE * resp_fields.comp_effecter_count;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* form get_state_effecter_states response to send to the requesting
     * terminus
     */
    rc = pldm_platform_api->encode_get_state_effecter_states_resp(
        pldm_req->hdr.instance_id,
        &resp_fields,
        *pldm_resp_ptr,
        *resp_len_ptr - PLDM_MSG_HDR_T_SIZE);

    PLDM_ASSERT(rc);
}

/* pldm set state effecter states packet processing */
/* api to process pldm_platform set state effecter states request packets */
void handle_pldm_set_state_effecter_states_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint16_t effecter_id = 0;
    uint32_t composite_effecter_count = 0;
    set_effecter_state_field fields[8];
    int rc;
    uint8_t cc = PLDM_SUCCESS;

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm platform api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm set state effecter states request */
    rc = pldm_platform_api->decode_set_state_effecter_states_req(
        pldm_req,
        req_len - PLDM_MSG_HDR_T_SIZE,
        &effecter_id,
        (uint8_t *)&composite_effecter_count,
        &fields[0]);

    PLDM_ASSERT(rc);

    /* TODO : Handle State Effecter states */
    rc = state_effecter_dispatch_call(
        SENSOR_HANDLE_OPERATION_SET,
        effecter_id,
        (void *)&fields[0],
        &composite_effecter_count);
    if (rc != 0) {
        cc = PLDM_PLATFORM_INVALID_EFFECTER_ID;
        FWK_LOG_DEBUG("Effecter ID %d not support\n", effecter_id);
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + PLDM_SET_STATE_EFFECTER_STATES_RESP_BYTES;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* form set_state_effecter_states response to send to the requesting
     * terminus
     */
    rc = pldm_platform_api->encode_set_state_effecter_states_resp(
        pldm_req->hdr.instance_id, cc, *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get sensor reading packet processing */
/* api to process pldm_platform get_sensor reading request packets */
void handle_pldm_get_sensor_reading_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t resp_cnt = 0;
    uint64_t sensor_value = 0;
    uint32_t sensor_size = 0;
    uint16_t sensor_id = 0;
    bool8_t rearm_event_state = 0;
    int rc;

    pldm_platform_api_t *pldm_platform_api;

    /* get pldm platform api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm get sensor reading request */
    rc = pldm_platform_api->decode_get_sensor_reading_req(
        pldm_req,
        PLDM_GET_SENSOR_READING_REQ_BYTES,
        &sensor_id,
        &rearm_event_state);
    PLDM_ASSERT(rc);

    /* TODO: Design Sensor Reading per System Design */
    rc = numeric_sensor_dispatch_call(
        SENSOR_HANDLE_OPERATION_GET, sensor_id, &sensor_value, &sensor_size);
    if (rc != 0) {
        PLDM_ASSERT(rc);
    }

    resp_cnt = sensor_size - 1;

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_sensor_reading_resp_t) + resp_cnt;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* form get_pdr response to send to the requesting terminus */
    rc = pldm_platform_api->encode_get_sensor_reading_resp(
        pldm_req->hdr.instance_id,
        PLDM_SUCCESS,
        sensor_size,
        PLDM_SENSOR_ENABLED,
        PLDM_NO_EVENT_GENERATION,
        PLDM_SENSOR_NORMAL,
        PLDM_SENSOR_NORMAL,
        PLDM_SENSOR_NORMAL,
        (uint8_t *)&sensor_value,
        *pldm_resp_ptr,
        sizeof(pldm_get_sensor_reading_resp_t) + resp_cnt);

    PLDM_ASSERT(rc);
}

/* pldm poll for platform event packet processing */
/* api to process pldm_platform poll for platform event request packets */
void handle_pldm_poll_for_platform_event_message(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    pldm_platform_api_t *pldm_platform_api;
    uint8_t format_version;
    uint8_t transfer_operation_flag;
    uint32_t data_transfer_handle;
    uint16_t event_id_to_acknowledge;
    int rc;

    /* get pldm platform api to access required fps */
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode pldm get sensor reading request */
    rc = pldm_platform_api->decode_poll_for_platform_event_message_req(
        pldm_req,
        PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE_REQ_BYTES,
        &format_version,
        &transfer_operation_flag,
        &data_transfer_handle,
        &event_id_to_acknowledge);

    PLDM_ASSERT(rc);

    static uint8_t event_data[EVENT_MAX_SIZE];
    static uint16_t event_id = 0;
    static uint32_t event_size = 0;
    static uint32_t checksum = 0;
    static uint8_t event_class = 0;

    uint8_t transfer_flag = PLDM_START;
    uint8_t completion_code = PLDM_SUCCESS;
    uint16_t xfer_id = 0;
    uint32_t max_xfer_size = (pldm_fw_mcp_ctx.event_terminus_max_buffer_size >
                              pldm_fw_mcp_ctx.event_receiver_max_buffer_size) ?
        pldm_fw_mcp_ctx.event_receiver_max_buffer_size :
        pldm_fw_mcp_ctx.event_terminus_max_buffer_size;
    uint32_t xfer_size = 0;
    uint32_t next_data_transfer_handle = 0;
    size_t payload_length = 0;

    switch (transfer_operation_flag) {
    case PLDM_ACKNOWLEDGEMENT_ONLY:
        if (pldm_fw_mcp_ctx.event_queue.length > 0) {
            xfer_id = 0xffff;
        } else {
            xfer_id = 0;
        }

        if (event_id == event_id_to_acknowledge) {
            event_id = 0; // mark event_data is empty
            completion_code = PLDM_SUCCESS;
        } else {
            completion_code = PLDM_PLATFORM_EVENT_ID_NOT_VALID;
        }

        data_transfer_handle = 0;
        next_data_transfer_handle = 0;
        xfer_size = 0;
        payload_length += PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE_MIN_RESP_BYTES;
        break;

    case PLDM_GET_FIRSTPART:
        if (event_id == 0) {
            event_queue_get(
                event_data, &event_size, &event_id, &event_class, &checksum);
        }

        if (event_id == 0) {
            // Empty Queue
            xfer_id = event_id;
            payload_length +=
                PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE_MIN_RESP_BYTES;
        } else {
            // Get first event in queue
            if (event_size >= max_xfer_size) {
                transfer_flag = PLDM_START;
                xfer_size = max_xfer_size;
            } else {
                transfer_flag = PLDM_START_AND_END;
                xfer_size = event_size;
                // Need checksum at start_and_end op
                payload_length += sizeof(checksum);
            }

            xfer_id = event_id;
            data_transfer_handle = 0;
            next_data_transfer_handle = xfer_size;
            payload_length +=
                (PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE_RESP_BYTES + xfer_size);
        }
        break;

    case PLDM_GET_NEXTPART:
    default:
        transfer_flag = PLDM_MIDDLE;
        xfer_id = event_id;
        if (event_id_to_acknowledge != 0xffff) {
            completion_code = PLDM_PLATFORM_EVENT_ID_NOT_VALID;
            xfer_size = 0;
            data_transfer_handle = 0;
            next_data_transfer_handle = 0;
            break;
        }

        if (event_id == 0x0 || data_transfer_handle > event_size) {
            completion_code = PLDM_PLATFORM_INVALID_DATA_TRANSFER_HANDLE;
            xfer_size = 0;
            data_transfer_handle = 0;
            next_data_transfer_handle = 0;
            break;
        }

        xfer_size = event_size - data_transfer_handle;
        if (xfer_size > max_xfer_size) {
            xfer_size = max_xfer_size;
        }
        next_data_transfer_handle = data_transfer_handle + xfer_size;
        payload_length +=
            (PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE_RESP_BYTES + xfer_size);

        if ((xfer_size + sizeof(checksum)) <= max_xfer_size) {
            transfer_flag = PLDM_END;
            payload_length += sizeof(checksum);
        }
        break;
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE + payload_length;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    rc = pldm_platform_api->encode_poll_for_platform_event_message_resp(
        pldm_req->hdr.instance_id,
        completion_code,
        ctx->tid,
        xfer_id,
        next_data_transfer_handle,
        transfer_flag,
        event_class,
        xfer_size,
        &event_data[data_transfer_handle],
        checksum,
        *pldm_resp_ptr,
        payload_length);

    PLDM_ASSERT(rc);
}

void handle_pldm_platform_event_message_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    uint8_t format_version;
    uint8_t tid;
    uint8_t event_class;
    uint8_t *event_data;
    uint32_t event_data_size = 0;
    size_t event_data_offset;
    uint8_t status;
    uint8_t *sensor_event_class = NULL;
    int rc;
    uint32_t crc32_calc;

    pldm_platform_api_t *pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));
    pldm_utils_api_t *pldm_utils_api =
        GET_PLDM_UTILS_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_UTILS_API_IDX));

    /* decode request packet */
    rc = pldm_platform_api->decode_platform_event_message_req(
        pldm_req,
        req_len - PLDM_MSG_HDR_T_SIZE,
        &format_version,
        &tid,
        &event_class,
        &event_data_offset);

    PLDM_ASSERT(rc);

    // TODO: Format version
    // TODO: tid

    // Log event message
    event_data = (uint8_t *)&pldm_req->payload[0] + event_data_offset;
    switch (event_class) {
    case PLDM_SENSOR_EVENT:
        // TODO : Check if numeric / state sensor event by SensorEventClass
        sensor_event_class = (uint8_t *)event_data + 2;
        if (*sensor_event_class == 0x1) { // StatSensorState
            event_data_size = sizeof(pldm_event_data_state_sensor_state);
        } else if (*sensor_event_class == 0x2) { // NumericSensorState
            // TODO: data size for int8/uint8, int16/uint16 and int32/uint32
            event_data_size =
                sizeof(pldm_event_data_numeric_sensor_state_uint8);
        }
        break;
    case PLDM_CPER_EVENT:
        event_data_size =
            sizeof(pldm_cper_event_data_firmware_error_record_reference);
        break;
    default:
        event_data_size = 0;
        FWK_LOG_ERR("Unsupporteed PLDM Event Class.");
        break;
    };

    crc32_calc = pldm_utils_api->crc32(event_data, event_data_size);
    event_queue_put(event_data, event_data_size, event_class, crc32_calc);

    /* encode response packet */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_platform_event_message_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_alloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    completion_code = PLDM_SUCCESS;
    status = PLDM_EVENT_LOGGED;
    rc = pldm_platform_api->encode_platform_event_message_resp(
        pldm_req->hdr.instance_id, completion_code, status, *pldm_resp_ptr);

    PLDM_ASSERT(rc);

    // Send a PLDM event to notify receiver
    struct fwk_event event;
    event = (struct fwk_event){
        .target_id = fwk_module_id_pldm_fw,
        .source_id = fwk_module_id_pldm_fw,
        .id = FWK_ID_EVENT_INIT(
            FWK_MODULE_IDX_PLDM_FW, PLDM_FW_EVENT_IDX_PLDM_EVENT_MESSAGE),
    };

    rc = fwk_put_event(&event);
    PLDM_ASSERT(rc);
}

void handle_pldm_platform_event_message_resp(
    pldm_msg_t *pldm_resp,
    size_t resp_len)
{
    uint8_t completion_code = PLDM_SUCCESS;
    uint8_t status = PLDM_EVENT_NO_LOGGING;
    pldm_platform_api_t *pldm_platform_api;

    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode response packet */
    int rc = pldm_platform_api->decode_platform_event_message_resp(
        pldm_resp, resp_len, &completion_code, &status);

    PLDM_ASSERT(rc);
}

/* pldm event message buffer packet processing */
/* api to process pldm platform event message buffer request packets */
void handle_pldm_event_message_buffer_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    int rc;
    uint16_t max_buffer_size = 0;

    pldm_platform_api_t *pldm_platform_api;
    pldm_platform_api = GET_PLDM_PLATFORM_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_PLATFORM_API_IDX));

    /* decode request packet */
    rc = pldm_platform_api->decode_event_message_buffer_size_req(
        pldm_req, PLDM_EVENT_MESSAGE_BUFFER_SIZE_REQ_BYTES, &max_buffer_size);

    PLDM_ASSERT(rc);

    /* update event state */
    ctx->event_receiver_max_buffer_size = max_buffer_size;

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_event_message_buffer_size_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_platform_api->encode_event_message_buffer_size_resp(
        pldm_req->hdr.instance_id,
        completion_code,
        ctx->event_terminus_max_buffer_size,
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get fru record table metadata processing */
/* api to process pldm get fru record table metadata request packets */
void handle_pldm_get_fru_record_table_metadata(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    int rc = 0;
    pldm_fru_api_t *pldm_fru_api;
    pldm_fru_api =
        GET_PLDM_FRU_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_FRU_API_IDX));

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_MSG_HDR_T_SIZE + sizeof(pldm_get_fru_record_table_metadata_resp_t);
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_fru_api->encode_get_fru_record_table_metadata_resp(
        pldm_req->hdr.instance_id, // instance id
        PLDM_SUCCESS, // CompleteCode
        0x01,
        0x00, // major and minor version
        0 /* SetFruRecorTable not support */,
        get_fru_record_table_size(), // FruTableLength
        1, // Total number of Record Set Identifier
        1, // Total number of records
        0x01020304, // Checksum
        *pldm_resp_ptr);

    PLDM_ASSERT(rc);
}

/* pldm get fru record table processing */
/* api to process pldm get fru record table request packets */
void handle_pldm_get_fru_record_table(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t completion_code = PLDM_SUCCESS;
    uint32_t data_transfer_handle = 0;
    uint8_t transfer_operation_flag = 0;
    int rc = 0;
    const uint8_t *fru_record_table = NULL;
    int fru_record_table_size = 0;
    pldm_get_fru_record_table_resp_t *resp;
    int ret = 0;

    pldm_fru_api_t *pldm_fru_api;
    pldm_fru_api =
        GET_PLDM_FRU_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_FRU_API_IDX));

    /* decode request packet */
    rc = pldm_fru_api->decode_get_fru_record_table_req(
        pldm_req,
        req_len - PLDM_MSG_HDR_T_SIZE,
        &data_transfer_handle,
        &transfer_operation_flag);

    PLDM_ASSERT(rc);

    /* get fru record information */
    fru_record_table = get_fru_record_table_data();
    fru_record_table_size = get_fru_record_table_size();

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_MSG_HDR_T_SIZE +
        sizeof(pldm_get_fru_record_table_resp_t) - 1 + fru_record_table_size;
    *pldm_resp_ptr = (pldm_msg_t *)fwk_mm_calloc(1, *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_fru_api->encode_get_fru_record_table_resp(
        pldm_req->hdr.instance_id,
        completion_code,
        0,
        PLDM_START_AND_END,
        *pldm_resp_ptr);

    /* Fru Record Table */
    resp = (pldm_get_fru_record_table_resp_t *)(*pldm_resp_ptr)->payload;
    memcpy(
        resp->fru_record_table_data, fru_record_table, fru_record_table_size);
    ret += fru_record_table_size;

    PLDM_ASSERT(rc);
}

void handle_pldm_base_multipart_receive_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    uint8_t pldm_type;
    uint8_t transfer_operation;
    uint32_t transfer_ctx;
    uint32_t transfer_handle;
    uint32_t section_offset;
    uint32_t section_length;

    uint8_t completion_code = PLDM_SUCCESS;
    uint32_t data_length_bytes = MULTIPART_RECEIVE_MAX_BTYES -
        PLDM_BASE_MULTIPART_RECEIVE_RESP_MIN_BYTES;
    uint32_t transfer_crc = 0xFF11FF11;

    uint8_t *buffer = NULL;
    uint8_t *file_ptr = NULL;
    uint64_t file_size = 0;
    uint32_t data_size = 0;

    pldm_base_api_t *pldm_base_api;
    pldm_base_api =
        GET_PLDM_BASE_API(pldm_fw_get_elem_ctx(PLDM_FW_BIND_BASE_API_IDX));

    /* decode request packet */
    int rc = pldm_base_api->decode_multipart_receive_req(
        pldm_req,
        sizeof(pldm_multipart_receive_req_t),
        &pldm_type,
        &transfer_operation,
        &transfer_ctx,
        &transfer_handle,
        &section_offset,
        &section_length);

    PLDM_ASSERT(rc);

    // Only support PLDM File Transfer
    if (pldm_type != PLDM_FILE) {
        FWK_LOG_ERR(MOD_NAME "PLDM type not support for multipart receive");
        return;
    }

    // fileDescriptor
    if (transfer_ctx >= MAX_FD) {
        FWK_LOG_ERR(MOD_NAME "PLDM Error File Descriptor");
        return;
    }

    switch (fd_table[transfer_ctx].file_identifier) {
    case PLDM_FILE_IDENTIFIER_TELEMETRY:
        file_ptr = telemetry_ptr;
        numeric_sensor_dispatch_call(
            SENSOR_HANDLE_OPERATION_GET,
            PLDM_COMPACT_NUMERIC_SENSOR_ID_TELEMETRY_FILE_SIZE,
            &file_size,
            &data_size);
        break;
    case PLDM_FILE_IDENTIFIER_CRASHDUMP:
        file_ptr = crashdump_ptr;
        numeric_sensor_dispatch_call(
            SENSOR_HANDLE_OPERATION_GET,
            PLDM_COMPACT_NUMERIC_SENSOR_ID_CRASHDUMP_FILE_SIZE,
            &file_size,
            &data_size);
        break;
    default:
        FWK_LOG_ERR(MOD_NAME "PLDM Unsupport File Identifier");
        return;
    }

    // start from 0
    if ((section_offset + section_length) > file_size) {
        FWK_LOG_ERR(MOD_NAME "PLDM Section offset and length over file size");
        FWK_LOG_ERR(
            MOD_NAME "Section offset %lu, length %lu",
            section_offset,
            section_length);
        return;
    }

    if (transfer_operation == PLDM_XFER_FIRST_PART) {
        fd_table[transfer_ctx].transfer_flag = PLDM_START;
        fd_table[transfer_ctx].sendingBytes = 0;
        fd_table[transfer_ctx].next_data_transfer_handle++;
    } else if (transfer_operation == PLDM_XFER_NEXT_PART) {
        if (fd_table[transfer_ctx].next_data_transfer_handle !=
            transfer_handle) {
            fd_table[transfer_ctx].next_data_transfer_handle = 0;
            fd_table[transfer_ctx].transfer_flag = 0;
            fd_table[transfer_ctx].sendingBytes = 0;
            FWK_LOG_ERR(
                MOD_NAME
                "PLDM data handle doesn't match (%lu : %lu). Reset all state.",
                fd_table[transfer_ctx].next_data_transfer_handle,
                transfer_handle);
            return;
        }

        if ((data_length_bytes + fd_table[transfer_ctx].sendingBytes) >=
            file_size) {
            data_length_bytes = file_size - fd_table[transfer_ctx].sendingBytes;
            fd_table[transfer_ctx].transfer_flag = PLDM_END;
            fd_table[transfer_ctx].next_data_transfer_handle = 0;
        } else {
            fd_table[transfer_ctx].transfer_flag = PLDM_MIDDLE;
            fd_table[transfer_ctx].next_data_transfer_handle++;
        }
    } else if (transfer_operation == PLDM_XFER_COMPLETE) {
        fd_table[transfer_ctx].next_data_transfer_handle = 0;
        fd_table[transfer_ctx].transfer_flag = PLDM_ACKNOWLEDGEMENT_ONLY;
        fd_table[transfer_ctx].sendingBytes = 0;
        data_length_bytes = 0;
        FWK_LOG_INFO(MOD_NAME "PLDM Acknowledge");
    } else {
        FWK_LOG_ERR(
            MOD_NAME "transfer_operation not support for multipart receive");
        return;
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr =
        PLDM_BASE_MULTIPART_RECEIVE_RESP_MIN_BYTES + data_length_bytes;

    if (transfer_operation != PLDM_XFER_COMPLETE) {
        buffer = (file_ptr + fd_table[transfer_ctx].sendingBytes);
        FWK_LOG_DEBUG(MOD_NAME "telemetry offset: %p", buffer);
    } else {
        buffer = (uint8_t *)&data_length_bytes;
        data_length_bytes = 0;
    }

    if (fd_table[transfer_ctx].transfer_flag == PLDM_END ||
        fd_table[transfer_ctx].transfer_flag == PLDM_START_AND_END) {
        *resp_len_ptr += sizeof(uint32_t); // Include CRC
    }

    *pldm_resp_ptr =
        (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    pldm_multipart_receive_resp_t resp_data;

    resp_data.completion_code = completion_code;
    resp_data.transfer_flag = fd_table[transfer_ctx].transfer_flag;
    resp_data.next_transfer_handle =
        fd_table[transfer_ctx].next_data_transfer_handle;
    resp_data.data.ptr = buffer;
    resp_data.data.length = data_length_bytes;

    rc = pldm_base_api->encode_base_multipart_receive_resp(
        pldm_req->hdr.instance_id,
        &resp_data,
        transfer_crc,
        *pldm_resp_ptr,
        resp_len_ptr);

    PLDM_ASSERT(rc);
    *resp_len_ptr += PLDM_MSG_HDR_T_SIZE;
    fd_table[transfer_ctx].sendingBytes += data_length_bytes;
}

void handle_pldm_file_transfer_open_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    int rc;
    int fd;
    pldm_file_df_open_req_t req;
    pldm_file_df_open_resp_t resp;

    pldm_file_transfer_api_t *pldm_file_transfer_api;
    pldm_file_transfer_api = GET_PLDM_FILE_TRANSFER_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_FILE_TRANSFER_API_IDX));

    /* decode pldm file transfer dfopen request */
    rc = pldm_file_transfer_api->decode_pldm_file_df_open_req(
        pldm_req, PLDM_DF_OPEN_REQ_BYTES, &req);

    PLDM_ASSERT(rc);

    (void)req.file_attribute;

    fd = get_available_file_table();
    if (fd == -1) {
        FWK_LOG_ERR(MOD_NAME "Cannot get file descriptor");
        PLDM_ASSERT(fd);
    }

    fd_table[fd].file_identifier = req.file_identifier;
    fd_table[fd].file_used = true;

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_DF_OPEN_RESP_BYTES;
    *pldm_resp_ptr =
        (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    resp.completion_code = PLDM_SUCCESS;
    resp.file_descriptor = fd;

    /* encode response packet */
    rc = pldm_file_transfer_api->encode_pldm_file_df_open_resp(
        pldm_req->hdr.instance_id, &resp, *pldm_resp_ptr, resp_len_ptr);

    PLDM_ASSERT(rc);

    *resp_len_ptr += PLDM_MSG_HDR_T_SIZE;
}

void handle_pldm_file_transfer_close_req(
    pldm_msg_t *pldm_req,
    size_t req_len,
    pldm_msg_t **pldm_resp_ptr,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    int rc;
    pldm_file_df_close_req_t req;
    pldm_file_df_close_resp_t resp;

    telemetry_agent_api_t *telemetry_agent_api;
    telemetry_agent_api = GET_TELEMETRY_AGENT_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX));

    pldm_file_transfer_api_t *pldm_file_transfer_api;
    pldm_file_transfer_api = GET_PLDM_FILE_TRANSFER_API(
        pldm_fw_get_elem_ctx(PLDM_FW_BIND_FILE_TRANSFER_API_IDX));

    /* decode pldm file transfer dfclose request */
    rc = pldm_file_transfer_api->decode_pldm_file_df_close_req(
        pldm_req, PLDM_DF_CLOSE_REQ_BYTES, &req);

    PLDM_ASSERT(rc);

    if (req.file_descriptor < MAX_FD) {
        fd_table[req.file_descriptor].file_used = false;
        fd_table[req.file_descriptor].file_identifier = 0;
        resp.completion_code = PLDM_SUCCESS;

        // Check ZeroLength request
        if (req.df_close_options.bits.bit0) {
            telemetry_agent_api->set_telemetry_payload_length(0);
        }
    } else {
        resp.completion_code = PLDM_FILE_CC_INVALID_FILE_DESCRIPTOR;
    }

    /* populate size for response packet and allocate memory */
    *resp_len_ptr = PLDM_DF_CLOSE_RESP_BYTES;
    *pldm_resp_ptr =
        (pldm_msg_t *)fwk_mm_calloc(1, PLDM_MSG_HDR_T_SIZE + *resp_len_ptr);

    MM_ASSERT(*pldm_resp_ptr);

    /* encode response packet */
    rc = pldm_file_transfer_api->encode_pldm_file_df_close_resp(
        pldm_req->hdr.instance_id, &resp, *pldm_resp_ptr, resp_len_ptr);
    PLDM_ASSERT(rc);

    *resp_len_ptr += PLDM_MSG_HDR_T_SIZE;
}

/*
 * implements request - response framework (From here on rr fwk). rr fwk helps
 * identify a received packet to be either a request or a response. Once
 * identified, they are passed onto their corresponding handlers. For request
 * packets, a well formed response packet is expected at the end of processing.
 * This response packet is layer passed onto the transport layer to carry on
 * with pldm transactions.
 */
void process_pldm_packet(
    pldm_msg_t *pldm_packet,
    size_t len,
    pldm_msg_t **pldm_resp_ptr,
    uint16_t hash,
    size_t *resp_len_ptr,
    pldm_fw_terminus_ctx_t *ctx)
{
    switch (hash) {
    case PLDM_HASH(PLDM_BASE, PLDM_SET_TID):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_set_tid_req(
                pldm_packet, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_BASE, PLDM_GET_TID):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_tid_req(
                pldm_packet, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_get_tid_resp(pldm_packet, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_SET_EVENT_RECEIVER):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_set_event_receiver_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_set_event_receiver_resp(pldm_packet, len, ctx);
        }
        break;

    case PLDM_HASH(PLDM_BASE, PLDM_GET_PLDM_TYPES):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_pldm_types_req(
                pldm_packet, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_get_pldm_types_resp(pldm_packet, ctx);
        }
        break;

    case PLDM_HASH(PLDM_BASE, PLDM_GET_PLDM_VERSION):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_version_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_get_version_resp(pldm_packet, len, ctx);
        }
        break;

    case PLDM_HASH(PLDM_BASE, PLDM_GET_PLDM_COMMANDS):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_commands_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_get_commands_resp(pldm_packet, len, ctx);
        }
        break;

    case PLDM_HASH(PLDM_BASE, PLDM_MULTIPART_RECEIVE):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_base_multipart_receive_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_GET_PDR):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_pdr_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_get_pdr_resp(pldm_packet, len, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_GET_SENSOR_READING):

        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_sensor_reading_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_GET_STATE_SENSOR_READINGS):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_state_sensor_reading_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_GET_STATE_EFFECTER_STATES):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_state_effecter_states_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_SET_STATE_EFFECTER_STATES):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_set_state_effecter_states_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_POLL_FOR_PLATFORM_EVENT_MESSAGE):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_poll_for_platform_event_message(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_PLATFORM_EVENT_MESSAGE):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_platform_event_message_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        } else {
            handle_pldm_platform_event_message_resp(pldm_packet, len);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_GET_EVENT_RECEIVER):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_event_receiver_req(
                pldm_packet, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_PLATFORM, PLDM_EVENT_MESSAGE_BUFFER_SIZE):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_event_message_buffer_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_FRU, PLDM_GET_FRU_RECORD_TABLE_METADATA):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_fru_record_table_metadata(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_FRU, PLDM_GET_FRU_RECORD_TABLE):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_get_fru_record_table(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_FILE, PLDM_FILE_CMD_DF_OPEN):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_file_transfer_open_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    case PLDM_HASH(PLDM_FILE, PLDM_FILE_CMD_DF_CLOSE):
        if (pldm_resp_ptr != NULL) {
            handle_pldm_file_transfer_close_req(
                pldm_packet, len, pldm_resp_ptr, resp_len_ptr, ctx);
        }
        break;

    default:
        FWK_LOG_INFO(MOD_NAME "PLDM_ERROR_UNSUPPORTED_PLDM_CMD");
        if (pldm_resp_ptr != NULL) {
            pldm_response_unsupport(pldm_packet, pldm_resp_ptr, resp_len_ptr);
        }
        break;
    }
}

/* receive's data from transport layer and processes it accordingly */
static void pldm_fw_receive_from_transport_layer(
    void *data,
    void *pldm_packet,
    size_t len)
{
    uint8_t request;
    uint16_t hash;
    size_t size = 0;
    pldm_msg_t *pldm_resp = NULL;
    pldm_msg_t *msg = (pldm_msg_t *)pldm_packet;
    char *buf = (char *)pldm_packet;
    uint32_t *bus = (uint32_t *)data;

    request = get_pldm_request(pldm_packet);
    hash = pldm_get_hash(pldm_packet);

    (void)msg;
    (void)buf;

#if FWK_LOG_LEVEL < FWK_LOG_LEVEL_INFO
    FWK_LOG_INFO(MOD_NAME "Request : %d from %ld", msg->hdr.request, *bus);
    FWK_LOG_INFO(MOD_NAME "Instance_id : %d ", msg->hdr.instance_id);
    FWK_LOG_INFO(MOD_NAME "Type : %d ", msg->hdr.type);
    FWK_LOG_INFO(MOD_NAME "Ver : %d ", msg->hdr.header_ver);
    FWK_LOG_INFO(MOD_NAME "Command : %d ", msg->hdr.command);

    FWK_LOG_DEBUG(MOD_NAME "Rx Len : %d ", len);
    for (size = 0; size < len; size++) {
        FWK_LOG_DEBUG("Rx: 0x%02x ", buf[size]);
    }
#endif

    /*
     * If the received packet is a request, pass the response pointer and
     * response len pointers along to the handling api. The handlers would
     * process the request, take the corresponding action and populates the
     * response and response length pointers. These are then pushed to the
     * transport layer.
     *
     * If the received packet is a response, it could be passed on directly with
     * no addtional fields.
     * */
    if (request == PLDM_REQUEST) {
        process_pldm_packet(
            pldm_packet, len, &pldm_resp, hash, &size, &pldm_fw_mcp_ctx);
        send_pldm_packet(*bus, 0, 0, pldm_resp, size);

        fwk_mm_free(pldm_resp);
    } else {
        process_pldm_packet(
            pldm_packet, len, NULL, hash, &size, &pldm_fw_mcp_ctx);
    }
}

/* pldm_fw_api_t definition for valid functions exposed */
static const pldm_fw_api_t mod_pldm_fw_api = {
    .pldm_fw_receive_from_transport_layer =
        pldm_fw_receive_from_transport_layer,
};

/* apis exposed by this module would be shared via bind request */
static int pldm_fw_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    switch (fwk_id_get_api_idx(api_id)) {
    case PLDM_FW_BIND_REQ_API_IDX:
        *api = &mod_pldm_fw_api;
        break;

    default:
        return FWK_E_PARAM;
    }
    return FWK_SUCCESS;
}

/* start off pldm handshakes starting from discovery */
static int pldm_fw_start(fwk_id_t id)
{
    int status;
    uint32_t index;
    size_t telemetry_size = 0;

    if (fwk_id_is_type(id, FWK_ID_TYPE_ELEMENT) &&
        fwk_id_get_element_idx(id) == PLDM_FW_BIND_BASE_API_IDX) {
        pldm_fw_elem_ctx_t *elem_ctx =
            &pldm_fw_ctx.elem_ctx_table[PLDM_FW_BIND_PDR_API_IDX];

        /*
         * mcp needs to be initialized first as bmc init would start off the
         * discovery.
         */
        mcp_init(GET_PLDM_PDR_API(elem_ctx));

        ///* get telemetry_agent shared memory region */
        telemetry_agent_api_t *telemetry_agent_api;
        telemetry_agent_api = GET_TELEMETRY_AGENT_API(
            pldm_fw_get_elem_ctx(PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX));
        status = telemetry_agent_api->get_telemetry_shmti(
            &telemetry_ptr, &telemetry_size);
        if (status != FWK_SUCCESS)
            FWK_LOG_ERR(
                MOD_NAME "Get telemetry_agent shared memory region failed");

        FWK_LOG_INFO(
            MOD_NAME "telemetry_agent shared memory region : %p",
            telemetry_ptr);
        FWK_LOG_INFO(
            MOD_NAME "telemetry_agent shared memory size : %zu",
            telemetry_size);

#ifdef BUILD_HAS_DEBUGGER
        // Debugger command
        for (index = 0; pldm_commands[index].command != 0; index++) {
            status = cli_command_register(pldm_commands[index]);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(MOD_NAME "Debugger command register failed.");
                return status;
            }
        }
#endif
    }

    return FWK_SUCCESS;
}

/* pldm_fw binds with other modules within this api */
static int pldm_fw_bind(fwk_id_t id, unsigned int round)
{
    int status = FWK_SUCCESS;
    pldm_fw_elem_ctx_t *elem_ctx;

    if (round == 0 && fwk_id_is_type(id, FWK_ID_TYPE_ELEMENT)) {
        elem_ctx = pldm_fw_get_elem_ctx(fwk_id_get_element_idx(id));

        switch (fwk_id_get_element_idx(id)) {
        /* bind to pldm_base spec - required for most of discovery */
        case PLDM_FW_BIND_BASE_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_BASE_API(elem_ctx)));
            break;

        /* bind to mctp fw to get fp for pushing data to mctp layer */
        case PLDM_FW_BIND_MCTP_FW_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_MCTP_FW_API(elem_ctx)));
            break;

        /* bind to telemetry_agent */
        case PLDM_FW_BIND_TELEMETRY_AGENT_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_TELEMETRY_AGENT_API(elem_ctx)));
            break;

        case PLDM_FW_BIND_PLATFORM_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_PLATFORM_API(elem_ctx)));
            break;

        case PLDM_FW_BIND_PDR_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_PDR_API(elem_ctx)));
            break;

        case PLDM_FW_BIND_FRU_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_FRU_API(elem_ctx)));
            break;

        case PLDM_FW_BIND_UTILS_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_UTILS_API(elem_ctx)));
            break;

        case PLDM_FW_BIND_FILE_TRANSFER_API_IDX:
            status = fwk_module_bind(
                elem_ctx->pldm_fw_config->driver_id,
                elem_ctx->pldm_fw_config->driver_api_id,
                &(GET_PLDM_FILE_TRANSFER_API(elem_ctx)));
            break;

        default:
            return FWK_E_HANDLER;
        }

        if (status != FWK_SUCCESS) {
            return FWK_E_HANDLER;
        }
        elem_ctx->driver_id = elem_ctx->pldm_fw_config->driver_id;
    }
    return status;
}

/* pldm_fw module init */
static int pldm_fw_init(
    fwk_id_t module_id,
    unsigned int elem_count,
    const void *config)
{
    pldm_fw_ctx.data = (struct pldm_fw_data *)config;

    pldm_fw_ctx.elem_ctx_table =
        fwk_mm_calloc(elem_count, sizeof(pldm_fw_ctx.elem_ctx_table[0]));

    MM_ASSERT(pldm_fw_ctx.elem_ctx_table);

    if (pldm_fw_ctx.elem_ctx_table == NULL) {
        return FWK_E_NOMEM;
    }

    pldm_fw_ctx.elem_count = elem_count;
    return FWK_SUCCESS;
}

/* pldm_fw element init */
static int pldm_fw_elem_init(
    fwk_id_t elem_id,
    unsigned int unused,
    const void *data)
{
    pldm_fw_elem_ctx_t *elem_ctx;

    elem_ctx = &pldm_fw_ctx.elem_ctx_table[fwk_id_get_element_idx(elem_id)];
    elem_ctx->pldm_fw_config = (pldm_fw_elem_config_t *)data;
    elem_ctx->id = elem_id;

    return FWK_SUCCESS;
}

static int pldm_fw_process_event(
    const struct fwk_event *event,
    struct fwk_event *resp)
{
    int rc = 0;
    switch (fwk_id_get_event_idx(event->id)) {
    case PLDM_FW_EVENT_IDX_PLDM_EVENT_MESSAGE:
        rc = send_pldm_platform_event_message(1, 0);
        if (rc != FWK_SUCCESS) {
            FWK_LOG_ERR(
                MOD_NAME "Sending pldm platform event message failed : %d.",
                rc);
        }
        return FWK_SUCCESS;
    case PLDM_FW_EVENT_IDX_PLDM_EVENT_CRASHDUMP:
        /* Store system crashdump log */
        memcpy(
            (void *)crashdump_ptr,
            (void *)pldm_fw_ctx.data->crashdump_addr,
            pldm_fw_ctx.data->crashdump_size);

        /* Send out health state event */
        rc = send_pldm_platform_event_message_state_sensor(
            1, 0, PLDM_STATE_SENSOR_ID_HEALTH, 0, 2);
        FWK_LOG_ERR(MOD_NAME "Sending pldm platform event crashdump : %d.", rc);

        return FWK_SUCCESS;
    default:
        FWK_LOG_ERR(
            MOD_NAME "Invalid event request: %s.", FWK_ID_STR(event->id));
        return FWK_E_PARAM;
    }
}

/* module description */
const struct fwk_module module_pldm_fw = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .init = pldm_fw_init,
    .api_count = PLDM_FW_BIND_REQ_API_IDX_COUNT,
    .event_count = PLDM_FW_EVENT_IDX_COUNT,
    .element_init = pldm_fw_elem_init,
    .bind = pldm_fw_bind,
    .start = pldm_fw_start,
    .process_bind_request = pldm_fw_process_bind_request,
    .process_event = pldm_fw_process_event,
};
