/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Description:
 *     Definitions and utility functions for the programming CML.
 */

#include <internal/cmn_cyprus_ccg_ha_reg.h>
#include <internal/cmn_cyprus_ccg_ra_reg.h>
#include <internal/cmn_cyprus_ccla_reg.h>
#include <internal/cmn_cyprus_cml_setup.h>
#include <internal/cmn_cyprus_ctx.h>
#include <internal/cmn_cyprus_hns_reg.h>
#include <internal/cmn_cyprus_node_info_reg.h>
#include <internal/cmn_cyprus_reg.h>

#include <mod_cmn_cyprus.h>
#include <mod_timer.h>

#include <fwk_assert.h>
#include <fwk_log.h>
#include <fwk_math.h>
#include <fwk_status.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Maximum Agent ID in AgentID-to-LinkID mapping in CCG nodes */
#define MAX_AGENT_ID 63

/* CML Protocol Link 0 */
#define CML_LINK_0 0

// TO-DO: use timer id from config data
static const fwk_id_t timer_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_TIMER, 0);

/* Shared driver context pointer */
static const struct cmn_cyprus_ctx *shared_ctx;

/* CML info structure */
struct cml_link_info {
    /* Link id */
    uint8_t link;

    /* Pointer to the CCG RA node */
    struct cmn_cyprus_ccg_ra_reg *ccg_ra;

    /* Pointer to the CCG HA node */
    struct cmn_cyprus_ccg_ha_reg *ccg_ha;
};

static void program_ra_sam(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    uint8_t ccg_idx,
    uint8_t cpag_ccg_count,
    const struct mod_cmn_cyprus_remote_region *remote_mmap_table)
{
    uint8_t region_idx;
    const struct mod_cmn_cyprus_remote_region *region;

    for (region_idx = 0; region_idx < CMN_CYPRUS_MAX_RA_SAM_ADDR_REGION;
         region_idx++) {
        region = &remote_mmap_table[region_idx];

        /* If the size is zero, skip that entry */
        if (region->region_mmap.size == 0) {
            continue;
        }

        FWK_LOG_INFO(
            MOD_NAME "  [0x%llx - 0x%llx] --> HAID:%u",
            region->region_mmap.base,
            (region->region_mmap.base + region->region_mmap.size - 1),
            region->target_haid[ccg_idx]);

        ccg_ra_configure_region(
            ccg_ra,
            region_idx,
            region->region_mmap.base,
            region->region_mmap.size);

        ccg_ra_configure_target_haid(
            ccg_ra, region_idx, region->target_haid[ccg_idx]);

        ccg_ra_set_region_valid(ccg_ra, region_idx);
    }
}

static void program_agentid_to_linkid(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    uint8_t agent_id;

    FWK_LOG_INFO(MOD_NAME "Program AgentID-to-LinkID LUT");

    for (agent_id = 0; agent_id <= MAX_AGENT_ID; agent_id++) {
        /*
         * Set the AgentID-to-LinkID mapping as valid.
         *
         * Note: CCG nodes only support LinkID 0 which is the reset value in the
         * CCG node AgentID-to-LinkID LUT registers. Hence, just set the LinkID
         * mapping as valid, skipping the configuration.
         */
        ccg_ra_set_linkid_valid(ccg_ra, agent_id);
        ccg_ha_set_linkid_valid(ccg_ha, agent_id);
    }
}

static void init_lcn_raid(void)
{
    uint8_t start_idx;
    uint8_t offset_pos;
    uint8_t chip_id;
    unsigned int chip_count;
    uint16_t raid_value;
    unsigned int offset_id;

    chip_count = shared_ctx->config_table->chip_count;

    /* Calculate the number of bits required to represent chip id */
    offset_pos = fwk_math_log2(chip_count);
    start_idx = (chip_count * shared_ctx->max_rn_count);
    offset_id = start_idx;

    for (chip_id = 0; chip_id < chip_count; chip_id++) {
        /* Use chip ID and offset ID for generating unique base IDs */
        raid_value = (chip_id | (offset_id << offset_pos));

        /* Generate unique Request Agent ID */
        shared_ctx->raid_table[start_idx + chip_id] = raid_value;
        offset_id++;
    }
}

