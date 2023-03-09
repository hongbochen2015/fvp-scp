/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "clock_soc.h"
#include "scp_css_mmap.h"
#include "scp_soc_mmap.h"

#include <mod_cmn_cyprus.h>

#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* PCIe ECAM and MMIO constants */
#define AP_PCIE_ECAM_BASE  (0x4000000000ULL)
#define AP_PCIE_MMIOL_BASE (0x60000000)
#define AP_PCIE_MMIOH_BASE (0x4040000000ULL)

#define AP_PCIE_ECAM_SIZE_PER_RC  (64ULL * FWK_MIB)
#define AP_PCIE_MMIOL_SIZE_PER_RC (128 * FWK_MIB)
#define AP_PCIE_MMIOH_SIZE_PER_RC (64ULL * FWK_GIB)

/*
 * CMN_CYPRUS nodes
 */
#if (PLATFORM_VARIANT == 0)
#   define MEM_CNTRL0_ID 64
#   define MEM_CNTRL1_ID 128
#   define MEM_CNTRL2_ID 192
#   define MEM_CNTRL3_ID 256
#   define MEM_CNTRL4_ID 104
#   define MEM_CNTRL5_ID 168
#   define MEM_CNTRL6_ID 232
#   define MEM_CNTRL7_ID 296

#   define NODE_ID_HND  300

#   define NODE_ID_HNT0 4
#   define NODE_ID_HNT1 260
#   define NODE_ID_HNT2 44

#   define NODE_ID_HNP0 324
#   define NODE_ID_HNP1 332
#   define NODE_ID_HNP2 340
#   define NODE_ID_HNP3 348
#   define NODE_ID_HNP4 356
#   define NODE_ID_HNP5 364

#   define NODE_ID_SBSX 172

#   define NODE_ID_NON_PCIE_IO_MACRO NODE_ID_HNP4

#   define MESH_SIZE_X 7
#   define MESH_SIZE_Y 6
#elif (PLATFORM_VARIANT == 1)
#	define MEM_CNTRL0_ID 32
#	define MEM_CNTRL1_ID 64

#	define NODE_ID_HND  68

#	define NODE_ID_HNT0 0
#	define NODE_ID_HNP0 2
#	define NODE_ID_HNP1 3

#	define NODE_ID_SBSX 66

#	define NODE_ID_NON_PCIE_IO_MACRO NODE_ID_HNP1

#	define MESH_SIZE_X 3
#	define MESH_SIZE_Y 3
#endif

static const unsigned int snf_table[] = {
    MEM_CNTRL0_ID, /* Maps to HN-F logical node 0  */
    MEM_CNTRL0_ID, /* Maps to HN-F logical node 1  */
    MEM_CNTRL0_ID, /* Maps to HN-F logical node 2  */
    MEM_CNTRL0_ID, /* Maps to HN-F logical node 3  */
    MEM_CNTRL1_ID, /* Maps to HN-F logical node 4  */
    MEM_CNTRL1_ID, /* Maps to HN-F logical node 5  */
    MEM_CNTRL1_ID, /* Maps to HN-F logical node 6  */
    MEM_CNTRL1_ID, /* Maps to HN-F logical node 7  */
#if (PLATFORM_VARIANT == 0)
    MEM_CNTRL2_ID, /* Maps to HN-F logical node 8  */
    MEM_CNTRL2_ID, /* Maps to HN-F logical node 9  */
    MEM_CNTRL2_ID, /* Maps to HN-F logical node 10  */
    MEM_CNTRL2_ID, /* Maps to HN-F logical node 11  */
    MEM_CNTRL3_ID, /* Maps to HN-F logical node 12  */
    MEM_CNTRL3_ID, /* Maps to HN-F logical node 13  */
    MEM_CNTRL3_ID, /* Maps to HN-F logical node 14  */
    MEM_CNTRL3_ID, /* Maps to HN-F logical node 15  */
    MEM_CNTRL4_ID, /* Maps to HN-F logical node 16  */
    MEM_CNTRL4_ID, /* Maps to HN-F logical node 17  */
    MEM_CNTRL4_ID, /* Maps to HN-F logical node 18  */
    MEM_CNTRL4_ID, /* Maps to HN-F logical node 19  */
    MEM_CNTRL5_ID, /* Maps to HN-F logical node 20  */
    MEM_CNTRL5_ID, /* Maps to HN-F logical node 21  */
    MEM_CNTRL5_ID, /* Maps to HN-F logical node 22  */
    MEM_CNTRL5_ID, /* Maps to HN-F logical node 23  */
    MEM_CNTRL6_ID, /* Maps to HN-F logical node 24  */
    MEM_CNTRL6_ID, /* Maps to HN-F logical node 25  */
    MEM_CNTRL6_ID, /* Maps to HN-F logical node 26  */
    MEM_CNTRL6_ID, /* Maps to HN-F logical node 27  */
    MEM_CNTRL7_ID, /* Maps to HN-F logical node 28  */
    MEM_CNTRL7_ID, /* Maps to HN-F logical node 29  */
    MEM_CNTRL7_ID, /* Maps to HN-F logical node 30  */
    MEM_CNTRL7_ID, /* Maps to HN-F logical node 31  */
#endif
};

