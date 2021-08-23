/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "tzc400.h"

#include <mod_clock.h>
#include <mod_system_info.h>
#include <mod_tzc400.h>

#include <fwk_interrupt.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_notification.h>

#define MOD_NAME "[TZC400] "

#define TZC400_LOOP_OPEN_STATUS_TIMEOUT 1000

/*
 * Represent TZC400 hardware build configuration. These values are extracted
 * from BUILD_CONFIG register.
 */
struct tzc400_hwconfig {
    /*! Defines the width of the ACE-Lite address bus. */
    uint8_t addr_width;

    /*! Defines the number of filter units in the design implementation. */
    uint8_t num_filters;

    /*! Defines the number of regions that the TZC400 provides. */
    uint8_t num_regions;
};

/* TZC400 module level information */
struct tzc400_module_info {
    /*! API structure needed for getting the system information. */
    struct mod_system_info_get_info_api *system_info_api;

    /*! Generic information about the current system. */
    const struct mod_system_info *system_info;

    /*! The id of the chip that executing this firmware. */
    unsigned int chip_id;

    /*! The total count of chips in the system. */
    unsigned int nr_chips;
};

/* TZC400 device configuration. */
struct mod_tzc400_dev_ctx {
    /*!
     * Hardware build configuration extracted from BUILD_CONFIG
     * register.
     */
    struct tzc400_hwconfig hwconfig;

    /*! Stores TZC400 configuration data of an element. */
    const struct mod_tzc400_dev_config *config;
};

static struct mod_tzc400_dev_ctx *ctx_table;
static struct tzc400_module_info module_info;

static inline unsigned int tzc400_read_open_status(struct tzc400_reg *base)
{
    return (base->GATE_KEEPER >> GATE_KEEPER_OS_SHIFT) & GATE_KEEPER_OS_MASK;
}

static unsigned int tzc400_get_gate_keeper(
    struct tzc400_reg *base,
    unsigned int filter)
{
    unsigned int open_status;

    open_status = tzc400_read_open_status(base);

    return (open_status >> filter) & GATE_KEEPER_FILTER_MASK;
}

static int tzc400_set_gate_keeper(
    struct tzc400_reg *base,
    unsigned int filter,
    bool enable)
{
    unsigned int open_status;
    unsigned int loop_count;

    open_status = tzc400_read_open_status(base);
    if (enable == ENABLE_FILTER) {
        open_status |= (1UL << filter);
    } else {
        open_status &= ~(1UL << filter);
    }

    base->GATE_KEEPER = (open_status & GATE_KEEPER_OR_MASK)
        << GATE_KEEPER_OR_SHIFT;

    loop_count = TZC400_LOOP_OPEN_STATUS_TIMEOUT;
    /* Wait here until we see the change reflected in the TZC status. */
    while (tzc400_read_open_status(base) != open_status) {
        if (--loop_count == 0) {
            FWK_LOG_ERR(
                MOD_NAME "setting filter %d gatekeeper failed.", filter);
            return FWK_E_TIMEOUT;
        }
    }

    return FWK_SUCCESS;
}

static int tzc400_enable_filters(
    struct mod_tzc400_dev_ctx *ctx,
    struct tzc400_reg *base_addr)
{
    unsigned int state;
    unsigned int filter;
    int status;

