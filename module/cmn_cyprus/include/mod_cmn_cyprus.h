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

/*! Maximum CCG Protocol Links supported */
#define CMN_CYPRUS_MAX_CCG_PROTOCOL_LINKS 3

/*! Maximum RA SAM Address regions */
#define CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION 8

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

    /*!
     * Region used for CCG access (serviced by the CCRA nodes).
     */
    MOD_CMN_CYPRUS_REGION_TYPE_CCG,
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

struct hns_info {
    /* Pointer to the HN-S register */
    uintptr_t hns;
    /* Pointer to HN-S node position structure */
    struct node_pos node_pos;
    /* Pointer to the connected XP register */
    uintptr_t xp;
};

/* Maximum Non Hash Mem Group regions in first group */
#define NON_HASH_MEM_REG_COUNT 24
/* Maximum Non Hash Mem Group regions in second group */
#define NON_HASH_MEM_REG_GRP2_COUNT 40

/*
 * Request Node System Address Map (RN-SAM) registers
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

/* External nodes that require RN-SAM mapping during run-time */
struct external_rnsam_tuple {
    unsigned int node_id;
    struct cmn_cyprus_rnsam_reg *node;
};

/* Pair of CCG Request Agent (CCG_RA) register and its node-id */
struct ccg_ra_reg_tuple {
    unsigned int node_id;
    struct cmn_cyprus_ccg_ra_reg *ccg_ra_reg;
};

/* Pair of CCG Request Agent (CCG_HA) register and its node-id */
struct ccg_ha_reg_tuple {
    unsigned int node_id;
    struct cmn_cyprus_ccg_ha_reg *ccg_ha_reg;
};

/* Pair of CCG Link Agent (CCLA) register and its node-id */
struct ccla_reg_tuple {
    unsigned int node_id;
    struct cmn_cyprus_ccla_reg *ccla_reg;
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
     * mod_cmn_cyprus_mem_region_type.MOD_CMN_CYPRUS_REGION_TYPE_SYSCACHE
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
 * \brief Mesh configuration data.
 * \note Used when \ref skip_discovery flag is enabled.
 */
struct mod_cmn_cyprus_mesh_info {
    /* Total count of the internal RNSAM in the mesh */
    unsigned int internal_rnsam_count;
    /* Total count of the HN-S nodes in the mesh */
    unsigned int hns_count;
    /* Total count of the RN-D nodes in the mesh */
    unsigned int rnd_count;
    /* Total count of the RN-F nodes in the mesh */
    unsigned int rnf_count;
    /* Total count of the RN-I nodes in the mesh */
    unsigned int rni_count;
    /* Internal RNSAM table */
    struct cmn_cyprus_rnsam_reg **internal_rnsam_table;
    /* HN-S node table */
    struct hns_info *hns_table;
    /* Node count of CCG_RA, CCG_HA, CCLA nodes each. */
    size_t ccg_node_count;
    /* CCG_RA register and node_id pairs */
    struct ccg_ra_reg_tuple *ccg_ra_reg_table;
    /* CCG_HA register and node_id pairs */
    struct ccg_ha_reg_tuple *ccg_ha_reg_table;
    /* CCLA register and node_id pairs */
    struct ccla_reg_tuple *ccla_reg_table;
};

/*!
 * \brief Isolated HN-S node info
 */
struct isolated_hns_info {
    /* Identifier of the isolated HN-S node */
    unsigned int node_id;
    /* Base address of the isolated HN-S node */
    void *base_addr;
};

/*
 * \brief Remote Agent to Link ID mapping
 *
 * \details Each CCG nodes can communicate up to three remote CCG protocol
 *      links. Each remote agent, identified by their AgentID (RAID or HAID)
 *      will be behind one of these three links. This structure holds the start
 *      and end Agent IDs for each link. The remote AgentID to LinkID LUT
 *      registers (por_{ccg_ra,ccg_ha, ccla}_agentid_to_linkid_reg<X>) will be
 *      configured sequentially from
 *      ::mod_cmn_cyprus_agentid_to_linkid_map::remote_agentid_start and
 *      ::mod_cmn_cyprus_agentid_to_linkid_map::remote_agentid_end values. For
 *      all three links, corresponding to these remote Agent IDs, HN-S's
 *      RN_PHYS_ID registers will be programmed with the node id of the CCG
 *      block.
 */
struct mod_cmn_cyprus_agentid_to_linkid_map {
    /*! Remote Agent ID start */
    unsigned int remote_agentid_start;

    /*! Remote Agent ID end */
    unsigned int remote_agentid_end;
};

/*!
 * \brief Remote Memory region map descriptor which will be used by CCRA SAM
 *      programming
 */
struct mod_cmn_cyprus_ra_mem_region_map {
    /*! Base address */
    uint64_t base;

    /*! Region size in bytes */
    uint64_t size;

