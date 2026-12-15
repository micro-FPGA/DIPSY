#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Disassemble one function of the firmware: tools/dis.sh <function>
X="$HOME/cp/xpack/xpack-riscv-none-elf-gcc-15.2.0-1/bin/riscv-none-elf"
cd "$(dirname "$0")/../build-dipsy40nx" || exit 1
for f in "$@"; do
    "$X-objdump" -d --no-show-raw-insn firmware.elf --disassemble="$f" | sed -n '7,200p'
done
