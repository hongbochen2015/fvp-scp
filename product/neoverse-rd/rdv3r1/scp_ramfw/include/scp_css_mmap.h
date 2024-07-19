/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Base address definitions for the SCP's sub-system and access extending
 *     into the rest of the CSS.
 */

#ifndef SCP_CSS_MMAP_H
#define SCP_CSS_MMAP_H

/* Base address and size of SCP's ITCM */
#define SCP_ITC_RAM_BASE (0x00000000)
#define SCP_ITC_RAM_SIZE (256 * 1024)

/* Base address and size of SCP's DTCM */
#define SCP_DTC_RAM_BASE (0x20000000)
#define SCP_DTC_RAM_SIZE (256 * 1024)

/* SCP sub-system peripherals */
#define SCP_REFCLK_CNTCONTROL_BASE (0x1A430000)
#define SCP_SID_BASE (0x1A4A0000)
#define SCP_REFCLK_CNTCTL_BASE     (0x44000000)
#define SCP_REFCLK_CNTBASE0_BASE   (0x44001000)
#define SCP_UART_BASE (0x44002000)
#define SCP_SCP2AP_MHUV3_SEND_NS_BASE  (0x45000000)
#define SCP_AP2SCP_MHUV3_RCV_NS_BASE   (0x45010000)
#define SCP_SCP2AP_MHUV3_SEND_S_BASE  (0x45020000)
#define SCP_AP2SCP_MHUV3_RCV_S_BASE   (0x45030000)
#define SCP_SCP2MCP_MHUV3_SEND_S_BASE (0x45800000)
#define SCP_MCP2SCP_MHUV3_RCV_S_BASE  (0x45810000)
#define SCP_SCP2RSS_MHUV3_SEND_S_BASE (0x46000000)
#define SCP_RSS2SCP_MHUV3_RCV_S_BASE  (0x46010000)
#define SCP_POWER_CONTROL_BASE (0x50000000)
#define SCP_ATU_BASE                  (0x50010000)
#define SCP_SYSTEM_PIK_BASE    (0x50040000)
#define SCP_PPU_SYS0_BASE      (0x50041000)

/* Base address of SCP expansion memory regions */
#define SCP_SOC_EXPANSION3_BASE (0x40000000) /* 64MB size */

/* SCP addresses mapped via ATU into address translation windows */
#define SCP_ADDRESS_TRANSLATION_WINDOW0_BASE (0x60000000)
#define SCP_ADDRESS_TRANSLATION_WINDOW1_BASE (0xA0000000)

/*
 * Offsets within SCP's Address Translation Window0
 *          __________________________
 *         |                          |
 *         |     IO Block NCI 16M     |
 *         |__________________________| 0x88600000
 *         |                          |
 *         |     Remap Window 1M      |
 *         |__________________________| 0x88500000
 *         |                          |
 *         |     RSM_SRAM 4M          |
 *         |__________________________| 0x88100000
 *         |                          |
 *         |     GPC_MMU 1M           |
 *         |__________________________| 0x88000000
 *         |                          |
 *         |     SHARED SRAM 128M     |
 *         |__________________________| 0x80000000
 *         |                          |
 *         |     LCP CLUSTER 256M     |
 *         |__________________________| 0x70000000
 *         |                          |
 *         |   AP CLUSTER UTIL 256M   |
 *         |__________________________| 0x60000000
 */

#define SCP_ATW0_AP_CLUSTER_UTILITY_SIZE      (256 * FWK_MIB)
#define SCP_ATW0_LCP_CLUSTER_SIZE             (256 * FWK_MIB)
#define SCP_ATW0_AP_PERIPHERAL_SRAM_SIZE      (128 * FWK_MIB)
#define SCP_ATW0_AP_PERIPHERAL_GPC_SMMU_SIZE  (1 * FWK_MIB)
#define SCP_ATW0_SHARED_SRAM_RSM_SIZE         (4 * FWK_MIB)
#define SCP_ATW0_DYNAMIC_ADDRESS_TRANSLATION_SIZE (1 * FWK_MIB)
#define SCP_ATW0_AP_IO_BLOCK_NCI_SIZE         (16 * FWK_MIB)

#define SCP_ATW0_AP_CLUSTER_UTILITY_BASE \
    SCP_ADDRESS_TRANSLATION_WINDOW0_BASE
#define SCP_ATW0_LCP_CLUSTER_BASE \
    (SCP_ATW0_AP_CLUSTER_UTILITY_BASE + SCP_ATW0_AP_CLUSTER_UTILITY_SIZE)
#define SCP_ATW0_AP_PERIPHERAL_SRAM_BASE \
    (SCP_ATW0_LCP_CLUSTER_BASE + SCP_ATW0_LCP_CLUSTER_SIZE)
#define SCP_ATW0_AP_PERIPHERAL_GPC_SMMU_BASE \
    (SCP_ATW0_AP_PERIPHERAL_SRAM_BASE + SCP_ATW0_AP_PERIPHERAL_SRAM_SIZE)
