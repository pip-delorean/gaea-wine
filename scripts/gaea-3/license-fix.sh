#!/usr/bin/env bash
# Fix the Gaea 3 license window crash by installing Wine's builtin x86_64
# wminet_utils.dll and the .NETFramework InstallRoot registry value.
#
# Usage: ./license-fix.sh [wine-prefix-root]
# Env: WINEPREFIX, WINE_BIN (default: wine), WMINET_DLL (override builtin path)
set -euo pipefail

PREFIX="${1:-${WINEPREFIX:-$HOME/Games/Heroic/Prefixes/Gaea 3.0}}"
WINE_BIN="${WINE_BIN:-wine}"
WMINET_DLL="${WMINET_DLL:-}"

if [ ! -d "$PREFIX/drive_c" ]; then
    echo "Wine prefix not found at $PREFIX (expected $PREFIX/drive_c)." >&2
    exit 1
fi

if [ -z "$WMINET_DLL" ]; then
    for candidate in \
        /usr/lib/wine/x86_64-windows/wminet_utils.dll \
        /usr/lib64/wine/x86_64-windows/wminet_utils.dll; do
        if [ -f "$candidate" ]; then
            WMINET_DLL="$candidate"
            break
        fi
    done
fi

if [ ! -f "$WMINET_DLL" ]; then
    echo "wminet_utils.dll not found; install the host wine package or set WMINET_DLL." >&2
    exit 1
fi

DEST_DIR="$PREFIX/drive_c/windows/Microsoft.NET/Framework64/v4.0.30319"
mkdir -p "$DEST_DIR"
install -m 0644 "$WMINET_DLL" "$DEST_DIR/wminet_utils.dll"

export WINEPREFIX="$PREFIX"
export WINEDEBUG="${WINEDEBUG:--all}"
unset DOTNET_ROOT DOTNET_CLI_HOME NUGET_PACKAGES

"$WINE_BIN" reg add 'HKLM\Software\Microsoft\.NETFramework' \
    /v InstallRoot /t REG_SZ /d 'C:\windows\Microsoft.NET\Framework64\' /f >/dev/null

echo "Installed wminet_utils.dll and set .NETFramework InstallRoot in $PREFIX"
