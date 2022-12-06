/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */
#include <mod_system_info.h>

/*!
 * \brief Get system information data.
 *
 * \details API to be used by the module requesting for the system
 *      information data.
 *
 * \param[out] sys_info Pointer to the system information data.
 *
 * \retval ::FWK_SUCCESS if the sys_info pointer has been successfully set.
 * \retval ::FWK_E_SUPPORT if the system information is not supported by the
 *      product.
 */
int get_system_info(const struct mod_system_info **sys_info);
