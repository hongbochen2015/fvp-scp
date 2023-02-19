/*
 * Arm SCP/MCP Software
 * Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "scp_unity.h"
#include "unity.h"

#include <Mockfwk_id.h>
#include <Mockfwk_module.h>
#include <atu_utils.c>

#include <internal/atu_utils.h>

#include <mod_atu.h>

#include <fwk_element.h>
#include <fwk_macros.h>
#include <fwk_string.h>

#include UNIT_TEST_SRC

#include "config_atu.h"

#define FAKE_ATU_NTR 32
#define FAKE_ATU_PS  0xD
#define FAKE_ATU_PAW 5

struct mod_atu_ctx atu_ctx;

void setUp(void)
{
    struct atu_reg atu;
    /* Initialize the configuration data */
    atu_ctx.config = config_atu.data;

    /* Set the ATU register to a dummy variable */
    atu_ctx.atu = &atu;

    /* Initialize the ATU configuration details */
    atu_ctx.ntr = FAKE_ATU_NTR;
    atu_ctx.page_size = FAKE_ATU_PS;
    atu_ctx.phy_addr_width = FAKE_ATU_PAW;
}

void tearDown(void)
{
    /* Do Nothing */
}

/*!
 * \brief atu unit test: atu_init(), empty config data.
 *
 *  \details Handle case in atu_init() where empty config data is passed.
 */
void test_atu_init_fail(void)
{
    int status;

    /* Test init by passing NULL pointer instead of data */
    status = atu_init(FWK_ID_MODULE(FWK_MODULE_IDX_ATU), 0, NULL);
    TEST_ASSERT_EQUAL(status, FWK_E_DATA);
}

/*!
 * \brief atu unit test: atu_init(), valid config data.
 *
 *  \details Handle case in atu_init() where valid config data is passed.
 */
void test_atu_init_success(void)
{
    int status;

    status = atu_init(FWK_ID_MODULE(FWK_MODULE_IDX_ATU), 0, &config_atu);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

/*!
 * \brief atu unit test: atu_region_init(), empty config data.
 *
 *  \details Handle case in atu_region_init() where empty config data is
 *       passed.
 */
void test_atu_region_init_fail(void)
{
    int status;

    fwk_id_t element_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_ATU, 0);

    fwk_id_get_element_idx_ExpectAndReturn(element_id, 0);

    status = atu_element_init(element_id, 0, NULL);
    TEST_ASSERT_EQUAL(status, FWK_E_DATA);
}

/*!
 * \brief atu unit test: atu_region_init(), valid config data.
 *
 *  \details Handle case in atu_region_init() where valid config data is
 *       passed.
 */
void test_atu_region_init_success(void)
{
    int status;

    fwk_id_t element_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_ATU, 0);

    fwk_id_get_element_idx_ExpectAndReturn(element_id, 0);

    status = atu_element_init(element_id, 0, translation_region_table[0].data);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

/*!
 * \brief atu unit test: atu_process_bind_request(), invalid bind.
 *
 *  \details Handle case in atu_process_bind_request() where binding is
 *       requested for an element instead of the module.
 */
void test_atu_process_bind_request_fail(void)
{
    int status;
    const void *api;

    fwk_id_t source_id = fwk_module_id_fake;

    fwk_id_t api_id = FWK_ID_API_INIT(FWK_MODULE_IDX_ATU, MOD_ATU_API_IDX_ATU);

    fwk_id_t target_element_id = FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_ATU, 0);

    /*
     * Bind to element instead of the module.
     * FWK_E_PARAM should be returned by atu_process_bind_request().
     */
    fwk_id_is_type_ExpectAnyArgsAndReturn(false);
    fwk_id_get_api_idx_ExpectAndReturn(api_id, MOD_ATU_API_IDX_ATU);

    status =
        atu_process_bind_request(source_id, target_element_id, api_id, &api);
    TEST_ASSERT_EQUAL(status, FWK_E_PARAM);
}

/*!
 * \brief atu unit test: atu_process_bind_request(), valid bind.
 *
 *  \details Handle case in atu_process_bind_request() where binding is
 *       requested for the module.
 */
void test_atu_process_bind_request_success(void)
{
    int status;
    const void *api;

    fwk_id_t source_id = fwk_module_id_fake;

    fwk_id_t api_id = FWK_ID_API_INIT(FWK_MODULE_IDX_ATU, MOD_ATU_API_IDX_ATU);

    fwk_id_t target_module_id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_ATU);

    /*
     * Bind to module with correct API id.
     * FWK_SUCCESS should be returned by atu_process_bind_request().
     */
    fwk_id_is_type_ExpectAnyArgsAndReturn(true);
    fwk_id_get_api_idx_ExpectAndReturn(api_id, MOD_ATU_API_IDX_ATU);

    status =
        atu_process_bind_request(source_id, target_module_id, api_id, &api);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
    TEST_ASSERT_EQUAL_PTR(api, &atu_api);
}

/*!
 * \brief atu unit test: atu_set_region(), invalid translation region.
 *
 *  \details Handle case in atu_set_region() where an invalid translation
 *       region is requested to be mapped.
 */
