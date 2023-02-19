/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for the ATU driver module
 */

#ifndef ATU_UTILS_INTERNAL_H
#define ATU_UTILS_INTERNAL_H

#include <mod_atu.h>

#include <fwk_id.h>

#include <stdint.h>

/*! Bit field offset for roba value */
#define ATU_ROBA_VALUE_OFFSET (0u)
/*! Bit field mask for roba value */
#define ATU_ROBA_VALUE_MASK (3u)

/*! Bit field offset for roba attribute */
#define ATU_ROBA_ATTR_OFFSET (2u)
/*! Bit field mask for roba attribute */
#define ATU_ROBA_ATTR_MASK (7u)

/*! Macro to decode the attribute from region config data */
#define ATU_DECODE_ROBA_ATTR(x) \
    ((x >> ATU_ROBA_ATTR_OFFSET) & ATU_ROBA_ATTR_MASK)

/*! Macro to decode the value from region config data */
#define ATU_DECODE_ROBA_VALUE(x) \
    ((x >> ATU_ROBA_VALUE_OFFSET) & ATU_ROBA_VALUE_MASK)

/*! ATU BC Register NTR bit field offset */
#define ATU_BC_NTR_OFFSET (0u)
/*! ATU BC Register NTR bit field mask */
#define ATU_BC_NTR_MASK (0x7u << ATU_BC_NTR_OFFSET)

/*! ATU BC Register PS bit field offset */
#define ATU_BC_PS_OFFSET (4u)
/*! ATU BC Register PS bit field mask */
#define ATU_BC_PS_MASK (0xFu << ATU_BC_PS_OFFSET)

/*! ATU BC Register PAW bit field offset */
#define ATU_BC_PAW_OFFSET (8u)
/*! ATU BC Register PAW bit field mask */
#define ATU_BC_PAW_MASK (0xFu << ATU_BC_PAW_OFFSET)

/*! ATU ROBA bit field mask */
#define ATU_ROBA_MASK (3u)

/*! ATU ROBA Register AxNSE bit field offset */
#define ATU_ATUROBA_AXNSE_OFFSET (14u)
/*! ATU ROBA Register AxNSE bit field mask */
#define ATU_ATUROBA_AXNSE_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXNSE_OFFSET)

/*! ATU ROBA Register AxCACHE3 bit field offset */
#define ATU_ATUROBA_AXCACHE3_OFFSET (12u)
/*! ATU ROBA Register AxCACHE3 bit field mask */
#define ATU_ATUROBA_AXCACHE3_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXCACHE3_OFFSET)

/*! ATU ROBA Register AxCACHE2 bit field offset */
#define ATU_ATUROBA_AXCACHE2_OFFSET (10u)
/*! ATU ROBA Register AxCACHE2 bit field mask */
#define ATU_ATUROBA_AXCACHE2_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXCACHE2_OFFSET)

/*! ATU ROBA Register AxCACHE1 bit field offset */
#define ATU_ATUROBA_AXCACHE1_OFFSET (8u)
/*! ATU ROBA Register AxCACHE1 bit field mask */
#define ATU_ATUROBA_AXCACHE1_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXCACHE1_OFFSET)

/*! ATU ROBA Register AxCACHE0 bit field offset */
#define ATU_ATUROBA_AXCACHE0_OFFSET (6u)
/*! ATU ROBA Register AxCACHE0 bit field mask */
#define ATU_ATUROBA_AXCACHE0_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXCACHE0_OFFSET)

/*! ATU ROBA Register AxPROT2 bit field offset */
#define ATU_ATUROBA_AXPROT2_OFFSET (4u)
/*! ATU ROBA Register AxPROT2 bit field mask */
#define ATU_ATUROBA_AXPROT2_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXPROT2_OFFSET)

/*! ATU ROBA Register AxPROT1 bit field offset */
#define ATU_ATUROBA_AXPROT1_OFFSET (2u)
/*! ATU ROBA Register AxPROT1 bit field mask */
#define ATU_ATUROBA_AXPROT1_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXPROT1_OFFSET)

/*! ATU ROBA Register AxPROT0 bit field offset */
#define ATU_ATUROBA_AXPROT0_OFFSET (0u)
/*! ATU ROBA Register AxPROT0 bit field mask */
#define ATU_ATUROBA_AXPROT0_MASK (ATU_ROBA_MASK << ATU_ATUROBA_AXPROT0_OFFSET)

/*!
 * \brief Find the translation window in which the requested translation
 *        region can be mapped.
 *
 * \param map Translation region map info.
 * \param[out] tw_idx Index of the available translation window.
 *
 * \retval ::FWK_SUCCESS The operation succeeded.
 * \retval ::FWK_E_RANGE Valid translation window was not found.
 */
int atu_find_tw_for_mapping(struct atu_mapping *map, int8_t *tw_idx);

/*!
 * \brief Find the index of the translation window in which the requested
 *        region has been mapped.
 *
 * \param region_idx Index of the translation region.
 * \param[out] tw_idx Index of the translation window in which the requested
 *             region has been mapped.
 *
 * \retval ::FWK_SUCCESS The operation succeeded.
 * \retval ::FWK_E_RANGE Valid translation window was not found.
 */
int atu_find_tw_of_region(uint8_t region_idx, int8_t *tw_idx);

/*!
 * \brief Enable a translation region.
 *
 * \param region_idx Index of the translation region to be enabled.
 * \param window_idx Index of the translation window in which the region
 *        is mapped.
 *
 * \retval ::FWK_SUCCESS The translation region has been enabled.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_enable_region(uint8_t region_idx, uint8_t window_idx);

/*!
 * \brief Disable a translation region.
 *
 * \param region_idx Index of the translation region to be disabled.
 * \param window_idx Index of the translation window in which the region
 *        is mapped.
 *
 * \retval ::FWK_SUCCESS The translation region has been disabled.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_disable_region(uint8_t region_idx, uint8_t window_idx);

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
/*!
 * \brief Print all the active translation regions mapped in the given
 *        translation window.
 *
 * \param t_w Pointer to the translation window structure.
 *
 * \retval Nothing.
 */
