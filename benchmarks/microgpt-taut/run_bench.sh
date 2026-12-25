#!/usr/bin/env bash
# Reproducible single-core microGPT benchmark & numerical parity harness
# Compares:
#   1. microgpt-taut (Pure Taut, Kova backend -O3)
#   2. microgpt-taut (Pure Taut, LLVM AOT backend -O3)
#   3. ref_microgpt.c (Apple Clang -O3 -mcpu=native, exact microgpt-blood algorithm)
# Across BOTH `fast-exp` (exact Schraudolph parity with microgpt-blood) and `--strict-exp` (IEEE-754).

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
CACHE_DIR="${REPO_ROOT}/.bench-cache/microgpt-taut"
mkdir -p "${CACHE_DIR}"

TAUT_BIN="${TAUT_BIN:-/Users/lijie/.local/bin/taut}"
CLANG_BIN="${CLANG_BIN:-/usr/bin/clang}"
STEPS="${STEPS:-20000}"
TOKENS="${TOKENS:-5000000}"
RUNS="${RUNS:-3}"

CORPUS="${1:-}"
if [ -z "${CORPUS}" ]; then
    if [ -f "/tmp/microgpt_blood_ref/data/names.txt" ]; then
        CORPUS="/tmp/microgpt_blood_ref/data/names.txt"
    elif [ -f "${CACHE_DIR}/names.txt" ]; then
        CORPUS="${CACHE_DIR}/names.txt"
    else
        echo "Fetching Karpathy names.txt into ${CACHE_DIR}/names.txt ..."
        curl -fsSL "https://raw.githubusercontent.com/karpathy/makemore/master/names.txt" -o "${CACHE_DIR}/names.txt"
        CORPUS="${CACHE_DIR}/names.txt"
    fi
fi

EXPECTED_SHA="816d2a728695db28a20e17eae61c9c423091a511b3df09a06a489dccbf0876c7"
ACTUAL_SHA="$(shasum -a 256 "${CORPUS}" | awk '{print $1}')"
echo "=== Environment & Versions ==="
echo "Host:     $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m) ($(sysctl -n hw.ncpu 2>/dev/null || nproc) cores)"
echo "OS:       $(uname -srm)"
echo "taut:     $("${TAUT_BIN}" --version)"
echo "kova:     $(/Users/lijie/.local/bin/kova --version 2>/dev/null || echo 'bundled')"
echo "clang:    $("${CLANG_BIN}" --version | head -n 1)"
echo "corpus:   ${CORPUS} (sha256=${ACTUAL_SHA})"
if [ "${ACTUAL_SHA}" != "${EXPECTED_SHA}" ]; then
    echo "NOTE: custom corpus (sha256 differs from names.txt ${EXPECTED_SHA})"
fi
echo ""

echo "=== 1. Formal Verification & Trap-Elimination Audit ==="
"${TAUT_BIN}" fmt --check "${SCRIPT_DIR}/model.taut" "${SCRIPT_DIR}/trainer.taut" "${SCRIPT_DIR}/decoder.taut" "${SCRIPT_DIR}/main.taut"
"${TAUT_BIN}" check "${SCRIPT_DIR}" --profile-proofs --report-traps
echo ""

echo "=== 2. Unit Tests (taut test --backend kova) ==="
"${TAUT_BIN}" test --backend kova "${SCRIPT_DIR}"
echo ""

echo "=== 3. Cold Build & Binary Sizes ==="
t0=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
"${CLANG_BIN}" -O3 -mcpu=native -Wall -Wextra -o "${CACHE_DIR}/ref_clang" "${SCRIPT_DIR}/ref_microgpt.c" -lm
t1=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
clang_build_ms=$((t1 - t0))

t0=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
"${TAUT_BIN}" build "${SCRIPT_DIR}" --backend kova --opt O3 -o "${CACHE_DIR}/microgpt_kova"
t1=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
kova_build_ms=$((t1 - t0))

t0=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
"${TAUT_BIN}" build "${SCRIPT_DIR}" --backend llvm --opt O3 -o "${CACHE_DIR}/microgpt_llvm"
t1=$(python3 -c 'import time; print(int(time.monotonic()*1000))')
llvm_build_ms=$((t1 - t0))

