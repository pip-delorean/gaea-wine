#!/usr/bin/env bash
# Install a built HIP shim PE into a Gaea Wine prefix.
#
# Usage: ./install.sh <6|7> [wine-prefix-root]
# Gaea 2.0 uses amdhip64_6.dll; Gaea 3.0 uses amdhip64_7.dll.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

case "${1:-}" in
    6) VERSION="6"; RELEASE="2.0" ;;
    7) VERSION="7"; RELEASE="3.0" ;;
    *)
        echo "Usage: $0 <6|7> [wine-prefix-root]" >&2
        exit 1
        ;;
esac

PREFIX="${2:-${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea ${RELEASE}}}"
SRC="$SCRIPT_DIR/dist/x86_64-windows/amdhip64_${VERSION}.dll"
DEST_DIR="$PREFIX/drive_c/windows/system32"

if [ ! -f "$SRC" ]; then
    echo "Missing $SRC; run $SCRIPT_DIR/build.sh first." >&2
    exit 1
fi
if [ ! -d "$DEST_DIR" ]; then
    echo "Wine prefix not found at $PREFIX (expected $DEST_DIR)." >&2
    exit 1
fi

install -m 0644 "$SRC" "$DEST_DIR/amdhip64_${VERSION}.dll"
echo "Installed $DEST_DIR/amdhip64_${VERSION}.dll"
echo "Set WINEDLLPATH=$SCRIPT_DIR/dist in Heroic's per-game environment."
