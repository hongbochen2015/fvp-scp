/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for direct ATU configuration.
 */

#ifndef ATU_UTILS_INTERNAL_H
#define ATU_UTILS_INTERNAL_H

#include <mod_atu.h>

#include <stdint.h>

/*
 * Mask for reading the output bus attributes to be configured for the ATU
 * region.
 */
#define ATU_REGION_ROBA_MASK (0xFFFFu)

/*!
 * \brief Get available ATU region index.
 *
 * \param device_ctx Pointer to the ATU device context.
 * \param[out] region_idx Index of the available ATU region.
 *
 * \retval ::FWK_SUCCESS Operation succeeded.
 * \retval ::FWK_E_SUPPORT No available ATU regions.
 */
int get_available_region_index(void *device_ctx, uint8_t *region_idx);

/*!
 * \brief Enable a translation region.
 *
 * \param region_idx Index of the translation region to be enabled.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS The translation region has been enabled.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_enable_region(uint8_t region_idx, void *device_ctx);

/*!
 * \brief Disable a translation region.
 *
 * \param region_idx Index of the translation region to be disabled.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS The translation region has been disabled.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_disable_region(uint8_t region_idx, void *device_ctx);

#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
/*!
 * \brief Print the ATU region info.
 *
 * \param region_idx Index of the ATU region.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS Operation succeeded.
 * \retval ::FWK_E_DATA The region was skipped as the ATU region has been mapped
 *         by the security subsystem firmware and the ATU driver does not have
 *         the region info.
 */
int atu_print_region(uint8_t region_idx, void *device_ctx);

/*!
 * \brief Print all the active ATU regions.
 *
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval Nothing.
 */
void atu_print_active_regions(void *device_ctx);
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
 * \retval ::FWK_E_SUPPORT The region overlaps the existing translation region.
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
 * \param active_map Mapping of the existing active translation region.
 *
 * \retval ::FWK_SUCCESS The region does not overlap the existing translation
 *         region.
 * \retval ::FWK_E_SUPPORT The region overlaps the existing translation region.
 */
int atu_check_log_addr_overlap(
    const struct atu_region_map *region,
    const struct atu_region_map *active_region);

/*!
 * \brief Validate the translation region.
 *
 * \param map Mapping of the region to be checked.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS The region can be mapped.
 * \retval ::FWK_E_PARAM The region does not align with the ATU page size.
 *         configure this region.
 * \retval ::FWK_E_SUPPORT The region overlaps with an existing translation
 *          region.
 */
int atu_validate_region(const struct atu_region_map *region, void *device_ctx);

/*!
 * \brief Map a new translation region.
 *
 * \param region Mapping of the translation region to be added.
 * \param region_idx Index of the translation region to be mapped.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS The requested translation region has been mapped.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_map_region(
    const struct atu_region_map *region,
    uint8_t region_idx,
    void *device_ctx);

/*!
 * \brief Unmap a translation region.
 *
 * \param region_idx Index of the translation region to be removed.
 * \param device_ctx Pointer to the ATU device context.
 *
 * \retval ::FWK_SUCCESS The translation region has been unmapped.
 * \retval ::FWK_E_SUPPORT The translation region exceeds the number of active
 *         translation regions supported by the ATU.
 */
int atu_unmap_region(uint8_t region_idx, void *device_ctx);

#endif /* ATU_UTILS_INTERNAL_H */
