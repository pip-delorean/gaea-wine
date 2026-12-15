#!/usr/bin/env bash
# Remove the Gaea 2 3D viewport DPI compatibility flag.
#
# Usage: ./revert.sh [wine-prefix-root]
# Env: WINEPREFIX, WINE_BIN (default: wine)
set -euo pipefail

PREFIX="${1:-${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 2.0}}"
WINE_BIN="${WINE_BIN:-wine}"

export WINEPREFIX="$PREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-winemenubuilder.exe=d}"

"$WINE_BIN" reg delete 'HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers' \
    /v 'gaea.viewport.exe' /f >/dev/null 2>&1 || true

echo "Removed 3D viewport DPI compatibility flag from $PREFIX"
