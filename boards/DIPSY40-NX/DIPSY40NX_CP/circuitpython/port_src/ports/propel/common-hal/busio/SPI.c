// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// busio.SPI bit-banged on the Propel GPIO block (the SoC has no SPI IP).
// Uses the GPIO SET_DATA / CLEAR_DATA registers, so other GPIO bits (LEDs,
// SD CS) are never disturbed. Any GPIO pins can be used; 8-bit words, all
// four modes. Top speed is set by the APB GPIO accesses (a few MHz); lower
// baud rates (e.g. the 250-400 kHz an SD card needs during init) are timed
// with mtime, which counts CPU clocks.

#include "shared-bindings/busio/SPI.h"
#include "shared-bindings/microcontroller/Pin.h"

#include "py/runtime.h"

#include "propel_soc.h"

static void check_pin(const mcu_pin_obj_t *pin) {
    if (pin == NULL) {
        return;
    }
    if (pin->number >= PROPEL_GPIO_COUNT || !common_hal_mcu_pin_is_free(pin)) {
        raise_ValueError_invalid_pin();
    }
}

void common_hal_busio_spi_construct(busio_spi_obj_t *self,
    const mcu_pin_obj_t *clock, const mcu_pin_obj_t *mosi,
    const mcu_pin_obj_t *miso, bool half_duplex) {
    if (half_duplex) {
        mp_raise_NotImplementedError(NULL);
    }
    check_pin(clock);
    check_pin(mosi);
    check_pin(miso);

    self->clock = clock;
    self->mosi = mosi;
    self->miso = miso;
    self->sck_mask = 1u << clock->number;
    self->mosi_mask = mosi ? 1u << mosi->number : 0;
    self->miso_mask = miso ? 1u << miso->number : 0;
    self->has_lock = false;

    claim_pin(clock);
    if (mosi) {
        claim_pin(mosi);
    }
    if (miso) {
        claim_pin(miso);
    }
    PROPEL_GPIO_CLEAR_DATA = self->sck_mask;
    if (self->mosi_mask) {
        PROPEL_GPIO_SET_DATA = self->mosi_mask;
    }
    PROPEL_GPIO_DIRECTION = (PROPEL_GPIO_DIRECTION | self->sck_mask | self->mosi_mask) & ~self->miso_mask;

    common_hal_busio_spi_configure(self, 250000, 0, 0, 8);
}

void common_hal_busio_spi_never_reset(busio_spi_obj_t *self) {
    (void)self;
}

bool common_hal_busio_spi_deinited(busio_spi_obj_t *self) {
    return self->clock == NULL;
}

void common_hal_busio_spi_mark_deinit(busio_spi_obj_t *self) {
    self->clock = NULL;
}

void common_hal_busio_spi_deinit(busio_spi_obj_t *self) {
    if (common_hal_busio_spi_deinited(self)) {
        return;
    }
    common_hal_reset_pin(self->clock);
    common_hal_reset_pin(self->mosi);
    common_hal_reset_pin(self->miso);
    self->mosi = NULL;
    self->miso = NULL;
    common_hal_busio_spi_mark_deinit(self);
}

bool common_hal_busio_spi_configure(busio_spi_obj_t *self,
    uint32_t baudrate, uint8_t polarity, uint8_t phase, uint8_t bits) {
    if (bits != 8) {
        return false;
    }
    if (baudrate == 0) {
        baudrate = 1;
    }
    self->baudrate = baudrate;
    self->polarity = polarity;
    self->phase = phase;
    self->bits = bits;
    // Below ~60 CPU clocks per half period the GPIO accesses alone are slower
    // than the requested rate: run as fast as possible.
    uint32_t hp = PROPEL_CLK_HZ / (2 * baudrate);
    self->half_period = hp > 60 ? hp : 0;
    if (polarity) {
        PROPEL_GPIO_SET_DATA = self->sck_mask;
    } else {
        PROPEL_GPIO_CLEAR_DATA = self->sck_mask;
    }
    return true;
}

bool common_hal_busio_spi_try_lock(busio_spi_obj_t *self) {
    if (common_hal_busio_spi_deinited(self) || self->has_lock) {
        return false;
    }
    self->has_lock = true;
    return true;
}

bool common_hal_busio_spi_has_lock(busio_spi_obj_t *self) {
    return self->has_lock;
}

void common_hal_busio_spi_unlock(busio_spi_obj_t *self) {
    self->has_lock = false;
}

uint32_t common_hal_busio_spi_get_frequency(busio_spi_obj_t *self) {
    return self->baudrate;
}

uint8_t common_hal_busio_spi_get_phase(busio_spi_obj_t *self) {
    return self->phase;
}

uint8_t common_hal_busio_spi_get_polarity(busio_spi_obj_t *self) {
    return self->polarity;
}

