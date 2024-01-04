/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP Platform Support
 */

#ifndef MOD_MCP_PLATFORM_H
#define MOD_MCP_PLATFORM_H

/*!
 * \brief Indices of the interfaces exposed by the module.
 */
enum mod_mcp_platform_api_idx {
    /*! Interface for Transport module */
    MOD_MCP_PLATFORM_API_IDX_TRANSPORT_SIGNAL,

    /*! Number of exposed interfaces */
    MOD_MCP_PLATFORM_API_COUNT
};

#endif /* MOD_MCP_PLATFORM_H */