clang_sz=$(stat -f%z "${CACHE_DIR}/ref_clang" 2>/dev/null || stat -c%s "${CACHE_DIR}/ref_clang")
kova_sz=$(stat -f%z "${CACHE_DIR}/microgpt_kova" 2>/dev/null || stat -c%s "${CACHE_DIR}/microgpt_kova")
llvm_sz=$(stat -f%z "${CACHE_DIR}/microgpt_llvm" 2>/dev/null || stat -c%s "${CACHE_DIR}/microgpt_llvm")
echo "  clang-c (-O3):    compile=${clang_build_ms} ms | size=${clang_sz} B"
echo "  taut-kova (-O3):  compile=${kova_build_ms} ms | size=${kova_sz} B"
echo "  taut-llvm (-O3):  compile=${llvm_build_ms} ms | size=${llvm_sz} B"
echo ""

echo "=== 4. Strict Output & Numerical Parity Check ==="
"${CACHE_DIR}/ref_clang" "${CORPUS}" --steps "${STEPS}" --tokens 10000 --verify-parity --quiet > "${CACHE_DIR}/parity_clang.txt"
"${CACHE_DIR}/microgpt_kova" "${CORPUS}" --steps "${STEPS}" --tokens 10000 --verify-parity --quiet > "${CACHE_DIR}/parity_kova.txt"
"${CACHE_DIR}/microgpt_llvm" "${CORPUS}" --steps "${STEPS}" --tokens 10000 --verify-parity --quiet > "${CACHE_DIR}/parity_llvm.txt"

for label in clang kova llvm; do
    echo "--- ${label} parity ---"
    grep -E "num docs|vocab size|num params|final_loss|parity:|sample " "${CACHE_DIR}/parity_${label}.txt"
done

python3 - "${CACHE_DIR}/parity_clang.txt" "${CACHE_DIR}/parity_kova.txt" "${CACHE_DIR}/parity_llvm.txt" <<'PY'
import re, sys

def parse(path):
    txt = open(path).read()
    samples = re.findall(r"sample\s+\d+:\s+(\S+)", txt)
    m_loss = re.search(r"final_loss:\s+([0-9.]+)", txt)
    m_avg = re.search(r"final_avg:\s+([0-9.]+)", txt)
    m_par = re.search(r"decoder_vs_trainer_max_abs=([0-9.eE+-]+)", txt)
    m_fsl = re.search(r"fast_vs_strict_logit_max_abs=([0-9.eE+-]+)", txt)
    m_fsp = re.search(r"fast_vs_strict_prob_max_abs=([0-9.eE+-]+)", txt)
    return (
        samples,
        float(m_loss.group(1)),
        float(m_avg.group(1)),
        float(m_par.group(1)),
        float(m_fsl.group(1)),
        float(m_fsp.group(1)),
    )

cs, cl, ca, cp, cfsl, cfsp = parse(sys.argv[1])
ks, kl, ka, kp, kfsl, kfsp = parse(sys.argv[2])
ls, ll, la, lp, lfsl, lfsp = parse(sys.argv[3])
print("\nParity summary:")
print(f"  samples clang == kova: {cs == ks} ({len(cs)}/10 exact match: {' '.join(ks)})")
print(f"  samples clang == llvm: {cs == ls} ({len(ls)}/10 exact match)")
print(f"  final_avg: clang={ca:.6f}, kova={ka:.6f}, llvm={la:.6f} (|clang-taut|={abs(ca - ka):.6f}, |kova-llvm|={abs(ka - la):.6f})")
print(f"  final_loss: clang={cl:.6f}, kova={kl:.6f}, llvm={ll:.6f} (|kova-llvm|={abs(kl - ll):.6f})")
print(f"  decoder_vs_trainer_max_abs: clang={cp:.2e}, kova={kp:.2e}, llvm={lp:.2e}")
print(f"  fast_vs_strict delta (logit / prob): clang=({cfsl:.4f} / {cfsp:.4f}), taut=({kfsl:.4f} / {kfsp:.4f})")
assert cs == ks and cs == ls and len(cs) == 10, "Generated 10 samples did not match!"
assert cp < 2e-5 and kp < 2e-5 and lp < 2e-5, "Decoder vs trainer parity exceeded 2e-5!"
assert abs(ka - la) < 1e-6 and abs(kl - ll) < 1e-6, "Kova vs LLVM mismatch!"
assert abs(ca - ka) < 1e-2, "Training avg loss diverged!"
PY
echo ""

