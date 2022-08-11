/*
 * Arm SCP/MCP Software
 * Copyright (c) 2020-2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     MHU module device indexes.
 */

#ifndef SCP_PLATFORM_MHU_H
#define SCP_PLATFORM_MHU_H

enum scp_platform_mhu_device_idx {
    SCP_PLATFORM_MHU_DEVICE_IDX_SCP_AP_S_CLUS0,
#if (PLATFORM_VARIANT == 2)
    SCP_SIDEBAND_MHU_DEVICE_IDX_0,
    SCP_SIDEBAND_MHU_DEVICE_IDX_1,
    SCP_SIDEBAND_MHU_DEVICE_IDX_2,
#endif
    SCP_PLATFORM_MHU_DEVICE_IDX_COUNT
};

#endif /* SCP_PLATFORM_MHU_H */