void test_atu_set_region_fail(void)
{
    int status;
    uint8_t region_idx;
    /*
     * The address translation region is invalid since the end logical address
     * lies beyond the the boundary of the address translation window.
     */
    struct atu_mapping map = {
        .l_start = FAKE_ADDR_TRANS_WINDOW0_BASE,
        .l_end = (FAKE_ADDR_TRANS_WINDOW1_BASE + (256 * FWK_MIB)),
        .p_start = 0x00000000,
        .p_end = (256 * FWK_MIB),
    };

    /* No output bus attributes to be configured */
    uint8_t *roba_list = NULL;
    unsigned int roba_count = 0;

    status = atu_set_region(&map, &region_idx, roba_list, roba_count);
    TEST_ASSERT_EQUAL(status, FWK_E_RANGE);
}

/*!
 * \brief atu unit test: atu_set_region(), invalid output bus attribute list
 * count.
 *
 *  \details Handle case in atu_set_region() where the output bus attributes
 *       list is empty but the count is not zero.
 */
void test_atu_set_region_roba_fail(void)
{
    int status;
    uint8_t region_idx;

    struct atu_mapping map = {
        .l_start = FAKE_ADDR_TRANS_WINDOW1_BASE,
        .l_end = (FAKE_ADDR_TRANS_WINDOW1_BASE + (256 * FWK_MIB)),
        .p_start = 0x00000000,
        .p_end = (256 * FWK_MIB),
    };

    /* No output bus attributes to be configured */
    uint8_t *roba_list = NULL;
    unsigned int roba_count = 1;

    status = atu_set_region(&map, &region_idx, roba_list, roba_count);
    TEST_ASSERT_EQUAL(status, FWK_E_PARAM);
}

/*!
 * \brief atu unit test: atu_set_region(), valid translation region.
 *
 *  \details Handle case in atu_set_region() where a valid translation
 *       region is requested to be mapped.
 */
void test_atu_set_region_success(void)
{
    int status;
    uint8_t region_idx;
    struct atu_mapping map = {
        .l_start = FAKE_ADDR_TRANS_WINDOW0_BASE,
        .l_end = (FAKE_ADDR_TRANS_WINDOW0_BASE + (256 * FWK_MIB)),
        .p_start = 0x00000000,
        .p_end = (256 * FWK_MIB),
    };

    /* No output bus attributes to be configured */
    uint8_t *roba_list = NULL;
    unsigned int roba_count = 0;

    status = atu_set_region(&map, &region_idx, roba_list, roba_count);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
    TEST_ASSERT_EQUAL_UINT8(region_idx, 1);
}

/*!
 * \brief atu unit test: atu_set_region(), valid translation region.
 *
 *  \details Handle case in atu_set_region() where a valid translation
 *       region with output bus attributes is requested to be mapped.
 */
void test_atu_set_region_roba_success(void)
{
    int status;
    uint8_t region_idx;
    struct atu_mapping map = {
        .l_start = FAKE_ADDR_TRANS_WINDOW1_BASE,
        .l_end = (FAKE_ADDR_TRANS_WINDOW1_BASE + (256 * FWK_MIB)),
        .p_start = 0x00000000,
        .p_end = (256 * FWK_MIB),
    };

    uint8_t roba_list[] = {
        [0] = ATU_ENCODE_ATTR_VAL(MOD_ATU_ROBA_AXNSE, MOD_ATU_ROBA_SET_1),
    };

    unsigned int roba_count = 1;

    status = atu_set_region(&map, &region_idx, roba_list, roba_count);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

/*!
 * \brief atu unit test: atu_remove_region(), invalid region.
 *
 *  \details Handle case in atu_add_region() where an invalid translation
 *       region is requested to be removed.
 */
void test_atu_remove_region_fail(void)
{
    int status;
    /* A non-existing translation region */
    uint8_t region_idx = 2;

    status = atu_remove_region(region_idx);
    TEST_ASSERT_EQUAL(status, FWK_E_RANGE);
}

/*!
 * \brief atu unit test: atu_remove_region(), valid region.
 *
 *  \details Handle case in atu_add_region() where a valid translation
 *       region is requested to be removed.
 */
void test_atu_remove_region_success(void)
{
    int status;
    uint8_t region_idx = 0;

    status = atu_remove_region(region_idx);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

int atu_test_main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_atu_init_fail);
    RUN_TEST(test_atu_init_success);
    RUN_TEST(test_atu_region_init_fail);
    RUN_TEST(test_atu_region_init_success);
    RUN_TEST(test_atu_process_bind_request_fail);
    RUN_TEST(test_atu_process_bind_request_success);
    RUN_TEST(test_atu_set_region_fail);
    RUN_TEST(test_atu_set_region_roba_fail);
    RUN_TEST(test_atu_set_region_success);
    RUN_TEST(test_atu_set_region_roba_success);
    RUN_TEST(test_atu_remove_region_fail);
    RUN_TEST(test_atu_remove_region_success);

    return UNITY_END();
}

int main(void)
{
    return atu_test_main();
}
