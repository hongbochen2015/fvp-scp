/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021-2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "clock_soc.h"
#include "config_cmn700.h"
#include "platform_def.h"
#include "platform_sds.h"
#include "scp_css_mmap.h"
#include "scp_software_mmap.h"

#include <mod_pcie_integ_ctrl.h>

#if (PLATFORM_VARIANT == 2)
#    include <scp_platform_transport.h>
#endif

#include <fwk_id.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>

#define CHIP_ADDRESS_SPACE_SIZE        (UINT64_C(64) * FWK_TIB)
#define CHIP_ADDRESS_SPACE_OFFSET(idx) (idx * CHIP_ADDRESS_SPACE_SIZE)
#define CHIP_ECAM_BASE_ADDRESS(idx) \
    (0x1010000000ULL + CHIP_ADDRESS_SPACE_OFFSET(idx))
#define CHIP_MMIOL_BASE_ADDRESS(idx) \
    (0x4000000000ULL + CHIP_ADDRESS_SPACE_OFFSET(idx))
/* PCIe ECAM and MMIO addresses */
#define CHIP_PCIE_ECAM_SIZE   (0x40000000UL)
#define CHIP_PCIE_MMIOH_SIZE  (0x4000000000ULL)
#define CHIP_PCIE_BUS_SIZE    256
#define CHIP_PCIE_MMIOL_SIZE  (0x8000000UL)
#define CHIP0_PCIE_MMIOL_BASE (0x60000000UL)
#define CHIP1_PCIE_MMIOL_BASE (CHIP0_PCIE_MMIOL_BASE + CHIP_PCIE_MMIOL_SIZE)
#define CHIP2_PCIE_MMIOL_BASE (CHIP1_PCIE_MMIOL_BASE + CHIP_PCIE_MMIOL_SIZE)
#define CHIP3_PCIE_MMIOL_BASE (CHIP2_PCIE_MMIOL_BASE + CHIP_PCIE_MMIOL_SIZE)

#if (PLATFORM_VARIANT == 2)
#    define TRANSPORT_IDS \
        { \
            FWK_ID_ELEMENT_INIT( \
                FWK_MODULE_IDX_TRANSPORT, SCP_CROSS_CHIP_TRANSPORT_IDX_0), \
                FWK_ID_ELEMENT_INIT( \
                    FWK_MODULE_IDX_TRANSPORT, SCP_CROSS_CHIP_TRANSPORT_IDX_1), \
                FWK_ID_ELEMENT_INIT( \
                    FWK_MODULE_IDX_TRANSPORT, SCP_CROSS_CHIP_TRANSPORT_IDX_2), \
        }
#else
#    define TRANSPORT_IDS \
        { \
            { \
                0 \
            } \
        }
#endif

#define CHIP_MEMMAP(idx) \
    { \
        .chip_address_space = CHIP_ADDRESS_SPACE_SIZE, \
        .mmap = { \
            .ecam1 = { \
                .start = CHIP_ECAM_BASE_ADDRESS(idx), \
                .size = CHIP_PCIE_ECAM_SIZE, \
            }, \
            .mmiol = { \
                .start = CHIP##idx##_PCIE_MMIOL_BASE, \
                .size = CHIP_PCIE_MMIOL_SIZE, \
            }, \
            .mmioh = { \
                .start = CHIP_MMIOL_BASE_ADDRESS(idx), \
                .size = CHIP_PCIE_MMIOH_SIZE \
            }, \
            .bus = { \
                .start = 0, \
                .size = CHIP_PCIE_BUS_SIZE \
            } \
        }, \
        .x4_0_base_interrupt_id = 0x0, \
        .x4_1_base_interrupt_id = 0x10000, \
        .x8_base_interrupt_id = 0x20000, \
        .x16_base_interrupt_id = 0x30000, \
        .transport_ids = TRANSPORT_IDS \
    }

#define RD_N2_PCIE_INTEG_START_ADDR(index, base, size) (base + (size * index))

