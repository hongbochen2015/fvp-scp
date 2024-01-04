/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     The dynamic address translation serves as an interface for accessing
 *     address space without requiring permanent mapping in the ATU. It
 *     operates by reserving a carveout to map to any region in the target
 *     memory space and provides APIs for 8, 16, 32, and 64-bit Read/Write
 *     operations. These APIs map a given address to the reserved carveout
 *     window and then perform the Read/Write operation. If the subsequent
 *     address falls within the window, the Read/Write operation is carried out
 *     without the need for remapping the address.
 */

#ifndef ATU_DYNAMIC_ADDRESS_TRANSLATION_H
#define ATU_DYNAMIC_ADDRESS_TRANSLATION_H

#include <fwk_id.h>

#include <stddef.h>
#include <stdint.h>

/*!
 * \brief Sets the context used for dynamically mapping address.
 *
 * \param device_ctx Context of the ATU device used for mapping.
 * \param device_id  Id of the ATU device used for mappin.
 *
 * \retval ::FWK_E_SUPPORT The context is alreay initialised.
 * \retval ::FWK_SUCCESS The context successfully initialised.
 */
int set_device_ctx(struct atu_device_ctx *device_ctx, fwk_id_t device_id);

/*!
 * \brief Get the pointer to the Dynamic translation Read and Write APIs.
 *
 * \return Pointer to the Dynamic read and write APIs.
 */
struct interface_address_remapper_rw_api *mod_atu_get_rw_apis(void);

#endif /* MOD_DYNAMIC_ADDRESS_TRANSLATION_H */
