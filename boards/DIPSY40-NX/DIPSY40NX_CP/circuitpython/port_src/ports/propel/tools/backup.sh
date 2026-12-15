#!/bin/bash
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
#
# SPDX-License-Identifier: MIT

# Copy the port source (plus changes to upstream files) into the Propel
# project so it can be committed to SVN. Override with PROPEL_PROJECT=/mnt/b/...
set -e
SRC="$(cd "$(dirname "$0")/../../.." && pwd)"
DEST="${PROPEL_PROJECT:-/mnt/b/SVN/cores/lattice/Propel/26.1.1/DIPSY40NX_CP}/circuitpython/port_src"
mkdir -p "$DEST/ports" "$DEST/supervisor/stub"
rsync -a --delete --exclude 'build-*' "$SRC/ports/propel/" "$DEST/ports/propel/"
cp "$SRC/supervisor/stub/filesystem.c" "$DEST/supervisor/stub/filesystem.c"
cd "$SRC"
git diff -- . ':(exclude)ports/propel' > "$DEST/upstream-changes.patch"
echo "CircuitPython $(git describe --tags) $(git rev-parse --short HEAD)" > "$DEST/BASE_VERSION.txt"
echo "backup: $(find "$DEST" -type f | wc -l) files in $DEST"
