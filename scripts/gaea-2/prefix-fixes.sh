#!/usr/bin/env bash
# Apply Gaea 2 Wine prefix compatibility settings:
# - Wine font replacements for readable WPF text
# - Disable WPF hardware acceleration
# - Force Wine's builtin OpenCL and disable NVIDIA helper DLLs for Gaea.Nv.exe
#
# Usage: ./prefix-fixes.sh [wine-prefix-root]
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

reg_add() {
    "$WINE_BIN" reg add "$@" >/dev/null
}

reg_add 'HKCU\Software\Microsoft\Avalon.Graphics' \
    /v DisableHWAcceleration /t REG_DWORD /d 1 /f

reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Ebrima' /t REG_SZ /d 'DejaVu Sans' /f
reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Palatino Linotype' /t REG_SZ /d 'Times New Roman' /f
reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Segoe UI' /t REG_SZ /d 'Times New Roman' /f
reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Segoe UI Semibold' /t REG_SZ /d 'Times New Roman' /f
reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Segoe UI Symbol' /t REG_SZ /d 'DejaVu Sans' /f
reg_add 'HKCU\Software\Wine\Fonts\Replacements' /v 'Verdana' /t REG_SZ /d 'Arial' /f

reg_add 'HKCU\Software\Wine\DllOverrides' /v opencl /t REG_SZ /d builtin /f
reg_add 'HKCU\Software\Wine\AppDefaults\Gaea.Nv.exe\DllOverrides' /v nvapi /t REG_SZ /d disabled /f
reg_add 'HKCU\Software\Wine\AppDefaults\Gaea.Nv.exe\DllOverrides' /v nvapi64 /t REG_SZ /d disabled /f
reg_add 'HKCU\Software\Wine\AppDefaults\Gaea.Nv.exe\DllOverrides' /v nvofapi64 /t REG_SZ /d disabled /f

echo "Applied Gaea 2 prefix compatibility settings to $PREFIX"
