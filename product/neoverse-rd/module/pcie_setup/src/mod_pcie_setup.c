/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Neoverse-RD PCIe Setup.
 */

#include <mod_pcie_enumeration.h>
#include <mod_pcie_setup.h>
#include <mod_sds.h>
#include <mod_system_info.h>

#include <interface_address_remapper.h>
#include <interface_cmn.h>
#include <interface_io_block.h>

#include <fwk_assert.h>
#include <fwk_event.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_notification.h>
#include <fwk_status.h>

#include <fmw_cmsis.h>

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#define MOD_NAME "[PCIE_SETUP]"

struct mod_pcie_setup_context {
    /* Pointer to the element configuration pointers (table) */
    struct mod_pcie_setup_config **config;

    /* APIs required to do PCIe bus walk and resource discovery */
    struct mod_pcie_enumeration_api *pcie_enumeration_api;

    /* Pointer to the module configuration info */
    struct mod_pcie_setup_resource_info resource_info;

    /* Pointer to system info APIs */
    struct mod_system_info_get_info_api *system_info_api;

    /* Pointer to system info configuration. */
    const struct mod_system_info *system_info;

    /* API to program PCIe memory region in GVP NCI. */
    struct interface_io_block_memmap_api *io_block_memmap_api;

    /* APIs to configure CMN moudle. */
    struct interface_cmn_memmap_rnsam_api *cmn_memmap_rnsam_api;

    /* APIs to memory map regions during runtime. */
    struct mod_atu_api *atu_api;

    /* AP remap Address read write APIs */
    struct interface_address_remapper_rw_api *remapper_rw_api;

    /* APIs to program PCIe memory map configuration info in SDS. */
    struct mod_sds_api *sds_api;

    /*
     * Size of block config. This depends on the number of rootport in
     * the block.
     */
    size_t block_config_size;

    size_t block_count;
};

struct mod_pcie_setup_context pcie_setup_context;

static int mod_pcie_setup_init(
    fwk_id_t module_id,
    unsigned int block_count,
    const void *data)
{
    size_t block_config_size;

    if (block_count == 0) {
        /* There must be at least one pcie setup config data */
        fwk_unexpected();
        return FWK_E_PARAM;
    }

    if (data == NULL) {
        fwk_unexpected();
        return FWK_E_DATA;
    }

    pcie_setup_context.block_count = block_count;

    memcpy(
        &pcie_setup_context.resource_info,
        data,
        sizeof(struct mod_pcie_setup_resource_info));
    pcie_setup_context.config =
        fwk_mm_calloc(block_count, sizeof(struct mod_pcie_setup_config *));
    if (pcie_setup_context.config == NULL) {
        return FWK_E_NOMEM;
    }

    block_config_size = sizeof(struct mod_pcie_setup_block_mmap) +
        (sizeof(struct mod_pcie_setup_mmap) *
         pcie_setup_context.resource_info.ep_count);
    pcie_setup_context.block_config_size = block_config_size;

    return FWK_SUCCESS;
}

static int mod_pcie_setup_element_init(
    fwk_id_t element_id,
    unsigned int unused,
    const void *data)
{
    struct mod_pcie_setup_config *config;

    config = (struct mod_pcie_setup_config *)data;
    if ((config == NULL) || (config->reg_base == 0)) {
        fwk_unexpected();
        return FWK_E_DATA;
    }

    pcie_setup_context.config[fwk_id_get_element_idx(element_id)] = config;

    return FWK_SUCCESS;
}

