#!/usr/bin/env bash
# Build script for hardware-accelerated ARMv8 AES-CE + PMULL (`B6`) Pure-Taut TLS 1.3 server.
# Requires next-gen `tautc` (>= 3f085787 with MIR AES/CLMUL intrinsics) + `kova` (>= ad5ff4c).
# Default pinned `taut_net/` keeps 100% compatibility with `taut v0.8.0 + kova v1.4.0` in CI.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TAUTC_BIN="${TAUTC_BIN:-tautc}"
OUT_BIN="${OUT_BIN:-$SCRIPT_DIR/build/taut_net_hw_aes}"
mkdir -p "$(dirname "$OUT_BIN")"

"$TAUTC_BIN" build --skip-verify --opt O3 --no-cache -o "$OUT_BIN" "$SCRIPT_DIR"
echo "Built hardware AES-CE + PMULL server: $OUT_BIN"
