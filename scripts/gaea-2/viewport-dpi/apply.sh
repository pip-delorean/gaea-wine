#!/usr/bin/env bash
# Let Gaea.Viewport.exe embed into the WPF Gaea window under Wine by matching
# its DPI awareness to the main process. Restart Gaea after applying.
#
# Usage: ./apply.sh [wine-prefix-root]
# Env: WINEPREFIX, WINE_BIN (default: wine)
set -euo pipefail

PREFIX="${1:-${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 2.0}}"
WINE_BIN="${WINE_BIN:-wine}"

if [ ! -d "$PREFIX/drive_c" ]; then
    echo "Wine prefix not found at $PREFIX (expected $PREFIX/drive_c)." >&2
    exit 1
fi

export WINEPREFIX="$PREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-winemenubuilder.exe=d}"

"$WINE_BIN" reg add 'HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers' \
    /v 'gaea.viewport.exe' /t REG_SZ /d '~ HIGHDPIAWARE' /f >/dev/null

echo "Applied 3D viewport DPI compatibility flag to $PREFIX"