    for (filter = 0U; filter < ctx->hwconfig.num_filters; filter++) {
        state = tzc400_get_gate_keeper(base_addr, filter);
        if (state != 0U) {
            /*
             * The TZC filter is already configured. Changing the programmer's
             * view in an active system can cause unpredictable behavior
             * therefore panic for now rather than trying to determine whether
             * this is safe in this instance.
             *
             * See the 'ARM (R) CoreLink TM TZC-400 TrustZone (R) Address Space
             * Controller' Technical Reference Manual.
             */
            FWK_LOG_ERR(
                MOD_NAME "filter %d: gatekeeper already enabled.", filter);
            return FWK_E_DEVICE;
        }

        status = tzc400_set_gate_keeper(base_addr, filter, ENABLE_FILTER);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int tzc400_disable_filters(
    struct mod_tzc400_dev_ctx *ctx,
    struct tzc400_reg *base_addr)
{
    unsigned int filter;
    int status;

    for (filter = 0; filter < ctx->hwconfig.num_filters; filter++) {
        status = tzc400_set_gate_keeper(base_addr, filter, DISABLE_FILTER);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

/*
 * tzc400_configure_region0() is used to program region 0 into the TrustZone
 * controller. Region 0 covers the whole address space that is not mapped to any
 * other region and is enabled on all filters; this cannot be changed. This
 * function only changes the access permissions.
 */
static void tzc400_configure_region0(struct tzc400_reg *base_addr)
{
    FWK_LOG_DEBUG(MOD_NAME "configuring region 0...");

    FWK_LOG_DEBUG(
        MOD_NAME "region sec_attr = 0x%x, NSAIDs = 0x%x",
        TZC400_REGION_S_NONE,
        NO_NS_ACCESS);

    /* Set secure attributes on region */
    base_addr->REGION_CTRL_REGS[REGION_0].REGION_ATTRIBUTES =
        (TZC400_REGION_S_NONE << TZC400_REGION_ATTR_SEC_SHIFT);

    /* Specify which non-secure devices have permission to access the region. */
    base_addr->REGION_CTRL_REGS[REGION_0].REGION_ID_ACCESS = NO_NS_ACCESS;
}

/*
 * tzc400_configure_region() is used to program regions into the TrustZone
 * controller. A region can be associated with more than one filter. The
 * associated filters are passed in as a bitmap (bit0 = filter0), except that
 * the value TZC400_REGION_ATTR_FILTER_BIT_ALL selects all filters, based on
 * the value of hwconfig.num_filters.
 *
 * NOTE: Region 0 is special; it is preferable to use tzc400_configure_region0
 * for this region (see comment for that function).
 */
static void tzc400_configure_region(
    struct mod_tzc400_dev_ctx *ctx,
    int sub_element_idx,
    unsigned int region,
    const struct tzc_regions_info *regions_info,
    struct tzc400_reg *base_addr)
{
    const struct mod_tzc400_dev_config *sub_element_config =
        ctx->config + sub_element_idx;
    unsigned int filters;

    /* Do range checks on regions. */
    if (region > ctx->hwconfig.num_regions) {
        FWK_LOG_ERR(
            MOD_NAME "only %d regions are supported in the hardware!",
            ctx->hwconfig.num_regions);
        return;
    }

    filters = sub_element_config->filters;
    if (filters == 0U) {
        FWK_LOG_ERR(MOD_NAME "no filter is associated with the region!");
        return;
    }

    /* Adjust filter mask by real filter number. */
    if (filters == TZC400_REGION_ATTR_FILTER_BIT_ALL) {
        filters = (1U << ctx->hwconfig.num_filters) - 1U;
    }

    /* Do range checks on filters. */
    if ((filters >> ctx->hwconfig.num_filters) != 0U) {
        FWK_LOG_ERR(
            MOD_NAME "only %d filter units are supported in the hardware!",
            ctx->hwconfig.num_filters);
        return;
    }

    /*
     * Do address range check based on TZC configuration. A 64-bit address is
     * the max and expected case.
     */
    if (regions_info->end > (UINT64_MAX >> (64U - ctx->hwconfig.addr_width))) {
        FWK_LOG_ERR(
            MOD_NAME "invalid region end value 0x%llx !", regions_info->end);
        return;
    }

    if (regions_info->base > regions_info->end) {
        FWK_LOG_ERR(MOD_NAME "region base address is bigger than end value!");
        return;
    }

    /* region_base and (region_top + 1) must be 4KB aligned. */
    if (((regions_info->base | (regions_info->end + 1U)) & (4096U - 1U)) !=
        0U) {
        FWK_LOG_ERR(MOD_NAME "region base or top address is not 4KB aligned!");
        return;
    }

    if (regions_info->sec_attr > TZC400_REGION_S_RDWR) {
        FWK_LOG_ERR(MOD_NAME "region secure attribute value is invalid!");
        return;
    }

    FWK_LOG_DEBUG(MOD_NAME "configuring region %d", region);
    FWK_LOG_DEBUG(
        MOD_NAME "base=0x%llx, end=0x%llx",
        regions_info->base,
        regions_info->end);
    FWK_LOG_DEBUG(
        MOD_NAME "region sec_attr = 0x%x, NSAIDs = 0x%x, filters 0x%x",
        regions_info->sec_attr,
        regions_info->nsaid_permissions,
        filters);

    /*
     * All the address registers are 32 bits wide and have a LOW and HIGH
     * component used to construct an address up to a 64bit.
     */
    base_addr->REGION_CTRL_REGS[region].REGION_BASE_LOW =
        LOW_WORD(regions_info->base);
    base_addr->REGION_CTRL_REGS[region].REGION_BASE_HIGH =
        HIGH_WORD(regions_info->base);

    base_addr->REGION_CTRL_REGS[region].REGION_TOP_LOW =
        LOW_WORD(regions_info->end);
    base_addr->REGION_CTRL_REGS[region].REGION_TOP_HIGH =
        HIGH_WORD(regions_info->end);

    /* Set secure attributes on region. */
    base_addr->REGION_CTRL_REGS[region].REGION_ATTRIBUTES =
        (regions_info->sec_attr << TZC400_REGION_ATTR_SEC_SHIFT) |
        (filters << TZC400_REGION_ATTR_F_EN_SHIFT);

    /* Specify which non-secure devices have permission to access the region. */
    base_addr->REGION_CTRL_REGS[region].REGION_ID_ACCESS =
        regions_info->nsaid_permissions;
}

static void tzc400_init(
    struct mod_tzc400_dev_ctx *ctx,
    struct tzc400_reg *base_addr)
{
    unsigned int tzc400_build;

    /* Save values for later use. */
    tzc400_build = base_addr->BUILD_CONFIG;
    ctx->hwconfig.num_filters =
        (uint8_t)(
            (tzc400_build >> BUILD_CONFIG_NF_SHIFT) & BUILD_CONFIG_NF_MASK) +
        1U;
    ctx->hwconfig.addr_width =
        (uint8_t)(
            (tzc400_build >> BUILD_CONFIG_AW_SHIFT) & BUILD_CONFIG_AW_MASK) +
        1U;
    ctx->hwconfig.num_regions =
        (uint8_t)(
            (tzc400_build >> BUILD_CONFIG_NR_SHIFT) & BUILD_CONFIG_NR_MASK) +
        1U;

    FWK_LOG_DEBUG(MOD_NAME "hardware configurations: ");
    FWK_LOG_DEBUG(
        MOD_NAME
        "build: 0x%x "
        "address width: 0x%x ",
        tzc400_build,
        ctx->hwconfig.addr_width);
    FWK_LOG_DEBUG(
        MOD_NAME
        "number of filters: 0x%x "
        "number of regions: 0x%x ",
        ctx->hwconfig.num_filters,
        ctx->hwconfig.num_regions);
}

/* TZC400 interrupt handler. */
static void tzc400_isr(uintptr_t param)
{
    struct mod_tzc400_dev_config *config;
    struct tzc400_reg *base_addr;
    uint8_t max_filters;
    int filter;

    config = (struct mod_tzc400_dev_config *)param;
    if (config == NULL) {
        FWK_LOG_ERR(MOD_NAME "device configuration can not be NULL!");
        return;
    }

    base_addr = (struct tzc400_reg *)config->tzc_base;
    if (base_addr == NULL) {
        FWK_LOG_ERR(MOD_NAME "invalid TZC-400 controller base address!");
        return;
    }

    FWK_LOG_ERR(
        MOD_NAME "irq%d: region permission failed in chip%d!",
        config->irq,
        module_info.chip_id);
    FWK_LOG_INFO(
        MOD_NAME "interrupt status: 0x%x", (unsigned int)base_addr->INT_STATUS);

    max_filters = (uint8_t)(
                      (base_addr->BUILD_CONFIG >> BUILD_CONFIG_NF_SHIFT) &
                      BUILD_CONFIG_NF_MASK) +
        1U;
    for (filter = 0; filter < max_filters; filter++) {
        FWK_LOG_INFO(
            MOD_NAME "filter %d: Fail address:0x%08x%08x",
            filter,
            (unsigned int)base_addr->FAIL_STATUS[filter].FAIL_ADDRESS_HIGH,
            (unsigned int)base_addr->FAIL_STATUS[filter].FAIL_ADDRESS_LOW);
        FWK_LOG_INFO(
            MOD_NAME "filter %d: Fail control:0x%x, Fail id:0x%x",
            filter,
            (unsigned int)base_addr->FAIL_STATUS[filter].FAIL_CONTROL,
            (unsigned int)base_addr->FAIL_STATUS[filter].FAIL_ID);
    }

    fwk_interrupt_clear_pending(config->irq);
}

static struct tzc400_reg *get_sub_element_base_addr(
    const struct mod_tzc400_dev_config *config,
    int sub_element_idx)
{
    return (struct tzc400_reg *)((config + sub_element_idx)->tzc_base);
}

/* Initialize the TrustZone controller. */
static int tzc400_setup(struct mod_tzc400_dev_ctx *ctx, int sub_element_idx)
{
    const struct tzc_regions_info *tzc_regions_info;
    const struct mod_tzc400_dev_config *sub_element_config =
        ctx->config + sub_element_idx;
    struct tzc400_reg *base_addr;
    unsigned int region_index;
    int sub_element_irq;
    int status;

    base_addr = get_sub_element_base_addr(ctx->config, sub_element_idx);
    FWK_LOG_INFO(
        MOD_NAME "configuring TrustZone controller (0x%lx)",
        (long unsigned int)base_addr);

    tzc400_init(ctx, base_addr);

    /* Disable filters. */
    if (tzc400_disable_filters(ctx, base_addr) != FWK_SUCCESS) {
        return FWK_E_DEVICE;
    }

    /* Region 0 set to no access by default. */
    tzc400_configure_region0(base_addr);

    /* Rest Regions set according to tzc_regions array. */
    tzc_regions_info = sub_element_config->regions;
    for (region_index = 1; tzc_regions_info->base != 0ULL; tzc_regions_info++) {
        tzc400_configure_region(
            ctx, sub_element_idx, region_index, tzc_regions_info, base_addr);
        region_index++;
    }

    FWK_LOG_INFO(MOD_NAME "total of %u regions set.", region_index);

    /* Setup the TZC400 isr */
    sub_element_irq = sub_element_config->irq;
    status = fwk_interrupt_set_isr_param(
        sub_element_irq, tzc400_isr, (uintptr_t)sub_element_config);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            MOD_NAME "failed to set isr parameters for IRQ%d", sub_element_irq);
        return status;
    }

    status = fwk_interrupt_clear_pending(sub_element_irq);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            MOD_NAME "failed to clear pending interrupt for IRQ%d",
            sub_element_irq);
        return status;
    }

