// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// Lattice Propel SoC (riscv_mc CPU) peripheral access.
// Base addresses and clock come from the board's mpconfigboard.h.

#pragma once

#include <stdint.h>
#include "mpconfigboard.h"

#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))

// riscv_mc local PIC/timer block
#define PROPEL_PIC_STATUS       REG32(PROPEL_CPU_BASE + 0x00)   // write 1 to clear
#define PROPEL_PIC_EN           REG32(PROPEL_CPU_BASE + 0x04)
#define PROPEL_MTIME_LO        REG32(PROPEL_CPU_BASE + 0x400)
#define PROPEL_MTIME_HI         REG32(PROPEL_CPU_BASE + 0x404)
#define PROPEL_MTIMECMP_LO      REG32(PROPEL_CPU_BASE + 0x410)
#define PROPEL_MTIMECMP_HI      REG32(PROPEL_CPU_BASE + 0x414)

// Propel UART (16550-like, 32-bit register stride, divisor = clk / baud)
#define PROPEL_UART_RXTX        REG32(PROPEL_UART_BASE + 0x00)
#define PROPEL_UART_IER         REG32(PROPEL_UART_BASE + 0x04)
#define PROPEL_UART_IIR         REG32(PROPEL_UART_BASE + 0x08)
#define PROPEL_UART_IER_RX      (0x01)
#define PROPEL_UART_LCR         REG32(PROPEL_UART_BASE + 0x0C)
#define PROPEL_UART_LSR         REG32(PROPEL_UART_BASE + 0x14)
#define PROPEL_UART_DLR_LSB     REG32(PROPEL_UART_BASE + 0x20)
#define PROPEL_UART_DLR_MSB     REG32(PROPEL_UART_BASE + 0x24)
#define PROPEL_UART_LSR_RX_RDY  (0x01)
#define PROPEL_UART_LSR_TX_RDY  (0x20)

// Propel GPIO
#define PROPEL_GPIO_RD_DATA     REG32(PROPEL_GPIO_BASE + 0x00)
#define PROPEL_GPIO_WR_DATA     REG32(PROPEL_GPIO_BASE + 0x04)
#define PROPEL_GPIO_SET_DATA    REG32(PROPEL_GPIO_BASE + 0x08)
#define PROPEL_GPIO_CLEAR_DATA  REG32(PROPEL_GPIO_BASE + 0x0C)
#define PROPEL_GPIO_DIRECTION   REG32(PROPEL_GPIO_BASE + 0x10)   // 1 = output

static inline uint64_t propel_mtime(void) {
    uint32_t hi, lo;
    do {
        hi = PROPEL_MTIME_HI;
        lo = PROPEL_MTIME_LO;
    } while (hi != PROPEL_MTIME_HI);
    return ((uint64_t)hi << 32) | lo;
}

static inline void propel_set_mtimecmp(uint64_t t) {
    PROPEL_MTIMECMP_HI = 0xFFFFFFFF;          // avoid a spurious match while updating
    PROPEL_MTIMECMP_LO = (uint32_t)t;
    PROPEL_MTIMECMP_HI = (uint32_t)(t >> 32);
}

void propel_uart_init(uint32_t baud);
void propel_uart_rx_isr(void);
void propel_pic_isr(void);
void propel_uart_putc(char c);
int propel_uart_rx_ready(void);
uint32_t propel_uart_rx_count(void);
char propel_uart_getc(void);
void propel_uart_puts(const char *s);
void propel_uart_puthex(uint32_t v);
void propel_mext_selftest(void);
