/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <mod_system_crashdump_collector.h>
#include <mod_transport.h>

#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_notification.h>

#include <string.h>

#define MOD_NAME "[CRASHDUMP] "

/* System Crashdump Collector context */
struct mod_system_crashdump_collector_dev_ctx {
    const struct mod_system_crashdump_collector_config *config;
    const struct mod_transport_firmware_api *transport_api;
};

static struct mod_system_crashdump_collector_dev_ctx ctx;

static void watchdog_isr(uintptr_t unused)
{
    fwk_interrupt_clear_pending(ctx.config->watchdog_irq);
    fwk_interrupt_disable(ctx.config->watchdog_irq);

    int status;
    uint8_t dummy = 0;

    FWK_LOG_ERR(MOD_NAME "Receive watchdog interrupt");
    status = ctx.transport_api->transmit(
        ctx.config->transport_id,
        MESSAGE_HEADER_CRASHDUMP_EVENT,
        &dummy,
        sizeof(dummy),
        0);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Failed to send Crashdump event to MCP");
    }
}

static void enable_watchdog_interrupt(void)
{
    fwk_interrupt_set_isr_param(
        ctx.config->watchdog_irq, watchdog_isr, (uintptr_t)NULL);

    fwk_interrupt_clear_pending(ctx.config->watchdog_irq);
    fwk_interrupt_enable(ctx.config->watchdog_irq);
}

/*
 * Framework handlers
 */
static int mod_system_crashdump_collector_init(
    fwk_id_t module_id,
    unsigned int unused,
    const void *data)
{
    ctx.config = (struct mod_system_crashdump_collector_config *)data;
    fwk_assert(ctx.config != NULL);

    int rc = fwk_module_bind(
        ctx.config->transport_id,
        ctx.config->transport_api_id,
        &ctx.transport_api);
    if (rc != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Binding Firmware Transport Failed - %d", rc);
    }

    return rc;
}

static int mod_system_crashdump_collector_start(fwk_id_t id)
{
    enable_watchdog_interrupt();

    return FWK_SUCCESS;
}

static int mod_system_crashdump_collector_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    return FWK_SUCCESS;
}

const struct fwk_module module_system_crashdump_collector = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = mod_system_crashdump_collector_init,
    .start = mod_system_crashdump_collector_start,
    .process_notification = mod_system_crashdump_collector_process_notification,
};
