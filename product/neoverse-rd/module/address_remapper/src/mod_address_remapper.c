/*
 * Arm SCP/MCP Software
 * Copyright (c) 2024, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Address Mapper module.
 */

#include <mod_address_remapper.h>
#include <mod_atu.h>

#include <interface_address_remapper.h>

#include <fwk_assert.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_status.h>

#define MOD_NAME "[ADDRESS REMAPPER] "

enum read_write_width {
    MOD_ADDRESS_REMAPPER_BYTE = 1,
    MOD_ADDRESS_REMAPPER_HALFWORD,
    MOD_ADDRESS_REMAPPER_WORD,
    MOD_ADDRESS_REMAPPER_DOUBLEWORD,
};

/*! Module Context */
struct address_remapper_context {
    /*! Module config. */
    const struct mod_address_remapper_config *config;
    /*! Address translation unit APIs. */
    struct mod_atu_api *atu_api;
    /*! current mapped physical address in the ATU. */
    uint64_t current_mapped_phys_address;
    /*! Region index of the mapping in ATU. */
    uint8_t mapped_index;
};

static struct address_remapper_context ctx;

/*! Return the size of the data type. */
static size_t get_size(enum read_write_width width)
{
    size_t size;

    switch (width) {
    case MOD_ADDRESS_REMAPPER_BYTE:
        size = sizeof(uint8_t);
        break;

    case MOD_ADDRESS_REMAPPER_HALFWORD:
        size = sizeof(uint16_t);
        break;

    case MOD_ADDRESS_REMAPPER_WORD:
        size = sizeof(uint32_t);
        break;

    case MOD_ADDRESS_REMAPPER_DOUBLEWORD:
        size = sizeof(uint64_t);
        break;

    default:
        size = 0;
        fwk_unexpected();
        break;
    };

    return size;
}

static bool check_if_mapped(uint64_t address, size_t size)
{
    return (address >= ctx.current_mapped_phys_address) &&
        ((address + size) <
         (ctx.current_mapped_phys_address + ctx.config->map_size));
}

static uintptr_t check_and_map_region(
    uint64_t request_phy_address,
    enum read_write_width width)
{
    struct atu_region_map atu_map;
    uint64_t aligned_request_phy_address;
    int status;

    if (!check_if_mapped(request_phy_address, get_size(width))) {
        if (ctx.current_mapped_phys_address != 0) {
            status = ctx.atu_api->remove_region(
                ctx.mapped_index,
                ctx.config->atu_id,
                FWK_ID_MODULE(FWK_MODULE_IDX_ADDRESS_REMAPPER));
            if (status != FWK_SUCCESS) {
                fwk_unexpected();
            }
        }

        aligned_request_phy_address = request_phy_address -
            (request_phy_address & (ctx.config->map_size - 1));
        atu_map.region_owner_id =
            FWK_ID_MODULE(FWK_MODULE_IDX_ADDRESS_REMAPPER);
        atu_map.attributes = ATU_ENCODE_ATTRIBUTES_ROOT_PAS;
        atu_map.log_addr_base = ctx.config->window_address;
        atu_map.region_size = ctx.config->map_size;
        atu_map.phy_addr_base = aligned_request_phy_address;

        status = ctx.atu_api->add_region(
            &atu_map, ctx.config->atu_id, &ctx.mapped_index);
        if (status != FWK_SUCCESS) {
            fwk_unexpected();
        }

        ctx.current_mapped_phys_address = aligned_request_phy_address;
    }

    /* Return the adjusted mapped address. */
    return ctx.config->window_address +
        (request_phy_address - ctx.current_mapped_phys_address);
}

static uint64_t read_value(uint64_t address, enum read_write_width width)
{
    uintptr_t mapped_log_address;
    uint64_t value;

    mapped_log_address = check_and_map_region(address, width);

    switch (width) {
    case MOD_ADDRESS_REMAPPER_BYTE:
        value = *((volatile uint8_t *)mapped_log_address);
        break;

    case MOD_ADDRESS_REMAPPER_HALFWORD:
        value = *((volatile uint16_t *)mapped_log_address);
        break;

    case MOD_ADDRESS_REMAPPER_WORD:
        value = *((volatile uint32_t *)mapped_log_address);
        break;

    case MOD_ADDRESS_REMAPPER_DOUBLEWORD:
        value = *((volatile uint64_t *)mapped_log_address);
        break;

    default:
        value = 0;
        break;
    };

    return value;
}

