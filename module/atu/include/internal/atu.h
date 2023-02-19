/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef ATU_INTERNAL_H
#define ATU_INTERNAL_H

#include <fwk_macros.h>

#include <stdbool.h>
#include <stdint.h>

/*!
 * \brief ATU Register Definitions
 */
// clang-format off
struct atu_reg {
    /*! ATU Build Configuration Register */
    FWK_R uint32_t ATUBC;
    /*! ATU Configuration Register */
    FWK_RW uint32_t ATUC;
    /*! ATU Interrupt Status Register */
    FWK_R uint32_t ATUIS;
    /*! ATU Interrupt Enable Register */
    FWK_RW uint32_t ATUIE;
    /*! ATU Interrupt Clear Register */
    FWK_RW uint32_t ATUIC;
    /*! ATU Mismatched Address Register */
    FWK_R uint32_t ATUMA;
    /*! Reserved */
    uint32_t RESERVED0[2];
    /* ATU Right Shifted Start Logical Address n Register */
    FWK_RW uint32_t ATURSSLA[32];
    /* ATU Right Shifted End Logical Address n Register */
    FWK_RW uint32_t ATURSELA[32];
    /*! ATU Region Add Value Low n Register */
    FWK_RW uint32_t ATURAV_L[32];
    /*! ATU Region Add Value High n Register */
    FWK_RW uint32_t ATURAV_H[32];
    /*! ATU Region Output Bus Attributes n Register */
    FWK_RW uint32_t ATUROBA[32];
    /*! ATU Region General Purpose n Register */
    FWK_RW uint32_t ATURGPV[32];
    /*! Reserved */
    uint32_t RESERVED1[811];
    /*! Peripheral ID 4 */
    FWK_R uint32_t PIDR4;
    /*! Reserved */
    uint32_t RESERVED2[2];
    /*! Peripheral ID 0 */
    FWK_R uint32_t PIDR0;
    /*! Peripheral ID 1 */
    FWK_R uint32_t PIDR1;
    /*! Peripheral ID 2 */
    FWK_R uint32_t PIDR2;
    /*! Peripheral ID 3 */
    FWK_R uint32_t PIDR3;
    /*! Component ID 0 */
    FWK_R uint32_t CIDR0;
    /*! Component ID 1 */
    FWK_R uint32_t CIDR1;
    /*! Component ID 2 */
    FWK_R uint32_t CIDR2;
    /*! Component ID 3 */
    FWK_R uint32_t CIDR3;
};
// clang-format on

/*!
 * \brief ATU module context.
 */
struct mod_atu_ctx {
#if defined(BUILD_HAS_ATU_PERMS)
    /*! ATU register */
    struct atu_reg *atu;

    /*! Number of translation regions supported by the ATU */
    uint8_t ntr;

    /*! Page size granularity */
    uint8_t page_size;

    /*! SOC's Physcial address width */
    uint8_t phy_addr_width;

    /*! Table of region contexts */
    struct atu_region_ctx *region_ctx_table;

    /*! Total number of active mappings in the context */
    uint8_t total_map_count;

    /*! Translation window table */
    struct atu_window *tr_window;

    /*! Element count */
    unsigned int element_count;
#else
    /*! Flag to indicate if a new message has been received */
    bool msg_received;

    /*! Transport API to send/respond to a message */
    const struct mod_transport_firmware_api *transport_api;

    /*! Timer API */
    const struct mod_timer_api *timer_api;
#endif
    /*! ATU module configuration data */
    const struct mod_atu_config *config;
};

#endif /* ATU_INTERNAL_H*/
