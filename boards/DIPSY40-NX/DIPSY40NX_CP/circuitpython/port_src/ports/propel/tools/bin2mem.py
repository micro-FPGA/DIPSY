#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Convert a flat binary into Propel/Radiant .mem files: one 32-bit
# little-endian word per line, 8 hex digits.
#
#   bin2mem.py firmware.bin firmware.mem
#       whole image in one file
#   bin2mem.py firmware.bin firmware.mem 0x20000
#       also writes firmware_0.mem (bytes 0..0x1FFFF, e.g. LRAM at 0x0) and
#       firmware_1.mem (the rest, e.g. EBR at 0x20000), each padded to full size
#       when a second size is given: bin2mem.py in out 0x20000 0x20000
import os
import struct
import sys


def write_mem(path, data, size=None):
    if size is not None:
        data = data + b"\0" * (size - len(data))
    data += b"\0" * (-len(data) % 4)
    words = struct.unpack("<%dI" % (len(data) // 4), data)
    with open(path, "w") as f:
        for w in words:
            f.write("%08X\n" % w)


data = open(sys.argv[1], "rb").read()
write_mem(sys.argv[2], data)

if len(sys.argv) > 3:
    split = int(sys.argv[3], 0)
    size1 = int(sys.argv[4], 0) if len(sys.argv) > 4 else None
    if size1 is not None and len(data) > split + size1:
        sys.exit("image (%d bytes) does not fit in 0x%x + 0x%x" % (len(data), split, size1))
    base = os.path.splitext(sys.argv[2])[0]
    write_mem(base + "_0.mem", data[:split], split)
    write_mem(base + "_1.mem", data[split:], size1)