static int mod_pcie_setup_bind(fwk_id_t id, unsigned int round)
{
    struct mod_pcie_setup_resource_info *res_info;
    int status;

    res_info = &pcie_setup_context.resource_info;

    status = fwk_module_bind(
        res_info->address_remapper_id,
        res_info->address_remapper_api_id,
        &pcie_setup_context.remapper_rw_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        res_info->cmn_id,
        res_info->cmn_api_id,
        &pcie_setup_context.cmn_memmap_rnsam_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_SYSTEM_INFO),
        FWK_ID_API(FWK_MODULE_IDX_SYSTEM_INFO, MOD_SYSTEM_INFO_GET_API_IDX),
        &pcie_setup_context.system_info_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        res_info->io_block_id,
        res_info->io_block_api_id,
        &pcie_setup_context.io_block_memmap_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    if (pcie_setup_context.sds_api == NULL) {
        status = fwk_module_bind(
            FWK_ID_MODULE(FWK_MODULE_IDX_SDS),
            FWK_ID_API(FWK_MODULE_IDX_SDS, 0),
            &pcie_setup_context.sds_api);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_PCIE_ENUMERATION),
        FWK_ID_API(FWK_MODULE_IDX_PCIE_ENUMERATION, 0),
        &pcie_setup_context.pcie_enumeration_api);
}

static int pcie_setup_update_sds(
    struct mod_pcie_setup_block_mmap *block_info,
    struct mod_pcie_setup_config *config)
{
    static uint32_t offset = sizeof(struct mod_pcie_setup_block_mmap_list);
    static uint64_t count = 0;
    static uint64_t table_size = sizeof(struct mod_pcie_setup_block_mmap_list);
    size_t block_size;
    int status;

    count++;
    status = pcie_setup_context.sds_api->struct_write(
        config->sds_struct_id,
        offsetof(struct mod_pcie_setup_block_mmap_list, block_count),
        &count,
        sizeof(((struct mod_pcie_setup_block_mmap_list *)0)->block_count));
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("Block count: SDS Update failed, error:%d", status);
        return status;
    }

    block_size = sizeof(struct mod_pcie_setup_block_mmap) +
        (block_info->ep_count * sizeof(struct mod_pcie_setup_mmap));

    table_size += block_size;
    status = pcie_setup_context.sds_api->struct_write(
        config->sds_struct_id,
        offsetof(struct mod_pcie_setup_block_mmap_list, table_size),
        &table_size,
        sizeof(((struct mod_pcie_setup_block_mmap_list *)0)->table_size));
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("Table Size: SDS Update failed, error:%d", status);
        return status;
    }

    status = pcie_setup_context.sds_api->struct_write(
        config->sds_struct_id, offset, block_info, block_size);
    offset += block_size;
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("PCIe Table: SDS Update failed, error:%d", status);
    }

    return status;
}

static void allocate_ecam_address(
    struct mod_pcie_setup_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_setup_resource_info *res_info;

    res_info = &pcie_setup_context.resource_info;

    if (mmap_size->ecam != 0) {
        if (mmap_size->ecam > res_info->mmap.ecam.size) {
            FWK_LOG_ERR(MOD_NAME "No memory left to allocate for ECAM");
            fwk_unexpected();
        }
        mmap->ecam.start = res_info->mmap.ecam.start;
        mmap->ecam.size = mmap_size->ecam;
        res_info->mmap.ecam.start += mmap_size->ecam;
        res_info->mmap.ecam.size -= mmap_size->ecam;
    } else {
        /*
         * Reset the values to zero to prevent caller from using garbage values.
         */
        mmap->ecam.start = 0;
        mmap->ecam.size = 0;
    }
}

static void allocate_mmiol_address(
    struct mod_pcie_setup_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_setup_resource_info *res_info;

    res_info = &pcie_setup_context.resource_info;

    if (mmap_size->mmiol != 0) {
        if (mmap_size->mmiol > res_info->mmap.mmiol.size) {
            FWK_LOG_ERR(MOD_NAME " No memory left to allocate for MMIOL");
            fwk_unexpected();
        }
        mmap->mmiol.start = res_info->mmap.mmiol.start;
        mmap->mmiol.size = mmap_size->mmiol;
        res_info->mmap.mmiol.start += mmap_size->mmiol;
        res_info->mmap.mmiol.size -= mmap_size->mmiol;
    } else {
        /*
         * Reset the values to zero to prevent caller from using garbage values.
         */
        mmap->mmiol.start = 0;
        mmap->mmiol.size = 0;
    }
}

