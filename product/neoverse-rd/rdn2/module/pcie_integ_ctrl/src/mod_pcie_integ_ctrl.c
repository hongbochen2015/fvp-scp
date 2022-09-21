/*
 * Arm SCP/MCP Software
 * Copyright (c) 2021-2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     PCIe Integration Control module.
 */

#include "pcie_integ_ctrl_reg.h"
#include "platform_core.h"

#include <interface_cmn.h>
#include <scp_platform_transport.h>

#include <mod_apremap.h>
#include <mod_clock.h>
#include <mod_pcie_enumeration.h>
#include <mod_pcie_integ_ctrl.h>
#include <mod_sds.h>
#include <mod_system_info.h>
#include <mod_transport.h>

#include <fwk_assert.h>
#include <fwk_core.h>
#include <fwk_event.h>
#include <fwk_id.h>
#include <fwk_log.h>
#include <fwk_mm.h>
#include <fwk_module.h>
#include <fwk_module_idx.h>
#include <fwk_notification.h>
#include <fwk_status.h>

#define MOD_NAME "[PCIE_INTEG_CTRL] "

#define PCIE_INTEG_CTRL_MESSAGE_TYPE_SHIFT 28
#define PCIE_INTEG_CTRL_MESSAGE_ID_MASK \
    ((1U << PCIE_INTEG_CTRL_MESSAGE_TYPE_SHIFT) - 1)

/*!
 * \brief PCIe integ ctrl notification indices.
 */
enum mod_pcie_integ_ctrl_event_idx {
    /*! Main SCP is ready to receive data. */
    MOD_PCIE_INTEG_CTRL_EVENT_IDX_MASTER_SCP_READY,

    /*! Data received from the remote SCPs. */
    MOD_PCIE_INTEG_CTRL_EVENT_IDX_RECEIVED_PCIE_DATA,

    /*! Number of defined notifications. */
    MOD_PCIE_INTEG_CTRL_EVENT_IDX_COUNT
};

/* Module context. */
struct mod_pcie_integ_ctrl_ctx {
    /* Pointer to the module configuration info */
    struct mod_pcie_integ_ctrl_resource_info *resource_info;

    /* AP remap Address translation enable/disable APIs */
    struct mod_apremap_cmn_atrans_api *apremap_cmn_atrans_api;

    /* AP remap Address read write APIs */
    struct mod_apremap_rw_api *apremap_rw_api;

    /* APIs required to do PCIe bus walk and resource discovery */
    struct mod_pcie_enumeration_api *pcie_enumeration_api;

    /* Pointer to the element configuration pointers (table) */
    const struct mod_pcie_integ_ctrl_config **config_table;

    /* Pointer to system info APIs */
    struct mod_system_info_get_info_api *system_info_api;

    /* Pointer to system info configuration. */
    const struct mod_system_info *system_info;

    /* APIs to configure CMN700 moudle */
    const struct interface_cmn_memmap_rnsam_api *memmap_rnsam_api;

    /* APIs to program PCIe memory map configuration info in SDS. */
    struct mod_sds_api *sds_api;

    /*
     * Points to the end point memory map region configuration passed via SDS
     * for each integration controller present on the system.
     */
    struct mod_pcie_integ_ctrl_ep_sds_info *sds_info;

    const struct mod_transport_firmware_api *transport_api;

    /* Counter for SDS data received from the remote chip. */
    uint32_t sds_update_count;
};

static struct mod_pcie_integ_ctrl_ctx pcie_integ_ctrl_ctx;

static int pcie_integ_ctrl_send_sds_updated_notification(void)
{
    struct fwk_event notification_event = { 0 };
    unsigned int notification_count;

    notification_event.id = mod_pcie_integ_ctrl_notification_sds_updated;
    notification_event.source_id = fwk_module_id_pcie_integ_ctrl;
    return fwk_notification_notify(&notification_event, &notification_count);
}

static int pcie_integ_ctrl_update_sds(
    struct mod_pcie_integ_ctrl_ep_sds_info *sds_info,
    const struct mod_pcie_integ_ctrl_config *config)
{
    int status;
    static uint32_t offset = 0;

    status = pcie_integ_ctrl_ctx.sds_api->struct_write(
        config->sds_struct_id,
        offset,
        sds_info,
        sizeof(struct mod_pcie_integ_ctrl_ep_sds_info));
    offset += sizeof(struct mod_pcie_integ_ctrl_ep_sds_info);
    return status;
}

