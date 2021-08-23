/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef TZC400_H
#define TZC400_H

#include <mod_pcid.h>

/* Macros to extract upper and lower 32-bits from a 64-bit value */
#define LOW_WORD(x)  ((unsigned int)((x)&UINT32_MAX))
#define HIGH_WORD(x) ((unsigned int)(((x) >> 32) & UINT32_MAX))

/* Macros for BUILD_CONFIG register */
#define BUILD_CONFIG_NF_SHIFT 24
#define BUILD_CONFIG_NF_MASK  0x3
#define BUILD_CONFIG_AW_SHIFT 8
#define BUILD_CONFIG_AW_MASK  0x3f
#define BUILD_CONFIG_NR_SHIFT 0
#define BUILD_CONFIG_NR_MASK  0x1f

/* Macros for GATE_KEEPER register */
#define GATE_KEEPER_OS_SHIFT    16
#define GATE_KEEPER_OS_MASK     0xf
#define GATE_KEEPER_OR_SHIFT    0
#define GATE_KEEPER_OR_MASK     0xf
#define GATE_KEEPER_FILTER_MASK 0x1

/* Filter enable bits in a TZC400 */
#define TZC400_REGION_ATTR_FILTER_BIT_ALL 0xf

/* Enable or disable macros used for configuring GATE_KEEPER register */
#define ENABLE_FILTER  1
#define DISABLE_FILTER 0

/* Macros for configuring no Non-secure access to Region0 of a TZC */
#define REGION_0     0
#define NO_NS_ACCESS 0

/*
 * Controls secure access to a region. If not enabled, secure access is not
 * allowed to a region.
 */
#define TZC400_REGION_S_NONE 0
#define TZC400_REGION_S_RD   1
#define TZC400_REGION_S_WR   2
#define TZC400_REGION_S_RDWR (TZC400_REGION_S_RD | TZC400_REGION_S_WR)

/*
 * Macros for enabling filter units and enabling global secure access
 * permissions in Region attributes register.
 */
#define TZC400_REGION_ATTR_F_EN_SHIFT 0
#define TZC400_REGION_ATTR_SEC_SHIFT  30

/*
 * Types of actions performed when an access violation occurs. The actions
 * include sending an AXI Decode error response signaling (DECERR) and/or
 * an interrupt (TZCINT).
 *
 * TZC400_ACTION_NONE           - No interrupt, no Exception
 * TZC400_ACTION_DECERR         - No interrupt, raise Decode Error -> sync
 *                                external data abort
 * TZC400_ACTION_TZCINT         - Raise interrupt, no exception
 * TZC400_ACTION_DECERR_TZCINT  - Raise interrupt, raise Decode Error -> sync
 *                                external data abort
 */
#define TZC400_ACTION_DECERR (1 << 0)
#define TZC400_ACTION_TZCINT (1 << 1)
#define TZC400_ACTION_DECERR_TZCINT \
    (TZC400_ACTION_DECERR | TZC400_ACTION_TZCINT)

/*
 * Structures defining the TZC400 registers
 */
struct filter_fail_status_reg {
    FWK_R uint32_t FAIL_ADDRESS_LOW;
    FWK_R uint32_t FAIL_ADDRESS_HIGH;
    FWK_R uint32_t FAIL_CONTROL;
    FWK_R uint32_t FAIL_ID;
};

struct region_ctrl_reg {
    FWK_RW uint32_t REGION_BASE_LOW;
    FWK_RW uint32_t REGION_BASE_HIGH;
    FWK_RW uint32_t REGION_TOP_LOW;
    FWK_RW uint32_t REGION_TOP_HIGH;
    FWK_RW uint32_t REGION_ATTRIBUTES;
    FWK_RW uint32_t REGION_ID_ACCESS;
    FWK_R uint32_t RESERVED[2];
};

struct tzc400_reg {
    FWK_R uint32_t BUILD_CONFIG;
    FWK_RW uint32_t ACTION;
    FWK_RW uint32_t GATE_KEEPER;
    FWK_RW uint32_t SPECULATION_CTRL;
    FWK_R uint32_t INT_STATUS;
    FWK_W uint32_t INT_CLEAR;
    uint8_t RESERVED1[0x20 - 0x18];
    struct filter_fail_status_reg FAIL_STATUS[4];
    uint8_t RESERVED2[0x100 - 0x60];
    struct region_ctrl_reg REGION_CTRL_REGS[9];
    uint8_t RESERVED3[0xFD0 - 0x220];
    struct mod_pcid_registers PCID;
};

#endif /*TZC400_H*/
