/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "clock_soc.h"
#include "platform_core.h"

#include <scp_soc_mmap.h>
#include <scp_software_mmap.h>

#include <mod_tzc400.h>

#include <fwk_module.h>

#include <fmw_cmsis.h>

/* Define number of DRAM mappings in the platform */
#define NR_DRAM_MAPPINGS 2

/* Remote chip configuration for Multi-Chip platforms */
#if (PLATFORM_VARIANT == 2)
#    define CSS_SGI_ADDR_BITS_PER_CHIP (46) /* 64TB */

/* Remote chip address offset */
#    define CSS_SGI_REMOTE_CHIP_MEM_OFFSET(n) \
        (((unsigned long long)(1) << CSS_SGI_ADDR_BITS_PER_CHIP) * (n))

#    define SGI_PLAT_TZC_NS_REMOTE_REGIONS_DEF(n) \
        { CSS_SGI_REMOTE_CHIP_MEM_OFFSET(n) + ARM_DRAM1_BASE, \
          CSS_SGI_REMOTE_CHIP_MEM_OFFSET(n) + ARM_DRAM1_END, \
          TZC_REGION_S_NONE, \
          PLAT_ARM_TZC_NS_DEV_ACCESS }, \
        { \
            CSS_SGI_REMOTE_CHIP_MEM_OFFSET(n) + ARM_DRAM2_BASE, \
                CSS_SGI_REMOTE_CHIP_MEM_OFFSET(n) + ARM_DRAM2_END, \
                TZC_REGION_S_NONE, PLAT_ARM_TZC_NS_DEV_ACCESS \
        }
#endif /* PLATFORM_VARIANT == 2 */

/* Define number of DMC or TZC400 controllers in a platform */
#if (PLATFORM_VARIANT == 1)
#    define PLATFORM_DMC_COUNT 2
#elif (PLATFORM_VARIANT == 2)
#    define PLATFORM_DMC_COUNT 4
#else
#    define PLATFORM_DMC_COUNT 8
#endif

/* TZC base address calculation */
#define SCP_TZC400_BASE(n) \
    (SCP_SYSTEM_ACCESS_PORT1_BASE + 0x10720000 + (n)*0x1000000)

/* NSAID definitions */
#define TZC_NSAID_ALL_AP (0)
#define TZC_NSAID_PCI    (1)
#define TZC_NSAID_HDLCD0 (2)
#define TZC_NSAID_DMA    (5)
#define TZC_NSAID_CLCD   (7)
#define TZC_NSAID_DMA2   (8)
#define TZC_NSAID_AP     (9)
#define TZC_NSAID_VIRTIO (15)

/*
 * Macros to create bitmask for enabling non-secure read and write access to
 * NSAIDs
 */
#define PLAT_ARM_TZC_NS_DEV_ACCESS \
    (TZC_REGION_ACCESS_RDWR(TZC_NSAID_ALL_AP)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_PCI)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_HDLCD0)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_DMA)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_CLCD)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_DMA2)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_AP)) | \
        (TZC_REGION_ACCESS_RDWR(TZC_NSAID_VIRTIO))

/* Macro to create bitmask for enabling filters */
#define TZC400_FILTERS TZC400_REGION_ATTR_FILTER_BIT(0)

/*
 * TrustZone controller region list
 *
 * Configuration:
 *   - Region 0 is set to no access by default - not mapping in the below table
 *   - Region 1 is set with secure access only
 *   - the remaining DRAM regions access from the given Non-Secure masters
 */
static const struct tzc_regions_info tzc_regions[NR_DRAM_MAPPINGS + 3] = {
    { /* Region 1 mapping information */
      ARM_AP_TZC_DRAM1_BASE,
      ARM_EL3_TZC_DRAM1_END,
      TZC_REGION_S_RDWR,
      0 },
    { ARM_NS_DRAM1_BASE,
      ARM_NS_DRAM1_END,
      TZC_REGION_S_NONE,
      PLAT_ARM_TZC_NS_DEV_ACCESS },
    { ARM_DRAM2_BASE,
      ARM_DRAM2_END,
      TZC_REGION_S_NONE,
      PLAT_ARM_TZC_NS_DEV_ACCESS },
    { PLAT_SP_IMAGE_NS_BUF_BASE,
      (PLAT_SP_IMAGE_NS_BUF_BASE + PLAT_SP_IMAGE_NS_BUF_SIZE) - 1,
      TZC_REGION_S_NONE,
      PLAT_ARM_TZC_NS_DEV_ACCESS },
    {}
};

