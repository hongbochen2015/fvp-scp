/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef TEST_FWK_MODULE_MODULE_IDX_H
#define TEST_FWK_MODULE_MODULE_IDX_H

#include <fwk_id.h>

enum fwk_module_idx {
    FWK_MODULE_IDX_CMN_CYPRUS,
    FWK_MODULE_IDX_CLOCK,
    FWK_MODULE_IDX_SYSTEM_INFO,
    FWK_MODULE_IDX_TIMER,
    FWK_MODULE_IDX_COUNT,
};

enum fwk_element_idx {
    FWK_ELEMENT_IDX_DUMMY,
    FWK_ELEMENT_IDX_FAKE_CLOCK,
    FWK_ELEMENT_IDX_COUNT,
};

#endif /* TEST_FWK_MODULE_MODULE_IDX_H */
