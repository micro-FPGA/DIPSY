#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Report size, key symbols and M-extension usage of the built firmware.
export PATH="$HOME/cp/xpack/xpack-riscv-none-elf-gcc-15.2.0-1/bin:$PATH"
cd "$(dirname "$0")/../build-dipsy40nx" || exit 1
riscv-none-elf-size firmware.elf
ls -l firmware.bin firmware.mem
head -3 firmware.mem
riscv-none-elf-nm firmware.elf | grep -E ' (_start|_etext|_ebss|_estack|trap_entry|__global_pointer\$)$'
echo "mul/div instructions: $(riscv-none-elf-objdump -d firmware.elf | grep -cE '\s(mul|mulh|mulhu|div|divu|rem|remu)\s')"
riscv-none-elf-objdump -d firmware.elf | head -12 | tail -5
