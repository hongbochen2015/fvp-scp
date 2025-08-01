/*
 * Arm SCP/MCP Software
 * Copyright (c) 2025, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Base address and size definitions for the various MCP's firmware defined
 *     memory carveouts.
 */

#ifndef MCP_FW_MMAP_H
#define MCP_FW_MMAP_H

#include <fwk_macros.h>

#include <inttypes.h>
#include <stdint.h>

#define SCP_SID_BASE             (0x1A4A0000)
#define SID_SYS_NODE_NUMBER_MASK UINT32_C(0xFF)

#define CHIP_ADDRESS_SPACE (64ULL * FWK_GIB)

struct system_sid_reg {
    uint8_t RESERVED0[0x40 - 0];
    FWK_R uint32_t SYSTEM_ID;
    uint8_t RESERVED1[0x50 - 0x44];
    FWK_R uint32_t SOC_ID;
    uint8_t RESERVED2[0x60 - 0x54];
    FWK_R uint32_t NODE_ID;
    uint8_t RESERVED3[0x70 - 0x64];
    FWK_R uint32_t SYSTEM_CFG;
    uint8_t RESERVED4[0xFD0 - 0x74];
};

static inline uint8_t platform_get_chip_id(void)
{
    struct system_sid_reg *sid_reg = (struct system_sid_reg *)(SCP_SID_BASE);
    return (sid_reg->NODE_ID & SID_SYS_NODE_NUMBER_MASK);
}

#endif /* MCP_FW_MMAP_H */