    /*! Target HAID of remote CCG for CCRA SAM Address region */
    unsigned int remote_haid;
};

/*!
 * \brief CCG block descriptor
 *
 * \details Each CCG block can have up to eight remote memory map
 *      ::mod_cmn_cyprus_ra_mem_region_map descriptors and can have three links
 *      which can target range of remote agent ids. User is expected to assign
 *      an Home AgentID (HAID) ::mod_cmn_cyprus_ccg_config::haid for each
 *      logical ids of the CCG blocks. Overall structure of the descriptor is
 *      shown below:
 *
 *         +----------------------------------------------------------+
 *         | mod_cmn_cyprus_ccg_config<ldid>                              |
 *         |                                                          |
 *         |   HAID = haid                                            |
 *         +----------------------------------+-----------------------+
 *         | ra_mmap_table0                   | agentid_to_linkid_map0|
 *         |                                  |  remote_agent_id_start|
 *         | base..base+size --> remote_haid  |  .                    |
 *         |                                  |  .                    |
 *         +----------------------------------+  .                    |
 *         | ra_mmap_table1                   |  .                    |
 *         |                                  |  remote_agent_id_end  |
 *         | base..base+size --> remote_haid  |                       |
 *         |                                  +-----------------------+
 *         +----------------------------------+ agentid_to_linkid_map1|
 *         | .                                |  remote_agent_id_start|
 *         | .                                |  .                    |
 *         | .                                |  .                    |
 *         | .                                |  .                    |
 *         | .                                |  .                    |
 *         | .                                |  remote_agent_id_end  |
 *         +----------------------------------+                       |
 *         | ra_mmap_table6                   +-----------------------+
 *         |                                  | agentid_to_linkid_map2|
 *         | base..base+size --> remote_haid  |  remote_agent_id_start|
 *         |                                  |  .                    |
 *         +----------------------------------+  .                    |
 *         | ra_mmap_table7                   |  .                    |
 *         |                                  |  .                    |
 *         | base..base+size --> remote_haid  |  remote_agent_id_end  |
 *         |                                  |                       |
 *         +----------------------------------+-----------------------+
 */
struct mod_cmn_cyprus_ccg_config {
    /*! Logical ID of the CCG block to which this configuration applies */
    unsigned int ldid;

    /*! Unique HAID in a multi-chip system. This has to be assigned manually */
    unsigned int haid;

    /*! Number of remote RN Caching agents. */
    unsigned int remote_rnf_count;

    /*! Table of region memory map entries */
    const struct mod_cmn_cyprus_mem_region_map
        remote_mmap_table[CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION];

    /*! Table of remote region memory map entries */
    const struct mod_cmn_cyprus_ra_mem_region_map
        ra_mmap_table[CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION];

    /*! Table of remote agent ids start and end backed by the links */
    struct mod_cmn_cyprus_agentid_to_linkid_map
        remote_agentid_to_linkid_map[CMN_CYPRUS_MAX_CCG_PROTOCOL_LINKS];

    /*! SMP Mode */
    bool smp_mode;

    /*!
     * \brief CCLA to CCLA direct connect mode
     *
     * \details CCG enables direct connection of CXS interface from the CCLA on
     * one CMN Cyprus to the CXS interface of the other. When such connection is
     * present, set this option to true in order to enable upper link layer to
     * upper link layer connection between CCLAs.
     */
    bool ull_to_ull_mode;

    /*! Port Aggregation Mode */
    bool port_aggregate;

    /*!
     * \brief Logical ID (LDID) of the CCG to which port aggregation pair to be
     *      created
     */
    unsigned int port_aggregate_ldid;

    /*! HAID of the CCG to which port aggregation pair to be created */
    unsigned int port_aggregate_haid;

    /*!
     * \brief Target HAID of remote CCG for CCRA SAM Address region for
     *      the port aggregated CCG block
     */
    unsigned int port_aggregate_remote_haid[CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION];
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

    /*! Flag to indicate whether discovery can be skipped */
    bool skip_discovery;

    /*! Mesh info. Used when \ref skip_discovery flag is set */
    struct mod_cmn_cyprus_mesh_info *mesh_info;

    /*! List of HN-S nodes to be isolated in the mesh */
    struct isolated_hns_info *isolated_hns_table;

    /*! Number of entries in the \ref isolated_hns_nodes */
    size_t isolated_hns_count;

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

    /*! Table of CCG configuration */
    const struct mod_cmn_cyprus_ccg_config *ccg_config_table;

    /*!
     * \brief Number of entries in the
     *      ::mod_cmn_cyprus_config::ccg_config_table table.
     */
    const size_t ccg_table_count;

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
 * \brief Module API indices
 */
enum mod_cmn_cyprus_api_idx {
    MOD_CMN_CYPRUS_API_IDX_MAP_IO_REGION,
    MOD_CMN_CYPRUS_API_COUNT,
};

/*!
 * \brief Module interface to manage the mappings in RN-SAM
 */
struct mod_cmn_cyprus_memmap_rnsam_api {
    /*!
     * \brief Program the given IO memory carveout region in the RN-SAM of all
     *        the nodes.
     * \param base Base address of the carveout region to be mapped.
     * \param size Size of the carveout region.
     * \param node_id Target node id to which carveout region will be mapped.
     *
     * \return FWK_SUCCESS The carveout region was mapped succesfully.
     * \return FWK_E_DATA Invalid region.
     */
    int (*map_io_region)(uint64_t base, size_t size, uint32_t node_id);
};

/*!
 * @}
 */

/*!
 * @}
 */

#endif /* MOD_CMN_CYPRUS_H */
