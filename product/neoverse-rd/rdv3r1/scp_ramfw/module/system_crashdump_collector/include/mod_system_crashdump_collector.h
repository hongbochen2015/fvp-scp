/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     System Crashdump Collector
 */

#ifndef MOD_SYSTEM_CRASHDUMP_COLLECTOR_H
#define MOD_SYSTEM_CRASHDUMP_COLLECTOR_H

#include <fwk_id.h>

/* Protocol Id : OEM (0x80), Message Id : 0x3 */
#define MESSAGE_HEADER_CRASHDUMP_EVENT 0x20003

/*!
 * \brief Configuration data for a system crashdump collector.
 */
struct mod_system_crashdump_collector_config {
    /*!
     * Identifier of the transport api that this collector depends on.
     */
    fwk_id_t transport_api_id;

    /*!
     * Identifier of the transport module that this collector depends on.
     */
    fwk_id_t transport_id;

    /*!
     * Watchdog IRQ number
     */
    const unsigned int watchdog_irq;
};

#endif /* MOD_SYSTEM_CRASHDUMP_COLLECTOR_H */
