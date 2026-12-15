// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common-hal/microcontroller/Pin.h"
#include "py/obj.h"

typedef struct {
    mp_obj_base_t base;
    const mcu_pin_obj_t *clock;
    const mcu_pin_obj_t *mosi;
    const mcu_pin_obj_t *miso;
    uint32_t sck_mask;
    uint32_t mosi_mask;
    uint32_t miso_mask;
    uint32_t baudrate;
    uint32_t half_period;       // mtime ticks (CPU clocks) per half SCK period, 0 = full speed
    uint8_t polarity;
    uint8_t phase;
    uint8_t bits;
    bool has_lock;
} busio_spi_obj_t;
