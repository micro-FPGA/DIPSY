// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

#include "propel_soc.h"
#include "py/runtime.h"
#include "shared/runtime/interrupt_char.h"

// Receive ring buffer, filled from the UART RX interrupt. The Propel UART has
// (at most) a tiny RX FIFO, so polling from the REPL loses characters.
#define RX_BUF_SIZE 256         // power of two
static volatile uint8_t rx_buf[RX_BUF_SIZE];
static volatile uint32_t rx_head;   // written by the ISR
static volatile uint32_t rx_tail;   // written by the reader

void propel_uart_init(uint32_t baud) {
    uint32_t div = (PROPEL_UART_CLK_HZ + baud / 2) / baud;
    PROPEL_UART_IER = 0;
    PROPEL_UART_LCR = 0x03;               // 8N1
    PROPEL_UART_DLR_LSB = div & 0xFF;
    PROPEL_UART_DLR_MSB = (div >> 8) & 0xFF;

    rx_head = rx_tail = 0;
    while (PROPEL_UART_LSR & PROPEL_UART_LSR_RX_RDY) {
        (void)PROPEL_UART_RXTX;           // drop stale input
    }
    (void)PROPEL_UART_IIR;
    PROPEL_PIC_STATUS = 1u << PROPEL_UART_IRQ;
    PROPEL_PIC_EN |= 1u << PROPEL_UART_IRQ;
    PROPEL_UART_IER = PROPEL_UART_IER_RX;
}

void propel_uart_rx_isr(void) {
    (void)PROPEL_UART_IIR;
    while (PROPEL_UART_LSR & PROPEL_UART_LSR_RX_RDY) {
        uint8_t c = (uint8_t)PROPEL_UART_RXTX;
        if (c == mp_interrupt_char) {
            // Ctrl-C: interrupt running Python code, and drop queued input.
            rx_tail = rx_head;
            mp_sched_keyboard_interrupt();
            continue;
        }
        uint32_t next = (rx_head + 1) & (RX_BUF_SIZE - 1);
        if (next != rx_tail) {            // drop the byte if the buffer is full
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
}

// Machine external interrupt: dispatch the riscv_mc PIC sources.
void propel_pic_isr(void) {
    uint32_t pending = PROPEL_PIC_STATUS & PROPEL_PIC_EN;
    if (pending & (1u << PROPEL_UART_IRQ)) {
        propel_uart_rx_isr();
    }
    PROPEL_PIC_STATUS = pending;          // clear what we handled
}

void propel_uart_putc(char c) {
    while ((PROPEL_UART_LSR & PROPEL_UART_LSR_TX_RDY) == 0) {
    }
    PROPEL_UART_RXTX = (uint8_t)c;
}

int propel_uart_rx_ready(void) {
    return rx_head != rx_tail;
}

uint32_t propel_uart_rx_count(void) {
    return (rx_head - rx_tail) & (RX_BUF_SIZE - 1);
}

char propel_uart_getc(void) {
    while (rx_head == rx_tail) {
        RUN_BACKGROUND_TASKS;
    }
    char c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) & (RX_BUF_SIZE - 1);
    return c;
}

void propel_uart_puts(const char *s) {
    while (*s) {
        propel_uart_putc(*s++);
    }
}

// Unrolled with constant shifts only (srli), so it keeps working in the trap
// handler even if register shifts (srl) are the instruction that faults.
#define HEXDIGIT(v, sh) propel_uart_putc("0123456789ABCDEF"[((v) >> (sh)) & 0xF])
void propel_uart_puthex(uint32_t v) {
    HEXDIGIT(v, 28); HEXDIGIT(v, 24); HEXDIGIT(v, 20); HEXDIGIT(v, 16);
    HEXDIGIT(v, 12); HEXDIGIT(v, 8); HEXDIGIT(v, 4); HEXDIGIT(v, 0);
}

#if PROPEL_MEXT_SELFTEST
// Boot-time test of the RV32M instructions, one at a time, with operands the
// compiler cannot fold. Prints the name before executing each instruction, so
// a hang or trap shows which one caused it.
#define MTEST(op, a, b, expect) do { \
        uint32_t _r, _a = (a), _b = (b); \
        __asm__ volatile ("" : "+r" (_a), "+r" (_b)); \
        propel_uart_puts("  " #op " "); \
        propel_uart_puthex(_a); propel_uart_putc(','); propel_uart_puthex(_b); \
        propel_uart_puts(" = "); \
        __asm__ volatile (#op " %0, %1, %2" : "=r" (_r) : "r" (_a), "r" (_b)); \
        propel_uart_puthex(_r); \
        propel_uart_puts(_r == (uint32_t)(expect) ? " ok\r\n" : " WRONG\r\n"); \
} while (0)

void propel_mext_selftest(void) {
    uint32_t misa;
    __asm__ volatile ("csrr %0, misa" : "=r" (misa));
    propel_uart_puts("\r\n[propel] M extension self-test, misa=");
    propel_uart_puthex(misa);
    propel_uart_puts((misa & (1u << 12)) ? " (M set)\r\n" : " (M NOT set)\r\n");
    MTEST(srl, 0x12345678, 28, 0x1);
    MTEST(mul, 7, 6, 42);
    MTEST(mul, 0x12345678, 0x9ABCDEF0, 0x242D2080);
    MTEST(mulh, 0xFFFFFFFE, 3, 0xFFFFFFFF);
    MTEST(mulhsu, 0xFFFFFFFE, 3, 0xFFFFFFFF);
    MTEST(mulhu, 0x80000000, 4, 2);
    MTEST(div, 100, 7, 14);
    MTEST(div, -100, 7, -14);
    MTEST(divu, 1000000, 10, 100000);
    MTEST(divu, 18000000, 115200, 156);
    MTEST(rem, -100, 7, -2);
    MTEST(remu, 1000003, 10, 3);
    MTEST(divu, 5, 0, 0xFFFFFFFF);
    propel_uart_puts("[propel] M self-test done\r\n");
}
#endif