static void init_raid_table(void)
{
    uint8_t idx;
    uint8_t start_idx;
    uint8_t offset_pos;
    uint8_t chip_id;
    uint16_t raid_value;
    unsigned int offset_id;

    /* Calculate the number of bits required to represent chip id */
    offset_pos = fwk_math_log2(shared_ctx->config_table->chip_count);

    for (chip_id = 0; chip_id < shared_ctx->config_table->chip_count;
         chip_id++) {
        start_idx = (chip_id * shared_ctx->max_rn_count);
        offset_id = start_idx;

        for (idx = 0; idx < shared_ctx->max_rn_count; idx++) {
            /* Use chip ID and offset ID for generating unique base IDs */
            raid_value = (chip_id | (offset_id << offset_pos));

            /* Generate unique Request Agent ID */
            shared_ctx->raid_table[idx + start_idx] = raid_value;

            /* Increment the offset value sequentially */
            offset_id++;
        }
    }

    if (shared_ctx->config->enable_lcn) {
        init_lcn_raid();
    }
}

static void program_ccg_ra_ldid_to_raid_lut(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra)
{
    uint8_t rnf_ldid;
    uint8_t rni_ldid;
    uint8_t rnd_ldid;
    uint8_t chip_count;
    uint8_t chip_id;
    uint8_t raid_idx;

    /* Assign expanded RAID to RN-F LDIDs */
    for (rnf_ldid = 0; rnf_ldid < shared_ctx->rnf_count; rnf_ldid++) {
        ccg_ra_configure_rnf_ldid_to_exp_raid(
            ccg_ra, rnf_ldid, shared_ctx->raid_table[rnf_ldid]);
    }

    /* Assign expanded RAID to RN-I LDIDs */
    for (rni_ldid = 0; rni_ldid < shared_ctx->rni_count; rni_ldid++) {
        ccg_ra_configure_rni_ldid_to_exp_raid(
            ccg_ra, rni_ldid, shared_ctx->raid_table[rni_ldid]);
    }

    /* Assign expanded RAID to RN-D LDIDs */
    for (rnd_ldid = 0; rnd_ldid < shared_ctx->rnd_count; rnd_ldid++) {
        ccg_ra_configure_rnd_ldid_to_exp_raid(
            ccg_ra, rnd_ldid, shared_ctx->raid_table[rnd_ldid]);
    }

    /* Assign expanded RAID to LCN */
    if (shared_ctx->config->enable_lcn) {
        chip_count = shared_ctx->config_table->chip_count;
        chip_id = shared_ctx->chip_id;
        raid_idx = (chip_count * shared_ctx->max_rn_count) + chip_id;

        ccg_ra_configure_hns_ldid_to_exp_raid(
            ccg_ra, shared_ctx->raid_table[raid_idx]);
    }
}

static void program_ccg_ha_raid_to_ldid_lut(
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    uint8_t chip_id;
    uint8_t offset_idx;
    uint8_t ra_idx;
    uint8_t lcn_raid_idx;
    uint16_t remote_ldid;
    unsigned int chip_count;

    offset_idx = (shared_ctx->chip_id * shared_ctx->max_rn_count);
    remote_ldid = shared_ctx->max_rn_count;
    chip_count = shared_ctx->config_table->chip_count;

    /* Assign LDID to remote RAIDs */
    for (chip_id = 0; chip_id < chip_count; chip_id++) {
        /* Skip local chip */
        if (chip_id == shared_ctx->chip_id) {
            continue;
        }

        offset_idx = (chip_id * shared_ctx->max_rn_count);

        for (ra_idx = 0; ra_idx < shared_ctx->max_rn_count; ra_idx++) {
            ccg_ha_configure_raid_to_ldid(
                ccg_ha,
                shared_ctx->raid_table[ra_idx + offset_idx],
                remote_ldid);

            ccg_ha_set_raid_as_rnf(
                ccg_ha, shared_ctx->raid_table[ra_idx + offset_idx]);

            remote_ldid++;
        }

        if (shared_ctx->config->enable_lcn) {
            lcn_raid_idx = (shared_ctx->max_rn_count * chip_count) + chip_id;
            ccg_ha_configure_raid_to_ldid(
                ccg_ha, shared_ctx->raid_table[lcn_raid_idx], remote_ldid);

            ccg_ha_set_raid_as_rnf(
                ccg_ha, shared_ctx->raid_table[lcn_raid_idx]);
        }
    }
}

