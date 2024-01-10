/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     SCP Platform Support - Power Management
 */

#include "platform_core.h"
#include "scp_cfgd_transport.h"
#include "scp_fw_mmap.h"

#include <internal/scp_platform.h>

#include <mod_power_domain.h>
#include <mod_system_power.h>
#include <mod_transport.h>

#include <fwk_core.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_status.h>

#include <fmw_cmsis.h>

/* SCMI message header format bit field */
#define SCMI_MSG_ID_SHIFT               0
#define SCMI_MSG_ID_WIDTH               8
#define SCMI_MSG_ID_MASK                ((1 << SCMI_MSG_ID_WIDTH) - 1)

#define SCMI_MSG_PROTO_ID_SHIFT         10
#define SCMI_MSG_PROTO_ID_WIDTH         8
#define SCMI_MSG_PROTO_ID_MASK          ((1 << SCMI_MSG_PROTO_ID_WIDTH) - 1)

#define SCMI_MSG_TOKEN_SHIFT            18
#define SCMI_MSG_TOKEN_WIDTH            10
#define SCMI_MSG_TOKEN_MASK             ((1 << SCMI_MSG_TOKEN_WIDTH) - 1)

#define SCMI_MSG_CREATE(_protocol, _msg_id, _token)                            \
        ((((_protocol) & SCMI_MSG_PROTO_ID_MASK) << SCMI_MSG_PROTO_ID_SHIFT) | \
        (((_msg_id) & SCMI_MSG_ID_MASK) << SCMI_MSG_ID_SHIFT) |                \
        (((_token) & SCMI_MSG_TOKEN_MASK) << SCMI_MSG_TOKEN_SHIFT))

#define SCMI_SYS_PWR_PROTO_ID                   0x12
#define SCMI_SYS_PWR_STATE_SET_MSG              0x3

/*! Transport API to send/respond to a message */
const struct mod_transport_firmware_api *transport_api;

/* Module 'power_domain' restricted API pointer */
static struct mod_pd_restricted_api *pd_restricted_api;

/* Count of number of warm reset completion check iterations */
static unsigned int warm_reboot_check_cnt;

/* Event for checking power domain status */
static struct fwk_event_light check_pd_off_event = {
    .id = mod_scp_platform_event_check_ppu_off,
    .target_id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_SCP_PLATFORM),
};


/* System shutdown function */
static int platform_shutdown(enum mod_pd_system_shutdown system_shutdown)
{
    int status;
    fwk_id_t rss_transport_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_SCP_PLATFORM,
        SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_RSS);
    fwk_id_t mcp_transport_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
        SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_MCP);
    uint32_t msg_header = SCMI_MSG_CREATE(SCMI_SYS_PWR_PROTO_ID,
        SCMI_SYS_PWR_STATE_SET_MSG, 0);
    uint32_t power_down_mode = (uint32_t)system_shutdown;

    /* Inform RSS prior to MCP in case of shutdown. And for reboot, inform MCP first */
    if (power_down_mode == MOD_PD_SYSTEM_SHUTDOWN) {
        status = transport_api->transmit(rss_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to RSS");
            return status;
        }
	/* TODO: Expect a response from RSS */

        status = transport_api->transmit(mcp_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to MCP");
            return status;
        }
    } else {
        status = transport_api->transmit(mcp_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to MCP");
            return status;
        }
	/* TODO: Expect a response from MCP */

        status = transport_api->transmit(rss_transport_id,
            msg_header,
            (const void *)&power_down_mode,
            sizeof (power_down_mode),
            false);

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("[SCP_PLATFORM] ERROR! Unable to send shutdown request "
                "to RSS");
            return status;
        }
	/* TODO: Expect a response from RSS */
    }

    while (1) {
        __WFI();
    }

    return FWK_E_DEVICE;
}

/* Module 'system_power' driver interface */
const struct mod_system_power_driver_api platform_system_pwr_drv_api = {
    .system_shutdown = platform_shutdown,
};

const void *get_platform_system_power_driver_api(void)
{
    return &platform_system_pwr_drv_api;
}

int platform_power_mgmt_bind(void)
{
    int status;

    /* Bind to RSS transport shutdown channel */
    status = fwk_module_bind(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
            SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_RSS),
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE),
        &transport_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Bind to MCP transport shutdown channel */
    status = fwk_module_bind(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT,
            SCP_CFGD_MOD_TRANSPORT_EIDX_SYSTEM_SHUTDOWN_MCP),
        FWK_ID_API(FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE),
        &transport_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return fwk_module_bind(
        fwk_module_id_power_domain,
        mod_pd_api_id_restricted,
        &pd_restricted_api);
}

int init_ap_core(uint8_t core_idx)
{
    bool resp_requested;
    uint32_t pd_state;
    fwk_id_t pd_id;

    pd_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, core_idx);

    /* Notification event at the end of request processing is not required */
    resp_requested = false;

    /* Composite Power Domain state to be set for the AP */
    pd_state = MOD_PD_COMPOSITE_STATE(
        MOD_PD_LEVEL_2, 0, MOD_PD_STATE_ON, MOD_PD_STATE_ON, MOD_PD_STATE_ON);

    return pd_restricted_api->set_state(pd_id, resp_requested, pd_state);
}

