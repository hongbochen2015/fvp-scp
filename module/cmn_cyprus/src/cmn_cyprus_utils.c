/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for the CMN-Cyprus module.
 */

#include <internal/cmn_cyprus_reg.h>
#include <internal/cmn_cyprus_utils.h>

#include <mod_cmn_cyprus.h>

#include <inttypes.h>
#include <stdint.h>

/* Node Info */
#define CMN_CYPRUS_NODE_INFO_ID             UINT64_C(0x00000000FFFF0000)
#define CMN_CYPRUS_NODE_INFO_ID_POS         16
#define CMN_CYPRUS_NODE_INFO_LOGICAL_ID     UINT64_C(0x0000FFFF00000000)
#define CMN_CYPRUS_NODE_INFO_LOGICAL_ID_POS 32

unsigned int get_node_id(void *node_base)
{
    struct node_header *node = node_base;
    return (node->NODE_INFO & CMN_CYPRUS_NODE_INFO_ID) >>
        CMN_CYPRUS_NODE_INFO_ID_POS;
}

unsigned int get_node_logical_id(void *node_base)
{
    struct node_header *node = node_base;
    return (node->NODE_INFO & CMN_CYPRUS_NODE_INFO_LOGICAL_ID) >>
        CMN_CYPRUS_NODE_INFO_LOGICAL_ID_POS;
}
