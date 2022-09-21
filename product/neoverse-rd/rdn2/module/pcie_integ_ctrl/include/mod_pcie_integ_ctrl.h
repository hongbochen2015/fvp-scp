/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     PCIe Integration Control register intialization module for Neoverse
 *     reference design platforms.
 */

#ifndef MOD_PCIE_INTEG_CTRL_H
#define MOD_PCIE_INTEG_CTRL_H

#include <fwk_id.h>
#include <fwk_module_idx.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \ingroup GroupModules Modules
 * \defgroup GroupModulePCIeIntegCtrl PCIe integ ctrl
 *
 * \brief PCIe integration control module.
 *
 * \details This module implements PCIe integration control register
 *    initialization.
 * \{
 */

/*!
 * \brief Type of device attached to PCIe integration controller.
 */
enum mod_pcie_integ_ctrl_dev_type {
    MOD_PCIE_INTEG_CTRL_DEV_PCIE,
    MOD_PCIE_INTEG_CTRL_DEV_NON_PCIE
};

/*!
 * \brief Defines base address and size of carveout.
 */
struct mod_pcie_integ_ctrl_carveout {
    /*! Start of the carveout */
    uint64_t start;
    /*! Size of the carveout */
    uint64_t size;
};

/*!
 * \brief Defines regions for ECAM, MMIOL, MMIOH and Bus.
 */
struct mod_pcie_integ_ctrl_mmap {
    struct mod_pcie_integ_ctrl_carveout ecam1;
    struct mod_pcie_integ_ctrl_carveout mmiol;
    struct mod_pcie_integ_ctrl_carveout mmioh;
    struct mod_pcie_integ_ctrl_carveout bus;
    uint64_t base_interrupt_id;
};

/*!
 * \brief Placeholder to put ECAM, MMIOL, MMIOH and Bus number info for each x16
 * x8, x4_1, and x4_0.
 */
struct mod_pcie_integ_ctrl_ep_mmap {
    struct mod_pcie_integ_ctrl_mmap x4_0;
    struct mod_pcie_integ_ctrl_mmap x4_1;
    struct mod_pcie_integ_ctrl_mmap x8;
    struct mod_pcie_integ_ctrl_mmap x16;
};

/*!
 * \brief End point configuration to be passed to the next stage binary via SDS.
 */
struct mod_pcie_integ_ctrl_ep_sds_info {
    struct mod_pcie_integ_ctrl_ep_mmap mmap;
    uint64_t segment;
    uint64_t hostbridge_id;
    uint64_t translation;
};

/*!
 * \brief configuration for a single end point and memory map for non io macro.
 */
struct mod_pcie_integ_ctrl_ep_config {
    /*! Valid flag to indicate if the mapping is valid to program */
    bool valid;

    /*! Allow non-secure access
     *
     * By default only secure accesses are allowed. Set this to true to allow
     * non-secure access as well.
     */
    bool allow_ns_access;

    /*! Memory map capturing region info for the non pcie IO macro. */
    struct mod_pcie_integ_ctrl_carveout non_pcie_io_macro_region;
};

/*!
 * \brief Module configuration data used for per chip resource allocation. */
struct mod_pcie_integ_ctrl_resource_info {
    /*! Address space size assigned to each chip. */
    uint64_t chip_address_space;

    /*! Memory map information for each of the root complex in IO macro. */
    struct mod_pcie_integ_ctrl_mmap mmap;
    uint64_t x4_0_base_interrupt_id;
    uint64_t x4_1_base_interrupt_id;
    uint64_t x8_base_interrupt_id;
    uint64_t x16_base_interrupt_id;

    /*! Transport channel IDs for cross-chip SCP communication.
     *
     * Each SCP has 3 transport channels for cross-chip inter-scp communication.
     * So, the identifiers corresponding to the cross-chip transport channels,
     * as defined in the transport module should be passed via config data.
     */
    fwk_id_t transport_ids[3];
};

/*!
 * \brief PCIe Integration control registers configuration data which contains
 * mapping of x4_0, x4_1, x8 and x16.
 */
struct mod_pcie_integ_ctrl_config {
    /*! Register base of IO Macro instance */
    uintptr_t reg_base;

    /*! Type of the device that is attached to the PCIe integration controller.
     *
     *  For PCIe device mmio carveouts size and address will be generated during
     *  runtime.
     *
     *  For Non-PCIe device carveout size and address will be fixed during
     *  compile time.
     */
    enum mod_pcie_integ_ctrl_dev_type type;

    /*! End point config for x4_0 */
    struct mod_pcie_integ_ctrl_ep_config x4_0;

    /*! End point config for x4_1 */
    struct mod_pcie_integ_ctrl_ep_config x4_1;

    /*! End point config for x8 */
    struct mod_pcie_integ_ctrl_ep_config x8;

    /*! End point config for x16 */
    struct mod_pcie_integ_ctrl_ep_config x16;

    /*! Identifier of the clock this module depends on */
    fwk_id_t clock_id;

    /*! ID of the node in the CMN mesh configuration */
    unsigned int node_id;

    /*!
     * Identifier of the SDS structure to place PCIE mmap info.
     */
    uint32_t sds_struct_id;

    /*! Id of the IO Macro block */
    uint64_t hostbridge_id;
};

/*!
 * \brief PCIe Integ ctrl notification indices.
 */
enum mod_pcie_integ_ctrl_notification_idx {
    /*! The SDS region has been updated */
    MOD_PCIE_INTEG_CTRL_NOTIFICATION_IDX_SDS_UPDATED,

    /*! Number of defined notifications */
    MOD_PCIE_INTEG_CTRL_NOTIFICATION_IDX_COUNT
};

/*!
 * \brief Identifier for the ::MOD_SDS_NOTIFICATION_IDX_INITIALIZED
 *     notification.
 */
static const fwk_id_t mod_pcie_integ_ctrl_notification_sds_updated =
    FWK_ID_NOTIFICATION_INIT(
        FWK_MODULE_IDX_PCIE_INTEG_CTRL,
        MOD_PCIE_INTEG_CTRL_NOTIFICATION_IDX_SDS_UPDATED);

/*!
 * \brief Indices of the interfaces exposed by the module.
 */
enum mod_pcie_integ_ctrl_api_idx {
    /*! API index for the driver interface of the TRANSPORT module */
    MOD_PCIE_INTEG_CTRL_API_IDX_TRANSPORT,

    /*! Number of exposed interfaces */
    MOD_PCIE_INTEG_CTRL_API_COUNT,
};

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* MOD_PCIE_INTEG_CTRL_H */
