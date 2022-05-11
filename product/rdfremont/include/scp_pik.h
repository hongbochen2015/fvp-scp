/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP PIK registers
 */

#ifndef SCP_PIK_H
#define SCP_PIK_H

#include "scp_css_mmap.h"

#include <fwk_macros.h>

#include <stdint.h>

/*!
 * \brief SCP PIK register definitions
 */
// clang-format off
struct pik_scp_reg {
            uint8_t   RESERVED0[0x10 - 0x0];
    FWK_RW  uint32_t  RESET_SYNDROME;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP0;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP1;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP2;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP3;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP4;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP5;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP6;
    FWK_RW  uint32_t  LCP2SCP_INT_SOURCE_GROUP7;
            uint8_t   RESERVED1[0x40 - 0x38];
    FWK_RW  uint32_t  WS1_TIMER_MATCH;
    FWK_RW  uint32_t  WS1_TIMER_EN;
    FWK_W   uint32_t  SS_RESET_SET;
            uint8_t   RESERVED2[0x200 - 0x04C];
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP0;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP1;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP2;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP3;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP4;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP5;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP6;
    FWK_R   uint32_t  SCP2LCP_MHU_PBX_INT_SOURCE_GROUP7;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP0;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP1;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP2;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP3;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP4;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP5;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP6;
    FWK_R   uint32_t  LCP2SCP_MHU_MBX_INT_SOURCE_GROUP7;
            uint8_t   RESERVED3[0x810 - 0x248];
    FWK_RW  uint32_t  CORECLK_CTRL;
    FWK_RW  uint32_t  CORECLK_DIV1;
            uint8_t   RESERVED4[0x820 - 0x818];
    FWK_RW  uint32_t  ACLK_CTRL;
    FWK_RW  uint32_t  ACLK_DIV1;
            uint8_t   RESERVED5[0x830 - 0x828];
    FWK_RW  uint32_t  GTSYNCCLK_CTRL;
    FWK_RW  uint32_t  GTSYNCCLK_DIV1;
            uint8_t   RESERVED6[0x840 - 0x838];
    FWK_RW  uint32_t  LCPCLK_CTRL;
    FWK_RW  uint32_t  LCPCLK_DIV1;
            uint8_t   RESERVED7[0xA00 - 0x848];
    FWK_R   uint32_t  CLKFORCE_STATUS;
    FWK_W   uint32_t  CLKFORCE_SET;
    FWK_W   uint32_t  CLKFORCE_CLEAR;
            uint8_t   RESERVED8[0xA60 - 0xA0C];
    FWK_R   uint32_t  CONS_MMUTCU_INT_STATUS;
    FWK_W   uint32_t  CONS_MMUTCU_INT_CLR;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS0;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR0;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS1;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR1;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS2;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR2;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS3;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR3;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS4;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR4;
    FWK_R   uint32_t  CONS_MMUTBU_INT_STATUS5;
    FWK_W   uint32_t  CONS_MMUTBU_INT_CLR5;
            uint8_t   RESERVED9[0xB20 - 0xA98];
    FWK_R   uint32_t  CPU_PPU_INT_STATUS[4];
            uint8_t   RESERVED10[0xB40 - 0xB30];
    FWK_R   uint32_t  CLUS_PPU_INT_STATUS[4];
            uint8_t   RESERVED11[0xB80 - 0xB50];
    FWK_RW  uint32_t  CPU_PLL_LOCK_STATUS[4];
            uint8_t   RESERVED12[0xBC0 - 0xB90];
    FWK_RW  uint32_t  CPU_PLL_UNLOCK_STATUS[4];
            uint8_t   RESERVED13[0xC00 - 0xBD0];
    FWK_RW  uint32_t  CONS_CLUS_SCF_INT_STATUS[4];
    FWK_W   uint32_t  SMCF_MGI_TRIGGER;
            uint8_t   RESERVED14[0xC20 - 0xC14];
    FWK_R   uint32_t  SRAMECC_ERRFR;
    FWK_R   uint32_t  SRAMECC_ERRFR_H;
    FWK_RW  uint32_t  SRAMECC_ERRCTRL;
    FWK_RW  uint32_t  SRAMECC_ERRCTRL_H;
    FWK_RW  uint32_t  SRAMECC_ERRSTATUS;
    FWK_RW  uint32_t  SRAMECC_ERRSTATUS_H;
    FWK_RW  uint32_t  SRAMECC_ERRADDR;
    FWK_RW  uint32_t  SRAMECC_ERRADDR_H;
            uint8_t   RESERVED15[0xC48 - 0xC40];
    FWK_RW  uint32_t  SRAMECC_ERRMISC1;
    FWK_RW  uint32_t  SRAMECC_ERRMISC1_H;
            uint8_t   RESERVED16[0xFC0 - 0xC50];
    FWK_R   uint32_t  PWR_CTRL_CONFIG;
            uint8_t   RESERVED17[0xFD0 - 0xFC4];
    FWK_R   uint32_t  PID4;
    FWK_R   uint32_t  PID5;
    FWK_R   uint32_t  PID6;
    FWK_R   uint32_t  PID7;
    FWK_R   uint32_t  PID0;
    FWK_R   uint32_t  PID1;
    FWK_R   uint32_t  PID2;
    FWK_R   uint32_t  PID3;
    FWK_R   uint32_t  ID0;
    FWK_R   uint32_t  ID1;
    FWK_R   uint32_t  ID2;
    FWK_R   uint32_t  ID3;
};
// clang-format on

#define PLL_STATUS_0_REFCLK     UINT32_C(0x00000001)
#define PLL_STATUS_0_SYSPLLLOCK UINT32_C(0x00000002)
#define PLL_STATUS_0_DDRPLLLOCK UINT32_C(0x00000004)
#define PLL_STATUS_0_INTPLLLOCK UINT32_C(0x00000008)

#define PLL_STATUS_CPUPLLLOCK(CPU) ((uint32_t)(1 << (CPU % 32)))

/* Pointer to SCP PIK */
#define SCP_PIK_PTR ((struct pik_scp_reg *)SCP_PIK_BASE)

#endif /* SCP_PIK_H */