static void allocate_mmioh_address(
    struct mod_pcie_setup_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_setup_resource_info *res_info;

    res_info = &pcie_setup_context.resource_info;

    if (mmap_size->mmioh != 0) {
        if (mmap_size->mmioh > res_info->mmap.mmioh.size) {
            FWK_LOG_ERR(MOD_NAME " No memory left to allocate for MMIOH");
            fwk_unexpected();
        }
        mmap->mmioh.start = res_info->mmap.mmioh.start;
        mmap->mmioh.size = mmap_size->mmioh;
        res_info->mmap.mmioh.start += mmap_size->mmioh;
        res_info->mmap.mmioh.size -= mmap_size->mmioh;
    } else {
        /*
         * Reset the values to zero to prevent caller from using garbage values.
         */
        mmap->mmioh.start = 0;
        mmap->mmioh.size = 0;
    }
}

static void allocate_bus(
    struct mod_pcie_setup_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_setup_resource_info *res_info;

    res_info = &pcie_setup_context.resource_info;

    if (mmap_size->bus != 0) {
        if (mmap_size->bus > res_info->mmap.bus.size) {
            FWK_LOG_ERR(MOD_NAME " No bus left to allocate");
            fwk_unexpected();
        }
        mmap->bus.start = res_info->mmap.bus.start;
        mmap->bus.size = mmap_size->bus;
        res_info->mmap.bus.start += mmap_size->bus;
        res_info->mmap.bus.size -= mmap_size->bus;
    } else {
        /*
         * Reset the values to zero to prevent caller from using garbage values.
         */
        mmap->bus.start = 0;
        mmap->bus.size = 0;
    }
}

/*
 * This takes in the size required for each of the region and then allocates
 * regions for them from platform provided configuration.
 */
static inline void get_address_range(
    struct mod_pcie_setup_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    allocate_ecam_address(mmap, mmap_size);
    allocate_mmiol_address(mmap, mmap_size);
    allocate_mmioh_address(mmap, mmap_size);
    allocate_bus(mmap, mmap_size);
}

static int map_region_in_io_block(
    enum interface_io_block_carveout_type carveout_type,
    struct mod_pcie_setup_config *config,
    uint8_t index,
    uint64_t address,
    uint64_t size)
{
    struct interface_io_block_carveout_info carveout_info = {
        .start = address,
        .size = size,
        .carveout_type = carveout_type,
        .target_id = config->ep_config[index].rp_node_id
    };
    struct interface_io_block_setup_mmap mmap_info = {
        .block_address = config->reg_base,
        .carveout_info = &carveout_info,
        .region_count = 1,
        .source_id = config->nci_source_node_id,
    };

    return pcie_setup_context.io_block_memmap_api->map_region(&mmap_info);
}

static int configure_non_pcie_endpoint(struct mod_pcie_setup_config *config)
{
    struct mod_pcie_setup_resource_info *res_info;
    uint8_t index;
    int status;

    status = FWK_SUCCESS;
    res_info = &pcie_setup_context.resource_info;
    for (index = 0; index < res_info->ep_count; index++) {
        if (!config->ep_config[index].valid) {
            continue;
        }

        status = map_region_in_io_block(
            INTERFACE_IO_BLOCK_CARVEOUT_TYPE_MMIOH,
            config,
            index,
            config->ep_config[index].non_pcie_io_macro_region.start,
            config->ep_config[index].non_pcie_io_macro_region.size);
        if (status != FWK_SUCCESS) {
            break;
        }
    }

    return status;
}

static int discover_and_configure_pcie_device(
    struct mod_pcie_setup_config *config,
    uint8_t index,
    struct mod_pcie_setup_mmap *mmap)
{
    struct interface_address_remapper_rw_api *remapper_rw_api;
    struct mod_pcie_enumeration_api *pcie_enumeration_api;
    struct mod_pcie_setup_resource_info *res_info;
    struct pcie_enumeration_rw_api pcie_rw_api;
    struct pcie_mmap_size mmap_size = { 0 };
    int status;

    res_info = &pcie_setup_context.resource_info;

