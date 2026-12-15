#!/usr/bin/env bash
# Install the locally built GLWpfControl.dll into a Gaea 3 install.
# A backup of the original is kept as GLWpfControl.dll.orig beside it.
#
# Usage: ./install.sh [wine-prefix-root-or-gaea-dir] [built-dll]
# Env: WINEPREFIX
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET="${1:-${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 3.0}}"
DLL="${2:-$SCRIPT_DIR/dist/GLWpfControl.dll}"

if [ -d "$TARGET/drive_c" ]; then
    GAEA_DIR="$TARGET/drive_c/Program Files/QuadSpinner/Gaea 3"
elif [ -f "$TARGET/Gaea.exe" ]; then
    GAEA_DIR="$TARGET"
else
    echo "Could not find Gaea 3 under $TARGET" >&2
    exit 1
fi

if [ ! -f "$DLL" ]; then
    echo "Missing $DLL; run $SCRIPT_DIR/build.sh first." >&2
    exit 1
fi
if [ ! -f "$GAEA_DIR/GLWpfControl.dll" ]; then
    echo "Missing $GAEA_DIR/GLWpfControl.dll" >&2
    exit 1
fi

if [ ! -f "$GAEA_DIR/GLWpfControl.dll.orig" ]; then
    cp -p "$GAEA_DIR/GLWpfControl.dll" "$GAEA_DIR/GLWpfControl.dll.orig"
fi

install -m 0644 "$DLL" "$GAEA_DIR/GLWpfControl.dll"
echo "Installed $DLL to $GAEA_DIR/GLWpfControl.dll"
echo "Original backup: $GAEA_DIR/GLWpfControl.dll.orig"
