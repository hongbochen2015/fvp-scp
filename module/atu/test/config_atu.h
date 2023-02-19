/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mod_atu.h>

#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

#define REGION_COUNT             (1)
#define TRANSLATION_WINDOW_COUNT (2)

#define FAKE_ATU_BASE_ADDR UINT32_C(0x50010000)

#define FAKE_ADDR_TRANS_WINDOW0_BASE UINT32_C(0x60000000)
#define FAKE_ADDR_TRANS_WINDOW1_BASE UINT32_C(0xA0000000)

#define DUMMY_REGION_LOG_ADDR FAKE_ADDR_TRANS_WINDOW1_BASE
#define DUMMY_REGION_PHY_ADDR UINT64_C(0x100000000)

static struct atu_tw_config regions[] = {
    [0] = {
        .base = FAKE_ADDR_TRANS_WINDOW0_BASE,
        .size = (1 * FWK_GIB),
    },
    [1] = {
        .base = FAKE_ADDR_TRANS_WINDOW1_BASE,
        .size = (1 * FWK_GIB),
    },
};

uint8_t attributes[] = {
    ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXNSE, MOD_ATU_ROBA_SET_1),
    ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXPROT1, MOD_ATU_ROBA_SET_0),
    ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXPROT0, MOD_ATU_ROBA_SET_1),
};

static const struct fwk_element translation_region_table[] = {
    [0] = {
        .name = "DUMMY_REGION",
        .data = &((
            struct mod_atu_region_config) {
            .log_addr = DUMMY_REGION_LOG_ADDR,
            .phy_addr = DUMMY_REGION_PHY_ADDR,
            .size = (1 * FWK_GIB),
            .attributes_list = attributes,
            .attributes_count = FWK_ARRAY_SIZE(attributes),
        }),
    },
    [1] = {0},
};

static const struct fwk_element *atu_get_region_table(fwk_id_t module_id)
{
    return translation_region_table;
}

struct fwk_module_config config_atu = {
    .data =
        &(struct mod_atu_config){
            .atu_base = FAKE_ATU_BASE_ADDR,
            .num_addr_trans_window = FWK_ARRAY_SIZE(regions),
            .tw_config = regions,
        },
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(atu_get_region_table),
};
