#
# Arm SCP/MCP Software
# Copyright (c) 2023, Arm Limited and Contributors. All rights reserved.
#
# SPDX-License-Identifier: BSD-3-Clause
#

add_library(${SCP_MODULE_TARGET} SCP_MODULE)

target_include_directories(
    ${SCP_MODULE_TARGET}
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_sources(
    ${SCP_MODULE_TARGET} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/mod_atu.c")

if(SCP_ENABLE_ATU_INIT)
    # The firmware has permission to configure the ATU.
    # cmake-format: off
    message(WARNING
        "\nATU access enabled in ${SCP_FIRMWARE} firmware! "
        "The ${SCP_FIRMWARE} firmware can configure the ATU to access system "
        "memory with increased privileges.")
    # cmake-format: on
    target_sources(
        ${SCP_MODULE_TARGET}
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/atu_utils.c")
else()
    # The firmware does not have permission to configure the ATU.
    target_sources(
        ${SCP_MODULE_TARGET}
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/atu_transport.c")

    target_link_libraries(${SCP_MODULE_TARGET} PRIVATE module-transport
        module-timer)
endif()
