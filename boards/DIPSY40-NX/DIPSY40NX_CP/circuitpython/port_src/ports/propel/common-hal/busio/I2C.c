// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
//
// SPDX-License-Identifier: MIT
//
// busio.I2C on the Lattice I2C Controller (i2cm 2.4.1, APB), polled.
// The controller runs whole transactions by itself: address, byte count and
// direction are set in registers, data goes through 16-byte TX/RX FIFOs.
// BYTE_CNT is 8 bits, so one transaction moves at most 255 bytes.
// SCL = clk / (2 * prescaler + 5), prescaler 11 bits.

#include "shared-bindings/busio/I2C.h"
#include "shared-bindings/microcontroller/Pin.h"

#include "py/mperrno.h"
#include "py/runtime.h"

#include "propel_soc.h"

#define I2C_REG(off)        REG32(PROPEL_I2C_BASE + (off))
#define I2C_DATA            I2C_REG(0x00)
#define I2C_ADDR_LO         I2C_REG(0x04)
#define I2C_CONFIG          I2C_REG(0x0C)
#define I2C_BYTE_CNT        I2C_REG(0x10)
#define I2C_MODE            I2C_REG(0x14)
#define I2C_CLK_DIV_LO      I2C_REG(0x18)
#define I2C_INT_STATUS1     I2C_REG(0x1C)
#define I2C_INT_ENABLE1     I2C_REG(0x20)
#define I2C_INT_STATUS2     I2C_REG(0x28)
#define I2C_INT_ENABLE2     I2C_REG(0x2C)
#define I2C_FIFO_STATUS     I2C_REG(0x34)

// CONFIG
#define CFG_RX_FIFO_RESET   0x40
#define CFG_TX_FIFO_RESET   0x20
#define CFG_REPEATED_START  0x08
#define CFG_RESET           0x04
#define CFG_START           0x01
// MODE
#define MODE_ADDR_10BIT     0x20
#define MODE_READ           0x08
#define MODE_CLK_DIV_HI     0x07
// INT_STATUS1
#define ST1_TRANSFER_DONE   0x80
#define ST1_TX_FIFO_FULL    0x20
// INT_STATUS2
#define ST2_NACK            0x08
#define ST2_ERRORS          0x0F
// FIFO_STATUS
#define FIFO_TX_AEMPTY      0x10
#define FIFO_RX_EMPTY       0x01

#define MAX_XFER            255

static void i2c_hw_reset(void) {
    I2C_CONFIG = CFG_RESET | CFG_RX_FIFO_RESET | CFG_TX_FIFO_RESET;
    I2C_CONFIG = 0;
    I2C_INT_STATUS1 = 0xFF;
    I2C_INT_STATUS2 = 0xFF;
}

static uint64_t deadline(busio_i2c_obj_t *self) {
    return propel_mtime() + (uint64_t)self->timeout_ms * (PROPEL_CLK_HZ / 1000);
}

static mp_negative_errno_t fail(int err) {
    i2c_hw_reset();
    return -err;
}

void common_hal_busio_i2c_construct(busio_i2c_obj_t *self,
    const mcu_pin_obj_t *scl, const mcu_pin_obj_t *sda, uint32_t frequency, uint32_t timeout) {
    // The controller is wired to fixed FPGA pins.
    if (scl != &pin_I2C_SCL || sda != &pin_I2C_SDA) {
        raise_ValueError_invalid_pins();
    }
    if (!common_hal_mcu_pin_is_free(scl) || !common_hal_mcu_pin_is_free(sda)) {
        mp_raise_ValueError(MP_ERROR_TEXT("I2C in use"));
    }
    if (frequency == 0) {
        frequency = 100000;
    }
    uint32_t div = PROPEL_I2C_CLK_HZ / frequency;
    uint32_t presc = div > 5 ? (div - 5 + 1) / 2 : 1;   // round to the nearer setting
    if (presc < 1) {
        presc = 1;
    } else if (presc > 2047) {
        presc = 2047;
    }
    self->scl = scl;
    self->sda = sda;
    self->frequency = PROPEL_I2C_CLK_HZ / (2 * presc + 5);
    self->timeout_ms = timeout ? timeout : 255;
    self->has_lock = false;

    I2C_INT_ENABLE1 = 0;            // polled
    I2C_INT_ENABLE2 = 0;
    I2C_MODE = (I2C_MODE & ~(MODE_CLK_DIV_HI | MODE_ADDR_10BIT | MODE_READ)) | ((presc >> 8) & MODE_CLK_DIV_HI);
    I2C_CLK_DIV_LO = presc & 0xFF;
    i2c_hw_reset();

    claim_pin(scl);
    claim_pin(sda);
}

bool common_hal_busio_i2c_deinited(busio_i2c_obj_t *self) {
    return self->sda == NULL;
}

void common_hal_busio_i2c_mark_deinit(busio_i2c_obj_t *self) {
    self->sda = NULL;
}

