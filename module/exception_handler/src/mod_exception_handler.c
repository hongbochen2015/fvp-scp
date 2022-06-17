/*
 * Arm SCP/MCP Software
 * Copyright (c) 2022, Arm Limited and Contributors. All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <fwk_attributes.h>
#include <fwk_log.h>
#include <fwk_macros.h>
#include <fwk_module.h>

#include <arch_exceptions.h>

#include <fmw_cmsis.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAKE_SYSTEM_REGISTER(addr) (*((uint32_t *)addr))

#define ICSR                 MAKE_SYSTEM_REGISTER(0xE000ED04)
#define ICSR_VECTACTIVE_MASK (0x000000FFUL)

#define HFSR                   MAKE_SYSTEM_REGISTER(0xE000ED2C)
#define HARD_FAULT_FORCED      (30U)
#define HARD_FAULT_FORCED_MASK (1U)

#define CFSR MAKE_SYSTEM_REGISTER(0xE000ED28)

#define MMSR_MASK      (0xFFU)
#define MMSR_WIDTH     (8U)
#define MMSR           (CFSR & MMSR_MASK)
#define MMAR           MAKE_SYSTEM_REGISTER(0xE000ED34)
#define MMSR_MMARVALID (7U)

#define BFSR_MASK      (0xFFU)
#define BFSR_WIDTH     (8U)
#define BFSR_SHIFT     (8)
#define BFSR           ((CFSR >> BFSR_SHIFT) & BFSR_MASK)
#define BFAR           MAKE_SYSTEM_REGISTER(0xE000ED38)
#define BFSR_BFARVALID (7U)

#define UFSR_MASK  (0xFFFFU)
#define UFSR_WIDTH (16U)
#define UFSR_SHIFT (16U)
#define UFSR       ((CFSR >> UFSR_SHIFT) & UFSR_MASK)

#define HARD_FAULT      0x3U
#define MEMMANAGE_FAULT 0x4U
#define BUS_FAULT       0x5U
#define USAGE_FAULT     0x6U

struct FWK_PACKED stacked_context {
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;
    uint32_t r14;
    uint32_t PC;
    uint32_t xPSR;
};

static char *mmanage_fault_errors[MMSR_WIDTH - 1] = {
    "Instruction access violation\n",
    "Data access violation\n",
    "Reserved\n",
    "MemManage fault on unstacking for a return from exception\n",
    "MemManage fault on stacking for exception entry\n",
    "MemManage fault occurred during floating-point lazy state preservation\n",
    "Reserved\n",
};

static char *bus_fault_errors[BFSR_WIDTH - 1] = {
    "Instruction bus error\n",
    "Precise data bus error\n",
    "Imprecise data bus error\n",
    "BusFault on unstacking for a return from exception\n",
    "BusFault on stacking for exception entry\n",
    "BusFault occurred during floating-point lazy state preservation\n",
    "Reserved\n",
};

static char *usage_fault_errors[UFSR_WIDTH] = {
    "Undefined instruction\n",
    "Invalid state\n",
    "Invalid PC load UsageFault, caused by an invalid PC load by EXC_RETURN\n",
    "The processor has attempted to access a coprocessor\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
    "The processor has made an unaligned memory access\n",
    "Divide by zero\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
    "Reserved\n",
};

const struct fwk_module_config config_exception_handler = { 0 };

static void handle_hard_fault(struct stacked_context *context)
{
    FWK_LOG_ERR("HARD FAULT occured at 0x%lx\n", context->PC);
    if (((HFSR >> HARD_FAULT_FORCED) & HARD_FAULT_FORCED_MASK) == 1U)
        FWK_LOG_ERR("Forced HARD FAULT\n");
}

static void handle_memmanage_fault(struct stacked_context *context)
{
    uint8_t idx;

    FWK_LOG_ERR("MEMMANAGE FAULT occured at 0x%lx\n", context->PC);
    for (idx = 0; idx < (MMSR_WIDTH - 1); idx++) {
        if (((MMSR >> idx) & 1U) == 1U) {
            FWK_LOG_ERR(mmanage_fault_errors[idx]);
        }
    }

    if (((MMSR >> MMSR_MMARVALID) & 1U) == 1U)
        FWK_LOG_ERR("MMAR: 0x%lx\n", MMAR);
}

static void handle_bus_fault(struct stacked_context *context)
{
    uint8_t idx;

    FWK_LOG_ERR("BUS FAULT occured at 0x%lx\n", context->PC);
    for (idx = 0; idx < (BFSR_WIDTH - 1); idx++) {
        if (((BFSR >> idx) & 1U) == 1U) {
            FWK_LOG_ERR(bus_fault_errors[idx]);
        }
    }

    if (((BFSR >> BFSR_BFARVALID) & 1U) == 1U)
        FWK_LOG_ERR("BFAR: 0x%lx\n", MMAR);
}

static void handle_usage_fault(struct stacked_context *context)
{
    uint8_t idx;

    FWK_LOG_ERR("USAGE FAULT occured at 0x%lx\n", context->PC);
    for (idx = 0; idx < (UFSR_WIDTH); idx++) {
        if (((UFSR >> idx) & 1U) == 1U) {
            FWK_LOG_ERR(usage_fault_errors[idx]);
        }
    }
}

static void handle_exception(struct stacked_context *context)
{
    uint8_t exception_number;

    FWK_LOG_ERR(
        "r0: 0x%lx\nr1: 0x%lx\nr2: 0x%lxr3: 0x%lxr12: 0x%lxr14: 0x%lx"
        "PC: 0x%lxxPSR: 0x%lx\n",
        context->r0,
        context->r1,
        context->r2,
        context->r3,
        context->r12,
        context->r14,
        context->PC,
        context->xPSR);
    exception_number = ICSR & ICSR_VECTACTIVE_MASK;
    switch (exception_number) {
    case HARD_FAULT:
        handle_hard_fault(context);
        break;
    case MEMMANAGE_FAULT:
        handle_memmanage_fault(context);
        break;
    case BUS_FAULT:
        handle_bus_fault(context);
        break;
    case USAGE_FAULT:
        handle_usage_fault(context);
        break;
    default:
        FWK_LOG_ERR(
            "Unhandled Fault: (%d) occured at 0x%lx",
            exception_number,
            context->PC);
        break;
    };
}

__attribute__((naked)) noreturn void arch_exception_invalid(void)
{
    struct stacked_context *context;

    __asm("mov %0, sp;" : "=r"(context));

    handle_exception(context);
    while (true) {
        __asm("WFI");
    }
}

static int exception_handler_init(
    fwk_id_t module_id,
    unsigned int unused,
    const void *unused2)
{
    return FWK_SUCCESS;
}

const struct fwk_module module_exception_handler = {
    .type = FWK_MODULE_TYPE_SERVICE,
    .api_count = 0,
    .event_count = 0,
    .init = exception_handler_init,
};
