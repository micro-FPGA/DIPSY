#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Build CircuitPython for the DIPSY-40NX Propel SoC.
# Usage: tools/build.sh [make args...]
set -e
export PATH="$HOME/cp/xpack/xpack-riscv-none-elf-gcc-15.2.0-1/bin:$PATH"
cd "$(dirname "$0")/.."
make BOARD=dipsy40nx -j"$(nproc)" "$@"
