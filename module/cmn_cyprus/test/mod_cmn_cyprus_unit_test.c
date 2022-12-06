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
#include <Mockfwk_notification.h>
#include <Mockmod_cmn_cyprus_extra.h>
#include <cmn_cyprus.h>

#include <internal/cmn_cyprus_ctx.h>

#include <mod_clock.h>
#include <mod_cmn_cyprus.h>
#include <mod_system_info.h>
#include <mod_timer.h>

#include <fwk_element.h>
#include <fwk_macros.h>
#include <fwk_notification.h>
#include <fwk_string.h>

#include UNIT_TEST_SRC
#include "cmn_cyprus.c"
#include "config_cmn_cyprus.h"

/*
 * Set up the global variables used by the module during the tests.
 */
static struct cmn_cyprus_device_ctx *ctx;
static struct mod_system_info_get_info_api *system_info_api;
static const struct mod_system_info dummy_system_info = {
    .multi_chip_mode = false,
    .chip_id = 0,
};
static const struct mod_system_info *system_info = &dummy_system_info;
static unsigned int chip_id;
static bool multi_chip_mode;

/* Set up the system_info API that will be invoked by the module */
static struct mod_system_info_get_info_api get_system_info_api = {
    .get_system_info = get_system_info,
};

void setUp(void)
{
    system_info_api = &get_system_info_api;
}

