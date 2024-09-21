/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     CMN node ID.
 */

#ifndef CMN_NODE_ID
#define CMN_NODE_ID

/*
 * CMN node ids
 */
#define MEM_CNTRL00_ID 8
#define MEM_CNTRL01_ID 16
#define MEM_CNTRL02_ID 24
#define MEM_CNTRL03_ID 32
#define MEM_CNTRL04_ID 40
#define MEM_CNTRL05_ID 48
#define MEM_CNTRL06_ID 1032
#define MEM_CNTRL07_ID 1040
#define MEM_CNTRL08_ID 1048
#define MEM_CNTRL09_ID 1056
#define MEM_CNTRL10_ID 1064
#define MEM_CNTRL11_ID 1072

#define NODE_ID_HND  1084

#define NODE_ID_HNT0 0
#define NODE_ID_HNT1 56
#define NODE_ID_HNT2 1024

#define NODE_ID_HNP0 176
#define NODE_ID_HNP1 432
#define NODE_ID_HNP2 688
#define NODE_ID_HNP3 316
#define NODE_ID_HNP4 572
#define NODE_ID_HNP5 828

#define NODE_ID_HNI0 128
#define NODE_ID_HNI1 256
#define NODE_ID_HNI2 384
#define NODE_ID_HNI3 512
#define NODE_ID_HNI4 640
#define NODE_ID_HNI5 768
#define NODE_ID_HNI6 896

#define NODE_ID_SBSX 952

/* D2D */
#define NODE_ID_CCG00 4
#define NODE_ID_CCG01 12
#define NODE_ID_CCG02 20
#define NODE_ID_CCG03 28
#define NODE_ID_CCG04 36
#define NODE_ID_CCG05 44
#define NODE_ID_CCG06 52
#define NODE_ID_CCG07 132
#define NODE_ID_CCG08 260
#define NODE_ID_CCG09 388
#define NODE_ID_CCG10 644
#define NODE_ID_CCG11 772
#define NODE_ID_CCG12 900
#define NODE_ID_CCG13 1028
#define NODE_ID_CCG14 1036
#define NODE_ID_CCG15 1044
#define NODE_ID_CCG16 1052
#define NODE_ID_CCG17 1060
#define NODE_ID_CCG18 1068
#define NODE_ID_CCG19 1076

/* S2S */
#define NODE_ID_CCG20 118
#define NODE_ID_CCG21 308
#define NODE_ID_CCG22 444
#define NODE_ID_CCG23 564
#define NODE_ID_CCG24 700
#define NODE_ID_CCG25 820

#define MESH_SIZE_X 9
#define MESH_SIZE_Y 8

#define IOVB_NODE_ID0   NODE_ID_HNP0
#define IOVB_NODE_ID1   NODE_ID_HNP1
#define IOVB_NODE_ID2   NODE_ID_HNP2
#define IOVB_NODE_ID0_1 NODE_ID_HNP3
#define IOVB_NODE_ID1_1 NODE_ID_HNP4
#define IOVB_NODE_ID2_1 NODE_ID_HNP5

#endif /* CMN_NODE_ID */