#define SCP_ATW0_SHARED_SRAM_RSM_BASE \
    (SCP_ATW0_AP_PERIPHERAL_GPC_SMMU_BASE + \
     SCP_ATW0_AP_PERIPHERAL_GPC_SMMU_SIZE)
#define SCP_ATW0_DYNAMIC_ADDRESS_TRANSLATION_BASE \
    (SCP_ATW0_SHARED_SRAM_RSM_BASE + SCP_ATW0_SHARED_SRAM_RSM_SIZE)
#define SCP_ATW0_AP_IO_BLOCK_NCI_BASE \
    SCP_ATW0_DYNAMIC_ADDRESS_TRANSLATION_BASE + \
        SCP_ATW0_DYNAMIC_ADDRESS_TRANSLATION_SIZE

#define SCP_ATW0_SHARED_SRAM_SECURE_BASE 0x90400000
#define SCP_ATW0_SHARED_SRAM_SECURE_SIZE (1 * FWK_MIB)

#define SCP_ATW0_SHARED_SRAM_NON_SECURE_SIZE (1 * FWK_MIB)
#define SCP_ATW0_SHARED_SRAM_NON_SECURE_BASE \
	(SCP_ATW0_SHARED_SRAM_SECURE_BASE + \
	 SCP_ATW0_SHARED_SRAM_SECURE_SIZE)

#define SCP_ATW0_SHARED_SRAM_REALM_SIZE (1 * FWK_MIB)
#define SCP_ATW0_SHARED_SRAM_REALM_BASE \
	(SCP_ATW0_SHARED_SRAM_NON_SECURE_BASE + \
	 SCP_ATW0_SHARED_SRAM_NON_SECURE_SIZE)

#define SCP_ATW0_SHARED_SRAM_RSM_NS_SIZE (1 * FWK_MIB)
#define SCP_ATW0_SHARED_SRAM_RSM_NS_BASE \
	(SCP_ATW0_SHARED_SRAM_REALM_BASE + \
	 SCP_ATW0_SHARED_SRAM_REALM_SIZE)

/*
 * Offsets within SCP's Address Translation Window1
 *          __________________________  0xE0000000
 *         |                          |
 *         |         CMN (1GB)        |
 *         |__________________________| 0xA0000000
 */
#define SCP_ATW1_CMN_BASE (SCP_ADDRESS_TRANSLATION_WINDOW1_BASE)
#define SCP_ATW1_CMN_SIZE (1 * FWK_GIB)

/*
 * LCP subsystem and Cluster Utility memory regions have two possible
 * configurations depending on whether or not there is a 1:1 LCP to AP core
 * mapping.
 *
 * In the 1:1 case:
 *      AP utility space and per core LCP are interleaved starting at
 *      0x1_4000_0000 in the order AP0 LCP0 AP1 LCP1 ...
 *
 * In the 1:N case:
 *      AP utility space starts at 0x1_4000_0000 and ends at 0x1_5FFF_FFFF
 *      LCP core space starts at 0x1_6000_0000 and ends at 0x1_7FFF_FFFF
 */

/*
 * Size of SCP's view of per-cluster LCP
 */
#define SCP_CLUSTER_LCP_SIZE (0x200000)
#define SCP_CLUSTER_UTILITY_SIZE (0x200000)

/* Base of cluster utility for ap core 'n' in 1:1 LCP:AP case */
#define SCP_CLUSTER_UTILITY_1_TO_1_BASE(n) \
    (SCP_ATW0_AP_CLUSTER_UTILITY_BASE + \
     (n * (SCP_CLUSTER_LCP_SIZE + SCP_CLUSTER_UTILITY_SIZE)))

/* Base of cluster LCP for lcp core 'n' in 1:1 LCP:AP case */
#define SCP_CLUSTER_LCP_1_TO_1_BASE(n) \
    (SCP_CLUSTER_UTILITY_1_TO_1_BASE(n) + SCP_CLUSTER_UTILITY_SIZE)

/* Base of cluster utility for ap core 'n' in 1:N LCP:AP case */
#define SCP_CLUSTER_UTILITY_1_TO_N_BASE(n) \
    (SCP_ATW0_AP_CLUSTER_UTILITY_BASE + (n * SCP_CLUSTER_UTILITY_SIZE))

/* Base of cluster LCP for lcp core 'n' in 1:N LCP:AP case */
#define SCP_CLUSTER_LCP_1_TO_N_BASE(n) \
    (SCP_ATW0_LCP_CLUSTER_BASE + (n * SCP_CLUSTER_LCP_SIZE))

#if 1
#define SCP_CLUSTER_UTILITY_BASE(n) SCP_CLUSTER_UTILITY_1_TO_N_BASE(n)
#define SCP_CLUSTER_LCP_BASE(n) SCP_CLUSTER_LCP_1_TO_N_BASE(n)
#else
#define SCP_CLUSTER_UTILITY_BASE(n) SCP_CLUSTER_UTILITY_1_TO_1_BASE(n)
#define SCP_CLUSTER_LCP_BASE(n) SCP_CLUSTER_LCP_1_TO_1_BASE(n)
#endif