#if (PLATFORM_VARIANT == 2)
/* TrustZone controller region list for other chips for Multi Chip Platforms */
static const struct tzc_regions_info
    tzc_regions_mc[PLATFORM_CHIP_COUNT - 1][NR_DRAM_MAPPINGS + 1] = {
        { /* TZC memory regions for second chip */
          SGI_PLAT_TZC_NS_REMOTE_REGIONS_DEF(1),
          {} },
        { /* TZC memory regions for third chip */
          SGI_PLAT_TZC_NS_REMOTE_REGIONS_DEF(2),
          {} },
        { /* TZC memory regions for fourth chip */
          SGI_PLAT_TZC_NS_REMOTE_REGIONS_DEF(3),
          {} },
    };
#endif /* PLATFORM_VARIANT == 2 */

static const struct mod_tzc400_dev_config chip0_devices[PLATFORM_DMC_COUNT] = {
    [0] = {
        .irq = DMC0_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(0),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [1] = {
        .irq = DMC1_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(1),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
#if (PLATFORM_DMC_COUNT > 2)
    [2] = {
        .irq = DMC2_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(2),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [3] = {
        .irq = DMC3_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(3),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
#    if (PLATFORM_DMC_COUNT > 4)
    [4] = {
        .irq = DMC4_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(4),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [5] = {
        .irq = DMC5_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(5),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [6] = {
        .irq = DMC6_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(6),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [7] = {
        .irq = DMC7_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(7),
        .regions = tzc_regions,
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
#    endif /* PLATFORM_DMC_COUNT > 4 */
#endif /* PLATFORM_DMC_COUNT > 2 */
};

#if (PLATFORM_VARIANT == 2)
static const struct mod_tzc400_dev_config chip1_devices[PLATFORM_DMC_COUNT] = {
    [0] = {
        .irq = DMC0_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(0),
        .regions = tzc_regions_mc[0],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [1] = {
        .irq = DMC1_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(1),
        .regions = tzc_regions_mc[0],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [2] = {
        .irq = DMC2_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(2),
        .regions = tzc_regions_mc[0],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [3] = {
        .irq = DMC3_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(3),
        .regions = tzc_regions_mc[0],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
};

static const struct mod_tzc400_dev_config chip2_devices[PLATFORM_DMC_COUNT] = {
    [0] = {
        .irq = DMC0_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(0),
        .regions = tzc_regions_mc[1],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [1] = {
        .irq = DMC1_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(1),
        .regions = tzc_regions_mc[1],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [2] = {
        .irq = DMC2_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(2),
        .regions = tzc_regions_mc[1],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [3] = {
        .irq = DMC3_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(3),
        .regions = tzc_regions_mc[1],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
};

static const struct mod_tzc400_dev_config chip3_devices[PLATFORM_DMC_COUNT] = {
    [0] = {
        .irq = DMC0_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(0),
        .regions = tzc_regions_mc[2],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [1] = {
        .irq = DMC1_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(1),
        .regions = tzc_regions_mc[2],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [2] = {
        .irq = DMC2_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(2),
        .regions = tzc_regions_mc[2],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
    [3] = {
        .irq = DMC3_COMBINED_ERR_INT_IRQ,
        .tzc_base = SCP_TZC400_BASE(3),
        .regions = tzc_regions_mc[2],
        .filters = TZC400_FILTERS,
        .clock_id = FWK_ID_ELEMENT_INIT(
            FWK_MODULE_IDX_CLOCK,
            CLOCK_IDX_INTERCONNECT),
    },
};
#endif /* PLATFORM_VARIANT == 2 */

/*
 * TZC400 module config
 */
static const struct fwk_element tzc400_dev_table[PLATFORM_CHIP_COUNT + 1] = {
    [PLATFORM_CHIP_0] = {
        .name = "CHIP0 TZC400 DEVICES",
        .data = &chip0_devices,
        .sub_element_count = PLATFORM_DMC_COUNT,
    },
#if (PLATFORM_VARIANT == 2)
    [PLATFORM_CHIP_1] = {
        .name = "CHIP1 TZC400 DEVICES",
        .data = &chip1_devices,
        .sub_element_count = PLATFORM_DMC_COUNT,
    },
    [PLATFORM_CHIP_2] = {
        .name = "CHIP2 TZC400 DEVICES",
        .data = &chip2_devices,
        .sub_element_count = PLATFORM_DMC_COUNT,
    },
    [PLATFORM_CHIP_3] = {
        .name = "CHIP3 TZC400 DEVICES",
        .data = &chip3_devices,
        .sub_element_count = PLATFORM_DMC_COUNT,
    },
#endif /* PLATFORM_VARIANT == 2 */
    [PLATFORM_CHIP_COUNT] = { 0 }, /* Termination description */
};

static const struct fwk_element *tzc400_get_dev_table(fwk_id_t module_id)
{
    return tzc400_dev_table;
}

const struct fwk_module_config config_tzc400 = {
    .elements = FWK_MODULE_DYNAMIC_ELEMENTS(tzc400_get_dev_table),
};