    status = fwk_interrupt_enable(sub_element_irq);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(
            MOD_NAME "failed to enable interrupt for IRQ%d", sub_element_irq);
        return status;
    }
    FWK_LOG_DEBUG(
        MOD_NAME "isr is set for interrupt source %d", sub_element_irq);

    /*
     * Raise an exception (SError) and generate an interrupt if a NS device
     * tries to access secure memory.
     */
    base_addr->ACTION = TZC400_ACTION_DECERR_TZCINT;

    /* Enable filters. */
    return tzc400_enable_filters(ctx, base_addr);
}

/* Framework handlers. */
static int mod_tzc400_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *unused)
{
    if (element_count == 0) {
        /* There must be at least one TZC400 config data. */
        FWK_LOG_ERR(MOD_NAME "no elements found in configuration data!");
        return FWK_E_PARAM;
    }

    /*
     * All the TZC instances are described under an element configuration data.
     * For multi-chip platforms, there will be one element instantiated for
     * every instance of the chip present on the platform.
     */
    module_info.nr_chips = element_count;

    ctx_table = fwk_mm_calloc(element_count, sizeof(ctx_table[0]));

    return FWK_SUCCESS;
}

static int mod_tzc400_element_init(
    fwk_id_t element_id,
    unsigned int sub_element_count,
    const void *data)
{
    struct mod_tzc400_dev_ctx *ctx;

    if (sub_element_count == 0) {
        /* There must be at least one sub element. */
        FWK_LOG_ERR(
            MOD_NAME "element %d has no sub-elements, ignoring",
            fwk_id_get_element_idx(element_id));
        return FWK_E_PARAM;
    }

    ctx = ctx_table + fwk_id_get_element_idx(element_id);
    ctx->config = (struct mod_tzc400_dev_config *)data;

    return FWK_SUCCESS;
}