static void program_hns_ldid_to_rn_nodeid(
    unsigned int ccg_ha_nodeid,
    uint8_t remote_chip_id,
    bool enable_cpa,
    uint8_t ccg_idx,
    const struct mod_cmn_cyprus_cpag_config *cpag_config)
{
    unsigned int ldid;
    uint8_t rn_idx;
    uint8_t hns_idx;
    struct cmn_cyprus_hns_info *hns_info_table;
    struct cmn_cyprus_hns_reg *hns;

    rn_idx = 0;

    /* LDID start value for remote RN-Fs */
    if (remote_chip_id == 0) {
        ldid = shared_ctx->rnf_count;
    } else {
        ldid = (remote_chip_id * shared_ctx->rnf_count);
    }

    hns_info_table = shared_ctx->hns_info_table;

    /*
     * Assign LDIDs to remote caching agents.
     *
     * Note: The remote chips are assumed to have the same number of caching
     * agents as the local chip.
     */
    while (rn_idx < shared_ctx->rnf_count) {
        for (hns_idx = 0; hns_idx < shared_ctx->hns_count; hns_idx++) {
            hns = hns_info_table[hns_idx].hns;

            /* Skip isolated HN-S nodes */
            if (hns == 0) {
                continue;
            }

            /* Configure HA NodeID at the LDID index of each remote caching
             * agent */
            hns_configure_rn_node_id(hns, ldid, ccg_ha_nodeid);

            /* Set the request node as remote */
            hns_set_rn_node_remote(hns, ldid);

            if (enable_cpa) {
                /* Enable CPA mode */
                hns_enable_rn_cpa(hns, ldid);
                /* Configure CPAG ID */
                hns_configure_rn_cpag_id(hns, ldid, cpag_config->cpag_id);

                hns_configure_rn_cpag_node_id(
                    hns,
                    cpag_config->cpag_id,
                    cpag_config->ccg_count,
                    ccg_idx,
                    ccg_ha_nodeid);
            }
        }
        rn_idx++;
        ldid++;
    }
}

/*
 * Helper function to check the status of the Upper link layer direct connect
 * (ull to ull) mode
 */
static bool is_ccla_ull_in_run_state(void *ccla_reg_ptr)
{
    bool rx_ull_state;
    bool tx_ull_state;
    struct cmn_cyprus_ccla_reg *ccla_reg;

    ccla_reg = (struct cmn_cyprus_ccla_reg *)ccla_reg_ptr;

    /* Read Rx ULL state */
    rx_ull_state = ccla_get_tx_ull_state(ccla_reg);

    /* Read Tx ULL state */
    tx_ull_state = ccla_get_rx_ull_state(ccla_reg);

    /* Check if both Rx ULL state and Tx ULL state bits are set to run state */
    return (rx_ull_state && tx_ull_state);
}

static int enable_ccla_direct_connect_mode(struct cmn_cyprus_ccla_reg *ccla)
{
    ccla_set_ull_to_ull_en(ccla);
    ccla_set_send_vd_init(ccla);

    /* Poll for ULL status */
    return shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccla_ull_in_run_state,
        (void *)ccla);
}

/*
 * Helper function to check the status of the Upper link layer direct connect
 * (ull to ull) mode
 */
static bool is_ccg_link_enabled(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_ctl(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_CTL_LINK_EN, &value);
    if (value == 0) {
        return false;
    }

    ccg_ha_get_cml_link_ctl(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_CTL_LINK_EN, &value);
    if (value == 0) {
        return false;
    }

    return true;
}

static void enable_ccg_link(struct cml_link_info *link_info)
{
    ccg_ra_enable_link(link_info->ccg_ra, link_info->link);
    ccg_ha_enable_link(link_info->ccg_ha, link_info->link);
}

/*
 * Helper function to check if the link up bits in the CCG RA and CCG HA
 * registers are clear.
 */
static bool is_ccg_link_up_bits_clear(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_ctl(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_CTL_LINK_UP, &value);
    if (value != 0) {
        return false;
    }

    ccg_ha_get_cml_link_ctl(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_CTL_LINK_UP, &value);
    if (value != 0) {
        return false;
    }

    return true;
}

/*
 * Helper function to check if the link down bits in the CCG RA and CCG HA
 * registers are set.
 */
static bool is_ccg_link_down_bits_set(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_status(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_STATUS_DOWN, &value);
    if (value == 0) {
        return false;
    }

    ccg_ha_get_cml_link_status(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_STATUS_DOWN, &value);
    if (value == 0) {
        return false;
    }

    return true;
}

/*
 * Helper function to check if the link ack bits in the CCG RA and CCG HA
 * registers are clear.
 */
static bool is_ccg_link_ack_bits_clear(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_status(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_STATUS_ACK, &value);
    if (value != 0) {
        return false;
    }

    ccg_ha_get_cml_link_status(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_STATUS_ACK, &value);
    if (value != 0) {
        return false;
    }

    return true;
}

static int verify_ccg_link_is_down(struct cml_link_info *link_info)
{
    int status;

    /* Wait till link up bits are cleared in control register */
    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_up_bits_clear,
        (void *)link_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Wait till link down bits are set in status register */
    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_down_bits_set,
        (void *)link_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    /* Wait till link ACK bits are cleared in status register */
    return shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_ack_bits_clear,
        (void *)link_info);
}

