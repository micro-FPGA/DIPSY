#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Clean build; prints only diagnostics and the size summary.
cd "$(dirname "$0")/.."
rm -rf build-dipsy40nx
bash tools/build.sh > build-dipsy40nx.log 2>&1
rc=$?
grep -E "error|warning:|Error|undefined|overflow" build-dipsy40nx.log | head -40
tail -n 8 build-dipsy40nx.log
echo "rc=$rc"
