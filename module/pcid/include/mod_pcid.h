/*
 * Arm SCP/MCP Software
 * Copyright (c) 2018-2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MOD_PCID_H
#define MOD_PCID_H

#include <fwk_macros.h>
#include <fwk_log.h>

#include <stdbool.h>
#include <stdint.h>

/*!
 * \addtogroup GroupModules Modules
 * \{
 */

/*!
 * \defgroup GroupModulePCID PCID
 *
 * \brief Module used to check the peripheral and component IDs.
 *
 * \{
 */

/*!
 * \brief PID and CID registers.
 */
struct mod_pcid_registers {
    FWK_R uint32_t PID4; /*!< Peripheral ID 4 */
    FWK_R uint32_t PID5; /*!< Peripheral ID 5 */
    FWK_R uint32_t PID6; /*!< Peripheral ID 6 */
    FWK_R uint32_t PID7; /*!< Peripheral ID 7 */
    FWK_R uint32_t PID0; /*!< Peripheral ID 0 */
    FWK_R uint32_t PID1; /*!< Peripheral ID 1 */
    FWK_R uint32_t PID2; /*!< Peripheral ID 2 */
    FWK_R uint32_t PID3; /*!< Peripheral ID 3 */
    FWK_R uint32_t CID0; /*!< Component ID 0 */
    FWK_R uint32_t CID1; /*!< Component ID 1 */
    FWK_R uint32_t CID2; /*!< Component ID 2 */
    FWK_R uint32_t CID3; /*!< Component ID 3 */
};

/*!
 * flags for each PID register in address order
 */
enum mod_pcid_register_flags {
    MOD_PCID_REGISTER_NONE = 0x000,
    MOD_PCID_REGISTER_PID4 = 0x001,
    MOD_PCID_REGISTER_PID5 = 0x002,
    MOD_PCID_REGISTER_PID6 = 0x004,
    MOD_PCID_REGISTER_PID7 = 0x008,
    MOD_PCID_REGISTER_PID0 = 0x010,
    MOD_PCID_REGISTER_PID1 = 0x020,
    MOD_PCID_REGISTER_PID2 = 0x040,
    MOD_PCID_REGISTER_PID3 = 0x080,
    MOD_PCID_REGISTER_CID0 = 0x100,
    MOD_PCID_REGISTER_CID1 = 0x200,
    MOD_PCID_REGISTER_CID2 = 0x400,
    MOD_PCID_REGISTER_CID3 = 0x800,
    MOD_PCID_REGISTER_ALL =  0xFFF,
};

struct mod_pcid_config {
    enum mod_pcid_register_flags enabled_pcid_registers;
};

/*!
 * \brief Check peripheral and component id registers against expected values.
 *
 * \param registers Pointer to set of PCID registers to check.
 * \param expected Pointer to set of PCID Registers that denote the expected
 *     values.
 *
 * \pre \p registers must not be NULL
 * \pre \p expected must not be NULL
 *
 * \retval true All the registers have the expected values.
 * \retval false One or more registers do not have the expected values.
 */
bool mod_pcid_check_registers(const struct mod_pcid_registers *registers,
                              const struct mod_pcid_registers *expected);

/*!
 * \brief Print the values in peripheral and component id registers and the
 *        expected values.
 *
 *        Like FWK_LOG_* this function is replaced with an empty macro when log
 *        level is too low to log anything.
 *
 * \param registers Pointer to set of PCID registers to check.
 * \param expected Pointer to set of PCID registers that denote the expected
 *     values.
 *
 * \pre \p registers must not be NULL
 * \pre \p expected must not be NULL
 */
#if FWK_LOG_LEVEL <= FWK_LOG_LEVEL_INFO
void _mod_pcid_log_registers(const struct mod_pcid_registers *registers,
                             const struct mod_pcid_registers *expected);

#    define mod_pcid_log_registers(registers, expected) \
        _mod_pcid_log_registers(registers, expected)
#else
#    define mod_pcid_log_registers(registers, expected)
#endif

/*!
 * \}
 */

/*!
 * \}
 */

#endif /* MOD_PCID_H */