/*
 * Helper function to check if the link ack bits in the CCG RA and CCG HA
 * registers are set.
 */
static bool is_ccg_link_ack_bits_set(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_status(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_STATUS_ACK, &value);
    if (value == 0) {
        return false;
    }

    ccg_ha_get_cml_link_status(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_STATUS_ACK, &value);
    if (value == 0) {
        return false;
    }

    return true;
}

/*
 * Helper function to check if the link down bits in the CCG RA and CCG HA
 * registers are clear.
 */
static bool is_ccg_link_down_bits_clear(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_status(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_STATUS_DOWN, &value);
    if (value != 0) {
        return false;
    }

    ccg_ha_get_cml_link_status(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_STATUS_DOWN, &value);
    if (value != 0) {
        return false;
    }

    return true;
}

static void request_ccg_link_up(struct cml_link_info *link_info)
{
    /* Set link req bits to generate request to link up */
    ccg_ra_set_cml_link_ctl(
        link_info->ccg_ra, link_info->link, CCG_RA_LINK_CTL_LINK_REQ);

    ccg_ha_set_cml_link_ctl(
        link_info->ccg_ha, link_info->link, CCG_HA_LINK_CTL_LINK_REQ);
}

static int verify_ccg_link_is_up(struct cml_link_info *link_info)
{
    int status;

    /*
     * Poll the RA and HA protocol link status registers to ensure that the
     * link up request is accepted.
     */
    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_ack_bits_set,
        (void *)link_info);
    if (status != FWK_SUCCESS) {
        return status;
    }

    return shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_down_bits_clear,
        (void *)link_info);
}

static int setup_cml_link(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    int status;
    struct cml_link_info link_info;

    link_info.ccg_ra = ccg_ra;
    link_info.ccg_ha = ccg_ha;
    /* Only link 0 is supported */
    link_info.link = 0;

    enable_ccg_link(&link_info);

    /* Ensure link is enabled */
    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_enabled,
        (void *)&link_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! Failed to enable CCG link");
        return status;
    }

    /* Verify that the link is down and can accept new link up request */
    status = verify_ccg_link_is_down(&link_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! CCG link down failed");
        return status;
    }

    request_ccg_link_up(&link_info);

    status = verify_ccg_link_is_up(&link_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! CCG link up failed");
    }

    return status;
}

static void cml_exchange_protocol_credit(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    /* Exchange protocol credits using link up bit */
    ccg_ra_set_cml_link_ctl(ccg_ra, CML_LINK_0, CCG_RA_LINK_CTL_LINK_UP);
    ccg_ha_set_cml_link_ctl(ccg_ha, CML_LINK_0, CCG_HA_LINK_CTL_LINK_UP);
}

/*
 * Helper function to check if the Snoop Coherency Domain Ack bits are set
 * in the CCG HA node link status register.
 */
static bool is_ccg_link_snp_domain_ack_bits_set(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ha_get_cml_link_status(
        link_info->ccg_ha,
        link_info->link,
        CCG_HA_LINK_STATUS_DVMDOMAIN_ACK,
        &value);
    if (value == 0) {
        return false;
    }

    return true;
}

/*
 * Helper function to check if the DVM Domain Ack bits are set in the
 * CCG RA node link status register.
 */
static bool is_ccg_link_dvm_domain_ack_bits_set(void *cml_link_info_ptr)
{
    uint8_t value;
    struct cml_link_info *link_info;

    link_info = (struct cml_link_info *)cml_link_info_ptr;

    ccg_ra_get_cml_link_status(
        link_info->ccg_ra,
        link_info->link,
        CCG_RA_LINK_STATUS_DVMDOMAIN_ACK,
        &value);
    if (value == 0) {
        return false;
    }

    return true;
}

static int cml_enter_coherency_domain(
    struct cmn_cyprus_ccg_ra_reg *ccg_ra,
    struct cmn_cyprus_ccg_ha_reg *ccg_ha)
{
    int status;
    struct cml_link_info link_info;

    /* Enable Snoop Coherency Domain entry */
    ccg_ha_set_cml_link_ctl(ccg_ha, CML_LINK_0, CCG_HA_LINK_CTL_DVMDOMAIN_REQ);

