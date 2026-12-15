#!/usr/bin/env bash
# Launch Gaea 3's Build Runner for a terrain project, with the AdaptiveCpp JIT
# cache collision workaround and the GPU HIP shim environment.
#
# Usage: ./run-build-runner.sh <terrain-Z-path>
# Then click Execute Build in the Build Runner window.
#
# Env: WINEPREFIX, WINE_BIN, PROTON_DIR, GAEA_DIR (Unix path to the Gaea 3 install)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
PREFIX="${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 3.0}"
GAEA_DIR="${GAEA_DIR:-$PREFIX/drive_c/Program Files/QuadSpinner/Gaea 3}"
PROTON_DIR="${PROTON_DIR:-$HOME/.local/share/Steam/compatibilitytools.d/GE-Proton11-7-x86_64}"

if [ -z "${WINE_BIN:-}" ]; then
    if [ -x "$PROTON_DIR/files/bin/wine" ]; then
        WINE_BIN="$PROTON_DIR/files/bin/wine"
    else
        WINE_BIN="wine"
    fi
fi

if [ "$#" -lt 1 ]; then
    echo "Usage: $0 <terrain-Z-path>" >&2
    exit 1
fi

export WINEPREFIX="$PREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
export ACPP_RT_NO_JIT_CACHE_POPULATION="${ACPP_RT_NO_JIT_CACHE_POPULATION:-1}"
export WINEDLLPATH="$ROOT/scripts/hip-shim/dist${WINEDLLPATH:+:$WINEDLLPATH}"
unset DOTNET_ROOT DOTNET_CLI_HOME NUGET_PACKAGES

exec "$WINE_BIN" "$GAEA_DIR/Gaea.exe" -build "$@"
