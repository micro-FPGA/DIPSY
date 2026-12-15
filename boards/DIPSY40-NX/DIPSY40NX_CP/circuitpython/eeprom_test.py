# Test the I2C EEPROM slave (rtl/i2c_eeprom_slave.v, address 0x50) over the
# I2C loopback. Upload and run:  python cpput.py eeprom_test.py /code.py
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
# SPDX-License-Identifier: MIT

import board
import busio

ADDR = 0x50


def read(i2c, start, n):
    buf = bytearray(n)
    i2c.writeto_then_readfrom(ADDR, bytes([start]), buf)
    return buf


def run(frequency=100000):
    i2c = busio.I2C(board.SCL, board.SDA, frequency=frequency)
    while not i2c.try_lock():
        pass
    errors = 0
    try:
        print("scan:", [hex(a) for a in i2c.scan()])

        # After FPGA configuration byte n = n; this changes once you write.
        print("bytes 0x00..0x0F:", " ".join("%02X" % b for b in read(i2c, 0x00, 16)))

        # Write 16 bytes at 0x40, read them back.
        pattern = bytes((0xA5 ^ (i * 17)) & 0xFF for i in range(16))
        i2c.writeto(ADDR, bytes([0x40]) + pattern)
        back = read(i2c, 0x40, 16)
        if back == pattern:
            print("write/read 16 bytes at 0x40: OK")
        else:
            errors += 1
            print("write/read 16 bytes at 0x40: FAIL")
            print("  wrote", " ".join("%02X" % b for b in pattern))
            print("  read ", " ".join("%02X" % b for b in back))

        # Read the whole 256 bytes in one transfer would be 256 > 255 bytes,
        # so read it in two halves.
        full = read(i2c, 0x00, 128) + read(i2c, 0x80, 128)
        print("read all 256 bytes: OK (%d bytes)" % len(full))

        # Wrong address must fail.
        try:
            i2c.writeto(0x51, b"\x00")
            errors += 1
            print("address 0x51 answered: FAIL")
        except OSError as e:
            print("address 0x51 not answering: OK (errno %d)" % e.args[0])
    finally:
        i2c.unlock()
        i2c.deinit()
    print("EEPROM TEST", "PASSED" if errors == 0 else "FAILED (%d)" % errors)


if __name__ == "__main__":
    run(100000)
    run(400000)
