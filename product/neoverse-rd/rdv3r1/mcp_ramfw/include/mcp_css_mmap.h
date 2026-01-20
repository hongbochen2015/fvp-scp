/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Base address definitions for the MCP's sub-system and access extending
 *     into the rest of the CSS.
 */

#ifndef MCP_CSS_MMAP_H
#define MCP_CSS_MMAP_H

// clang-format off

/* Base address and size of MCP's ITCM */
#define MCP_ITC_RAM_BASE (0x00000000)
#define MCP_ITC_RAM_SIZE (256 * 1024)

/* Base address and size of MCP's DTCM */
#define MCP_DTC_RAM_BASE (0x20000000)
#define MCP_DTC_RAM_SIZE (256 * 1024)

/* SCP sub-system peripherals */
#define MCP_REFCLK_CNTCTL_BASE (0x4C000000)
#define MCP_REFCLK_CNTBASE0_BASE (0x4C001000)
#define MCP_UART_BASE (0x4C002000)
#define AP_UART0_BASE (0x0C090000)
#define AP_UART1_BASE (0x0C0A0000)

#define MCP_AP2MCP_MHUV3_SEND_NS_BASE (0x4C400000)
#define MCP_AP2MCP_MHUV3_RCV_NS_BASE (0x4C410000)

/* MCP non-trusted RAM based address */
#define MCP_NONTRUSTED_RAM_BASE (0x60000000)

/* MCP Message Base Address */
#define MCP_AP_SHARED_NONSECURE_RAM (MCP_NONTRUSTED_RAM_BASE)
#define MCTP_PCC_PAYLOAD_SIZE (0x1000)

/* MCP Non-Secure Payload Areas
 *
 * 0x60000000 - 0x60001000  MCTP PCC Tx
 * 0x60001000 - 0x60002000  MCTP PCC Rx
 * 0x60002000 - 0x60012000  Crashdump Buffer
 * 0x60012000 - 0x60020000  Reserved
 */
#define MCTP_PCC_PAYLOAD_NS_A2P_BASE (MCP_AP_SHARED_NONSECURE_RAM)
#define MCTP_PCC_PAYLOAD_NS_P2A_BASE \
    (MCTP_PCC_PAYLOAD_NS_A2P_BASE + MCTP_PCC_PAYLOAD_SIZE)

#define CRASHDUMP_PAYLOAD_NS_A2P_BASE \
    (MCP_AP_SHARED_NONSECURE_RAM + 2 * MCTP_PCC_PAYLOAD_SIZE)
#define CRASHDUMP_PAYLOAD_SIZE (64 * FWK_KIB)

/* AP Shared SRAM Address */
#define AP_SHARED_SRAM_ADDRESS (0x00030000)
#define AP_SHARED_SRAM_SIZE (128 * FWK_KIB)

#define MCP_MHU_MCP_SCP_SND_NS_CLUS0 (0x45600000)
#define MCP_MHU_MCP_SCP_RCV_NS_CLUS0 (0x45610000)
/* MCP addresses translation window base addresses */
#define MCP_ADDRESS_TRANSLATION_WINDOW0_BASE (0x60000000)
#define MCP_ADDRESS_TRANSLATION_WINDOW1_BASE (0xA0000000)
/*
 * RSM memory region (shared between RSS, MCP, SCP) is mapped by ATU in
 * the MCP address translation window 0 at the address 0x6000_0000.
 */
#define MCP_SHARED_SRAM_RSM_BASE (MCP_ADDRESS_TRANSLATION_WINDOW0_BASE)

/* Payload Area for MCP-SCP outband message*/
#define MCP_SCP_TRANSPORT_PAYLOAD_BASE (MCP_SHARED_SRAM_RSM_BASE + 128)
#define MCP_SCP_TRANSPORT_PAYLOAD_SIZE (128)

// clang-format on

#endif /* MCP_CSS_MMAP_H */
