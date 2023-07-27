/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Register definitions for the CMN-Cyprus module.
 */

#ifndef INTERNAL_CMN_CYPRUS_REG_H
#define INTERNAL_CMN_CYPRUS_REG_H

#include <fwk_macros.h>

#include <stdint.h>

/*!
 * Node header registers.
 */
// clang-format off
struct node_header {
    FWK_R uint64_t NODE_INFO;
          uint8_t  RESERVED0[0x80 - 0x8];
    FWK_R uint64_t CHILD_INFO;
          uint8_t  RESERVED1[0x100 - 0x88];
    FWK_R uint64_t CHILD_POINTER[256];
};
// clang-format on

/*!
 * Configuration manager registers.
 */
// clang-format off
struct cmn_cyprus_cfgm_reg {
    FWK_R   uint64_t  NODE_INFO;
    FWK_RW  uint64_t  PERIPH_ID[4];
    FWK_RW  uint64_t  COMPONENT_ID[2];
            uint8_t   RESERVED0[0x80 - 0x38];
    FWK_R   uint64_t  CHILD_INFO;
};
// clang-format on

/*!
 * Crosspoint (XP) registers.
 */
// clang-format off
struct cmn_cyprus_mxp_reg {
    FWK_R  uint64_t  NODE_INFO;
    FWK_R  uint64_t  PORT_CONNECT_INFO[6];
    FWK_R  uint64_t  PORT_CONNECT_INFO_EAST;
    FWK_R  uint64_t  PORT_CONNECT_INFO_NORTH;
           uint8_t   RESERVED0[0x80 - 0x48];
    FWK_R  uint64_t  CHILD_INFO;
           uint8_t   RESERVED1[0x100 - 0x88];
    FWK_R  uint64_t  CHILD_POINTER[32];
           uint8_t   RESERVED2[0xA70 - 0x200];
    FWK_RW uint64_t  PORT_DISABLE;
};
// clang-format on

#define HNS_RN_CLUSTER_MAX    128
#define HNS_RN_PHYIDS_REG_MAX 4

/*!
 * Fully Coherent Home Node (HN-S) registers.
 */
// clang-format off
struct cmn_cyprus_hns_reg {
    FWK_R   uint64_t  NODE_INFO;
            uint8_t   RESERVED0[0x80 - 0x8];
    FWK_R   uint64_t  CHILD_INFO;
            uint8_t   RESERVED1[0x900 - 0x88];
    FWK_R   uint64_t  UNIT_INFO[2];
            uint8_t   RESERVED2[0xD00 - 0x910];
    FWK_RW  uint64_t  SAM_CONTROL;
    FWK_RW  uint64_t  SAM_MEMREGION[2];
            uint8_t   RESERVED3[0xD28 - 0xD18];
    FWK_RW  uint64_t  SAM_CONTROL_2;
            uint8_t   RESERVED4[0xD38 - 0xD30];
    FWK_RW  uint64_t  SAM_MEMREGION_END_ADDR[2];
            uint8_t   RESERVED5[0x1900 - 0xD48];
    FWK_RW  uint64_t  PPU_PWPR;
            uint8_t   RESERVED6[0x3C00 - 0x1908];
    FWK_RW  uint64_t
        HNS_RN_CLUSTER_PHYSID[HNS_RN_CLUSTER_MAX][HNS_RN_PHYIDS_REG_MAX];
};

/* Maximum Non Hash Mem Group regions in first group */
#define NON_HASH_MEM_REG_COUNT 24
/* Maximum Non Hash Mem Group regions in second group */
#define NON_HASH_MEM_REG_GRP2_COUNT 40

/*!
 * Request Node System Address Map (RN-SAM) registers.
 */
// clang-format off
struct cmn_cyprus_rnsam_reg {
    FWK_R   uint64_t  NODE_INFO;
            uint8_t   RESERVED0[0x80 - 0x8];
    FWK_R   uint64_t  CHILD_INFO;
            uint8_t   RESERVED1[0x900 - 0x88];
    FWK_R   uint64_t  UNIT_INFO[2];
            uint8_t   RESERVED2[0xC00 - 0x910];
    FWK_RW  uint64_t  NON_HASH_MEM_REGION[NON_HASH_MEM_REG_COUNT];
    FWK_RW  uint64_t  NON_HASH_MEM_REGION_CFG2[NON_HASH_MEM_REG_COUNT];
    FWK_RW  uint64_t  NON_HASH_TGT_NODEID[16];
    FWK_RW  uint64_t  SYS_CACHE_GRP_REGION[4];
    FWK_RW  uint64_t  HASHED_TGT_GRP_CFG1_REGION[4];
            uint8_t   RESERVED5[0xEA0 - 0xE40];
    FWK_RW  uint64_t  SYS_CACHE_GRP_HN_COUNT;
            uint8_t   RESERVED6[0xEB0 - 0xEA8];
    FWK_RW  uint64_t  SYS_CACHE_GRP_SN_ATTR[2];
            uint8_t   RESERVED7[0xF00 - 0xEC0];
    FWK_RW  uint64_t  SYS_CACHE_GRP_HN_NODEID[16];
            uint8_t   RESERVED8[0x1000 - 0xF80];
    FWK_RW  uint64_t  SYS_CACHE_GRP_SN_NODEID[32];
    FWK_RW  uint64_t  STATUS;
            uint64_t  GIC_MEM_REGION;
            uint8_t   RESERVED9[0x1120 - 0x1110];
    FWK_RW  uint64_t  SYS_CACHE_GRP_CAL_MODE;
    FWK_RW  uint64_t  HASHED_TARGET_GRP_CAL_MODE[3];
    FWK_RW  uint64_t  SYS_CACHE_GRP_SN_SAM_CFG[4];
            uint8_t   RESERVED10[0x20C0 - 0x1160];
    FWK_RW  uint64_t  NON_HASH_MEM_REGION_GRP2[NON_HASH_MEM_REG_GRP2_COUNT];
            uint8_t   RESERVED11[0x24C0 - 0x2200];
    FWK_RW  uint64_t  NON_HASH_MEM_REGION_CFG2_GRP2[NON_HASH_MEM_REG_GRP2_COUNT];
            uint8_t   RESERVED12[0x3100 - 0x2600];
    FWK_RW  uint64_t  HASHED_TGT_GRP_CFG2_REGION[32];
            uint8_t   RESERVED13[0x3400 - 0x3200];
    FWK_RW  uint64_t  HASHED_TARGET_GRP_HASH_CNTL[32];
};
// clang-format on

#endif /* INTERNAL_CMN_CYPRUS_REG_H */