void atu_print_mappings(struct atu_window *t_w);

/*!
 * \brief Print all the active translation regions.
 *
 * \retval Nothing.
 */
void atu_debug_info(void);
#endif

/*!
 * \brief Check if the given addresses overlap an existing mapping.
 *
 * \param start_addr Start address of the region to be checked.
 * \param end_addr End address of the region to be checked.
 * \param map_start Start address of the existing region.
 * \param map_end End address of the existing region.
 *
 * \retval ::FWK_SUCCESS The region does not overlap the existing translation
 *         region.
 * \retval ::FWK_PENDING The region overlaps the existing translation region.
 * \retval ::FWK_E_SUPPORT The region partially overlaps the existing
 *          translation region.
 */
int atu_check_addr_overlap(
    uint64_t start_addr,
    uint64_t end_addr,
    uint64_t map_start,
    uint64_t map_end);

/*!
 * \brief Check if the logical addresses of a region overlaps an existing
 *        mapping.
 *
 * \param map Mapping of the region to be checked.
 * \param active_map Mapping of the existing translation region.
 *
 * \retval ::FWK_SUCCESS The region does not overlap the existing translation
 *         region.
 * \retval ::FWK_PENDING The region overlaps the existing translation region.
 * \retval ::FWK_E_SUPPORT The region partially overlaps the existing
 *          translation region.
 */
int atu_check_log_addr_overlap(
    struct atu_mapping *map,
    struct atu_mapping *active_map);

/*!
 * \brief Check if the physical addresses of a region overlaps an existing
 *        mapping.
 *
 * \param map Mapping of the region to be checked.
 * \param active_map Mapping of the existing translation region.
 *
 * \retval ::FWK_SUCCESS The region does not overlap the existing translation
 *         region.
 * \retval ::FWK_PENDING The region overlaps the existing translation region.
 * \retval ::FWK_E_SUPPORT The region partially overlaps the existing
 *          translation region.
 */
int atu_check_phy_addr_overlap(
    struct atu_mapping *map,
    struct atu_mapping *active_map);

/*!
 * \brief Check if a translation region can be mapped in a translation
 *        window.
 *
 * \param map Mapping of the region to be checked.
 * \param tw_idx Index of the translation window.
 * \param[out] remap_idx index of the active translation region that must be
 *      remapped.
 *
 * \retval ::FWK_SUCCESS The region can be mapped within the translation
 *         region.
 * \retval ::FWK_PENDING An existing translation region must be remapped to
 *         accomodate this region.
 * \retval ::FWK_E_PARAM The pointer to remap_idx is NULL.
 * \retval ::FWK_E_SUPPORT The region cannot be mapped as it exceeds the number
 *         of active translation regions supported by the ATU.
 */
int atu_validate_mapping(
    struct atu_mapping *map,
    uint8_t tw_idx,
    uint8_t *remap_idx);

/*!
 * \brief Map a new translation region in the given translation window.
 *
 * \param map Mapping of the region to be added.
 * \param region_idx Index of the translation region to be mapped.
 * \param window_idx Index of the translation window.
 *
 * \retval ::FWK_SUCCESS The requested translation region has been mapped.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_map_region(
    struct atu_mapping *map,
    uint8_t region_idx,
    uint8_t window_idx);

/*!
 * \brief Remap a translation region in the given translation window.
 *
 * \param map Mapping of the region to be added.
 * \param region_idx Index of the translation region to be remapped.
 * \param window_idx Index of the translation window.
 *
 * \retval ::FWK_SUCCESS The requested translation region has been remapped.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_remap_region(
    struct atu_mapping *map,
    uint8_t region_idx,
    uint8_t window_idx);

/*!
 * \brief Get the mask and offset for the requested output bus attribute.
 *
 * \param roba Output bus attribute.
 * \param[out] mask Mask for the requested output bus attribute.
 * \param[out] offset Bit field offset for the requested output bus attribute.
 *
 * \retval ::FWK_SUCCESS The requested operation succeeded.
 * \retval ::FWK_E_PARAM Both the mask and offset pointers are NULL or undefined
 *         output bus attribute.
 */
int atu_get_roba_mask_offset(
    enum mod_atu_roba roba,
    uint32_t *mask,
    uint8_t *offset);

/*!
 * \brief Clear the output bus attribute for a translation region.
 *
 * \param roba Output bus attribute.
 * \param region_idx Index of the translation region.
 *
 * \retval ::FWK_SUCCESS The requested operation succeeded.
 * \retval ::FWK_E_PARAM The `roba` parameter is invalid.
 * \retval ::FWK_E_RANGE The `region_idx` parameter is invalid.
 */
int atu_clear_roba(enum mod_atu_roba roba, uint8_t region_idx);

/*!
 * \brief Set the output bus attribute for a translation region.
 *
 * \param roba Output bus attribute.
 * \param value Value to be set for the output bus attribute.
 * \param region_idx Index of the translation region.
 *
 * \retval ::FWK_SUCCESS The requested operation succeeded.
 * \retval ::FWK_E_PARAM The `roba` parameter or `value` parameter is invalid.
 * \retval ::FWK_E_RANGE The `region_idx` parameter is invalid.
 */
int atu_set_roba(
    enum mod_atu_roba roba,
    enum mod_atu_roba_value value,
    uint8_t region_idx);

#endif /* ATU_UTILS_INTERNAL_H */
