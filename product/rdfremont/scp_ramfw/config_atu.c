/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "scp_platform_transport.h"

#include <mod_atu.h>
#include <mod_transport.h>

#include <fwk_element.h>
#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module.h>

/* Pass an empty table since the SCP firmware does not configure the ATU */
static const struct fwk_element translation_region_table[] = {0};

static const struct fwk_element *atu_get_region_table(fwk_id_t module_id)
{
    return translation_region_table;
}

const struct fwk_module_config config_atu = {
    .data =
        &(struct mod_atu_config) {
            .timer_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_TIMER, 0),
            .transport_id =
                FWK_ID_ELEMENT_INIT(
                    FWK_MODULE_IDX_TRANSPORT,
                    SCP_PLATFORM_TRANSPORT_IDX_ATU),
        },
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(atu_get_region_table),
};
