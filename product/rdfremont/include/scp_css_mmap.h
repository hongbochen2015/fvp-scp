/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef SCP_CSS_MMAP_H
#define SCP_CSS_MMAP_H

#define SCP_ITC_RAM_BASE (0x00000000)

#define SCP_DTC_RAM_BASE (0x20000000)

#define SCP_REFCLK_CNTCONTROL_BASE (0x2A430000)

#define SCP_SID_BASE (0x2A4A0000)

#define SCP_SOC_EXPANSION3_BASE (0x40000000)

#define SCP_PERIPHERAL_BASE (0x44000000)

#define SCP_REFCLK_CNTCTL_BASE (SCP_PERIPHERAL_BASE + 0x0000)

#define SCP_REFCLK_CNTBASE0_BASE (SCP_PERIPHERAL_BASE + 0x1000)

#define SCP_UART_BASE (SCP_PERIPHERAL_BASE + 0x2000)

#define SCP_SCP2AP_MHUV3_SEND_S_BASE (0x45020000)

#define SCP_AP2SCP_MHUV3_RCV_S_BASE (0x45030000)

#define SCP_SCP2RSS_MHUV3_SEND_S_BASE (0x46000000)

#define SCP_RSS2SCP_MHUV3_RCV_S_BASE (0x46010000)

#define SCP_PIK_BASE (0x50000000)

#define SCP_PPU_SCP_BASE (SCP_PIK_BASE + 0x1000)

#define SCP_PIK_SYSTEM_BASE (SCP_PIK_BASE + 0x40000)

#define SCP_PPU_SYS0_BASE (SCP_PIK_SYSTEM_BASE + 0x1000)

#define SCP_ADDRESS_TRANSLATION_WINDOW0_BASE (0x60000000)

/*
 * Cluster Utility Memory space (0x2_0000_0000 - 0x2_0FFF_FFFF) in the AP
 * memory map is mapped in the SCP address translation window 0 from
 * 0x6000_0000 to 0x6FFF_FFFF via ATU configuration.
 */
#define SCP_PIK_CLUSTER_BASE(n) \
    (SCP_ADDRESS_TRANSLATION_WINDOW0_BASE + (n * 0x200000) + 0x80000)

#define SCP_CLUSTER_PPU_BASE(n) \
    (SCP_ADDRESS_TRANSLATION_WINDOW0_BASE + ((n*2 + 1) * 0x100000) + 0x30000)

#define SCP_CORE_PPU_BASE(n) \
    (SCP_ADDRESS_TRANSLATION_WINDOW0_BASE + ((n*2 + 1) * 0x100000) + 0x80000)

/*
 * RSM shared SRAM is mapped in the SCP address translation window 0 at
 * the address 0x7800_0000
 */
#define SCP_RSM_BASE (SCP_ADDRESS_TRANSLATION_WINDOW0_BASE + 0x18000000)

#define SCP_ADDRESS_TRANSLATION_WINDOW1_BASE (0xA0000000)

/* CMN config space is mapped in the SCP address translation window 1 */
#define SCP_CMN_BASE (SCP_ADDRESS_TRANSLATION_WINDOW1_BASE)

#endif /* SCP_CSS_MMAP_H */