static void allocate_ecam_address(
    struct mod_pcie_integ_ctrl_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    if (mmap_size->ecam != 0) {
        if (mmap_size->ecam > res_info->mmap.ecam1.size) {
            FWK_LOG_ERR(MOD_NAME "No memory left to allocate for ECAM");
            fwk_unexpected();
        }
        mmap->ecam1.start = res_info->mmap.ecam1.start;
        mmap->ecam1.size = mmap_size->ecam;
        res_info->mmap.ecam1.start += mmap_size->ecam;
        res_info->mmap.ecam1.size -= mmap_size->ecam;
    } else {
        /*
         * Reset the values to zero to prevent caller from using garbage values.
         */
        mmap->ecam1.start = 0;
        mmap->ecam1.size = 0;
    }
}

static void allocate_mmiol_address(
    struct mod_pcie_integ_ctrl_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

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
    struct mod_pcie_integ_ctrl_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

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
    struct mod_pcie_integ_ctrl_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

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
 * Static helpers
 */
static const struct mod_pcie_integ_ctrl_config *get_config(fwk_id_t id)
{
    fwk_assert(fwk_module_is_valid_element_id(id));

    return (pcie_integ_ctrl_ctx.config_table[fwk_id_get_element_idx(id)]);
}

static uint64_t pcie_integ_ctrl_temp_map_ecam(struct pcie_ctrl_reg_set *reg)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint64_t translation;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    translation =
        pcie_integ_ctrl_ctx.system_info->chip_id * res_info->chip_address_space;
    reg->ECAM1_START_ADDR =
        PCIE_INTEG_CTRL_REG_START_ADDR_EN(res_info->mmap.ecam1.start, 1);
    reg->ECAM1_END_ADDR = PCIE_INTEG_CTRL_REG_END_ADDR(
        (res_info->mmap.ecam1.start + res_info->mmap.ecam1.size) - 1);

    /*
     * Return the base address of temporary mapped ECAM region. This address is
     * used with apremap APIs which uses AP address. Adjust the address as per
     * chip id.
     */
    return res_info->mmap.ecam1.start + translation;
}

static inline void pcie_integ_ctrl_non_pcie_dev_configure_regs(
    struct pcie_ctrl_reg_set *reg,
    const struct mod_pcie_integ_ctrl_ep_config *cfg)
{
    reg->MMIOH_START_ADDR = PCIE_INTEG_CTRL_REG_START_ADDR_EN(
        cfg->non_pcie_io_macro_region.start, cfg->allow_ns_access);
    reg->MMIOH_END_ADDR = PCIE_INTEG_CTRL_REG_END_ADDR(
        cfg->non_pcie_io_macro_region.start +
        cfg->non_pcie_io_macro_region.size - 1);
}

static void pcie_integ_ctrl_configure_non_pcie_device(
    const struct mod_pcie_integ_ctrl_config *config)
{
    struct pcie_ctrl_reg *pcie_integ_ctrl_reg;

    pcie_integ_ctrl_reg = (struct pcie_ctrl_reg *)(config->reg_base);

    if (config->x4_0.valid) {
        pcie_integ_ctrl_non_pcie_dev_configure_regs(
            &pcie_integ_ctrl_reg->pcie_ctrl_x4_0, &config->x4_0);
    }

    if (config->x4_1.valid) {
        pcie_integ_ctrl_non_pcie_dev_configure_regs(
            &pcie_integ_ctrl_reg->pcie_ctrl_x4_1, &config->x4_1);
    }

    if (config->x8.valid) {
        pcie_integ_ctrl_non_pcie_dev_configure_regs(
            &pcie_integ_ctrl_reg->pcie_ctrl_x8, &config->x8);
    }

    if (config->x16.valid) {
        pcie_integ_ctrl_non_pcie_dev_configure_regs(
            &pcie_integ_ctrl_reg->pcie_ctrl_x16, &config->x16);
    }
}

/*
 * This takes in the size required for each of the region and then allocates
 * regions for them from platform provided configuration.
 */
