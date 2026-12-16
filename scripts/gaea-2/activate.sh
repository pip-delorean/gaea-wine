#!/usr/bin/env bash
# Activate Gaea 2.0 with a license key through Gaea.exe's CLI, using the
# Gaea 2 Wine environment (HIP shim, signal guard, and DXVK variables).
#
# Usage: ./activate.sh <license-key>
# Env: WINEPREFIX, WINE_BIN, GAEA_DIR (Unix path to the Gaea 2 install)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
PREFIX="${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 2.0}"
GAEA_DIR="${GAEA_DIR:-$PREFIX/drive_c/Program Files/QuadSpinner/Gaea 2}"
DEFAULT_WINE="${XDG_DATA_HOME:-$HOME/.local/share}/gaea-wine/wine-11.23-viewport-input/bin/wine"

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 <license-key>" >&2
    exit 1
fi

KEY="$1"

if [ -z "${WINE_BIN:-}" ]; then
    if [ -x "$DEFAULT_WINE" ]; then
        WINE_BIN="$DEFAULT_WINE"
    else
        WINE_BIN="wine"
    fi
fi

SHIM_DIST="$ROOT/scripts/hip-shim/dist"
SIGGUARD="$ROOT/scripts/gaea-2/sigguard/dist/sigguard.so"

if [ ! -f "$GAEA_DIR/Gaea.exe" ]; then
    echo "Gaea.exe not found at $GAEA_DIR/Gaea.exe (set GAEA_DIR or WINEPREFIX)." >&2
    exit 1
fi
if [ ! -f "$SHIM_DIST/x86_64-unix/amdhip64_6.so" ]; then
    echo "Missing HIP shim; run $ROOT/scripts/hip-shim/build.sh first." >&2
    exit 1
fi
if [ ! -f "$SIGGUARD" ]; then
    echo "Missing signal guard; run $ROOT/scripts/gaea-2/sigguard/build.sh first." >&2
    exit 1
fi

export WINEPREFIX="$PREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLPATH="$SHIM_DIST${WINEDLLPATH:+:$WINEDLLPATH}"
export LD_PRELOAD="$SIGGUARD${LD_PRELOAD:+:$LD_PRELOAD}"
export DXVK_ENABLE_NVAPI=1
export DXVK_NVAPI_ALLOW_OTHER_DRIVERS=1
unset DOTNET_ROOT DOTNET_CLI_HOME NUGET_PACKAGES

exec "$WINE_BIN" "$GAEA_DIR/Gaea.exe" -activate "$KEY"
