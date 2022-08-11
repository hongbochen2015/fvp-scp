/*
 * Arm SCP/MCP Software
 * Copyright (c) 2020-2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "scp_css_mmap.h"
#include "scp_platform_mhu.h"

#include <mod_mhu2.h>

#include <fwk_element.h>
#include <fwk_id.h>
#include <fwk_module.h>

#include <fmw_cmsis.h>

static const struct fwk_element mhu_element_table[] = {
    [SCP_PLATFORM_MHU_DEVICE_IDX_SCP_AP_S_CLUS0] = {
        .name = "MHU_SCP_AP_S",
        .sub_element_count = 1,
        .data = &((
            struct mod_mhu2_channel_config) {
                .irq = MHU_AP_SEC_IRQ,
                .recv = SCP_MHU_SCP_AP_RCV_S_CLUS0,
                .send = SCP_MHU_SCP_AP_SND_S_CLUS0,
                .channel = 0,
        }),
    },
#if (PLATFORM_VARIANT == 2)
    [SCP_SIDEBAND_MHU_DEVICE_IDX_0] = {
        .name = "MHU_SCP2SCP_0",
        .sub_element_count = 1,
        .data = &((
            struct mod_mhu2_channel_config) {
                .irq = MHU_SCP_SIDEBAND_RECV0_IRQ,
                .recv = SIDEBAND_MHU_SCP_RCV_S_0,
                .send = SIDEBAND_MHU_SCP_SND_S_0,
                .channel = 0,
        }),
    },
    [SCP_SIDEBAND_MHU_DEVICE_IDX_1] = {
        .name = "MHU_SCP2SCP_1",
        .sub_element_count = 1,
       .data = &((
            struct mod_mhu2_channel_config) {
                .irq = MHU_SCP_SIDEBAND_RECV1_IRQ,
                .recv = SIDEBAND_MHU_SCP_RCV_S_1,
                .send = SIDEBAND_MHU_SCP_SND_S_1,
                .channel = 0,
        }),
    },
    [SCP_SIDEBAND_MHU_DEVICE_IDX_2] = {
        .name = "MHU_SCP2SCP_2",
        .sub_element_count = 1,
        .data = &((
            struct mod_mhu2_channel_config) {
                .irq = MHU_SCP_SIDEBAND_RECV2_IRQ,
                .recv = SIDEBAND_MHU_SCP_RCV_S_2,
                .send = SIDEBAND_MHU_SCP_SND_S_2,
                .channel = 0,
        }),
    },
#endif
    [SCP_PLATFORM_MHU_DEVICE_IDX_COUNT] = { 0 },
};

static const struct fwk_element *mhu_get_element_table(fwk_id_t module_id)
{
    return mhu_element_table;
}

const struct fwk_module_config config_mhu2 = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(mhu_get_element_table),
};
