#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Copy the built firmware into the Propel SoC project, where the two
# preloaded memories (system0 = LRAM, system0_0 = EBR) read it from.
# After this: Generate in Propel Builder, rerun Radiant from synthesis, program.
# Override the destination with PROPEL_PROJECT=/mnt/b/... if needed.
set -e
cd "$(dirname "$0")/.."
DEST="${PROPEL_PROJECT:-/mnt/b/SVN/cores/lattice/Propel/26.1.1/DIPSY40NX_CP}/circuitpython"
B=build-dipsy40nx
[ -d "$DEST" ] || { echo "deploy: $DEST not found (is B: mounted in WSL?)"; exit 1; }
cp "$B/firmware_0.mem" "$DEST/cp_lram.mem"
cp "$B/firmware_1.mem" "$DEST/cp_ebr.mem"
cp "$B/firmware.elf"   "$DEST/firmware.elf"
ls -l "$DEST"
