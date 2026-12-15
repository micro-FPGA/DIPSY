// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2015 Glenn Ruben Bakke
// SPDX-FileCopyrightText: Copyright (c) 2018 Artur Pacholec
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

#include <string.h>

#include "py/mphal.h"
#include "py/mpstate.h"
#include "py/gc.h"
#include "supervisor/cpu.h"
#include "supervisor/shared/safe_mode.h"

#include "irq.h"
#include "propel_soc.h"

void mp_hal_delay_us(mp_uint_t delay) {
    uint64_t end = propel_mtime() + (uint64_t)delay * (PROPEL_CLK_HZ / 1000000);
    while (propel_mtime() < end) {
    }
}

extern void SysTick_Handler(void);
extern volatile uint32_t nesting_count;

// Set by the HyperRAM probe: a load/store access fault while this is non-zero
// is recorded in propel_probe_fault and the faulting instruction is skipped.
volatile uint32_t propel_probe_active;
volatile uint32_t propel_probe_fault;

void isr(void);
void isr(void) {
    uint32_t mcause = csrr(mcause);
    if ((mcause & MCAUSE_INTERRUPT) == 0) {
        if (propel_probe_active && (mcause == 5 || mcause == 7)) {
            uint32_t pc = csrr(mepc);
            uint16_t insn = *(volatile uint16_t *)pc;
            pc += ((insn & 3) == 3) ? 4 : 2;    // RVC instructions are 16-bit
            __asm__ volatile ("csrw mepc, %0" : : "r" (pc));
            propel_probe_fault = 1;
            return;
        }
        // Synchronous exception (illegal instruction, misaligned access, ...).
        // mret would return to the same instruction forever, so bail out.
        propel_uart_puts("\r\n[propel] exception mcause=");
        propel_uart_puthex(mcause);
        propel_uart_puts(" mepc=");
        propel_uart_puthex(csrr(mepc));
        propel_uart_puts(" mtval=");
        propel_uart_puthex(csrr(mtval));
        {
            // the faulting instruction (two halfwords: may be RVC or 32-bit)
            uint32_t pc = csrr(mepc);
            propel_uart_puts(" insn=");
            propel_uart_puthex(((uint32_t)*(volatile uint16_t *)(pc + 2) << 16) | *(volatile uint16_t *)pc);
        }
        propel_uart_puts("\r\n");
        reset_into_safe_mode(SAFE_MODE_HARD_FAULT);
    }
    nesting_count += 1;
    if ((mcause & 0x1F) == MCAUSE_MTI) {
        SysTick_Handler();
    } else if ((mcause & 0x1F) == MCAUSE_MEI) {
        propel_pic_isr();
    }
    nesting_count -= 1;
}
