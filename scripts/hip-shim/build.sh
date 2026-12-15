#!/usr/bin/env bash
# Build the Wine HIP forwarding shims for Gaea 2 (amdhip64_6) and Gaea 3
# (amdhip64_7). Both forward to the host ROCm HIP runtime.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DIST="${DIST:-$SCRIPT_DIR/dist}"
PE_DIR="$DIST/x86_64-windows"
UNIX_DIR="$DIST/x86_64-unix"
ROCM_LIB="${ROCM_LIB:-/opt/rocm/lib}"

if [ ! -e "$ROCM_LIB/libamdhip64.so" ]; then
    echo "ROCm HIP runtime not found at $ROCM_LIB/libamdhip64.so" >&2
    echo "Install Arch package hip-runtime-amd (or set ROCM_LIB)." >&2
    exit 1
fi

mkdir -p "$PE_DIR" "$UNIX_DIR"

# Host libraries needed by /opt/rocm/lib/libamdhip64.so.7 that the Steam
# Runtime (pressure-vessel) used by Heroic/umu lacks. They are resolved next
# to the Unix shim through an $ORIGIN RPATH.
for lib in libfmt.so.12 libglog.so.2 libnuma.so.1 libgflags.so.2.2; do
    src=""
    for dir in /usr/lib /usr/lib64; do
        if [ -e "$dir/$lib" ]; then
            src="$dir/$lib"
            break
        fi
    done
    if [ -z "$src" ]; then
        echo "Missing host library $lib (install the ROCm runtime dependencies)." >&2
        exit 1
    fi
    cp -L "$src" "$UNIX_DIR/$lib"
done

for version in 6 7; do
    gcc -O2 -fPIC -shared -Wall -Wextra \
        -I"$SCRIPT_DIR" \
        "$SCRIPT_DIR/hip_shim_unix.c" \
        -L"$UNIX_DIR" -Wl,--disable-new-dtags,-rpath,'$ORIGIN:/opt/rocm/lib' \
        -l:libfmt.so.12 -L"$ROCM_LIB" -lamdhip64 \
        -o "$UNIX_DIR/amdhip64_${version}.so"

    x86_64-w64-mingw32-gcc -O2 -shared -Wall -Wextra \
        -I"$SCRIPT_DIR" \
        -I/usr/include/wine/windows -I/usr/include/wine \
        "$SCRIPT_DIR/hip_shim_pe.c" \
        -o "$PE_DIR/amdhip64_${version}.dll" \
        -L/usr/lib/wine/x86_64-windows -lwinecrt0 -lntdll -lkernel32

    winebuild --builtin "$PE_DIR/amdhip64_${version}.dll"
done

echo "Built shims in $DIST"
echo "Use WINEDLLPATH=$DIST for both Gaea 2.0 and Gaea 3.0."