void common_hal_busio_i2c_deinit(busio_i2c_obj_t *self) {
    if (common_hal_busio_i2c_deinited(self)) {
        return;
    }
    i2c_hw_reset();
    common_hal_reset_pin(self->scl);
    common_hal_reset_pin(self->sda);
    self->scl = NULL;
    common_hal_busio_i2c_mark_deinit(self);
}

bool common_hal_busio_i2c_try_lock(busio_i2c_obj_t *self) {
    if (common_hal_busio_i2c_deinited(self) || self->has_lock) {
        return false;
    }
    self->has_lock = true;
    return true;
}

bool common_hal_busio_i2c_has_lock(busio_i2c_obj_t *self) {
    return self->has_lock;
}

void common_hal_busio_i2c_unlock(busio_i2c_obj_t *self) {
    self->has_lock = false;
}

void common_hal_busio_i2c_never_reset(busio_i2c_obj_t *self) {
    (void)self;
}

static void setup(uint16_t addr, size_t len, bool read) {
    I2C_INT_STATUS1 = 0xFF;
    I2C_INT_STATUS2 = 0xFF;
    I2C_BYTE_CNT = len;
    I2C_ADDR_LO = addr & 0x7F;
    I2C_MODE = read ? (I2C_MODE | MODE_READ) : (I2C_MODE & ~MODE_READ);
}

// Write len bytes; stop=false ends with a repeated start instead of STOP.
static mp_negative_errno_t do_write(busio_i2c_obj_t *self, uint16_t addr,
    const uint8_t *data, size_t len, bool stop) {
    if (len > MAX_XFER) {
        return -MP_EINVAL;
    }
    setup(addr, len, false);
    size_t n = 0;
    while (n < len && !(I2C_INT_STATUS1 & ST1_TX_FIFO_FULL)) {
        I2C_DATA = data[n++];
    }
    I2C_CONFIG = CFG_START | (stop ? 0 : CFG_REPEATED_START);
    uint64_t end = deadline(self);
    for (;;) {
        uint32_t st2 = I2C_INT_STATUS2;
        if (st2 & ST2_ERRORS) {
            return fail((st2 & ST2_NACK) ? MP_ENODEV : MP_EIO);
        }
        if (I2C_INT_STATUS1 & ST1_TRANSFER_DONE) {
            // A NACK can be flagged together with "done".
            st2 = I2C_INT_STATUS2;
            if (st2 & ST2_ERRORS) {
                return fail((st2 & ST2_NACK) ? MP_ENODEV : MP_EIO);
            }
            return 0;
        }
        if (n < len && (I2C_FIFO_STATUS & FIFO_TX_AEMPTY)) {
            I2C_DATA = data[n++];
        }
        if (propel_mtime() > end) {
            return fail(MP_ETIMEDOUT);
        }
    }
}

static mp_negative_errno_t do_read(busio_i2c_obj_t *self, uint16_t addr, uint8_t *data, size_t len) {
    if (len > MAX_XFER) {
        return -MP_EINVAL;
    }
    setup(addr, len, true);
    I2C_CONFIG = CFG_START;
    size_t n = 0;
    uint64_t end = deadline(self);
    while (n < len) {
        if (!(I2C_FIFO_STATUS & FIFO_RX_EMPTY)) {
            data[n++] = I2C_DATA & 0xFF;
            continue;
        }
        uint32_t st2 = I2C_INT_STATUS2;
        if (st2 & ST2_ERRORS) {
            return fail((st2 & ST2_NACK) ? MP_ENODEV : MP_EIO);
        }
        if (propel_mtime() > end) {
            return fail(MP_ETIMEDOUT);
        }
    }
    // Let the controller finish the STOP before the next transaction.
    while (!(I2C_INT_STATUS1 & ST1_TRANSFER_DONE) && propel_mtime() <= end) {
    }
    return 0;
}

bool common_hal_busio_i2c_probe(busio_i2c_obj_t *self, uint8_t addr) {
    // A 1-byte read: the controller has no address-only transaction.
    uint8_t dummy;
    return do_read(self, addr, &dummy, 1) == 0;
}

mp_negative_errno_t common_hal_busio_i2c_write(busio_i2c_obj_t *self, uint16_t addr,
    const uint8_t *data, size_t len) {
    if (len == 0) {
        return common_hal_busio_i2c_probe(self, addr) ? 0 : -MP_ENODEV;
    }
    return do_write(self, addr, data, len, true);
}

mp_negative_errno_t common_hal_busio_i2c_read(busio_i2c_obj_t *self, uint16_t addr,
    uint8_t *data, size_t len) {
    if (len == 0) {
        return 0;
    }
    return do_read(self, addr, data, len);
}

mp_negative_errno_t common_hal_busio_i2c_write_read(busio_i2c_obj_t *self, uint16_t addr,
    uint8_t *out_data, size_t out_len, uint8_t *in_data, size_t in_len) {
    if (out_len == 0) {
        return common_hal_busio_i2c_read(self, addr, in_data, in_len);
    }
    mp_negative_errno_t r = do_write(self, addr, out_data, out_len, in_len == 0);
    if (r != 0 || in_len == 0) {
        return r;
    }
    return do_read(self, addr, in_data, in_len);
}
