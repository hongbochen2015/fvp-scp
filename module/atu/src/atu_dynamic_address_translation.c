/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Address Mapper module.
 */

#include <internal/atu.h>
#include <internal/atu_dynamic_address_translation.h>

#include <mod_atu.h>

#include <interface_address_remapper.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_status.h>

#include <fmw_cmsis.h>

/*!
 * \brief Width of the Read/Write operation.
 */
enum read_write_width {
    /* 8 bit Read/Write operation .*/
    MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE = 1,
    /* 16 bit Read/Write operation .*/
    MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD,
    /* 32 bit Read/Write operation .*/
    MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD,
    /* 64 bit Read/Write operation .*/
    MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD,
};

/*!
 * \brief Context for storing dynamic address translation configuration.
 */
struct mod_atu_dynamic_address_translation_ctx {
    /*! Contex of the ATU device used for mapping. */
    struct atu_device_ctx *device_ctx;
    /*! ID of the ATU device used of translation. */
    uint8_t device_id;
    /*! APIs for mapping regions in ATU. */
    const struct mod_atu_api *atu_api;
    /*! Current mapped address. */
    uint64_t current_mapped_phys_address;
    /*! Current mapped index number. */
    uint8_t mapped_index;
};

static struct mod_atu_dynamic_address_translation_ctx ctx;

/*! Return the size of the data type. */
static size_t get_size(enum read_write_width width)
{
    size_t size;

    switch (width) {
    case MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE:
        size = sizeof(uint8_t);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD:
        size = sizeof(uint16_t);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD:
        size = sizeof(uint32_t);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD:
        size = sizeof(uint64_t);
        break;

    default:
        size = 0;
        fwk_unexpected();
        break;
    };

    return size;
}

/* Check if the address falls within previously mapped window. */
static bool check_if_mapped(uint64_t address, size_t size)
{
    return (address >= ctx.current_mapped_phys_address) &&
        ((address + size) <
         (ctx.current_mapped_phys_address + ctx.device_ctx->config->map_size));
}

/* Maps the address if it does not falls within previously mapped region. */
static uintptr_t check_and_map_region(
    uint64_t request_phy_address,
    enum read_write_width width)
{
    struct atu_region_map atu_map;
    fwk_id_t device_id;
    fwk_id_t region_owner_id;
    uint64_t aligned_request_phy_address;
    int status;

    if (ctx.device_ctx == NULL || ctx.atu_api == NULL) {
        FWK_LOG_ERR("[ATU] Dynamic mapper context invalid!");
        fwk_unexpected();
    }

    if (!check_if_mapped(request_phy_address, get_size(width))) {
        device_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_ATU, ctx.device_id);
        region_owner_id = FWK_ID_MODULE(FWK_MODULE_IDX_ATU);
        if (ctx.current_mapped_phys_address != 0) {
            /*
             * The same window is used for mapping all the Physical Addresses,
             * To prevent the stale value reads, invalidate the cache before
             * unmapping the region.
             */
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
            SCB_InvalidateDCache_by_Addr(
                ctx.device_ctx->config->window_address,
                ctx.device_ctx->config->map_size);
#endif
            status = ctx.atu_api->remove_region(
                ctx.mapped_index, device_id, region_owner_id);
            if (status != FWK_SUCCESS) {
                fwk_unexpected();
            }
        }

        /*
         * Align the physical address if it is not aligned with the translation
         * window.
         */
        aligned_request_phy_address = request_phy_address -
            (request_phy_address & (ctx.device_ctx->config->map_size - 1));
        atu_map.region_owner_id = region_owner_id;
        atu_map.attributes = ATU_ENCODE_ATTRIBUTES_ROOT_PAS;
        atu_map.log_addr_base = ctx.device_ctx->config->window_address;
        atu_map.region_size = ctx.device_ctx->config->map_size;
        atu_map.phy_addr_base = aligned_request_phy_address;

        status =
            ctx.atu_api->add_region(&atu_map, device_id, &ctx.mapped_index);
        if (status != FWK_SUCCESS) {
            fwk_unexpected();
        }

        ctx.current_mapped_phys_address = aligned_request_phy_address;
    }

    /* Return the adjusted mapped address. */
    return ctx.device_ctx->config->window_address +
        (request_phy_address - ctx.current_mapped_phys_address);
}

/* Generic fucntion for read operation. */
static uint64_t read_value(uint64_t address, enum read_write_width width)
{
    uintptr_t mapped_log_address;
    uint64_t value;

    mapped_log_address = check_and_map_region(address, width);

    switch (width) {
    case MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE:
        value = *((volatile uint8_t *)mapped_log_address);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD:
        value = *((volatile uint16_t *)mapped_log_address);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD:
        value = *((volatile uint32_t *)mapped_log_address);
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD:
        value = *((volatile uint64_t *)mapped_log_address);
        break;

    default:
        value = 0;
        break;
    };

    return value;
}

/* Generic fucntion for write operation. */
static void write_value(
    uint64_t address,
    uint64_t value,
    enum read_write_width width)
{
    uintptr_t mapped_log_address;

    mapped_log_address = check_and_map_region(address, width);

    switch (width) {
    case MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE:
        *((volatile uint8_t *)mapped_log_address) = (uint8_t)value;
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD:
        *((volatile uint16_t *)mapped_log_address) = (uint16_t)value;
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD:
        *((volatile uint32_t *)mapped_log_address) = (uint32_t)value;
        break;

    case MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD:
        *((volatile uint64_t *)mapped_log_address) = value;
        break;

    default:
        break;
    };
}

static uint8_t read8(uint64_t address)
{
    return (uint8_t)read_value(address, MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE);
}

static uint16_t read16(uint64_t address)
{
    return (uint16_t)read_value(
        address, MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD);
}

static uint32_t read32(uint64_t address)
{
    return (uint32_t)read_value(address, MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD);
}

static uint64_t read64(uint64_t address)
{
    return read_value(address, MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD);
}

static void write8(uint64_t address, uint8_t value)
{
    write_value(address, value, MOD_DYNAMIC_ADDRESS_TRANSLATION_BYTE);
}

static void write16(uint64_t address, uint16_t value)
{
    write_value(address, value, MOD_DYNAMIC_ADDRESS_TRANSLATION_HALFWORD);
}

static void write32(uint64_t address, uint32_t value)
{
    write_value(address, value, MOD_DYNAMIC_ADDRESS_TRANSLATION_WORD);
}

static void write64(uint64_t address, uint64_t value)
{
    write_value(address, value, MOD_DYNAMIC_ADDRESS_TRANSLATION_DOUBLEWORD);
}

static struct interface_address_remapper_rw_api rw_api = {
    .read8 = read8,
    .read16 = read16,
    .read32 = read32,
    .read64 = read64,
    .write8 = write8,
    .write16 = write16,
    .write32 = write32,
    .write64 = write64,
};

/* Set the local context during initialisation phase. */
int set_device_ctx(struct atu_device_ctx *device_ctx, fwk_id_t device_id)
{
    if (ctx.device_ctx != NULL) {
        /* Multiple Device registration not supported. */
        return FWK_E_SUPPORT;
    }

    ctx.device_ctx = device_ctx;
    ctx.device_id = fwk_id_get_element_idx(device_id);
    ctx.atu_api = device_ctx->atu_api;

    return FWK_SUCCESS;
}

struct interface_address_remapper_rw_api *mod_atu_get_rw_apis(void)
{
    return &rw_api;
}
