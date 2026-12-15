# i2cdetect for the DIPSY-40NX: scan the I2C bus and print a Linux i2cdetect
# style table.
#
# Upload and run:   python cpput.py i2cdetect.py /code.py
# Or keep it as a tool and run it from the REPL:
#     python cpput.py i2cdetect.py /lib/i2cdetect.py
#     >>> import i2cdetect
#     >>> i2cdetect.run()               # 100 kHz
#     >>> i2cdetect.run(400000)         # 400 kHz
#
# I2C pins: SCL = FPGA pin E10, SDA = FPGA pin B10 (board.SCL / board.SDA).
# The bus needs pull-up resistors on SCL and SDA.
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
# SPDX-License-Identifier: MIT

import time

import board
import busio


def run(frequency=100000, first=0x03, last=0x77):
    """Scan addresses first..last and print the table. Returns the list found."""
    try:
        i2c = busio.I2C(board.SCL, board.SDA, frequency=frequency)
    except ValueError as e:
        print("I2C not available:", e)
        return []
    while not i2c.try_lock():
        pass
    try:
        presc = max(1, min(2047, (18000000 // frequency - 5 + 1) // 2))
        print("I2C scan at %d Hz (SCL=E10, SDA=B10)" % (18000000 // (2 * presc + 5)))
        print("     " + " ".join("%2x" % c for c in range(16)))
        found = []
        errors = {}
        t0 = time.monotonic()
        for row in range(0, 0x80, 0x10):
            line = "%02x: " % row
            for col in range(16):
                addr = row + col
                if addr < first or addr > last:
                    line += "   "
                    continue
                try:
                    i2c.writeto(addr, b"")          # probe: 1-byte read on this port
                    line += "%02x " % addr
                    found.append(addr)
                except OSError as e:
                    code = e.args[0] if e.args else 0
                    if code == 19:                  # ENODEV: no ACK, nothing there
                        line += "-- "
                    else:                           # timeout or bus error
                        line += "XX "
                        errors[code] = errors.get(code, 0) + 1
            print(line.rstrip())
        dt = time.monotonic() - t0
    finally:
        i2c.unlock()
        i2c.deinit()

    print()
    if found:
        print("%d device(s): %s" % (len(found), ", ".join("0x%02X" % a for a in found)))
    else:
        print("No devices found.")
    if errors:
        print("Bus errors (XX):", ", ".join("errno %d x%d" % kv for kv in errors.items()))
        print("Check the pull-up resistors on SCL/SDA and the wiring.")
    print("Scan took %.0f ms" % (dt * 1000))
    return found


if __name__ == "__main__":
    run()