    status = map_region_in_io_block(
        INTERFACE_IO_BLOCK_CARVEOUT_TYPE_ECAM,
        config,
        index,
        res_info->mmap.ecam.start,
        res_info->mmap.ecam.size);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR("NCI mapping failed");
        return status;
    }

    remapper_rw_api = pcie_setup_context.remapper_rw_api;
    pcie_rw_api.read8 = remapper_rw_api->read8;
    pcie_rw_api.write8 = remapper_rw_api->write8;
    pcie_rw_api.read32 = remapper_rw_api->read32;
    pcie_rw_api.write32 = remapper_rw_api->write32;

    pcie_enumeration_api = pcie_setup_context.pcie_enumeration_api;
    pcie_enumeration_api->calculate_resource(
        res_info->mmap.ecam.start,
        &mmap_size,
        res_info->mmap.bus.start,
        &pcie_rw_api);
    get_address_range(mmap, &mmap_size);

    if (mmap->ecam.size != 0) {
        status = map_region_in_io_block(
            INTERFACE_IO_BLOCK_CARVEOUT_TYPE_ECAM,
            config,
            index,
            mmap->ecam.start,
            mmap->ecam.size);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("ECAM Mapping in NCI failed");
            return status;
        }
    }

    if (mmap->mmiol.size != 0) {
        status = map_region_in_io_block(
            INTERFACE_IO_BLOCK_CARVEOUT_TYPE_MMIOL,
            config,
            index,
            mmap->mmiol.start,
            mmap->mmiol.size);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("MMIOL Mapping in NCI failed");
            return status;
        }
    }

    if (mmap->mmioh.size != 0) {
        status = map_region_in_io_block(
            INTERFACE_IO_BLOCK_CARVEOUT_TYPE_MMIOH,
            config,
            index,
            mmap->mmioh.start,
            mmap->mmioh.size);
        if (status != FWK_SUCCESS) {
            FWK_LOG_ERR("MMIOH Mapping in NCI failed");
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int configure_pcie_endpoint(
    struct mod_pcie_setup_config *config,
    struct mod_pcie_setup_block_mmap *block_mmap)
{
    struct interface_cmn_memmap_rnsam_api *cmn_memmap_rnsam_api;
    struct mod_pcie_setup_mmap *ep_mmap;
    struct mod_pcie_setup_resource_info *res_info;
    uint64_t ecam_start;
    uint64_t mmiol_start;
    uint64_t mmioh_start;
    size_t ecam_size;
    size_t mmiol_size;
    size_t mmioh_size;
    uint8_t index;
    int status;

    res_info = &pcie_setup_context.resource_info;

    ecam_start = res_info->mmap.ecam.start;
    mmiol_start = res_info->mmap.mmiol.start;
    mmioh_start = res_info->mmap.mmioh.start;
    ecam_size = 0;
    mmiol_size = 0;
    mmioh_size = 0;

    cmn_memmap_rnsam_api = pcie_setup_context.cmn_memmap_rnsam_api;
    status = cmn_memmap_rnsam_api->map_io_region(
        res_info->mmap.ecam.start,
        res_info->mmap.ecam.size,
        config->cmn_node_id);
    if (status != FWK_SUCCESS) {
        return status;
    }

    for (index = 0; index < res_info->ep_count; index++) {
        if (config->ep_config[index].valid) {
            ep_mmap = &block_mmap->ep[block_mmap->ep_count];
            block_mmap->ep_count++;
            status = discover_and_configure_pcie_device(config, index, ep_mmap);
            ecam_size += ep_mmap->ecam.size;
            mmiol_size += ep_mmap->mmiol.size;
            mmioh_size += ep_mmap->mmioh.size;
            ep_mmap->interrupt_id = res_info->ep_interrupt_ids[index];
            block_mmap->segment = pcie_setup_context.system_info->chip_id;
            block_mmap->translation = pcie_setup_context.system_info->chip_id *
                res_info->chip_address_space;
            block_mmap->smmu_base = config->smmu_base;
        }
    }

    status = pcie_setup_update_sds(block_mmap, config);
    if (status != FWK_SUCCESS) {
        return status;
    }

    if (ecam_size != 0) {
        status = cmn_memmap_rnsam_api->map_io_region(
            ecam_start, ecam_size, config->cmn_node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    if (mmiol_size != 0) {
        status = cmn_memmap_rnsam_api->map_io_region(
            mmiol_start, mmiol_size, config->cmn_node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    if (mmioh_size != 0) {
        status = cmn_memmap_rnsam_api->map_io_region(
            mmioh_start, mmioh_size, config->cmn_node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int configure_pcie_ecam_mmio_space(
    struct mod_pcie_setup_config *config,
    unsigned int element)
{
    static struct fwk_event pcie_setup_notification_event = {
        .id = FWK_ID_NOTIFICATION_INIT(
            FWK_MODULE_IDX_PCIE_SETUP,
            MOD_PCIE_SETUP_NOTIFICATION_IDX_PCIE_INITIALIZED),
        .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_PCIE_SETUP)
    };
    struct mod_pcie_setup_block_mmap *block_mmap;
    static size_t block_count;
    unsigned int notification_count;
    int status = FWK_SUCCESS;

    FWK_LOG_INFO(MOD_NAME "Configuring PCIe: %d", element);
    if (config->type == MOD_PCIE_SETUP_DEV_PCIE) {
        block_mmap = fwk_mm_calloc(pcie_setup_context.block_config_size, 1);
        if (block_mmap == NULL) {
            return FWK_E_NOMEM;
        }
        block_mmap->id = config->block_id;
        status = configure_pcie_endpoint(config, block_mmap);
        fwk_mm_free(block_mmap);
    } else {
        status = configure_non_pcie_endpoint(config);
    }

    block_count++;
    if (pcie_setup_context.block_count == block_count) {
        fwk_notification_notify(
            &pcie_setup_notification_event, &notification_count);
    }

    return status;
}

static int mod_pcie_setup_start(fwk_id_t id)
{
    struct mod_pcie_setup_resource_info *res_info;
    struct mod_pcie_setup_config *config;
    unsigned int element;
    int status;

    if (fwk_id_is_type(id, FWK_ID_TYPE_MODULE)) {
        return FWK_SUCCESS;
    }

    fwk_assert(fwk_module_is_valid_element_id(id));

    status = pcie_setup_context.system_info_api->get_system_info(
        &pcie_setup_context.system_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    element = fwk_id_get_element_idx(id);

    res_info = &pcie_setup_context.resource_info;

    if (pcie_setup_context.system_info->chip_id != 0) {
        return FWK_SUCCESS;
    }

    if (fwk_id_type_is_valid(res_info->plat_notification.source_id)) {
        /* Bind to the platform notification that is needed to start module
         * configuration. */
        status = fwk_notification_subscribe(
            res_info->plat_notification.notification_id,
            res_info->plat_notification.source_id,
            id);
    } else {
        config = pcie_setup_context.config[element];
        status = configure_pcie_ecam_mmio_space(config, element);
    }

    return status;
}

static int mod_pcie_setup_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    struct mod_pcie_setup_resource_info *res_info;
    struct mod_pcie_setup_config *config;
    unsigned int element;
    int status;

    fwk_assert(!fwk_id_is_type(event->target_id, FWK_ID_TYPE_MODULE));

    res_info = &pcie_setup_context.resource_info;
    if (fwk_id_is_equal(
            event->id, res_info->plat_notification.notification_id)) {
        status = fwk_notification_unsubscribe(
            event->id, event->source_id, event->target_id);
        if (status != FWK_SUCCESS) {
            return status;
        }

        element = fwk_id_get_element_idx(event->target_id);
        config = pcie_setup_context.config[element];
        status = configure_pcie_ecam_mmio_space(config, element);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

const struct fwk_module module_pcie_setup = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .notification_count = MOD_PCIE_SETUP_NOTIFICATION_COUNT,
    .init = mod_pcie_setup_init,
    .element_init = mod_pcie_setup_element_init,
    .bind = mod_pcie_setup_bind,
    .start = mod_pcie_setup_start,
    .process_notification = mod_pcie_setup_process_notification,
};
