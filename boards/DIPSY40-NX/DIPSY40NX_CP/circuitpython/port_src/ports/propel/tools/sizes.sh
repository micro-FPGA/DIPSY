#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Per-object code size (text+rodata) of the firmware, largest first, grouped by directory.
export PATH="$HOME/cp/xpack/xpack-riscv-none-elf-gcc-15.2.0-1/bin:$PATH"
cd "$(dirname "$0")/../build-dipsy40nx" || exit 1
riscv-none-elf-nm --size-sort -S firmware.elf | awk '{s[$4]=strtonum("0x"$2)} END{}' >/dev/null
# group sections from the map file: lines " .text.foo  0xADDR 0xSIZE path/obj.o"
awk '
/^ \.(text|rodata|srodata)/ { if (NF>=4) {sz=strtonum($3); f=$4} else {getline; sz=strtonum($2); f=$3}
  n=split(f,p,"/"); d=(n>1)?p[1]"/"p[2]:f; if (f ~ /\.a\(/) d=f; sub(/\(.*/,"",d); tot[d]+=sz; obj[f]+=sz }
END { for (d in tot) printf "%7d %s\n", tot[d], d | "sort -rn | head -25"; close("sort -rn | head -25");
      print "--- objects"; for (o in obj) printf "%7d %s\n", obj[o], o | "sort -rn | head -40" }
' firmware.elf.map
