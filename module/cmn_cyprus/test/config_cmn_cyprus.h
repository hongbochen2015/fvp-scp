/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mod_cmn_cyprus.h>

#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

/*
 * CMN_CYPRUS nodes
 */
#define MEM_CNTRL0_ID 32
#define MEM_CNTRL1_ID 64

#define NODE_ID_HND  68
#define NODE_ID_HNI0 0
#define NODE_ID_SBSX 66

#define MESH_SIZE_X 3
#define MESH_SIZE_Y 3

#define FAKE_CMN_BASE (0x10000000)

static const unsigned int snf_table[] = {
    MEM_CNTRL0_ID, /* Maps to HN-S logical node 0  */
    MEM_CNTRL0_ID, /* Maps to HN-S logical node 1  */
    MEM_CNTRL0_ID, /* Maps to HN-S logical node 2  */
    MEM_CNTRL0_ID, /* Maps to HN-S logical node 3  */
    MEM_CNTRL1_ID, /* Maps to HN-S logical node 4  */
    MEM_CNTRL1_ID, /* Maps to HN-S logical node 5  */
    MEM_CNTRL1_ID, /* Maps to HN-S logical node 6  */
    MEM_CNTRL1_ID, /* Maps to HN-S logical node 7  */
};

static const struct mod_cmn_cyprus_mem_region_map mmap[] = {
    {
        /*
         * System cache backed region
         * Map: 0x0000_0000_0000 - 0x3FFF_FFFF_FFFF (64 TiB)
         */
        .base = UINT64_C(0x000000000000),
        .size = UINT64_C(64) * FWK_TIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE,
        .hns_pos_start = { 0, 0, 0 },
        .hns_pos_end = { MESH_SIZE_X - 1, MESH_SIZE_Y - 1, 1 },
    },
    {
        /*
         * Boot region
         * Map: 0x0000_0000_0000 - 0x0000_07FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x000000000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_REGION_TYPE_SYSCACHE_SUB,
        .node_id = NODE_ID_SBSX,
    },
    {
        /*
         * Boot Flash
         * Map: 0x00_0800_0000 - 0x00_0FFF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0008000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNI0,
    },
    {
        /*
         * Peripherals
         * Map: 0x00_1000_0000 - 0x00_1FFF_FFFF (256 MB)
         */
        .base = UINT64_C(0x0010000000),
        .size = UINT64_C(256) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Peripherals
         * Map: 0x00_2000_0000 - 0x00_3FFF_FFFF (512 MB)
         */
        .base = UINT64_C(0x0020000000),
        .size = UINT64_C(512) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * CMN_CYPRUS GPV
         * Map: 0x01_0000_0000 - 0x01_3FFF_FFFF (1 GB)
         */
        .base = UINT64_C(0x0100000000),
        .size = UINT64_C(1) * FWK_GIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Cluster Utility Memory region
         * Map: 0x2_0000_0000 - 0x2_3FFF_FFFF (1 GB)
         */
        .base = UINT64_C(0x200000000),
        .size = UINT64_C(1) * FWK_GIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Non Secure NOR Flash 0/1
         * Map: 0x10_5000_0000 - 0x10_57FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x1050000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Ethernet Controller PL91x
         * Map: 0x10_5C00_0000 - 0x10_5FFF_FFFF (64 MB)
         */
        .base = UINT64_C(0x105C000000),
        .size = UINT64_C(64) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
};

static const struct fwk_element cmn_cyprus_device_table[] = {
    [0] = { .name = "Chip-0 CMN Mesh Config",
            .data = &((struct mod_cmn_cyprus_config){
                .base = FAKE_CMN_BASE,
                .mesh_size_x = MESH_SIZE_X,
                .mesh_size_y = MESH_SIZE_Y,
                .hnd_node_id = NODE_ID_HND,
                .snf_table = snf_table,
                .snf_count = FWK_ARRAY_SIZE(snf_table),
                .mmap_table = mmap,
                .mmap_count = FWK_ARRAY_SIZE(mmap),
                .chip_addr_space = UINT64_C(64) * FWK_TIB,
                .clock_id = FWK_ID_ELEMENT_INIT(
                    FWK_MODULE_IDX_CLOCK,
                    FWK_ELEMENT_IDX_FAKE_CLOCK),
                .hns_cal_mode = true,
            }) },
};

static const struct fwk_element *cmn_cyprus_get_device_table(fwk_id_t module_id)
{
    return cmn_cyprus_device_table;
}

const struct fwk_module_config config_cmn_cyprus = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(cmn_cyprus_get_device_table),
};