void tearDown(void)
{
    /* Do Nothing */
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_init(), device_count = 0.
 *
 *  \details Handle case in cmn_cyprus_init() where device_count is 0.
 */
void test_cmn_cyprus_init_fail(void)
{
    void *data = NULL;
    unsigned int device_count = 0;
    fwk_id_t id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_CMN_CYPRUS);
    int status;

    status = cmn_cyprus_init(id, device_count, data);
    TEST_ASSERT_EQUAL(status, FWK_E_DATA);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_init(), valid device_count.
 *
 *  \details Handle case in cmn_cyprus_init() where valid device_count is
 * passed.
 */
void test_cmn_cyprus_init_success(void)
{
    void *data = NULL;
    unsigned int device_count = 1;
    fwk_id_t id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_CMN_CYPRUS);
    int status;

    status = cmn_cyprus_init(id, device_count, data);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_device_init(), invalid data.
 *
 *  \details Handle case in cmn_cyprus_device_init() where invalid data is
 * passed.
 */
void test_cmn_cyprus_device_init_fail(void)
{
    unsigned int element_count = 1;
    fwk_id_t element_id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    /* Empty device table config */
    struct mod_cmn_cyprus_config config;
    int status;

    fwk_id_get_element_idx_ExpectAndReturn(element_id, 0);

    status = cmn_cyprus_device_init(element_id, element_count, &config);
    TEST_ASSERT_EQUAL(status, FWK_E_DATA);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_device_init(), valid data.
 *
 *  \details Handle case in cmn_cyprus_device_init() where valid data is passed.
 */
void test_cmn_cyprus_device_init_success(void)
{
    unsigned int element_count = 1;
    fwk_id_t element_id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    int status;

    fwk_id_get_element_idx_ExpectAndReturn(element_id, 0);

    status = cmn_cyprus_device_init(
        element_id, element_count, cmn_cyprus_device_table[0].data);
    TEST_ASSERT_EQUAL(status, FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_bind(), element id, round 0.
 *
 *  \details Handle case in cmn_cyprus_bind() where valid element id is
 *  is passed for round 0.
 */
void test_cmn_cyprus_bind_element_round_0_success(void)
{
    fwk_id_t id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    unsigned int round = 0;
    int status;

    fwk_id_is_type_ExpectAnyArgsAndReturn(false);

    status = cmn_cyprus_bind(id, round);
    TEST_ASSERT(status == FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_bind(), invalid config data.
 *
 *  \details Handle case in cmn_cyprus_bind() where valid element id is
 *  is passed for round 0 but bind fails due to invalid config data.
 */
void test_cmn_cyprus_bind_module_fail(void)
{
    fwk_id_t id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    unsigned int round = 0;
    int status;

    fwk_id_is_type_ExpectAnyArgsAndReturn(true);

    /*
     * Return FWK_E_PARAM to indicate that one or more parameters are
     * invalid.
     */
    fwk_module_bind_ExpectAnyArgsAndReturn(FWK_E_PARAM);

    status = cmn_cyprus_bind(id, round);
    TEST_ASSERT(status == FWK_E_PARAM);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_bind(), valid config data.
 *
 *  \details Handle case in cmn_cyprus_bind() where module id is
 *  is passed for round 0 and bind to system info API succeeds.
 */
void test_cmn_cyprus_bind_module_success(void)
{
    fwk_id_t id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_CMN_CYPRUS);
    unsigned int round = 0;
    int status;

    fwk_id_is_type_ExpectAnyArgsAndReturn(true);
    fwk_module_bind_ExpectAnyArgsAndReturn(FWK_SUCCESS);

    status = cmn_cyprus_bind(id, round);
    TEST_ASSERT(status == FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_bind(), valid config data.
 *
 *  \details Handle case in cmn_cyprus_bind() where valid element id is
 *  is passed for round 1 and bind to timer API succeeds.
 */
void test_cmn_cyprus_bind_round_1_element_success(void)
{
    fwk_id_t id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    unsigned int round = 1;
    int status;

    fwk_id_is_type_ExpectAnyArgsAndReturn(false);
    fwk_id_get_element_idx_ExpectAnyArgsAndReturn(0);
    fwk_module_bind_ExpectAnyArgsAndReturn(FWK_SUCCESS);

    status = cmn_cyprus_bind(id, round);
    TEST_ASSERT(status == FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_bind(), invalid config data.
 *
 *  \details Handle case in cmn_cyprus_bind() where valid element id is
 *  is passed for round 1 and bind to timer API fails.
 */
void test_cmn_cyprus_bind_round_1_element_fail(void)
{
    fwk_id_t id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    unsigned int round = 1;
    int status;

    fwk_id_is_type_ExpectAnyArgsAndReturn(false);
    fwk_id_get_element_idx_ExpectAnyArgsAndReturn(0);
    /*
     * Return FWK_E_PARAM to indicate that one or more parameters are
     * invalid.
     */
    fwk_module_bind_ExpectAnyArgsAndReturn(FWK_E_PARAM);

    status = cmn_cyprus_bind(id, round);
    TEST_ASSERT(status == FWK_E_PANIC);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_start(), successful case.
 *
 *  \details Handle case in cmn_cyprus_start() where module id is passed.
 */
void test_cmn_cyprus_start_module_success(void)
{
    fwk_id_t id = FWK_ID_MODULE_INIT(FWK_MODULE_IDX_CMN_CYPRUS);
    int status;

    fwk_module_is_valid_element_id_ExpectAnyArgsAndReturn(false);

    status = cmn_cyprus_start(id);
    TEST_ASSERT(status == FWK_SUCCESS);
}

/*!
 * \brief cmn_cyprus unit test: cmn_cyprus_start(), successful case.
 *
 *  \details Handle case in cmn_cyprus_start() where valid element id is passed.
 */
void test_cmn_cyprus_start_success(void)
{
    fwk_id_t id =
        FWK_ID_ELEMENT_INIT(FWK_MODULE_IDX_CMN_CYPRUS, FWK_ELEMENT_IDX_DUMMY);
    int status;

    ctx = (struct cmn_cyprus_device_ctx *)cmn_cyprus_device_table;

    fwk_module_is_valid_element_id_ExpectAnyArgsAndReturn(true);

    get_system_info_ExpectAnyArgsAndReturn(FWK_SUCCESS);

    /* Return element idx same as chip id */
    fwk_id_get_element_idx_ExpectAnyArgsAndReturn(0);

    /*
     * Return zero as element idx so that the correct device context is
     * picked up.
     */
    fwk_id_get_element_idx_ExpectAnyArgsAndReturn(0);

    /* Return that ctx->config->clock_id is not equal to FWK_ID_NONE */
    fwk_id_is_equal_ExpectAnyArgsAndReturn(false);

    fwk_notification_subscribe_ExpectAnyArgsAndReturn(FWK_SUCCESS);

    status = cmn_cyprus_start(id);
    TEST_ASSERT(status == FWK_SUCCESS);
}

int cmn_cyprus_test_main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_cmn_cyprus_init_fail);
    RUN_TEST(test_cmn_cyprus_init_success);
    RUN_TEST(test_cmn_cyprus_device_init_fail);
    RUN_TEST(test_cmn_cyprus_device_init_success);
    RUN_TEST(test_cmn_cyprus_bind_module_fail);
    RUN_TEST(test_cmn_cyprus_bind_module_success);
    RUN_TEST(test_cmn_cyprus_bind_element_round_0_success);
    RUN_TEST(test_cmn_cyprus_bind_round_1_element_fail);
    RUN_TEST(test_cmn_cyprus_bind_round_1_element_success);
    RUN_TEST(test_cmn_cyprus_start_module_success);
    RUN_TEST(test_cmn_cyprus_start_success);

    return UNITY_END();
}

int main(void)
{
    return cmn_cyprus_test_main();
}
