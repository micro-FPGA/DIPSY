// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2024 Adafruit Industries LLC
//
// SPDX-License-Identifier: MIT
//
// Standard RISC-V machine-mode interrupt control (Propel riscv_mc).

#pragma once

#define CSR_MSTATUS_MIE  (1u << 3)
#define CSR_MIE_MTIE     (1u << 7)
#define MCAUSE_INTERRUPT (1u << 31)
#define MCAUSE_MTI       (7u)
#define MCAUSE_MEI       (11u)

#define csrr(reg) ({ unsigned long __tmp; \
                     asm volatile ("csrr %0, " #reg : "=r" (__tmp)); \
                     __tmp; })
#define csrw(reg, val) ({ asm volatile ("csrw " #reg ", %0" : : "r" (val)); })
#define csrs(reg, bit) ({ asm volatile ("csrrs x0, " #reg ", %0" : : "r" (bit)); })
#define csrc(reg, bit) ({ asm volatile ("csrrc x0, " #reg ", %0" : : "r" (bit)); })

static inline unsigned int irq_getie(void) {
    return (csrr(mstatus) & CSR_MSTATUS_MIE) != 0;
}

static inline void irq_setie(unsigned int ie) {
    if (ie) {
        csrs(mstatus, CSR_MSTATUS_MIE);
    } else {
        csrc(mstatus, CSR_MSTATUS_MIE);
    }
}
