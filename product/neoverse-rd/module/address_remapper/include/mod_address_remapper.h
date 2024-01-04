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

#ifndef MOD_ADDRESS_REMAPPER_H
#define MOD_ADDRESS_REMAPPER_H

#include <fwk_id.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \ingroup GroupModules Modules
 * \defgroup GroupModuleAddressRemapper Address Remapper
 *
 * \brief Address Remapper module.
 *
 * \details This module implements Address Remapper layout for the platform.
 * \{
 */

/*!
 * \brief Module API indices
 */
enum mod_address_remapper_api_idx {
    MOD_ADDRESS_REMAPPER_API_IDX_MEM_RW,
    MOD_ADDRESS_REMAPPER_API_IDX_MAX,
};

struct mod_address_remapper_config {
    uintptr_t map_address;
    uintptr_t map_size;
    fwk_id_t atu_id;
    fwk_id_t atu_api_id;
};

/*!
 * \}
 */

/*!
 * \}
 */
#endif /* MOD_ADDRESS_REMAPPER_H */
