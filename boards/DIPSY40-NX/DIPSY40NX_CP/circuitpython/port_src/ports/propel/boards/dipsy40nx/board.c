// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// DIPSY-40NX: console on the Propel UART (COM18 on the USB-C bridge).

#include "supervisor/board.h"
#include "supervisor/shared/serial.h"
#include "mpconfigboard.h"
#include "propel_soc.h"

void board_init(void) {
    // RGB LED is active low: start with all three off.
    PROPEL_GPIO_SET_DATA = 0x7;
    PROPEL_GPIO_DIRECTION |= 0x7;
    // SD card idle state: CS (GPIO3) high, SCK (GPIO4) low, MOSI (GPIO5)
    // high, MISO (GPIO8) input.
    #ifndef PROPEL_MINIMAL
    PROPEL_GPIO_SET_DATA = (1u << 3) | (1u << 5);
    PROPEL_GPIO_CLEAR_DATA = (1u << 4);
    PROPEL_GPIO_DIRECTION = (PROPEL_GPIO_DIRECTION | (1u << 3) | (1u << 4) | (1u << 5)) & ~(1u << 8);
    #endif
}

// After every soft reload (pins were released by reset_port): LEDs off again.
void reset_board(void) {
    board_init();
}

void board_serial_early_init(void) {
    propel_uart_init(PROPEL_UART_BAUD);
    #if PROPEL_MEXT_SELFTEST
    propel_mext_selftest();
    #endif
}

void board_serial_init(void) {
}

bool board_serial_connected(void) {
    return true;
}

char board_serial_read(void) {
    return propel_uart_getc();
}

uint32_t board_serial_bytes_available(void) {
    return propel_uart_rx_count();
}

void board_serial_write_substring(const char *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        propel_uart_putc(text[i]);
    }
}