static const struct mod_cmn_cyprus_mem_region_map mmap[] = {
    {
        /*
         * System cache backed region
         * Map: 0x0000_0000_0000 - 0x03FF_FFFF_FFFF (4 TiB)
         */
        .base = UINT64_C(0x000000000000),
        .size = UINT64_C(4) * FWK_TIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE,
        .hns_pos_start = { 0, 0, 0 },
        .hns_pos_end = { MESH_SIZE_X - 1, MESH_SIZE_Y - 1, 1 },
    },
    {
        /*
         * Shared SRAM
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
#if (PLATFORM_VARIANT == 0)
        .node_id = NODE_ID_HNT1,
#else
        .node_id = NODE_ID_HNT0,
#endif
    },
    {
        /*
         * Peripherals
         * Map: 0x00_1000_0000 - 0x00_2EFF_FFFF (496 MB)
         */
        .base = UINT64_C(0x0010000000),
        .size = UINT64_C(496) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Shared SRAM
         * Map: 0x00_2F00_0000 - 0x00_2F3F_FFFF (4 MB)
         */
        .base = UINT64_C(0x002F000000),
        .size = UINT64_C(4) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_REGION_TYPE_SYSCACHE_SUB,
        .node_id = NODE_ID_SBSX,
    },
    {
        /*
         * Peripherals
         * Map: 0x00_2F40_0000 - 0x00_5FFF_FFFF (780 MB)
         */
        .base = UINT64_C(0x002F400000),
        .size = UINT64_C(780) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Peripherals, PCIe 32-bit MMIO to IO Macro 0
         */
        .base = AP_PCIE_MMIOL_BASE,
        .size = AP_PCIE_MMIOL_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP0,
    },
#if (PLATFORM_VARIANT == 0)
    {
        /*
         * Peripherals, PCIe 32-bit MMIO to IO Macro 1
         */
        .base = AP_PCIE_MMIOL_BASE + (1 * AP_PCIE_MMIOL_SIZE_PER_RC),
        .size = AP_PCIE_MMIOL_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP1,
    },
    {
        /*
         * Peripherals, PCIe 32-bit MMIO to IO Macro 2
         */
        .base = AP_PCIE_MMIOL_BASE + (2 * AP_PCIE_MMIOL_SIZE_PER_RC),
        .size = AP_PCIE_MMIOL_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP2,
    },
    {
        /*
         * Peripherals, PCIe 32-bit MMIO to IO Macro 3
         */
        .base = AP_PCIE_MMIOL_BASE + (3 * AP_PCIE_MMIOL_SIZE_PER_RC),
        .size = AP_PCIE_MMIOL_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP3,
    },
#endif
    {
        /*
         * PCIe ECAM0 to IO Macro 0
         */
        .base = AP_PCIE_ECAM_BASE,
        .size = AP_PCIE_ECAM_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP0,
    },
#if (PLATFORM_VARIANT == 0)
    {
        /*
         * PCIe ECAM0 to IO Macro 1
         */
        .base = AP_PCIE_ECAM_BASE + (1 * AP_PCIE_ECAM_SIZE_PER_RC),
        .size = AP_PCIE_ECAM_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP1,
    },
    {
        /*
         * PCIe ECAM0 to IO Macro 2
         */
        .base = AP_PCIE_ECAM_BASE + (2 * AP_PCIE_ECAM_SIZE_PER_RC),
        .size = AP_PCIE_ECAM_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP2,
    },
    {
        /*
         * PCIe ECAM0 to IO Macro 3
         */
        .base = AP_PCIE_ECAM_BASE + (3 * AP_PCIE_ECAM_SIZE_PER_RC),
        .size = AP_PCIE_ECAM_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP3,
    },
#endif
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
         * Peripherals - Memory Controller
         * Map: 0x2_4000_0000 - 0x2_4FFF_FFFF (256 MB)
         */
        .base = UINT64_C(0x240000000),
        .size = UINT64_C(256) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Peripherals, NCI GPV Memory Map 0
         * Map: 0x02_8000_0000 - 0x02_87FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0280000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP0,
    },