// Full-speed mode 0 (the SD card case): MOSI changes while SCK is low, the
// device samples on the rising edge; MISO is read while SCK is high.
static void xfer_fast_mode0(busio_spi_obj_t *self, const uint8_t *out, uint8_t fill,
    uint8_t *in, size_t len) {
    volatile uint32_t *set = &PROPEL_GPIO_SET_DATA;
    volatile uint32_t *clr = &PROPEL_GPIO_CLEAR_DATA;
    volatile uint32_t *rd = &PROPEL_GPIO_RD_DATA;
    const uint32_t sck = self->sck_mask;
    const uint32_t mosi = self->mosi_mask;
    const uint32_t miso = self->miso_mask;
    uint32_t last = 0xFFFFFFFF;     // MOSI level last written (0 or mosi)

    for (size_t i = 0; i < len; i++) {
        uint32_t o = out ? out[i] : fill;
        uint32_t r = 0;
        for (int b = 0; b < 8; b++) {
            uint32_t lvl = (o & 0x80) ? mosi : 0;
            if (mosi && lvl != last) {
                if (lvl) {
                    *set = mosi;
                } else {
                    *clr = mosi;
                }
                last = lvl;
            }
            o <<= 1;
            *set = sck;
            r = (r << 1) | ((*rd & miso) ? 1 : 0);
            *clr = sck;
        }
        if (in) {
            in[i] = r;
        }
    }
}

static inline void wait_until(uint64_t t) {
    while (propel_mtime() < t) {
    }
}

static inline void put_mosi(uint32_t mosi, uint32_t bit) {
    if (mosi) {
        if (bit) {
            PROPEL_GPIO_SET_DATA = mosi;
        } else {
            PROPEL_GPIO_CLEAR_DATA = mosi;
        }
    }
}

// Any mode, timed for low baud rates.
static void xfer_slow(busio_spi_obj_t *self, const uint8_t *out, uint8_t fill,
    uint8_t *in, size_t len) {
    const uint32_t sck = self->sck_mask;
    const uint32_t mosi = self->mosi_mask;
    const uint32_t miso = self->miso_mask;
    const uint32_t hp = self->half_period;
    // leading / trailing edge of each clock pulse
    volatile uint32_t *lead = self->polarity ? &PROPEL_GPIO_CLEAR_DATA : &PROPEL_GPIO_SET_DATA;
    volatile uint32_t *trail = self->polarity ? &PROPEL_GPIO_SET_DATA : &PROPEL_GPIO_CLEAR_DATA;
    uint64_t t = propel_mtime();

    for (size_t i = 0; i < len; i++) {
        uint32_t o = out ? out[i] : fill;
        uint32_t r = 0;
        for (int b = 0; b < 8; b++) {
            uint32_t bit = o & 0x80;
            o <<= 1;
            if (self->phase == 0) {
                put_mosi(mosi, bit);
                t += hp;
                wait_until(t);
                *lead = sck;
                r = (r << 1) | ((PROPEL_GPIO_RD_DATA & miso) ? 1 : 0);
                t += hp;
                wait_until(t);
                *trail = sck;
            } else {
                t += hp;
                wait_until(t);
                *lead = sck;
                put_mosi(mosi, bit);
                t += hp;
                wait_until(t);
                *trail = sck;
                r = (r << 1) | ((PROPEL_GPIO_RD_DATA & miso) ? 1 : 0);
            }
        }
        if (in) {
            in[i] = r;
        }
    }
}

static void xfer(busio_spi_obj_t *self, const uint8_t *out, uint8_t fill, uint8_t *in, size_t len) {
    if (self->half_period == 0 && self->polarity == 0 && self->phase == 0) {
        xfer_fast_mode0(self, out, fill, in, len);
    } else {
        xfer_slow(self, out, fill, in, len);
    }
}

bool common_hal_busio_spi_write(busio_spi_obj_t *self, const uint8_t *data, size_t len) {
    if (self->mosi == NULL) {
        mp_raise_ValueError_varg(MP_ERROR_TEXT("No %q pin"), MP_QSTR_mosi);
    }
    xfer(self, data, 0, NULL, len);
    return true;
}

bool common_hal_busio_spi_read(busio_spi_obj_t *self, uint8_t *data, size_t len, uint8_t write_value) {
    if (self->miso == NULL) {
        mp_raise_ValueError_varg(MP_ERROR_TEXT("No %q pin"), MP_QSTR_miso);
    }
    xfer(self, NULL, write_value, data, len);
    return true;
}

bool common_hal_busio_spi_transfer(busio_spi_obj_t *self, const uint8_t *data_out, uint8_t *data_in, size_t len) {
    if (self->mosi == NULL || self->miso == NULL) {
        mp_raise_ValueError_varg(MP_ERROR_TEXT("No %q pin"), self->mosi ? MP_QSTR_miso : MP_QSTR_mosi);
    }
    xfer(self, data_out, 0, data_in, len);
    return true;
}