    link_info.ccg_ra = ccg_ra;
    link_info.ccg_ha = ccg_ha;
    link_info.link = CML_LINK_0;

    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_snp_domain_ack_bits_set,
        (void *)&link_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME
                    "Error! CCG link failed to enter Snoop coherency domain");
        return status;
    }

    /* Enable DVM Domain entry */
    ccg_ra_set_cml_link_ctl(ccg_ra, CML_LINK_0, CCG_RA_LINK_CTL_DVMDOMAIN_REQ);

    status = shared_ctx->timer_api->wait(
        timer_id,
        shared_ctx->config->cml_poll_timeout_us,
        is_ccg_link_dvm_domain_ack_bits_set,
        (void *)&link_info);
    if (status != FWK_SUCCESS) {
        FWK_LOG_ERR(MOD_NAME "Error! CCG link failed to enter DVM domain");
    }

    return status;
}

int cmn_cyprus_setup_cml(struct cmn_cyprus_ctx *ctx)
{
    int status;
    uint8_t idx;
    uint8_t ccg_idx;
    unsigned int ccg_ldid;
    const struct mod_cmn_cyprus_cml_config *cml_config;
    struct ccg_ra_info *ccg_ra_info_table;
    struct ccg_ha_info *ccg_ha_info_table;
    struct ccla_info *ccla_info_table;
    struct cmn_cyprus_ccg_ra_reg *ccg_ra;
    struct cmn_cyprus_ccg_ha_reg *ccg_ha;
    struct cmn_cyprus_ccla_reg *ccla;
    const struct mod_cmn_cyprus_cpag_config *cpag_config;

    if (ctx == NULL) {
        return FWK_E_PARAM;
    }

    shared_ctx = ctx;
    ccg_ra_info_table = shared_ctx->ccg_ra_info_table;
    ccg_ha_info_table = shared_ctx->ccg_ha_info_table;
    ccla_info_table = shared_ctx->ccla_info_table;

    init_raid_table();

    /* Iterate through each CML configuration */
    for (idx = 0; idx < shared_ctx->config->cml_table_count; idx++) {
        cml_config = &shared_ctx->config->cml_config_table[idx];
        cpag_config = &cml_config->cpag_config;

        ccg_idx = 0;

        do {
            ccg_ldid = cml_config->ccg_ldid[ccg_idx];
            ccg_ra = ccg_ra_info_table[ccg_ldid].ccg_ra;

            /* Program the RA SAM */
            program_ra_sam(
                ccg_ra,
                ccg_idx,
                cpag_config->ccg_count,
                cml_config->remote_mmap_table);

            ccg_ha = ccg_ha_info_table[ccg_ldid].ccg_ha;

            /* Assign LinkIDs to remote CML protocol links */
            program_agentid_to_linkid(ccg_ra, ccg_ha);

            ccg_ha_configure_haid(ccg_ha, cml_config->haid[ccg_idx]);

            /* Assign expanded RAID to local request agents */
            program_ccg_ra_ldid_to_raid_lut(ccg_ra);

            /* Assign LDIDs for remote request agents */
            program_ccg_ha_raid_to_ldid_lut(ccg_ha);

            /* Configure CCG HA node id in place of remote caching agents in
             * HN-S */
            program_hns_ldid_to_rn_nodeid(
                node_info_get_id(ccg_ha->CCG_HA_NODE_INFO),
                cml_config->remote_chip_id,
                cml_config->enable_cpa_mode,
                ccg_idx,
                cpag_config);

            /* Enable SMP mode */
            if (cml_config->enable_smp_mode) {
                ccg_ra_set_cml_link_ctl(
                    ccg_ra, CML_LINK_0, CCG_RA_LINK_CTL_SMP_EN);
                ccg_ha_set_cml_link_ctl(
                    ccg_ha, CML_LINK_0, CCG_HA_LINK_CTL_SMP_EN);
            }

            ccla = ccla_info_table[ccg_ldid].ccla;

            if (cml_config->enable_direct_connect_mode) {
                status = enable_ccla_direct_connect_mode(ccla);
                if (status != FWK_SUCCESS) {
                    FWK_LOG_ERR(
                        MOD_NAME
                        "Error! Failed to enable CML direct connect mode");
                    return status;
                }
            }

            status = setup_cml_link(ccg_ra, ccg_ha);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(MOD_NAME
                            "Error! Failed to setup CML protocol link");
                return status;
            }

            cml_exchange_protocol_credit(ccg_ra, ccg_ha);

            status = cml_enter_coherency_domain(ccg_ra, ccg_ha);
            if (status != FWK_SUCCESS) {
                FWK_LOG_ERR(MOD_NAME
                            "Error! CCG link failed to enter coherency domain");
                return status;
            }
            ccg_idx++;
        } while (ccg_idx < cpag_config->ccg_count);
    }

    FWK_LOG_INFO(MOD_NAME "CML setup complete");

    return FWK_SUCCESS;
}