static void write_value(
    uint64_t address,
    uint64_t value,
    enum read_write_width width)
{
    uintptr_t mapped_log_address;

    mapped_log_address = check_and_map_region(address, width);

    switch (width) {
    case MOD_ADDRESS_REMAPPER_BYTE:
        *((volatile uint8_t *)mapped_log_address) = (uint8_t)value;
        break;

    case MOD_ADDRESS_REMAPPER_HALFWORD:
        *((volatile uint16_t *)mapped_log_address) = (uint16_t)value;
        break;

    case MOD_ADDRESS_REMAPPER_WORD:
        *((volatile uint32_t *)mapped_log_address) = (uint32_t)value;
        break;

    case MOD_ADDRESS_REMAPPER_DOUBLEWORD:
        *((volatile uint64_t *)mapped_log_address) = value;
        break;

    default:
        break;
    };
}

static uint8_t read8(uint64_t address)
{
    return (uint8_t)read_value(address, MOD_ADDRESS_REMAPPER_BYTE);
}

static uint16_t read16(uint64_t address)
{
    return (uint16_t)read_value(address, MOD_ADDRESS_REMAPPER_HALFWORD);
}

static uint32_t read32(uint64_t address)
{
    return (uint32_t)read_value(address, MOD_ADDRESS_REMAPPER_WORD);
}

static uint64_t read64(uint64_t address)
{
    return read_value(address, MOD_ADDRESS_REMAPPER_DOUBLEWORD);
}

static void write8(uint64_t address, uint8_t value)
{
    write_value(address, value, MOD_ADDRESS_REMAPPER_BYTE);
}

static void write16(uint64_t address, uint16_t value)
{
    write_value(address, value, MOD_ADDRESS_REMAPPER_HALFWORD);
}

static void write32(uint64_t address, uint32_t value)
{
    write_value(address, value, MOD_ADDRESS_REMAPPER_WORD);
}

static void write64(uint64_t address, uint64_t value)
{
    write_value(address, value, MOD_ADDRESS_REMAPPER_DOUBLEWORD);
}

struct interface_address_remapper_rw_api rw_api = {
    .read8 = read8,
    .read16 = read16,
    .read32 = read32,
    .read64 = read64,
    .write8 = write8,
    .write16 = write16,
    .write32 = write32,
    .write64 = write64,
};

/*
 * Framework handlers.
 */
static int address_remapper_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *config)
{
    ctx.config = config;
    return FWK_SUCCESS;
}

static int address_remapper_bind(fwk_id_t id, unsigned int round)
{
    return fwk_module_bind(
        ctx.config->atu_id, ctx.config->atu_api_id, &ctx.atu_api);
}

static int address_remapper_start(fwk_id_t id)
{
    return FWK_SUCCESS;
}

static int address_remapper_process_bind_request(
    fwk_id_t requester_id,
    fwk_id_t id,
    fwk_id_t api_id,
    const void **api)
{
    enum mod_address_remapper_api_idx api_idx;
    int status;

    if (!fwk_module_is_valid_module_id(id)) {
        return FWK_E_PARAM;
    }

    status = FWK_SUCCESS;
    api_idx = (enum mod_address_remapper_api_idx)fwk_id_get_api_idx(api_id);
    switch (api_idx) {
    case MOD_ADDRESS_REMAPPER_API_IDX_MEM_RW:
        *api = &rw_api;
        break;
    default:
        status = FWK_E_PARAM;
        break;
    };

    return status;
}

const struct fwk_module module_address_remapper = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = address_remapper_init,
    .api_count = MOD_ADDRESS_REMAPPER_API_IDX_MAX,
    .bind = address_remapper_bind,
    .start = address_remapper_start,
    .process_bind_request = address_remapper_process_bind_request,
};
