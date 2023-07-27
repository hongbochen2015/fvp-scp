/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for the CMN-Cyprus module.
 */

#ifndef INTERNAL_CMN_CYPRUS_UTILS_H
#define INTERNAL_CMN_CYPRUS_UTILS_H

#include <stdint.h>

#define MOD_NAME "[CMN_CYPRUS] "

/*!
 * \brief Coordinate (x, y, port number, device number) of a node in the mesh.
 */
struct node_pos {
    /*! X position of the node in the mesh */
    unsigned int pos_x;

    /*! Y position of the node in the mesh */
    unsigned int pos_y;

    /*! port position of the node in the xp */
    unsigned int port_num;

    /*! Device position of the node in the xp port */
    unsigned int device_num;
};

/*!
 * \brief HN-S node info.
 */
struct hns_info {
    /* Pointer to the HN-S register */
    uintptr_t hns;
    /* Pointer to HN-S node position structure */
    struct node_pos node_pos;
    /* Pointer to the connected XP register */
    uintptr_t xp;
};

/*
 * Retrieve the physical identifier of a node from its hardware node descriptor.
 * This identifier encodes the node's position in the mesh.
 *
 * Note: Multiple node descriptors can share the same identifier if they are
 * related to the same device node in the mesh.
 *
 * \param node_base Pointer to the node descriptor
 *      \pre The node pointer must be valid
 *
 * \return Node's physical identifier
 */
unsigned int get_node_id(void *node_base);

/*
 * Retrieve the logical identifier of a node from its hardware node descriptor.
 * This is an unique identifier (index) among nodes of the same type in the
 * system.
 *
 * \param node_base Pointer to the node base address
 *      \pre The node pointer must be valid
 *
 * \return An integer representing the node's logical identifier
 */
unsigned int get_node_logical_id(void *node_base);

#endif /* INTERNAL_CMN_CYPRUS_UTILS_H */