static int mod_tzc400_bind(fwk_id_t id, unsigned int round)
{
    int status;

    if (round > 0) {
        /* Nothing to do in the second round of calls. */
        return FWK_SUCCESS;
    }

    /*
     * In case of a multi-chip platform, this module binds to system_info module
     * to get the current chip id. If the value of nr_chips is one,
     * fwk_module_bind call to the system_info module is skipped.
     */
    if (module_info.nr_chips == 1) {
        return FWK_SUCCESS;
    }

    if (fwk_id_is_type(id, FWK_ID_TYPE_MODULE)) {
        /* Bind to system info module to obtain multi-chip info. */
        status = fwk_module_bind(
            FWK_ID_MODULE(FWK_MODULE_IDX_SYSTEM_INFO),
            FWK_ID_API(FWK_MODULE_IDX_SYSTEM_INFO, MOD_SYSTEM_INFO_GET_API_IDX),
            &module_info.system_info_api);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR(MOD_NAME "failed to bind to system_info!");
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int mod_tzc400_start(fwk_id_t id)
{
    struct mod_tzc400_dev_ctx *ctx;
    const struct mod_tzc400_dev_config *sub_element_config;
    fwk_id_t sub_element_clock_id;
    int sub_element_idx;
    int sub_element_count;
    int status;

    if (fwk_module_is_valid_module_id(id)) {
        if (module_info.nr_chips > 1) {
            /*
             * Use the system_info module to ensure that this is a multi-chip
             * platform and obtain the chip-id of this chip.
             */
            status = module_info.system_info_api->get_system_info(
                &module_info.system_info);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(MOD_NAME "failed to get system info!");
                return status;
            }

            if (module_info.system_info->multi_chip_mode == false) {
                /*
                 * If nr_chips is greater than one, multi_chip_mode is
                 * expected to be true.
                 */
                FWK_LOG_ERR(MOD_NAME "multi_chip_mode is false!");
                return FWK_E_PARAM;
            }
            module_info.chip_id = module_info.system_info->chip_id;
        } else {
            module_info.chip_id = 0;
        }

        /* Nothing else to do for the module. */
        return FWK_SUCCESS;
    }

    /*
     * On a multi-chip platform, the module config data includes multiple
     * element data and is indexed (or selected) by the chip ID. So compare the
     * chip ID of this chip and the element index and skip the rest of this
     * function if the element number that this function is called with does not
     * match the chip ID.
     */
    if (module_info.chip_id != fwk_id_get_element_idx(id)) {
        FWK_LOG_DEBUG(
            MOD_NAME "skipping element %d for chip %d",
            fwk_id_get_element_idx(id),
            module_info.chip_id);
        return FWK_SUCCESS;
    }

    sub_element_count = fwk_module_get_sub_element_count(id);
    if (sub_element_count == 0) {
        FWK_LOG_ERR(
            MOD_NAME
            "incorrect config data for chip %d, no sub-elements present!",
            module_info.chip_id);
        return FWK_E_PARAM;
    }

    FWK_LOG_DEBUG(
        MOD_NAME "element (chip) %d has %d sub elements (TZC400 instances)",
        fwk_id_get_element_idx(id),
        sub_element_count);

    ctx = ctx_table + fwk_id_get_element_idx(id);
    for (sub_element_idx = 0; sub_element_idx < sub_element_count;
         sub_element_idx++) {
        sub_element_config = ctx->config + sub_element_idx;
        sub_element_clock_id = sub_element_config->clock_id;

        /* If clock_id is not defined, call setup function directly. */
        if (fwk_id_is_equal(sub_element_clock_id, FWK_ID_NONE)) {
            if (tzc400_setup(ctx, sub_element_idx) != FWK_SUCCESS) {
                FWK_LOG_ERR(
                    MOD_NAME
                    "failed to setup the TZC for sub element %d of element %d!",
                    sub_element_idx,
                    fwk_id_get_element_idx(id));
                return FWK_E_DEVICE;
            }
        } else {
            status = fwk_notification_subscribe(
                mod_clock_notification_id_state_changed,
                sub_element_clock_id,
                fwk_id_build_sub_element_id(id, sub_element_idx));
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(
                    MOD_NAME
                    "failed to subscribe the notification for sub element %d "
                    "of element %d!",
                    sub_element_idx,
                    fwk_id_get_element_idx(id));
                return status;
            }
        }
    }

    return FWK_SUCCESS;
}

