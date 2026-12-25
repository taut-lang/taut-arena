#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${DIR}/build"
mkdir -p "${OUT_DIR}"

TAUTC="${TAUTC_BIN:-tautc}"

echo "=== 1. Formal verification (tautc check) ==="
"${TAUTC}" check --allow-partial-coverage --json "${DIR}/todo.taut" > "${OUT_DIR}/todo_check.json"

echo "=== 2. Build Convex Wasm32 artifact (tautc + Kova wasm32 -O3) ==="
"${TAUTC}" build --allow-partial-coverage \
  --target wasm32 --opt O3 --no-runtime --lib obj \
  -o "${OUT_DIR}/todo.wasm" "${DIR}/todo.taut"

if command -v wasm-tools >/dev/null 2>&1; then
  wasm-tools validate "${OUT_DIR}/todo.wasm"
fi

echo "=== 3. Build wasmvm benchmark harness (wasm32 -O3) ==="
"${TAUTC}" build --allow-partial-coverage \
  --target wasm32 --opt O3 --no-runtime --lib obj \
  -o "${OUT_DIR}/wasmvm_bench.wasm" "${DIR}/wasmvm_bench.taut"

echo "=== 4. Build Pure Safe Native Kova -O3 binary ==="
"${TAUTC}" build --allow-partial-coverage \
  --opt O3 -o "${OUT_DIR}/todo_native" "${DIR}/todo_native.taut"

ls -lh "${OUT_DIR}/todo.wasm" "${OUT_DIR}/wasmvm_bench.wasm" "${OUT_DIR}/todo_native"
