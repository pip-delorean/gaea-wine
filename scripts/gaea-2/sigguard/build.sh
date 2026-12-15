#!/usr/bin/env bash
# Build the Wine alternate signal stack guard preload library for Gaea 2.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${1:-$SCRIPT_DIR/dist}"

mkdir -p "$OUT_DIR"
gcc -shared -fPIC -O2 -Wall -Wextra -Werror \
    -o "$OUT_DIR/sigguard.so" "$SCRIPT_DIR/sigguard.c" -ldl

echo "Built $OUT_DIR/sigguard.so"
