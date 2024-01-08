/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     IO Block driver module to define IO block configuration for RD Fremont
 *     platform.
 */

#ifndef MOD_IO_BLOCK_H
#define MOD_IO_BLOCK_H

#include <fwk_id.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \ingroup GroupModules Modules
 * \defgroup GroupModuleIOBlock IO Block
 *
 * \brief Io Block module.
 *
 * \details This module implements IO Block layout for the platform.
 * \{
 */

/*!
 * \brief Module API indices
 */
enum mod_io_block_api_idx {
    MOD_IO_BLOCK_API_IDX_MAP_REGION,
    MOD_IO_BLOCK_API_IDX_MAX,
};

struct mod_io_block_region {
    uint64_t base;
    uint64_t size;
};

struct mod_io_block_mem_map {
    uint32_t src_id;
    uint32_t dst_id;
    uint32_t count;
    struct mod_io_block_region *regions;
};

struct mod_io_block_element_config {
    uint64_t base;
    uint32_t mapping_count;
    struct mod_io_block_mem_map *mappings;
};

struct mod_io_block_platform_notification {
    /*! Identifier of the notification id */
    const fwk_id_t notification_id;

    /*! Identifier of the module sending the notification */
    const fwk_id_t source_id;
};

struct mod_io_block_config {
    fwk_id_t nci_id;
    fwk_id_t nci_api_id;
    fwk_id_t atu_id;
    fwk_id_t atu_api_id;
    struct mod_io_block_platform_notification plat_notification;
    uintptr_t logical_region_base;
    size_t logical_region_size;
    uint64_t chip_offset;
};

/*!
 * \}
 */

/*!
 * \}
 */
#endif /* MOD_IO_BLOCK_H */
