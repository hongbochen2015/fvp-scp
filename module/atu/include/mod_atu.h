/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_ATU_H
#define MOD_ATU_H

#include <fwk_id.h>
#include <fwk_module_idx.h>

#include <stdbool.h>
#include <stdint.h>

/*!
 * \brief The maximum number of active ATU regions.
 *
 * Based on the ATU build configuration, this value can be
 * 2, 4, 8, 16 or 32. But, the maximum value has been used here.
 */
#define ATU_MAX_REGION_COUNT (32u)

/*! Bit field offset for encoding roba attribute */
#define ROBA_ATTR_OFFSET (2u)

/*! Macro to encode the output bus attribute and value */
#define ATU_ENCODE_ATTR_VAL(attribute, value) \
    (value | (attribute << ROBA_ATTR_OFFSET))

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \defgroup GroupATU Address Translation Unit Driver
 * \{
 */

/*!
 * \brief ATU Region Output Bus Attributes
 */
enum mod_atu_roba {
    /*! AxNSE attribute */
    MOD_ATU_ROBA_AXNSE,
    /*! AxCACHE[3] attribute*/
    MOD_ATU_ROBA_AXCACHE3,
    /*! AxCACHE[2] attribute*/
    MOD_ATU_ROBA_AXCACHE2,
    /*! AxCACHE[1] attribute*/
    MOD_ATU_ROBA_AXCACHE1,
    /*! AxCACHE[0] attribute*/
    MOD_ATU_ROBA_AXCACHE0,
    /*! AxPROT[2] attribute */
    MOD_ATU_ROBA_AXPROT2,
    /*! AxPROT[1] attribute */
    MOD_ATU_ROBA_AXPROT1,
    /*! AxPROT[0] attribute */
    MOD_ATU_ROBA_AXPROT0,
    /*! Output bus attribute count */
    MOD_ATU_ROBA_COUNT,
};

/*!
 * \brief ATU Output Bus Attributes Values
 */
enum mod_atu_roba_value {
    /*! The attribute is set to passthrough */
    MOD_ATU_ROBA_PASSTHROUGH,
    /*! Reserved */
    MOD_ATU_ROBA_RESERVED,
    /*! The attribute is set to 0 */
    MOD_ATU_ROBA_SET_0,
    /*! The attribute is set to 1 */
    MOD_ATU_ROBA_SET_1,
    /*! The attribute value count */
    MOD_ATU_ROBA_VALUE_COUNT,
};

/*!
 * \brief Translation region mapping data.
 */
struct atu_mapping {
    /*! Region index corresponding to this mapping */
    uint8_t region_idx;
    /*! Start address(logical) of the mapping */
    uint32_t l_start;
    /*! End address(logical) of the mapping */
    uint32_t l_end;
    /*! Start address(physical) of the mapping */
    uint64_t p_start;
    /*! End address(physical) of the mapping */
    uint64_t p_end;
};

#if defined(BUILD_HAS_ATU_PERMS)
/*!
 * \brief Address Translation Window configuration.
 */
struct atu_tw_config {
    /*! Base address of the translation window */
    uintptr_t base;
    /*! Size of the translation window */
    uint32_t size;
};

/*!
 * \brief Address Translation Window data.
 */
struct atu_window {
    /*! Map index */
    uint8_t map_idx;
    /*! Array of mappings */
    struct atu_mapping mapping[ATU_MAX_REGION_COUNT];
};

/*!
 * \brief ATU region configuration data.
 */
struct mod_atu_region_config {
    /*! Logical address of the region to be mapped */
    uintptr_t log_addr;
    /*! Physical address of the region to be mapped */
    uint64_t phy_addr;
    /*! Size of the region to be mapped */
    uint32_t size;
    /*!
     * Array whose entries consist of enocoded
     * value-attribute as follows:
     * [1:0] value
     * [4:2] attribute
     * [7:5] reserved
     */
    uint8_t *attributes_list;
    /*! Number of attributes in the attributes_list */
    unsigned int attributes_count;
};

/*!
 * \brief ATU region context data
 */
struct atu_region_ctx {
    /* Region identifier */
    fwk_id_t id;

    /* Region configuration data */
    struct mod_atu_region_config *config;
};
#endif

/*!
 * \brief ATU module configuration data.
 */
struct mod_atu_config {
#if defined(BUILD_HAS_ATU_PERMS)
    /*! Base address of the ATU register */
    uintptr_t atu_base;

    /*! Number of Address Translation windows */
    uint32_t num_addr_trans_window;

    /*! Pointer to array of address translation windows */
    const struct atu_tw_config *tw_config;
#else
    /*! Transport channel identifier */
    fwk_id_t transport_id;

    /*! Timer identifier */
    fwk_id_t timer_id;
#endif
};

/*!
 * \brief ATU API
 *
 * \details Interface used by other modules to configure translation regions.
 */
struct mod_atu_api {
    /*!
     * \brief Configure translation region.
     *
     * \param map Map info of the translation region to be configured.
     * \param[out] idx Index of the mapped translation region.
     * \param roba_list Array of encoded attribute-value pairs.
     * \param roba_count Number of entries in the roba_list array.
     *
     * \retval ::FWK_SUCCESS The operation succeeded.
     * \retval ::FWK_E_PARAM An invalid parameter was encountered.
     *      - The `roba_list` parameter was null pointer when `roba_count` was a
     *        non-zero value.
     *      - The `map` parameter was null pointer value.
     *      - The`idx` parameter was null pointer value.
     *      - The size of the logical address range does not match the size of
     *      physical address range.
     *      - An invalid attribute/value was encountered in the `roba_list`
     *      parameter.
     *      - The size of the payload to be sent exceeds the size of the
     *      payload buffer.
     * \retval ::FWK_E_RANGE Valid translation window for the requested
     *      translation region was not found.
     * \retval ::FWK_E_TIMEOUT No response from security subsystem firmware.
     * \retval ::FWK_E_SUPPORT Operation not supported.
     *      - The region exceeds the total number of active translation regions
     *      supported by the ATU.
     *      - The requested translation region partially overlaps an existing
     *      translation region.
     * \retval ::FWK_E_BUSY The previous message was not read by security
     *      subsystem firmware.
     * \retval ::FWK_E_DATA Error in the response message received from the
     *      security subsystem firmware.
     */
    int (*set_region)(
        struct atu_mapping *map,
        uint8_t *idx,
        uint8_t *roba_list,
        unsigned int roba_count);

    /*!
     * \brief Remove translation region.
     *
     * \param region_idx Index of the translation region to be removed.
     *
     * \retval ::FWK_SUCCESS The operation succeeded.
     * \retval ::FWK_E_RANGE The requested translation region was not found.
     * \retval ::FWK_E_TIMEOUT No response from security subsystem firmware.
     * \retval ::FWK_E_SUPPORT Operation not supported.
     *      - The requested region number exceeds the total number of active
     *      translation regions supported by the ATU.
     * \retval ::FWK_E_BUSY The previous message was not read by security
     *      subsystem firmware.
     * \retval ::FWK_E_DATA Error in the response message received from the
     *      security subsystem firmware.
     */
    int (*remove_region)(uint8_t region_idx);
};

/*!
 * \brief ATU module API indices.
 */
enum mod_atu_api_idx {
    /*! Interface to configure translation regions in ATU */
    MOD_ATU_API_IDX_ATU,
#if !defined(BUILD_HAS_ATU_PERMS)
    /*! Interface to transport module */
    MOD_ATU_API_IDX_TRANSPORT_SIGNAL,
#endif
    /*! Total API count */
    MOD_ATU_API_IDX_COUNT,
};

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* MOD_ATU_H */
