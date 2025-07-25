/*
 * Arm SCP/MCP Software
 * Copyright (c) 2026, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stddef.h>
#include <stdint.h>

#define CRASHDUMP_BUFFER_SIZE (64 * 1024) // 64KB

uint8_t crashdump_ptr[CRASHDUMP_BUFFER_SIZE] = { 0 };
size_t crashdump_size = sizeof(crashdump_ptr);
