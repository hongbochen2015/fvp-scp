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

#define SCP_SID_BASE (0x2A4A0000)

#define SCP_PERIPHERAL_BASE (0x44000000)

#define SCP_UART_BASE (SCP_PERIPHERAL_BASE + 0x2000)

#define SCP_PIK_BASE (0x50000000)

#define SCP_ADDRESS_TRANSLATION_WINDOW0_BASE (0x60000000)

#endif /* SCP_CSS_MMAP_H */
