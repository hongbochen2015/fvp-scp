/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Inter-SCP transport channel indexes.
 */

#ifndef SCP_PLATFORM_TRANSPORT_H
#define SCP_PLATFORM_TRANSPORT_H

/* Cross-chip SCP transport channel indices */
enum scp_cross_chip_transport_idx {
    /* 0 is used for SCMI channel between AP & SCP */
    SCP_CROSS_CHIP_TRANSPORT_IDX_0 = 1,
    SCP_CROSS_CHIP_TRANSPORT_IDX_1,
    SCP_CROSS_CHIP_TRANSPORT_IDX_2,
    SCP_TRANSPORT_IDX_COUNT,
};

#endif /* SCP_PLATFORM_TRANSPORT_H */