static void boot_primary_core(void)
{
    uint8_t boot_cpu = 0;
    int status;

    FWK_LOG_INFO(MOD_NAME "Warm reset complete. Powering up boot cpu...");

    /*
     * All cores were powered down. Now power up the primary core to
     * complete the warm reboot sequence.
     */
    status = pd_restricted_api->set_state(
        FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, boot_cpu),
        false,
        MOD_PD_COMPOSITE_STATE(
            MOD_PD_LEVEL_0,
            0,
            0,
            0,
            MOD_PD_STATE_ON));
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME
            "Failed to power up boot cpu, issuing cold reset to recover");
        /*
         * The power up request of boot cpu power domain has failed.
         * The warm reset cannot be completed and the system is now in
         * an unusable state. So perform a full system cold boot reset
         * by which the SCP will also be reset to recover from this
         * situation.
         */
        status = pd_restricted_api->system_shutdown(MOD_PD_SYSTEM_COLD_RESET);
        fwk_assert(status == FWK_SUCCESS);
    }
}

static void power_off_all_cores(void)
{
    unsigned int pd_idx;
    unsigned int core_count;
    int status;

    core_count = platform_get_core_count();

    for (pd_idx = 0; pd_idx < core_count; pd_idx++) {
        FWK_LOG_INFO(MOD_NAME "Powering down %s",
            fwk_module_get_element_name(
                FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx)));

        status = pd_restricted_api->set_state(
            FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx),
            false,
            MOD_PD_COMPOSITE_STATE(MOD_PD_LEVEL_0, 0, 0, 0, MOD_PD_STATE_OFF));

        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "Power down of %s failed",
                fwk_module_get_element_name(
                    FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx)));
        }
        fwk_assert(status == FWK_SUCCESS);
    }
}

static int check_power_off_all_cores(void)
{
    unsigned int core_count;
    unsigned int power_state;
    unsigned int pd_idx;
    int status = 0;

    core_count = platform_get_core_count();

    /* Check if all the CPU power domain are powered down */
    for (pd_idx = 0; pd_idx < core_count; pd_idx++) {
        status = pd_restricted_api->get_state(
            FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx), &power_state);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "failed to get state of %s",
                fwk_module_get_element_name(
                    FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx)));
            return status;
        }

        /* Exit if any core is not powered down */
        if ((power_state &
             (MOD_PD_CS_STATE_MASK << MOD_PD_CS_LEVEL_0_STATE_SHIFT)) !=
            MOD_PD_STATE_OFF) {
            FWK_LOG_INFO(MOD_NAME "%s not yet powered down",
                fwk_module_get_element_name(
                    FWK_ID_ELEMENT(FWK_MODULE_IDX_POWER_DOMAIN, pd_idx)));
            return FWK_PENDING;
        }
    }
    return status;
}

int init_warm_reboot(void)
{
    /*
     * On receiving warm reset request, the power domain (PD) module will
     * issue the warm reset notification. The notification is handled by
     * the platform system module. The notification handler requests PD to
     * power off all the CPU cores through the HAL API exposed by PD. After
     * requesting for power off for all the cores, the platform system
     * module will send an event to itself to check whether all core power
     * domains are powered off. After all the core power domains are powered
     * off, the event handler will then power up the boot CPU.
     */

    int status;

    power_off_all_cores();

    warm_reboot_check_cnt = 0;
    status = fwk_put_event(&check_pd_off_event);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            MOD_NAME
            "Failed to send PD power off check event, returned %d",
            status);
        FWK_LOG_ERR(MOD_NAME "Issuing cold reboot to recover.");
        status = pd_restricted_api->system_shutdown(
            MOD_PD_SYSTEM_COLD_RESET);
        fwk_assert(status == FWK_SUCCESS);
    }

    return status;
}

void check_core_power_domain_state(void)
{
    int status;

    status = check_power_off_all_cores();
    if (status != FWK_SUCCESS) {
        /*
         * Increment the retry count. The count is initialized in the warm
         * reset notification handler
         */
        warm_reboot_check_cnt++;
        if (warm_reboot_check_cnt >= WARM_REBOOT_MAX_RETRIES) {
            FWK_LOG_ERR(
                MOD_NAME
                "warm reset retries reached maximum attempts and failed!");
            fwk_assert(warm_reboot_check_cnt < WARM_REBOOT_MAX_RETRIES);
        }

        /*
         * Continue monitoring core PPUs until all the core power domains
         * are powered down.
         */
        status = fwk_put_event(&check_pd_off_event);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "Failed to send event, returned %d", status);
        }
        fwk_assert(status == FWK_SUCCESS);
    } else {
        /*
         * All the CPU power domain are powered off. Start the process to
         * power on the first application core to complete the warm reboot
         * sequence.
         */
        boot_primary_core();
    }
}