/*
 * Offsets of various blocks within LCP subsystem and cluster utility that is
 * mapped into SCP's address translation window 0. These offsets are applicable
 * to each cluster in the system.
 */
#define SCP_LCP_CONTROL_OFFSET                  (0x21000)
#define SCP_LCP_EXTERNAL_CONTROL_OFFSET         (0x30000)
#define SCP_LCP_CORE_MANAGER                    (0x40000)

#define SCP_CLUSTER_UTILITY_CORE_MANAGER_OFFSET (0x4000)
#define SCP_CLUSTER_UTILITY_CLUSTER_PPU_OFFSET  (0x130000)
#define SCP_CLUSTER_UTILITY_CORE_PPU_OFFSET     (0x180000)

/*
 * For the following definitions assuming 1:1 LCP:AP ratio
 * TODO: Add way to specify or detect 1:1 or 1:N
 */

/* Core Manager base address for a cluster 'n' */
#define SCP_CLUSTER_UTILITY_CORE_MANAGER_BASE(n) \
    (SCP_CLUSTER_UTILITY_BASE(n) + \
     SCP_CLUSTER_UTILITY_CORE_MANAGER_OFFSET)

/* Cluster PPU base address */
#define SCP_CLUSTER_UTILITY_CLUSTER_PPU_BASE(n) \
    (SCP_CLUSTER_UTILITY_BASE(n) + \
     SCP_CLUSTER_UTILITY_CLUSTER_PPU_OFFSET)

/* Application core PPU base address */
#define SCP_CLUSTER_UTILITY_CORE_PPU_BASE(n) \
    (SCP_CLUSTER_UTILITY_BASE(n) + SCP_CLUSTER_UTILITY_CORE_PPU_OFFSET)

/* Base address of SCP's view of LCP's External Control register block */
#define SCP_LCP_EXTERNAL_CONTROL(n) \
    (SCP_CLUSTER_LCP_BASE(n) + SCP_LCP_EXTERNAL_CONTROL_OFFSET)

/* Offsets in the LCP external control register block */
#define SCP_LCP_EXT_CONTROL_UART_CTRL_OFFSET 0x20

/*
 * Base address of the LCP UART control regiser in the LCP External Control
 * register block.
 */
#define LCP_UART_CONTROL(n) \
    (SCP_LCP_EXTERNAL_CONTROL(n) + SCP_LCP_EXT_CONTROL_UART_CTRL_OFFSET)

/* Base address of SCP's view of LCP's Control register block */
#define SCP_LCP_CONTROL(n) \
    (SCP_CLUSTER_LCP_BASE(n) + SCP_LCP_CONTROL_OFFSET)

/* Offsets in the LCP control register block */
#define SCP_LCP_CONTROL_CPU_WAIT_OFFSET 0x120

/*
 * Base address of the LCP CPU WAIT register in the system control regiser block
 * located in the LCP Control register block.
 */
#define LCP_SYS_CTRL_CPU_WAIT(n) \
    (SCP_LCP_CONTROL(n) + SCP_LCP_CONTROL_CPU_WAIT_OFFSET)

#define SCP_LCP_CORE_MANAGER_BASE(n) \
    (SCP_CLUSTER_LCP_BASE(n) + SCP_LCP_CORE_MANAGER)

/*
 * Shared RSM SRAM (shared between RSS, MCP, SCP) is mapped by ATU in
 * the SCP address translation window 0 at the address 0x7810_0000.
 */
#define SCP_SHARED_SRAM_RSM_BASE    (SCP_ATW0_SHARED_SRAM_RSM_BASE)

/* CMN config space is mapped in the SCP address translation window 1 */
#define SCP_CMN_BASE SCP_ATW1_CMN_BASE

/* Base address of the IO block register bank. */
#define SCP_IO_BLOCK_BASE           (0x1C0000000UL)
/* Size of the register bank of IO block. */
#define SCP_IO_BLOCK_REGISTER_SIZE  (0x8000000UL)
/* Base address of the NCI GPV Space  */
#define SCP_IO_BLOCK_NCI_GPV_BASE   (SCP_IO_BLOCK_BASE + 0x4000000UL)
/* Base address of the IO Integration Control Registers. */
#define SCP_IO_BLOCK_CTRL_REG_BASE  (SCP_IO_BLOCK_BASE + 0x5B00000)
/* Base address of the RAS Agent Registers. */
#define SCP_IO_BLOCK_RAS_AGENT_REG_BASE (SCP_IO_BLOCK_BASE + 0x5B10000)

#define SYSTEM_SID_BASE             UINT32_C(0x1A4A0000)
#define SID_SYS_NODE_NUMBER_MASK    UINT32_C(0xFF)
/* Chip Offset: 64GB */
#define CHIP_ADDRESS_SPACE          (64ULL * FWK_GIB)

#endif /* SCP_CSS_MMAP_H */