echo "=== 5. Single-Core Benchmark (${TOKENS} tokens, ${RUNS} runs + train-only PMU baseline) ==="
run_and_parse() {
    local name="$1"
    local bin="$2"
    local extra="$3"
    local out_base="${CACHE_DIR}/run_${name}"

    # Train-only baseline (tokens=0) to isolate exact decode-only PMU instructions & cycles
    /usr/bin/time -l "${bin}" "${CORPUS}" --steps "${STEPS}" --tokens 0 ${extra} --quiet \
        > "${out_base}_train.stdout" 2> "${out_base}_train.time"

    local r=1
    while [ "${r}" -le "${RUNS}" ]; do
        /usr/bin/time -l "${bin}" "${CORPUS}" --steps "${STEPS}" --tokens "${TOKENS}" ${extra} --quiet \
            > "${out_base}_${r}.stdout" 2> "${out_base}_${r}.time"
        r=$((r + 1))
    done

    python3 - "${name}" "${TOKENS}" "${RUNS}" "${out_base}" <<'PY'
import re, statistics, sys

name, tokens, runs, base = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]

def parse_time(path):
    t = open(path).read()
    def get_int(pat):
        m = re.search(pat, t)
        return int(m.group(1)) if m else 0
    return (
        get_int(r"(\d+)\s+instructions retired"),
        get_int(r"(\d+)\s+cycles elapsed"),
        get_int(r"(\d+)\s+maximum resident set size"),
        get_int(r"(\d+)\s+peak memory footprint"),
    )

tr_inst, tr_cyc, _, _ = parse_time(f"{base}_train.time")
toks_list, inst_list, cyc_list, rss_list, foot_list = [], [], [], [], []
for r in range(1, runs + 1):
    so = open(f"{base}_{r}.stdout").read()
    m = re.search(r"(\d+)\s+tok/sec", so)
    toks_list.append(int(m.group(1)) if m else 0)
    ins, cyc, rss, foot = parse_time(f"{base}_{r}.time")
    inst_list.append(max(0, ins - tr_inst))
    cyc_list.append(max(0, cyc - tr_cyc))
    rss_list.append(rss)
    foot_list.append(foot)

med_toks = int(statistics.median(toks_list))
med_inst = statistics.median(inst_list)
med_cyc = statistics.median(cyc_list)
med_rss_mb = statistics.median(rss_list) / (1024 * 1024)
med_foot_mb = statistics.median(foot_list) / (1024 * 1024)
ipt = med_inst / tokens if tokens > 0 else 0.0
cpt = med_cyc / tokens if tokens > 0 else 0.0
ipc = med_inst / med_cyc if med_cyc > 0 else 0.0
print(f"  {name:<26} | {med_toks:>10,} tok/s | {cpt:>6.1f} cyc/tok | {ipt:>7.1f} inst/tok | IPC {ipc:.2f} | RSS {med_rss_mb:.2f} MiB (foot {med_foot_mb:.2f} MiB)")
PY
}

run_and_parse "clang-c (fast-exp)"    "${CACHE_DIR}/ref_clang"     ""
run_and_parse "taut-llvm (fast-exp)"  "${CACHE_DIR}/microgpt_llvm" ""
run_and_parse "taut-kova (fast-exp)"  "${CACHE_DIR}/microgpt_kova" ""
run_and_parse "clang-c (strict-exp)"  "${CACHE_DIR}/ref_clang"     "--strict-exp"
run_and_parse "taut-llvm (strict-exp)" "${CACHE_DIR}/microgpt_llvm" "--strict-exp"
run_and_parse "taut-kova (strict-exp)" "${CACHE_DIR}/microgpt_kova" "--strict-exp"
