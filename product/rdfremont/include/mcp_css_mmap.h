/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MCP_CSS_MMAP_H
#define MCP_CSS_MMAP_H

#define MCP_ITC_RAM_BASE (0x00000000)

#define MCP_DTC_RAM_BASE (0x20000000)

#define MCP_PERIPHERAL_BASE (0x4C000000)

#define MCP_UART_BASE (MCP_PERIPHERAL_BASE + 0x2000)

#endif /* MCP_CSS_MMAP_H */
