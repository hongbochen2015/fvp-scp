/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_CMN_CYPRUS_H
#define MOD_CMN_CYPRUS_H

#include <fwk_id.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * @{
 */

/*!
 * \defgroup GroupModuleCMN_CYPRUS CMN_CYPRUS
 *
 * \brief Arm Coherent Mesh Network (CMN) Cyprus driver module
 *
 * \details This module adds support for the CMN_CYPRUS interconnect
 * @{
 */

/*!
 * \brief Memory region configuration type
 */
enum mod_cmn_cyprus_mem_region_type {
    /*! Input/Output region (serviced by dedicated HN-I and HN-D nodes) */
    MOD_CMN_CYPRUS_MEM_REGION_TYPE_IO,

    /*!
     * Region backed by the system cache (serviced by all HN-S nodes in the
     * system)
     */
    MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE,

    /*!
     * Sub region of the system cache for non-hashed access (serviced by
     * dedicated SN-F nodes).
     */
    MOD_CMN_CYPRUS_REGION_TYPE_SYSCACHE_SUB,
};

/*!
 * \brief Coordinate (x, y, port number) of a node in the mesh
 */
struct node_pos {
    /*! x position of the node in the mesh */
    unsigned int pos_x;

    /*! y position of the node in the mesh */
    unsigned int pos_y;

    /*! port position of the node in the xp */
    unsigned int port_num;
};

/*!
 * \brief Memory region map descriptor
 */
struct mod_cmn_cyprus_mem_region_map {
    /*! Base address */
    uint64_t base;

    /*! Region size in bytes */
    uint64_t size;

    /*! Region configuration type */
    enum mod_cmn_cyprus_mem_region_type type;

    /*!
     * \brief Target node identifier
     *
     * \note Not used for \ref
     * mod_cmn_cyprus_mem_region_type.MOD_CMN_CYPRUS_REGION_TYPE_SYSCACHE_SUB
     * memory regions as it uses the pool of HN-S nodes available in the
     * system
     */
    unsigned int node_id;

    /*!
     * \brief HN-S start and end positions of a SCG/HTG
     *
     * \details Each SCG/HTG covers an address range and this address range can
     * be made to target a group of HN-Ss. These group of HN-Ss are typically
     * bound by an arbitrary rectangle/square in the mesh. To aid automatic
     * programming of the HN-Ss in SCG/HTG along with the discovery process,
     * each SCG/HTG takes hns_pos_start and hns_pos_end. HN-S nodes which are
     * bounded by this range will be assigned to the respective SCG/HTG. This
     * eliminates the process of manually looking at the mesh and assigning the
     * HN-S node ids to a SCG/HTG.
     *
     *                                        hns_pos_end
     *                                             xx
     *                                            xx
     *                                           xx
     *                    ┌─────────────────────xx
     *                    │                     │
     *                    │                     │
     *                    │                     │
     *                    │                     │
     *                    │    nth- SCG/HTG     │
     *                    │                     │
     *                    │                     │
     *                    │                     │
     *                    │                     │
     *                   xx─────────────────────┘
     *                  xx
     *                 xx
     *                xx
     *         hns_pos_start
     */

    /*!
     * \brief HN-S's bottom left node position
     *
     * \details \ref hns_pos_start is the HN-S's bottom left node position in
     * the rectangle covering the HN-Ss for a SCG/HTG
     *
     * \note To be used only with \ref
     * mod_cmn_cyprus_mem_region_type.MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE
     * memory regions.
     */
    struct node_pos hns_pos_start;

    /*!
     * \brief HN-S's top right node position
     *
     * \details \ref hns_pos_start is the HN-S's bottom left node position in
     * the rectangle covering the HN-Ss for a SCG/HTG
     *
     * \note To be used only with \ref
     * mod_cmn_cyprus_mem_region_type.MOD_CMN_CYPRUS_MEM_REGION_TYPE_SYSCACHE
     * memory regions.
     */
    struct node_pos hns_pos_end;
};

/*!
 * \brief HN-S to SN-F memory striping modes
 */
enum mod_cmn_cyprus_hns_to_snf_mem_strip_mode {
    /* Direct mapping */
    MOD_CMN_CYPRUS_1_SN_MODE,
    /* 3-SN mode */
    MOD_CMN_CYPRUS_3_SN_MODE,
    /* 5-SN mode */
    MOD_CMN_CYPRUS_5_SN_MODE,
    /* 6-SN mode */
    MOD_CMN_CYPRUS_6_SN_MODE,
};

/*!
 * \brief Hierarchical hashing configuration
 */
struct mod_cmn_cyprus_hierarchical_hashing {
    /*!
     * \brief Number of HN-Ss per cluster.
     *
     * \note The value should not account for \ref
     * mod_cmn_cyprus_config.hns_cal_mode
     */
    unsigned int hns_cluster_count;

    /*!
     * \brief HN-S to SN-F hashing mode.
     */
    enum mod_cmn_cyprus_hns_to_snf_mem_strip_mode sn_mode;

    /*!
     * \brief Top PA address bit 0 to use for striping
     *
     * \note top_address_bit0 should match with the value in HN-S to SN-F strip
     * setting
     */
    unsigned int top_address_bit0;

    /*!
     * \brief Top PA address bit 1 to use for striping
     *
     * \note top_address_bit1 should match with the value in HN-S to SN-F strip
     * setting
     */
    unsigned int top_address_bit1;

    /*!
     * \brief Top PA address bit 2 to use for striping
     *
     * \note top_address_bit2 should match with the value in HN-S to SN-F strip
     * setting
     */
    unsigned int top_address_bit2;
};

/*!
 * \brief CMN_CYPRUS configuration data
 */
struct mod_cmn_cyprus_config {
    /*! Peripheral base address. */
    uintptr_t base;

    /*! Size along x-axis of the interconnect mesh */
    unsigned int mesh_size_x;

    /*! Size along y-axis of the interconnect mesh */
    unsigned int mesh_size_y;

    /*! Default HN-D node identifier containing the global configuration */
    unsigned int hnd_node_id;

    /*!
     * \brief Table of SN-Fs used as targets for the HN-S nodes
     *
     * \details Each entry of this table corresponds to a HN-S node in the
     *      system. The HN-S's logical identifiers are used as indices in this
     *      table
     */
    const unsigned int *snf_table;

    /*! Number of entries in the \ref snf_table */
    size_t snf_count;

    /*! Hierarchical hashing support */
    bool hierarchical_hashing_enable;

    /*! Hierarchical hashing configuration */
    struct mod_cmn_cyprus_hierarchical_hashing hierarchical_hashing_config;

    /*! Table of region memory map entries */
    const struct mod_cmn_cyprus_mem_region_map *mmap_table;

    /*! Number of entries in the \ref mmap_table */
    size_t mmap_count;

    /*! Address space size of the chip */
    uint64_t chip_addr_space;

    /*! Identifier of the clock that this device depends on */
    fwk_id_t clock_id;

    /*!
     * \brief HN-S with CAL support flag
     * \details When set to true, enables HN-S with CAL support. This flag will
     * be used only if HN-S is found to be connected to CAL (When connected to
     * a CAL port, node id of HN-S will be a odd number).
     */
    bool hns_cal_mode;
};

/*!
 * @}
 */

/*!
 * @}
 */

#endif /* MOD_CMN_CYPRUS_H */
