
/*
 * Arm SCP/MCP Software
 * Copyright (c) 2017-2021, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *      MCP Platform support
 */
#ifndef MOD_TELEMETRY_AGENT_H
#define MOD_TELEMETRY_AGENT_H
#include <fwk_id.h>
#include <fwk_macros.h>
#include <fwk_module_idx.h>
struct mod_telemetry_agent_config {
    /*! IRQ number of the receive interrupt line */
    unsigned int irq;
    /*! Base address of the registers of the incoming MHU */
    uintptr_t recv;
    /*! Base address of the registers of the outgoing MHU */
    uintptr_t send;
};
#endif /* MOD_TELEMETRY_AGENT_H */