static int mod_tzc400_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    struct clock_notification_params *params;
    struct mod_tzc400_dev_ctx *ctx;
    int sub_element_idx;

    if (!fwk_id_is_equal(event->id, mod_clock_notification_id_state_changed)) {
        FWK_LOG_ERR(MOD_NAME "invalid event ID!");
        return FWK_E_PANIC;
    }

    if (!fwk_id_is_type(event->target_id, FWK_ID_TYPE_SUB_ELEMENT)) {
        FWK_LOG_ERR(MOD_NAME "target ID is not a SUB_ELEMENT type!");
        return FWK_E_PANIC;
    }

    params = (struct clock_notification_params *)event->params;
    if (params->new_state != MOD_CLOCK_STATE_RUNNING) {
        return FWK_SUCCESS;
    }

    ctx = ctx_table + fwk_id_get_element_idx(event->target_id);
    sub_element_idx = fwk_id_get_sub_element_idx(event->target_id);

    if (tzc400_setup(ctx, sub_element_idx) != FWK_SUCCESS) {
        FWK_LOG_ERR(
            MOD_NAME
            "failed to setup the TZC for sub element %d of element %d!",
            sub_element_idx,
            fwk_id_get_element_idx(event->target_id));
        return FWK_E_DEVICE;
    }

    return FWK_SUCCESS;
}

const struct fwk_module module_tzc400 = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = mod_tzc400_init,
    .element_init = mod_tzc400_element_init,
    .bind = mod_tzc400_bind,
    .start = mod_tzc400_start,
    .process_notification = mod_tzc400_process_notification,
};
