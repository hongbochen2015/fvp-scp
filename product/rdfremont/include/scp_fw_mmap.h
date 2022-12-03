/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef SCP_FW_MMAP_H
#define SCP_FW_MMAP_H

#include "scp_css_mmap.h"

#include <fwk_macros.h>

#include <stdint.h>

/*
 * Shared SRAM (0x00000000) in the AP memory map is mapped in the SCP address
 * translation window 0 (0x60000000 - 0x9FFFFFFF) at the offset 0x10000000
 * via ATU configuration.
 */
#define AP_SHARED_SRAM_OFFSET (0x10000000)

/* Shared SRAM */
#define SCP_SHARED_RAM_BASE \
    (SCP_ADDRESS_TRANSLATION_WINDOW0_BASE + AP_SHARED_SRAM_OFFSET)

/* SCP trusted SRAM */
#define SCP_TRUSTED_RAM_BASE (SCP_SHARED_RAM_BASE)
#define SCP_TRUSTED_RAM_SIZE (4 * FWK_KIB)

/* SCP non-trusted SRAM */
#define SCP_NONTRUSTED_RAM_BASE (SCP_SHARED_RAM_BASE + SCP_TRUSTED_RAM_SIZE)
#define SCP_NON_TRUSTED_RAM_SIZE (4 * FWK_KIB)

/* Secure Shared memory between AP and SCP */
#define SCP_AP_SHARED_SECURE_BASE (SCP_TRUSTED_RAM_BASE)
#define SCP_AP_SHARED_SECURE_SIZE (4 * FWK_KIB)

/* SDS Memory Region */
#define SCP_SDS_SECURE_BASE (SCP_AP_SHARED_SECURE_BASE)
#define SCP_SDS_SECURE_SIZE (3520)

/* AP Context Area */
#define SCP_AP_CONTEXT_BASE (SCP_AP_SHARED_SECURE_BASE + \
        SCP_AP_SHARED_SECURE_SIZE - SCP_AP_CONTEXT_SIZE)
#define SCP_AP_CONTEXT_SIZE (64)

/* SCMI Secure Payload Area */
#define SCP_SCMI_PAYLOAD_S_A2P_BASE (SCP_SDS_SECURE_BASE + SCP_SDS_SECURE_SIZE)
#define SCP_SCMI_PAYLOAD_SIZE (128)

/* Payload Area for ATU messages */
#define SCP_ATU_TRANSPORT_PAYLOAD_BASE \
    (SCP_SCMI_PAYLOAD_S_A2P_BASE + SCP_SCMI_PAYLOAD_SIZE)
#define SCP_ATU_TRANSPORT_PAYLOAD_SIZE (128)

#endif /* SCP_FW_MMAP_H */
