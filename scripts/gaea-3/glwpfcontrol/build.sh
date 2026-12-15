#!/usr/bin/env bash
# Build GLWpfControl.dll from upstream tag 4.3.6 with the copy-mode fallback
# patch, using metadatas matching the DLL shipped with Gaea 3.0.
#
# Usage: ./build.sh [output-dir]
# Env: WORK_DIR (upstream checkout), DOTNET_BIN (default: dotnet)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${1:-$SCRIPT_DIR/dist}"
WORK_DIR="${WORK_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/gaea-wine/GLWpfControl-4.3.6}"
DOTNET_BIN="${DOTNET_BIN:-dotnet}"
PATCH_FILE="$SCRIPT_DIR/glwpfcontrol-copy-fallback.patch"

if ! "$DOTNET_BIN" --list-sdks | grep -q .; then
    echo "A .NET SDK is required (install dotnet-sdk or set DOTNET_BIN)." >&2
    exit 1
fi

if [ ! -d "$WORK_DIR/.git" ]; then
    mkdir -p "$(dirname "$WORK_DIR")"
    git clone --depth 1 --branch 4.3.6 https://github.com/opentk/GLWpfControl.git "$WORK_DIR"
fi

git -C "$WORK_DIR" checkout --quiet --force 4.3.6
git -C "$WORK_DIR" reset --hard --quiet 4.3.6
git -C "$WORK_DIR" clean -fdq
git -C "$WORK_DIR" apply "$PATCH_FILE"

mkdir -p "$OUT_DIR"
export DOTNET_CLI_TELEMETRY_OPTOUT=1

"$DOTNET_BIN" build "$WORK_DIR/src/GLWpfControl/GLWpfControl.csproj" \
    -c Release -o "$OUT_DIR" \
    -p:EnableWindowsTargeting=true \
    -p:GenerateAssemblyInfo=true \
    -p:Version=4.3.6 -p:AssemblyVersion=4.3.6.0 -p:FileVersion=4.3.6 \
    -p:AssemblyTitle=GLWpfControl -p:Product=OpenTK.GLWpfControl \
    -p:Description='A native WPF control for OpenTK 4.X.'

echo "Built $OUT_DIR/GLWpfControl.dll"
