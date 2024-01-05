/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Module for configuring PCIe rootports and its memory map.
 */

#ifndef MOD_PCIE_SETUP_H
#define MOD_PCIE_SETUP_H

#include <fwk_id.h>
#include <fwk_module_idx.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*!
 * \brief Type of device attached to PCIe integration controller.
 */
enum mod_pcie_setup_dev_type {
    MOD_PCIE_SETUP_DEV_PCIE,
    MOD_PCIE_SETUP_DEV_NON_PCIE
};

/*!
 * \brief Notification indices.
 */
enum mod_pcie_setup_notification_idx {
    MOD_PCIE_SETUP_NOTIFICATION_IDX_PCIE_INITIALIZED,
    MOD_PCIE_SETUP_NOTIFICATION_COUNT,
};

/*!
 * \brief Defines base address and size of carveout.
 */

struct mod_pcie_setup_carveout {
    /*! Start of the carveout */
    uint64_t start;
    /*! Size of the carveout */
    uint64_t size;
};

/*!
 * \brief Defines regions for ECAM, MMIOL, MMIOH and Bus.
 */
struct mod_pcie_setup_mmap {
    struct mod_pcie_setup_carveout ecam;
    struct mod_pcie_setup_carveout mmiol;
    struct mod_pcie_setup_carveout mmioh;
    struct mod_pcie_setup_carveout bus;
    uint64_t interrupt_id;
};

/*!
 * \brief Placeholder to put ECAM, MMIOL, MMIOH and Bus number info for each RP.
 */
struct mod_pcie_setup_block_mmap {
    uint64_t id;
    uint64_t segment;
    uint64_t translation;
    uint64_t smmu_base;
    uint64_t ep_count;
    struct mod_pcie_setup_mmap ep[];
};

/*!
 * \brief Placeholder to put information of all the block present on the
 *        platform.
 */
struct mod_pcie_setup_block_mmap_list {
    uint64_t block_count;
    uint64_t table_size;
    struct mod_pcie_setup_block_mmap blocks[];
};

/*!
 * \brief configuration for a single end point and memory map for non io macro.
 */
struct mod_pcie_setup_ep_config {
    /*! Valid flag to indicate if the mapping is valid to program */
    bool valid;
    /*! Allow non-secure access
     *
     * By default only secure accesses are allowed. Set this to true to allow
     * non-secure access as well.
     */
    bool allow_ns_access;
    /*! ID of the Root port node. */
    uint8_t rp_node_id;
    /*! Memory map capturing region info for the non pcie IO macro. */
    struct mod_pcie_setup_carveout non_pcie_io_macro_region;
};

/*!
 * \brief Configuration information used for programming IO virtualisation
 *        block.
 */
struct mod_pcie_setup_config {
    /*! NCI GVP base */
    uint64_t reg_base;
    /*! Type of the device that is attached to the PCIe integration controller.
     *
     *  For PCIe device mmio carveouts size and address will be generated during
     *  runtime.
     *
     *  For Non-PCIe device carveout size and address will be fixed during
     *  compile time.
     */
    enum mod_pcie_setup_dev_type type;
    /*! ID of the node in the CMN mesh configuration */
    unsigned int cmn_node_id;
    /*!* ID of the source node in NCI */
    uint8_t nci_source_node_id;
    /*!* ID of the Io Virtualization block. */
    uint8_t block_id;
    /*! Identifier of the SDS structure to place PCIE mmap info. */
    uint32_t sds_struct_id;
    /*! SMMU base address for the block. */
    uint64_t smmu_base;
    /*! End point config for RPs */
    struct mod_pcie_setup_ep_config *ep_config;
};

/*!
 * \brief Platform notification source and notification id
 *
 * \details On platforms that require platform configuration to access the SDS
 *          memory regions, the platform notification can be subscribed. This is
 *          optional for a platform and if provided as module configuration
 *          data, the configuration will be done only after this notification is
 *          processed.
 */
struct mod_pcie_setup_platform_notification {
    /*! Identifier of the notification id */
    const fwk_id_t notification_id;

    /*! Identifier of the module sending the notification */
    const fwk_id_t source_id;
};

/*!
 * \brief Module configuration data used for per chip resource allocation. */
struct mod_pcie_setup_resource_info {
    /*! ID of concrete implementation of CMN interface. */
    fwk_id_t cmn_id;
    /*! ID of concrete implementation of IO Block interface. */
    fwk_id_t io_block_id;
    /*! ID of concrete implementation of Address Remapper. */
    fwk_id_t address_remapper_id;
    /*! ID of CMN map_io_region api. */
    fwk_id_t cmn_api_id;
    /*! ID of IO Block io_block_setup api. */
    fwk_id_t io_block_api_id;
    /*! ID of IO Block address remapper rw api. */
    fwk_id_t address_remapper_api_id;
    /*! Address space size assigned to each chip. */
    uint64_t chip_address_space;
    /*! Memory map information for each of the root complex in IO macro. */
    struct mod_pcie_setup_mmap mmap;
    /*! Number of endpoints in each IO Block. */
    uint8_t ep_count;
    /*! Platform notification source and notification id */
    struct mod_pcie_setup_platform_notification plat_notification;
    /*! Structure ID for PCIe configuration info in SDS table. */
    uint32_t sds_struct_id;
    /*! List of the interrupt IDs for the end points. */
    uint64_t *ep_interrupt_ids;
};

#endif /* MOD_PCIE_SETUP_H */
