/*
 * Arm SCP/MCP Software
 * Copyright (c) 2018-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <mod_pcid.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_module.h>
#include <fwk_status.h>

#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

struct mod_pcid_ctx {
    /* pcid config */
    const struct mod_pcid_config *config;
    /* bool determining whether init has been run */
    bool initialized;
};

static struct mod_pcid_ctx pcid_ctx;

bool mod_pcid_check_registers(const struct mod_pcid_registers *registers,
                              const struct mod_pcid_registers *expected)
{
    FWK_R uint32_t* registers_as_array;
    FWK_R uint32_t* expected_as_array;
    enum mod_pcid_register_flags enabled;
    int i;

    fwk_assert(registers != NULL);
    fwk_assert(expected != NULL);
    fwk_assert(pcid_ctx.initialized);

    if (pcid_ctx.config->enabled_pcid_registers == MOD_PCID_REGISTER_ALL) {
        return !memcmp(registers, expected, sizeof(*registers));
    }
    else {
        registers_as_array = (FWK_R uint32_t *)registers;
        expected_as_array = (FWK_R uint32_t *)expected;
        enabled = pcid_ctx.config->enabled_pcid_registers;
        i = 0;
        while (enabled) {
            if ((enabled & 1)
                && (registers_as_array[i] != expected_as_array[i]))
            {
                return false;
            }
            enabled >>= 1;
            i++;
        }
        return true;
    }
}

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
void _mod_pcid_log_registers(const struct mod_pcid_registers *registers,
                             const struct mod_pcid_registers *expected)
{
    FWK_R uint32_t* registers_as_array;
    FWK_R uint32_t* expected_as_array;
    enum mod_pcid_register_flags enabled;
    int i;

    FWK_LOG_INFO("[PCID] display registers in address order:");
    registers_as_array = (FWK_R uint32_t *)registers;
    expected_as_array = (FWK_R uint32_t *)expected;
    enabled = pcid_ctx.config->enabled_pcid_registers;
    i = 0;
    while (enabled) {
        if (enabled & 1) {
            FWK_LOG_INFO(
                "[PCID]    %d: value %" PRIX32 ", expected %" PRIX32,
                i, registers_as_array[i], expected_as_array[i]);
        }
        else {
            FWK_LOG_INFO("[PCID]    %d: register disabled", i);
        }
        enabled >>= 1;
        i++;
    }
}
#endif

static int pcid_init(fwk_id_t module_id,
                     unsigned int element_count,
                     const void *data)
{
    if ((data == NULL) || (element_count > 0))
        return FWK_E_PANIC;

    pcid_ctx.config = data;
    pcid_ctx.initialized = true;

    return FWK_SUCCESS;
}

const struct fwk_module module_pcid = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .init = pcid_init,
};
