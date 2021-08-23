/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_TZC400_H
#define MOD_TZC400_H

#include <fwk_id.h>

/* Macros for enabling secure read/write access permissions to a region */
#define TZC_REGION_S_NONE (0)
#define TZC_REGION_S_RD   (1)
#define TZC_REGION_S_WR   (2)
#define TZC_REGION_S_RDWR (TZC_REGION_S_RD | TZC_REGION_S_WR)

/* NSAID definitions */
#define TZC_REGION_ACCESS_WR_EN_SHIFT 16
#define TZC_REGION_ACCESS_RD_EN_SHIFT 0
#define TZC_REGION_ACCESS_ID_MASK     (0xf)

/* Macros to enable non-secure read or write access for a given NSAID */
#define TZC_REGION_ACCESS_RD(nsaid) \
    (((1) << ((nsaid)&TZC_REGION_ACCESS_ID_MASK)) \
     << TZC_REGION_ACCESS_RD_EN_SHIFT)
#define TZC_REGION_ACCESS_WR(nsaid) \
    (((1) << ((nsaid)&TZC_REGION_ACCESS_ID_MASK)) \
     << TZC_REGION_ACCESS_WR_EN_SHIFT)
#define TZC_REGION_ACCESS_RDWR(nsaid) \
    (TZC_REGION_ACCESS_RD(nsaid) | TZC_REGION_ACCESS_WR(nsaid))

/* Macro to create bitmask for enabling filters */
#define TZC400_REGION_ATTR_FILTER_BIT(x) (1 << (x))

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \brief Represent a region mapping for a filter unit
 */
struct tzc_regions_info {
    /*! Start-address of a region */
    uint64_t base;

    /*! End-address of a region */
    uint64_t end;

    /*! Secure read/write permissions for the region */
    uint32_t sec_attr;

    /*!
     * Bitmask represent each NSAID's non-secure read and write permissions to
     * this region
     */
    uint32_t nsaid_permissions;
};

/*!
 * \brief Configuration data for a tzc400 device
 *
 * \details The TZC-400 module config data is organized as -
 *      Sub-element - Represents one instance of TZC-400.
 *      Element - Array of sub-elements for all the TZC-400 instances in a chip.
 *      On a multi-chip platform, there is one element per chip.
 */
struct mod_tzc400_dev_config {
    /*! IRQ number of this tzc device */
    unsigned int irq;

    /*! Address of the device's tzc register base */
    const uintptr_t tzc_base;

    /*! Region mapping information for this tzc device */
    const struct tzc_regions_info *regions;

    /*! Filter information for this tzc device */
    const unsigned int filters;

    /*! Identifier of the clock that this device depends on */
    fwk_id_t clock_id;
};

/*!
 * \}
 */

#endif /* MOD_TZC400_H */
