/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions for Transport module configuration.
 */

#ifndef PLATFORM_TRANSPORT_H
#define PLATFORM_TRANSPORT_H

/* Transport indices */
enum scp_platform_transport_idx {
    SCP_PLATFORM_TRANSPORT_IDX_PSCI,
    SCP_PLATFORM_TRANSPORT_IDX_ATU,
    SCP_PLATFORM_TRANSPORT_IDX_SYSTEM,
    SCP_PLATFORM_TRANSPORT_IDX_COUNT,
};

#endif /* PLATFORM_TRANSPORT_H */
