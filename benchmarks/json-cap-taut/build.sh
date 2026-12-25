#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${DIR}/build"
mkdir -p "${OUT_DIR}"

TAUTC="${TAUTC_BIN:-tautc}"
TAUT="${TAUT_BIN:-taut}"

echo "=== 1. Formal verification (tautc check cap_bench.taut) ==="
"${TAUTC}" check --allow-partial-coverage --json "${DIR}/cap_bench.taut" > "${OUT_DIR}/cap_check.json"

echo "=== 2. Build Verified Tape JSON parser (tautc + Kova -O3) ==="
"${TAUTC}" build --allow-partial-coverage --opt O3 -o "${OUT_DIR}/cap_bench" "${DIR}/cap_bench.taut"

echo "=== 3. Build std/encoding/json DOM benchmarks (taut Kova -O3 & LLVM -O3) ==="
STD_DIR="${TAUT_STD_DIR:-/Users/lijie/source/taut-lang/taut-wt-spancursor-and-file-io/std}"
if [ -d "${STD_DIR}" ] && command -v "${TAUT}" >/dev/null 2>&1; then
  TAUT_STD_DIR="${STD_DIR}" "${TAUT}" build --backend kova --opt O3 -o "${OUT_DIR}/std_json_bench_kova" "${DIR}/std_json_bench.taut" || true
  TAUT_STD_DIR="${STD_DIR}" "${TAUT}" build --backend llvm --opt O3 -o "${OUT_DIR}/std_json_bench_llvm" "${DIR}/std_json_bench.taut" || true
fi

ls -lh "${OUT_DIR}/"