#if (PLATFORM_VARIANT == 0)
    {
        /*
         * Peripherals, NCI GPV Memory Map 1
         * Map: 0x02_8800_0000 - 0x02_8FFF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0288000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP1,
    },
    {
        /*
         * Peripherals, NCI GPV Memory Map 2
         * Map: 0x02_9000_0000 - 0x02_97FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0290000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP2,
    },
    {
        /*
         * Peripherals, NCI GPV Memory Map 3
         * Map: 0x02_9800_0000 - 0x02_9FFF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0298000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP3,
    },
    {
        /*
         * Peripherals, NCI GPV Memory Map 4
         * Map: 0x02_A000_0000 - 0x02_A7FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x02A0000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP4,
    },
#endif
    {
        /*
         * Non Secure NOR Flash 0/1
         * Map: 0x06_0000_0000 - 0x06_07FF_FFFF (128 MB)
         */
        .base = UINT64_C(0x0600000000),
        .size = UINT64_C(128) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Ethernet Controller PL91x
         * Map: 0x06_0C00_0000 - 0x06_0FFF_FFFF (64 MB)
         */
        .base = UINT64_C(0x060C000000),
        .size = UINT64_C(64) * FWK_MIB,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HND,
    },
    {
        /*
         * Peripherals, PCIe 64-bit MMIO to IO Macro 0
         */
        .base = AP_PCIE_MMIOH_BASE,
        .size = AP_PCIE_MMIOH_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP0,
    },
#if (PLATFORM_VARIANT == 0)
    {
        /*
         * Peripherals, PCIe 64-bit MMIO to IO Macro 1
         */
        .base = AP_PCIE_MMIOH_BASE + (1 * AP_PCIE_MMIOH_SIZE_PER_RC),
        .size = AP_PCIE_MMIOH_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP1,
    },
    {
        /*
         * Peripherals, PCIe 64-bit MMIO to IO Macro 2
         */
        .base = AP_PCIE_MMIOH_BASE + (2 * AP_PCIE_MMIOH_SIZE_PER_RC),
        .size = AP_PCIE_MMIOH_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP2,
    },
    {
        /*
         * Peripherals, PCIe 64-bit MMIO to IO Macro 3
         */
        .base = AP_PCIE_MMIOH_BASE + (3 * AP_PCIE_MMIOH_SIZE_PER_RC),
        .size = AP_PCIE_MMIOH_SIZE_PER_RC,
        .type = MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,
        .node_id = NODE_ID_HNP3,
	},
#endif
};

static const struct fwk_element cmn_cyprus_device_table[] = {
    [0] = { .name = "Chip-0 CMN Mesh Config",
            .data = &((struct mod_cmn_cyprus_config){
                .base = SCP_CMN_BASE,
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
                    CLOCK_IDX_INTERCONNECT),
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
