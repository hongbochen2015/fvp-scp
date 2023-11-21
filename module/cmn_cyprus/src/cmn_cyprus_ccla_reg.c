/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Utility functions for accessing CCLA register.
 */

#include <internal/cmn_cyprus_ccla_reg.h>
#include <internal/cmn_cyprus_reg.h>

#include <stdbool.h>
#include <stdint.h>

/* ULL to ULL Mode */
#define CCLA_ULL_CTL_ULL_TO_ULL_MODE_EN_SHIFT_VAL 1
#define CCLA_ULL_CTL_SEND_VD_INIT_SHIFT_VAL       0
#define CCLA_ULL_STATUS_SEND_RX_ULL_STATE_MASK    UINT64_C(0x2)
#define CCLA_ULL_STATUS_SEND_TX_ULL_STATE_MASK    UINT64_C(0x1)

void ccla_set_ull_to_ull_en(struct cmn_cyprus_ccla_reg *ccla_reg)
{
    ccla_reg->CCLA_ULL_CTL |= (1 << CCLA_ULL_CTL_ULL_TO_ULL_MODE_EN_SHIFT_VAL);
}

void ccla_set_send_vd_init(struct cmn_cyprus_ccla_reg *ccla_reg)
{
    ccla_reg->CCLA_ULL_CTL |= (1 << CCLA_ULL_CTL_SEND_VD_INIT_SHIFT_VAL);
}

bool ccla_get_tx_ull_state(struct cmn_cyprus_ccla_reg *ccla_reg)
{
    return (ccla_reg->CCLA_ULL_STATUS & CCLA_ULL_STATUS_SEND_TX_ULL_STATE_MASK);
}

bool ccla_get_rx_ull_state(struct cmn_cyprus_ccla_reg *ccla_reg)
{
    return (ccla_reg->CCLA_ULL_STATUS & CCLA_ULL_STATUS_SEND_RX_ULL_STATE_MASK);
}
