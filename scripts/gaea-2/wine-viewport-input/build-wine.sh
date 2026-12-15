#!/usr/bin/env bash
# Build Wine 11.23 with the Gaea 2 viewport focus/raw-input patch.
#
# Usage: ./build-wine.sh
# Env: WINE_VERSION (default: 11.23), SRC_DIR, OUT_DIR, JOBS
#
# Output: $OUT_DIR/bin/wine and $OUT_DIR/bin/wineserver
# Default OUT_DIR: ~/.local/share/gaea-wine/wine-11.23-viewport-input
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WINE_VERSION="${WINE_VERSION:-11.23}"
CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/gaea-wine"
SRC_DIR="${SRC_DIR:-$CACHE_DIR/wine-$WINE_VERSION}"
OUT_DIR="${OUT_DIR:-${XDG_DATA_HOME:-$HOME/.local/share}/gaea-wine/wine-${WINE_VERSION}-viewport-input}"
JOBS="${JOBS:-$(nproc)}"
PATCH_FILE="$SCRIPT_DIR/wine-11.23-viewport-input.patch"

if [ "$WINE_VERSION" != "11.23" ]; then
    echo "This patch is written for Wine 11.23; got WINE_VERSION=$WINE_VERSION." >&2
    exit 1
fi

if [ ! -f "$SRC_DIR/configure" ]; then
    archive="$CACHE_DIR/wine-$WINE_VERSION.tar.xz"
    mkdir -p "$CACHE_DIR" "$(dirname "$SRC_DIR")"
    if [ ! -f "$archive" ]; then
        echo "Downloading Wine $WINE_VERSION source..."
        curl -fL "https://dl.winehq.org/wine/source/11.x/wine-$WINE_VERSION.tar.xz" -o "$archive"
    fi
    tar -xJf "$archive" -C "$(dirname "$SRC_DIR")"
fi

if [ ! -f "$SRC_DIR/configure" ]; then
    echo "Wine $WINE_VERSION source not found at $SRC_DIR" >&2
    exit 1
fi

if ! grep -q 'maybe_focus_rawinput_target' "$SRC_DIR/dlls/win32u/rawinput.c"; then
    echo "Applying viewport input patch to $SRC_DIR..."
    patch -d "$SRC_DIR" -p1 < "$PATCH_FILE"
fi

mkdir -p "$OUT_DIR"
cd "$OUT_DIR"

if [ ! -f Makefile ]; then
    "$SRC_DIR/configure" --enable-archs=x86_64 --disable-tests
fi

make -j"$JOBS"

mkdir -p bin
ln -sfn ../tools/wine/wine bin/wine
ln -sfn ../server/wineserver bin/wineserver

echo "Built patched Wine $WINE_VERSION in $OUT_DIR"
echo "Use $OUT_DIR/bin/wine and $OUT_DIR/bin/wineserver in Heroic."