#define IO_MACRO_PCIE_ELEMENT_CONFIG(idx, x40_en, x41_en, x8_en, x16_en) \
    { \
        .name = "IO Macro " #idx, \
        .data = &((struct mod_pcie_integ_ctrl_config){ \
            .reg_base = PCIE_INTEG_CTRL_REG_BASE(idx), \
            .type = MOD_PCIE_INTEG_CTRL_DEV_PCIE, \
            .x4_0 = { .valid = x40_en, .allow_ns_access = true }, \
            .x4_1 = { .valid = x41_en, .allow_ns_access = true }, \
            .x8 = { .valid = x8_en, .allow_ns_access = true }, \
            .x16 = { .valid = x16_en, .allow_ns_access = true }, \
            .clock_id = FWK_ID_ELEMENT_INIT( \
                FWK_MODULE_IDX_CLOCK, CLOCK_IDX_INTERCONNECT), \
            .node_id = NODE_ID_HNP##idx, \
            .sds_struct_id = PLATFORM_SDS_PCIE_MMAP, \
            .hostbridge_id = idx, \
        }) \
    }

#if (PLATFORM_VARIANT == 0 || PLATFORM_VARIANT == 3)
#    define NON_PCIE_IO_MACRO_REG_BASE PCIE_INTEG_CTRL_REG_BASE(4)
#elif (PLATFORM_VARIANT == 1) || (PLATFORM_VARIANT == 2) /* RD-N2 Cfg1 and RD-N2-Cfg2 */
#    define NON_PCIE_IO_MACRO_REG_BASE PCIE_INTEG_CTRL_REG_BASE(1)
#endif

static const struct fwk_element pcie_integ_ctrl_element_table[] = {
#if (PLATFORM_VARIANT == 1)
    IO_MACRO_PCIE_ELEMENT_CONFIG(0, true, true, true, true),
#else
    IO_MACRO_PCIE_ELEMENT_CONFIG(0, false, false, false, true),
#endif

#if (PLATFORM_VARIANT == 0 || PLATFORM_VARIANT == 3)
    IO_MACRO_PCIE_ELEMENT_CONFIG(1, false, false, false, true),

    IO_MACRO_PCIE_ELEMENT_CONFIG(2, false, false, false, true),

    IO_MACRO_PCIE_ELEMENT_CONFIG(3, false, false, false, true),
#endif

    {
        .name = "Non-PCIe IO Macro",
        .data = &((struct mod_pcie_integ_ctrl_config) {
            .reg_base = NON_PCIE_IO_MACRO_REG_BASE,
            .type = MOD_PCIE_INTEG_CTRL_DEV_NON_PCIE,
            /* PL011_UART0 (64 KB) and MEM0 (4 MB) */
            .x4_0 = {
                .valid = true,
                .allow_ns_access = true,
                .non_pcie_io_macro_region = {
                    .start = 0x1080000000,
                    .size = 0x410000,
                },
            },
            /* PL330_DMA0_NS (64 KB) and PL330_DMA0_NS (64 KB) */
            .x4_1 = {
                .valid = true,
                .allow_ns_access = true,
                .non_pcie_io_macro_region = {
                   .start = 0x1090000000,
                   .size = 0x20000,
                },
            },
            /* PL011_UART1 (64 KB) */
            .x8 = {
                .valid = true,
                .allow_ns_access = true,
                .non_pcie_io_macro_region = {
                   .start = 0x10A0000000,
                   .size = 0x10000,
                },
            },
            /* PL330_DMA0_NS (64 KB), PL330_DMA0_NS(64 KB) and MEM1 (4 MB) */
            .x16 = {
                .valid = true,
                .allow_ns_access = true,
                .non_pcie_io_macro_region = {
                    .start = 0x10B0000000,
                    .size = 0x420000
                }
            },
            .clock_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CLOCK,
                CLOCK_IDX_INTERCONNECT),
        }),
    },

    { 0 }
};

static const struct mod_pcie_integ_ctrl_resource_info resource_info[] = {
    CHIP_MEMMAP(0),
/*
 * Keep the basic memory map regions identical. The module during runtime
 * will detect the chip number and update the translation fields
 * accordingly.
 */
#if (PLATFORM_VARIANT == 2)
    CHIP_MEMMAP(0),
    CHIP_MEMMAP(0),
    CHIP_MEMMAP(0),
#endif
    { 0 }
};

static const struct fwk_element *pcie_integ_get_element_table(
    fwk_id_t module_id)
{
    return pcie_integ_ctrl_element_table;
}

struct fwk_module_config config_pcie_integ_ctrl = {
    .data = resource_info,
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(pcie_integ_get_element_table),
};