static inline void get_address_range(
    struct mod_pcie_integ_ctrl_mmap *mmap,
    struct pcie_mmap_size *mmap_size)
{
    allocate_ecam_address(mmap, mmap_size);
    allocate_mmiol_address(mmap, mmap_size);
    allocate_mmioh_address(mmap, mmap_size);
    allocate_bus(mmap, mmap_size);
}

static void discover_and_configure_pcie_device(
    struct pcie_ctrl_reg_set *reg,
    const struct mod_pcie_integ_ctrl_ep_config *config,
    struct mod_pcie_integ_ctrl_mmap *mmap)
{
    struct pcie_mmap_size mmap_size = { 0 };
    struct pcie_enumeration_rw_api pcie_rw_api;
    struct mod_apremap_rw_api *apremap_rw_api;
    struct mod_pcie_enumeration_api *pcie_enumeration_api;
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint64_t ecam_address;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    apremap_rw_api = pcie_integ_ctrl_ctx.apremap_rw_api;
    pcie_rw_api.read8 = apremap_rw_api->mmio_ap_mem_read_8;
    pcie_rw_api.write8 = apremap_rw_api->mmio_ap_mem_write_8;
    pcie_rw_api.read32 = apremap_rw_api->mmio_ap_mem_read_32;
    pcie_rw_api.write32 = apremap_rw_api->mmio_ap_mem_write_32;

    /*
     * Enable temp ECAM memory map. It temporarily maps a region of 256M
     * in ECAM memory region.
     */
    ecam_address = pcie_integ_ctrl_temp_map_ecam(reg);

    pcie_enumeration_api = pcie_integ_ctrl_ctx.pcie_enumeration_api;
    pcie_enumeration_api->calculate_resource(
        ecam_address, &mmap_size, res_info->mmap.bus.start, &pcie_rw_api);

    get_address_range(mmap, &mmap_size);

    if (mmap->ecam1.size != 0) {
        reg->ECAM1_START_ADDR = PCIE_INTEG_CTRL_REG_START_ADDR_EN(
                mmap->ecam1.start, config->allow_ns_access);
        reg->ECAM1_END_ADDR = PCIE_INTEG_CTRL_REG_END_ADDR(
                (mmap->ecam1.start + mmap->ecam1.size) - 1);
    }

    if (mmap->mmiol.size != 0) {
        reg->MMIOL_START_ADDR = PCIE_INTEG_CTRL_REG_START_ADDR_EN(
                mmap->mmiol.start, config->allow_ns_access);
        reg->MMIOL_END_ADDR = PCIE_INTEG_CTRL_REG_END_ADDR(
                (mmap->mmiol.start + mmap->mmiol.size) - 1);
    }

    if (mmap->mmioh.size != 0) {
        reg->MMIOH_START_ADDR = PCIE_INTEG_CTRL_REG_START_ADDR_EN(
                mmap->mmioh.start, config->allow_ns_access);
        reg->MMIOH_END_ADDR = PCIE_INTEG_CTRL_REG_END_ADDR(
                (mmap->mmioh.start + mmap->mmioh.size) - 1);
    }
}

static int map_region_in_cmn700(
    uint64_t address,
    uint64_t size,
    unsigned int node_id)
{
    int status;

    pcie_integ_ctrl_ctx.apremap_cmn_atrans_api->enable();
    status = pcie_integ_ctrl_ctx.memmap_rnsam_api->map_io_region(
        address, size, node_id);
    pcie_integ_ctrl_ctx.apremap_cmn_atrans_api->disable();

    return status;
}

