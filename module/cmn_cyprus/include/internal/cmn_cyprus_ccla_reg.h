/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for accessing CCLA register.
 */

#ifndef CMN_CYPRUS_CCLA_REG_INTERNAL_H
#define CMN_CYPRUS_CCLA_REG_INTERNAL_H

#include <internal/cmn_cyprus_reg.h>

#include <stdbool.h>

/*
 * Enable ULL-to-ULL mode.
 *
 * \param ccla_reg Pointer to the CCLA node.
 *      \pre The CCLA node pointer must be valid.
 *
 * \return None.
 */
void ccla_set_ull_to_ull_en(struct cmn_cyprus_ccla_reg *ccla_reg);

/*
 * Send VD init.
 *
 * \param ccla_reg Pointer to the CCLA node.
 *      \pre The CCLA node pointer must be valid.
 *
 * \return None.
 */
void ccla_set_send_vd_init(struct cmn_cyprus_ccla_reg *ccla_reg);

/*
 * Get Tx ULL state.
 *
 * \param ccla_reg Pointer to the CCLA node.
 *      \pre The CCLA node pointer must be valid.
 *
 * \retval 0 Tx ULL is in Stop state.
 * \retval 1 Tx ULL is in Run state.
 */
bool ccla_get_tx_ull_state(struct cmn_cyprus_ccla_reg *ccla_reg);

/*
 * Get Rx ULL state.
 *
 * \param ccla_reg Pointer to the CCLA node.
 *      \pre The CCLA node pointer must be valid.
 *
 * \retval 0 Rx ULL is in Stop state.
 * \retval 1 Rx ULL is in Run state.
 */
bool ccla_get_rx_ull_state(struct cmn_cyprus_ccla_reg *ccla_reg);

#endif /* CMN_CYPRUS_CCLA_REG_INTERNAL_H */
