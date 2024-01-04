/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP sub-system support.
 */

#ifndef MCP_PLATFORM_H
#define MCP_PLATFORM_H

/* Module context */
struct mcp_platform_ctx {
    /*! Transport API to send/respond to a message */
    const struct mod_transport_firmware_api *transport_api;
};

#endif /* MCP_PLATFORM_H */