static int pcie_integ_ctrl_configure_pcie_controller(
    unsigned int index,
    const struct mod_pcie_integ_ctrl_config *config)
{
    struct pcie_ctrl_reg *pcie_integ_ctrl_reg;
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint64_t ecam_start;
    uint64_t mmiol_start;
    uint64_t mmioh_start;
    uint32_t chip_id;
    size_t ecam_size;
    size_t mmiol_size;
    size_t mmioh_size;
    int status;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    pcie_integ_ctrl_reg = (struct pcie_ctrl_reg *)(config->reg_base);
    struct mod_pcie_integ_ctrl_ep_mmap *mmap =
        &pcie_integ_ctrl_ctx.sds_info[index].mmap;

    /*
     * Update hostbridge ID in the config. This is used to map IO macro to the
     * SMMU node.
     */
    pcie_integ_ctrl_ctx.sds_info[index].hostbridge_id = config->hostbridge_id;

    pcie_integ_ctrl_ctx.sds_info[index].segment =
        pcie_integ_ctrl_ctx.system_info->chip_id;

    pcie_integ_ctrl_ctx.sds_info[index].translation =
        pcie_integ_ctrl_ctx.system_info->chip_id * res_info->chip_address_space;
    status = map_region_in_cmn700(
        res_info->mmap.ecam1.start, res_info->mmap.ecam1.size, config->node_id);
    if (status != FWK_SUCCESS) {
        return status;
    }

    ecam_start = res_info->mmap.ecam1.start;
    mmiol_start = res_info->mmap.mmiol.start;
    mmioh_start = res_info->mmap.mmioh.start;
    ecam_size = 0;
    mmiol_size = 0;
    mmioh_size = 0;

    /* Configure address routing on x4_0 */
    if (config->x4_0.valid) {
        discover_and_configure_pcie_device(
            &pcie_integ_ctrl_reg->pcie_ctrl_x4_0, &config->x4_0, &mmap->x4_0);
        mmap->x4_0.base_interrupt_id = res_info->x4_0_base_interrupt_id;
        ecam_size += mmap->x4_0.ecam1.size;
        mmiol_size += mmap->x4_0.mmiol.size;
        mmioh_size += mmap->x4_0.mmioh.size;
    }

    /* Configure address routing on x4_1 */
    if (config->x4_1.valid) {
        discover_and_configure_pcie_device(
            &pcie_integ_ctrl_reg->pcie_ctrl_x4_1, &config->x4_1, &mmap->x4_1);
        mmap->x4_1.base_interrupt_id = res_info->x4_1_base_interrupt_id;
        ecam_size += mmap->x4_1.ecam1.size;
        mmiol_size += mmap->x4_1.mmiol.size;
        mmioh_size += mmap->x4_1.mmioh.size;
    }

    /* Configure address routing on x8 */
    if (config->x8.valid) {
        discover_and_configure_pcie_device(
            &pcie_integ_ctrl_reg->pcie_ctrl_x8, &config->x8, &mmap->x8);
        mmap->x8.base_interrupt_id = res_info->x8_base_interrupt_id;
        ecam_size += mmap->x8.ecam1.size;
        mmiol_size += mmap->x8.mmiol.size;
        mmioh_size += mmap->x8.mmioh.size;
    }

    /* Configure address routing on x16 */
    if (config->x16.valid) {
        discover_and_configure_pcie_device(
            &pcie_integ_ctrl_reg->pcie_ctrl_x16, &config->x16, &mmap->x16);
        mmap->x16.base_interrupt_id = res_info->x16_base_interrupt_id;
        ecam_size += mmap->x16.ecam1.size;
        mmiol_size += mmap->x16.mmiol.size;
        mmioh_size += mmap->x16.mmioh.size;
    }

    if (ecam_size != 0) {
        status = map_region_in_cmn700(ecam_start, ecam_size, config->node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    if (mmiol_size != 0) {
        status = map_region_in_cmn700(mmiol_start, mmiol_size, config->node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    if (mmioh_size != 0) {
        status = map_region_in_cmn700(mmioh_start, mmioh_size, config->node_id);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int configure_pcie_ecam_mmio_space(
    unsigned int index,
    const struct mod_pcie_integ_ctrl_config *config)
{
    int status = FWK_SUCCESS;

    /* Disable CMN address translation to access the NCI GPV memory space */
    pcie_integ_ctrl_ctx.apremap_cmn_atrans_api->disable();

    FWK_LOG_INFO(MOD_NAME "Configuring PCIe integ ctrl reg set: %d", index);

    if (config->type == MOD_PCIE_INTEG_CTRL_DEV_PCIE) {
        status = pcie_integ_ctrl_configure_pcie_controller(index, config);
    } else {
        pcie_integ_ctrl_configure_non_pcie_device(config);
    }

    return status;
}

/*
 * Framework handlers
 */

static int pcie_integ_ctrl_init(
    fwk_id_t module_id,
    unsigned int element_count,
    const void *data)
{
    const struct mod_pcie_integ_ctrl_resource_info *resource_info;
    uint32_t count;

    if (element_count == 0) {
        /* There must be at least one pcie integ config data */
        fwk_unexpected();
        return FWK_E_PARAM;
    }

    if (data == NULL) {
        fwk_unexpected();
        return FWK_E_DATA;
    }

    resource_info = data;
    count = 0;
    while (resource_info[count++].chip_address_space != 0)
        ;

    pcie_integ_ctrl_ctx.resource_info =
        fwk_mm_calloc(count, sizeof(struct mod_pcie_integ_ctrl_resource_info));
    memcpy(
        pcie_integ_ctrl_ctx.resource_info,
        data,
        count * sizeof(struct mod_pcie_integ_ctrl_resource_info));

    pcie_integ_ctrl_ctx.config_table = fwk_mm_calloc(
        element_count, sizeof(struct mod_pcie_integ_ctrl_config **));
    pcie_integ_ctrl_ctx.sds_info = fwk_mm_calloc(
        element_count, sizeof(struct mod_pcie_integ_ctrl_ep_sds_info));

    return FWK_SUCCESS;
}

static int pcie_integ_ctrl_element_init(
    fwk_id_t element_id,
    unsigned int unused,
    const void *data)
{
    const struct mod_pcie_integ_ctrl_config *config;
    uint8_t idx;

    config = (const struct mod_pcie_integ_ctrl_config *)data;
    if ((config == NULL) || (config->reg_base == 0)) {
        fwk_unexpected();
        return FWK_E_DATA;
    }

    idx = fwk_id_get_element_idx(element_id);
    pcie_integ_ctrl_ctx.config_table[idx] = config;

    return FWK_SUCCESS;
}

static int pcie_integ_ctrl_start(fwk_id_t id)
{
    const struct mod_pcie_integ_ctrl_config *config;
    int status;

    /* Nothing to be done for module start call */
    if (fwk_id_get_type(id) == FWK_ID_TYPE_MODULE) {
        return FWK_SUCCESS;
    }

    status = pcie_integ_ctrl_ctx.system_info_api->get_system_info(
        &pcie_integ_ctrl_ctx.system_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    config = get_config(id);

    if (fwk_id_is_equal(config->clock_id, FWK_ID_NONE)) {
        return FWK_SUCCESS;
    }

    /* Register the element for clock state notifications */
    status = fwk_notification_subscribe(
        mod_clock_notification_id_state_changed, config->clock_id, id);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_notification_subscribe(
        mod_sds_notification_id_initialized, fwk_module_id_sds, id);

    return status;
}

static int pcie_integ_ctrl_bind(fwk_id_t id, unsigned int round)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    fwk_id_t transport_api_id;
    uint32_t chip_id;
    int status;
    int idx;

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_APREMAP),
        FWK_ID_API(FWK_MODULE_IDX_APREMAP, MOD_APREMAP_API_IDX_CMN_ATRANS),
        &pcie_integ_ctrl_ctx.apremap_cmn_atrans_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_APREMAP),
        FWK_ID_API(FWK_MODULE_IDX_APREMAP, MOD_APREMAP_API_IDX_AP_MEM_RW),
        &pcie_integ_ctrl_ctx.apremap_rw_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_PCIE_ENUMERATION),
        FWK_ID_API(FWK_MODULE_IDX_PCIE_ENUMERATION, 0),
        &pcie_integ_ctrl_ctx.pcie_enumeration_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_SYSTEM_INFO),
        FWK_ID_API(FWK_MODULE_IDX_SYSTEM_INFO, MOD_SYSTEM_INFO_GET_API_IDX),
        &pcie_integ_ctrl_ctx.system_info_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    status = fwk_module_bind(
        FWK_ID_MODULE(FWK_MODULE_IDX_CMN700),
        FWK_ID_API(FWK_MODULE_IDX_CMN700, 0),
        &pcie_integ_ctrl_ctx.memmap_rnsam_api);
    if (status != FWK_SUCCESS) {
        return status;
    }

    if (pcie_integ_ctrl_ctx.sds_api == NULL) {
        status = fwk_module_bind(
            FWK_ID_MODULE(FWK_MODULE_IDX_SDS),
            FWK_ID_API(FWK_MODULE_IDX_SDS, 0),
            &pcie_integ_ctrl_ctx.sds_api);
    }

#if (BUILD_HAS_PCIE_MULTICHIP_SUPPORT)
    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];
    if ((round == 0) && (fwk_id_is_type(id, FWK_ID_TYPE_MODULE))) {
        transport_api_id = FWK_ID_API(
            FWK_MODULE_IDX_TRANSPORT, MOD_TRANSPORT_API_IDX_FIRMWARE);

        status = fwk_module_bind(
            res_info->transport_ids[0],
            transport_api_id,
            &pcie_integ_ctrl_ctx.transport_api);
        if (status != FWK_SUCCESS) {
            return status;
        }

        for (idx = 1; idx < (SCP_TRANSPORT_IDX_COUNT - 1); idx++) {
            status = fwk_module_bind(
                res_info->transport_ids[idx],
                transport_api_id,
                &pcie_integ_ctrl_ctx.transport_api);
            if (status != FWK_SUCCESS) {
                return status;
            }
        }
    }
#else
    /* Initialize to keep cpp check happy. */
    chip_id = 0;
    res_info = NULL;
    transport_api_id = FWK_ID_API(0, 0);
    idx = 0;
    (void)chip_id;
    (void)res_info;
    (void)transport_api_id;
    (void)idx;
#endif // BUILD_HAS_PCIE_MULTICHIP_SUPPORT

    return status;
}

#if (BUILD_HAS_PCIE_MULTICHIP_SUPPORT)
static int pcie_integ_ctrl_signal_error(fwk_id_t channel_id)
{
    FWK_LOG_INFO("[PCIE_INTEG_CTRL] ## %d ##\n", __LINE__);
    return FWK_SUCCESS;
}

volatile bool primary_scp_is_ready;

static int pcie_integ_ctrl_add_primary_scp_ready_event(fwk_id_t id)
{
    struct fwk_event_light primary_scp_ready_event = {
        .id = FWK_ID_EVENT(
            FWK_MODULE_IDX_PCIE_INTEG_CTRL,
            MOD_PCIE_INTEG_CTRL_EVENT_IDX_MASTER_SCP_READY),
        .source_id = FWK_ID_MODULE(FWK_MODULE_IDX_PCIE_INTEG_CTRL),
        .target_id = id
    };

    return fwk_put_event(&primary_scp_ready_event);
}

static int pcie_integ_ctrl_transmit(
    fwk_id_t channel_id,
    uint8_t type,
    fwk_id_t id,
    void *payload,
    size_t size)
{
    uint32_t message_header;

    /*
     * Program a header that looks like below:
     *
     * b'31  28|27                 0
     *    --------------------------
     *   | 0xf |     target id     |
     *    --------------------------
     */
    message_header = (type << PCIE_INTEG_CTRL_MESSAGE_TYPE_SHIFT) | id.value;

    /* Transmit the data over the transport channel */
    return pcie_integ_ctrl_ctx.transport_api->transmit(
        channel_id, message_header, payload, size, true);
}

static int pcie_integ_ctrl_transmit_sds(
    fwk_id_t id,
    struct mod_pcie_integ_ctrl_ep_sds_info *sds_info,
    size_t size)
{
    fwk_id_t channel_id;

    channel_id = FWK_ID_ELEMENT(
        FWK_MODULE_IDX_TRANSPORT, SCP_CROSS_CHIP_TRANSPORT_IDX_0);
    /* Transmit the SDS data over the transport channel */
    return pcie_integ_ctrl_transmit(
        channel_id,
        MOD_PCIE_INTEG_CTRL_EVENT_IDX_RECEIVED_PCIE_DATA,
        id,
        sds_info,
        size);
}

static int pcie_integ_ctrl_transmit_scp_ready(fwk_id_t id)
{
    fwk_id_t channel_id;
    int idx;
    int status;

    for (idx = SCP_CROSS_CHIP_TRANSPORT_IDX_0; idx < SCP_TRANSPORT_IDX_COUNT;
         idx++) {
        channel_id = FWK_ID_ELEMENT(FWK_MODULE_IDX_TRANSPORT, idx);
        status = pcie_integ_ctrl_transmit(
            channel_id,
            MOD_PCIE_INTEG_CTRL_EVENT_IDX_MASTER_SCP_READY,
            id,
            NULL,
            0);
        if (status != FWK_SUCCESS) {
            return status;
        }
    }

    return FWK_SUCCESS;
}

static int pcie_integ_ctrl_signal_message(fwk_id_t channel_id)
{
    const struct mod_pcie_integ_ctrl_config *config;
    struct mod_pcie_integ_ctrl_ep_sds_info *payload;
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    fwk_id_t id;
    fwk_id_t transport_id;
    size_t size;
    uint32_t chip_id;
    uint32_t idx, offset;
    uint32_t message_header;
    uint32_t type;
    int status;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    if (pcie_integ_ctrl_ctx.system_info->multi_chip_mode) {
        for (idx = 0; idx < (SCP_TRANSPORT_IDX_COUNT - 1); idx++) {
            transport_id = res_info->transport_ids[idx];
            FWK_LOG_INFO("transport_id: %s\n", FWK_ID_STR(transport_id));
            status = pcie_integ_ctrl_ctx.transport_api->get_message_header(
                transport_id, &message_header);
            if (status != FWK_SUCCESS) {
                continue;
            }

            FWK_LOG_INFO("[PCIE INTEG] received non-scmi message! \n");
            FWK_LOG_INFO(
                "[PCIE INTEG] message_header: 0x%lx\n", message_header);

            type = message_header >> PCIE_INTEG_CTRL_MESSAGE_TYPE_SHIFT;
            id = (fwk_id_t)(message_header & PCIE_INTEG_CTRL_MESSAGE_ID_MASK);

            if (type == MOD_PCIE_INTEG_CTRL_EVENT_IDX_MASTER_SCP_READY) {
                status = pcie_integ_ctrl_add_primary_scp_ready_event(id);
                if (status != FWK_SUCCESS) {
                    return status;
                }
            } else if (
                type == MOD_PCIE_INTEG_CTRL_EVENT_IDX_RECEIVED_PCIE_DATA &&
                pcie_integ_ctrl_ctx.system_info->chip_id == 0) {
                status = pcie_integ_ctrl_ctx.transport_api->get_payload(
                    transport_id, (const void **)&payload, &size);
                if (status != FWK_SUCCESS) {
                    return status;
                }

                FWK_LOG_INFO("[PCIE INTEG] payload size: %u\n", size);
                if (size != 0) {
                    for (offset = 0; offset < size / sizeof(uint64_t); offset++)
                        FWK_LOG_INFO(
                            "[PCIE INTEG] payload: 0x%llx \n",
                            *((uint64_t *)payload + offset));
                }

                config = get_config(id);
                if (config->type == MOD_PCIE_INTEG_CTRL_DEV_PCIE) {
                    status = pcie_integ_ctrl_update_sds(payload, config);
                    if (status != FWK_SUCCESS) {
                        return status;
                    }
                    pcie_integ_ctrl_ctx.sds_update_count++;
                    if (pcie_integ_ctrl_ctx.sds_update_count ==
                        (SCP_TRANSPORT_IDX_COUNT - 1)) {
                        status =
                            pcie_integ_ctrl_send_sds_updated_notification();
                        if (status != FWK_SUCCESS) {
                            return status;
                        }
                    }
                }

                pcie_integ_ctrl_ctx.transport_api
                    ->release_transport_channel_lock(transport_id);
                break;
            } else {
                return FWK_E_ACCESS;
            }
        }
    }

    return FWK_SUCCESS;
}

struct mod_transport_firmware_signal_api pcie_integ_ctrl_from_transport_api = {
    .signal_error = pcie_integ_ctrl_signal_error,
    .signal_message = pcie_integ_ctrl_signal_message,
};

static int pcie_integ_ctrl_process_bind_request(
    fwk_id_t source_id,
    fwk_id_t target_id,
    fwk_id_t api_id,
    const void **api)
{
    struct mod_pcie_integ_ctrl_resource_info *res_info;
    uint32_t chip_id;

    chip_id = pcie_integ_ctrl_ctx.system_info->chip_id;
    res_info = &pcie_integ_ctrl_ctx.resource_info[chip_id];

    if ((!fwk_id_is_equal(res_info->transport_ids[0], source_id)) &&
        (!fwk_id_is_equal(res_info->transport_ids[1], source_id)) &&
        (!fwk_id_is_equal(res_info->transport_ids[2], source_id))) {
        fwk_unexpected();
        return FWK_E_ACCESS;
    }

    *api = &pcie_integ_ctrl_from_transport_api;
    FWK_LOG_INFO("[PLATFORM_SYSTEM] returned api to transport module!\n");

    return FWK_SUCCESS;
}

static int pcie_integ_ctrl_event_handler(
    const struct fwk_event *event,
    struct fwk_event *resp)
{
    const struct mod_pcie_integ_ctrl_config *config;
    int index;

    index = fwk_id_get_element_idx(event->target_id);
    config = get_config(event->target_id);
    if (config->type == MOD_PCIE_INTEG_CTRL_DEV_PCIE) {
        return pcie_integ_ctrl_transmit_sds(
            event->target_id,
            &pcie_integ_ctrl_ctx.sds_info[index],
            sizeof(struct mod_pcie_integ_ctrl_ep_sds_info));
    }

    return FWK_SUCCESS;
}
#endif // BUILD_HAS_PCIE_MULTICHIP_SUPPORT

static int pcie_integ_ctrl_process_notification(
    const struct fwk_event *event,
    struct fwk_event *resp_event)
{
    const struct mod_pcie_integ_ctrl_config *config;
    struct clock_notification_params *params;
    int status, index;
    int element_count;

    fwk_assert(fwk_id_is_type(event->target_id, FWK_ID_TYPE_ELEMENT));

    if (fwk_id_is_equal(event->id, mod_sds_notification_id_initialized)) {
        config = get_config(event->target_id);
        index = fwk_id_get_element_idx(event->target_id);
        if (config->type == MOD_PCIE_INTEG_CTRL_DEV_PCIE) {
            /*
             * Chip #0 SCP updates the SDS, and later consolidate
             * the remaining PCIe mmap into the SDS region.
             */
            if (pcie_integ_ctrl_ctx.system_info->chip_id == 0) {
                status = pcie_integ_ctrl_update_sds(
                    &pcie_integ_ctrl_ctx.sds_info[index], config);
                if (status != FWK_SUCCESS) {
                    return status;
                }
#if (BUILD_HAS_PCIE_MULTICHIP_SUPPORT)
                status = pcie_integ_ctrl_transmit_scp_ready(event->target_id);
                if (status != FWK_SUCCESS) {
                    return status;
                }
                element_count = 0;
                (void)element_count;
#else
                element_count =
                    fwk_module_get_element_count(fwk_module_id_pcie_integ_ctrl);
                /*
                 * Subtract element count with 2.
                 *   1 for adjusting the index.
                 *   1 for removing non pcie io macro.
                 */
                if ((element_count - 2) == index) {
                    status = pcie_integ_ctrl_send_sds_updated_notification();
                    if (status != FWK_SUCCESS) {
                        return status;
                    }
                }
#endif // BUILD_HAS_PCIE_MULTICHIP_SUPPORT
            }
        }
        /* Unsubscribe to the notification */
        return fwk_notification_unsubscribe(
            event->id, event->source_id, event->target_id);
    }

    fwk_assert(
        fwk_id_is_equal(event->id, mod_clock_notification_id_state_changed));
    params = (struct clock_notification_params *)event->params;

    if (params->new_state == MOD_CLOCK_STATE_RUNNING) {
        config = get_config(event->target_id);

        /* Configure the PCIe integration config registers */
        status = configure_pcie_ecam_mmio_space(
            fwk_id_get_element_idx(event->target_id), config);
        if (status != FWK_SUCCESS) {
            return status;
        }

        /* Unsubscribe to the notification */
        return fwk_notification_unsubscribe(
            event->id, event->source_id, event->target_id);
    }

    return FWK_SUCCESS;
}

const struct fwk_module module_pcie_integ_ctrl = {
    .type = FWK_MODULE_TYPE_DRIVER,
    .init = pcie_integ_ctrl_init,
    .element_init = pcie_integ_ctrl_element_init,
    .bind = pcie_integ_ctrl_bind,
#if (BUILD_HAS_PCIE_MULTICHIP_SUPPORT)
    .api_count = MOD_PCIE_INTEG_CTRL_API_COUNT,
    .process_bind_request = pcie_integ_ctrl_process_bind_request,
    .event_count = MOD_PCIE_INTEG_CTRL_EVENT_IDX_COUNT,
    .process_event = pcie_integ_ctrl_event_handler,
#endif // BUILD_HAS_PCIE_MULTICHIP_SUPPORT
    .start = pcie_integ_ctrl_start,
    .notification_count =
        (unsigned int)MOD_PCIE_INTEG_CTRL_NOTIFICATION_IDX_COUNT,
    .process_notification = pcie_integ_ctrl_process_notification,
};
