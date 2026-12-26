# `taut-lean` on Official Lean Kernel Arena (`arena.lean-lang.org`)

Reproducible harness, fail-closed Arena protocol wrapper, full 492-test conformance audit, large-corpus (`Init.Prelude`, `Init`, `Std`) head-to-head M4 Max benchmarks, and submission roadmap for [`taut-lean`](https://github.com/taut-lang/taut-lean) against the official [Lean Kernel Arena](https://arena.lean-lang.org/) ([`leanprover/lean-kernel-arena`](https://github.com/leanprover/lean-kernel-arena)).

## Contents

| File | Description |
|---|---|
| [`RESULTS.md`](RESULTS.md) | Full measured conformance (`234` neg + `258` pos + `6` static `corner-cases`) across `raw`, `allow-declared-axioms`, `arena-safe`, and `arena-310-only` modes; head-to-head M4 Max wall/RSS/instructions benchmarks on Lean `v4.36.0` `Init.Prelude`, `Init` (332 MB), and `Std` (532 MB) vs `leanchecker`, `con-ron`, `con-leche`, and `nanoda_bin`; direct comparison against live `arena.lean-lang.org` leaderboard (`rev 933727a8`, 2026-12-24). |
| [`GAP_ANALYSIS.md`](GAP_ANALYSIS.md) | File-and-line root-cause breakdown of all `45` raw false accepts (`4` genuine `3.1.0` bugs + `21` `bad-prelude` assumptions + `20` export `3.2.0` flags), `112` raw false rejects, the `1,587×` `Trans.noConfusion` 1T cliff, the `SIGBUS` macOS 512 KiB pthread worker stack overflow, `perf/shared-type-{let,nested}` DAG timeouts, and the prioritized checklist for official Arena submission + the verified `🧾` badge. |
| [`arena_eval/`](arena_eval/) | 100% Pure-Taut full-suite Arena evaluator (`eval`) & fail-closed Arena CLI wrapper (`wrap`) supporting `raw`, `allow-declared-axioms`, `arena-safe`, and `arena-310-only` modes, exact `lka.py` `$IN` exit codes (`0` accept, `1` reject, `2` decline), and `/usr/bin/time -l` median wall/RSS/instructions profiling. |
| [`taut-lean.yaml.template`](taut-lean.yaml.template) | Draft `checkers/taut-lean.yaml` conforming to `lean-kernel-arena/schemas/checker.json` (ready once P0/P1 blockers and `"taut"` language registration land). |

## Official Lean Kernel Arena Contract (`leanprover/lean-kernel-arena`)

1. **Wire Format**: Newline-delimited JSON (`.ndjson`) emitted by [`lean4export`](https://github.com/leanprover/lean4export):
   - **Format `3.1.0`** (Lean `v4.36.0` and older corpora `cedar`, `con-leche`, `navier-stokes-euler`, `reachability`): currently supported natively by `taut-lean`.
   - **Format `3.2.0`** (Lean `v4.38.0-rc1`, `490/492` downloadable tarball tests + `init`, `std`, `cslib`, `mathlib`): adds per-inductive flags (`isImpredicative`, `isK`, `hasProjections`, `hasEta`, `hasLargeElim` in `inductive.types`, Lean PR #16595), `rules: []` on `hasLargeElim: false` recursors, `Quot : Sort (max 1 u)` (Lean PR #15023), extended unit-like / major-premise / partial-application eta (Lean PRs #15371–#15374, #16896), and `byteArrayVal` lowercase-hex records (Lean PR #16917).
2. **CLI & Exit Codes** (`checkers/<name>.yaml`):
   - Input file path is passed via `$IN`.
   - Exit `0`: proof accepted (valid).
   - Exit `1`: proof rejected (invalid).
   - Exit `2`: declined (unsupported feature/format/limit — excluded from correctness scoring, NOT a wrong verdict).
   - Any other exit code / signal / timeout: error / crash (counted as declined `🚫`).
3. **Leaderboard Ranking** (`arena.lean-lang.org`):
   1. Fewest false accepts on negative tests (`✋ ❌` — **must be `0`**).
   2. Fewest false rejects on positive tests (`👍 ❌`).
   3. Lowest `mathlib` virtual CPU time (`instructions / 6.0e9`, measured via Linux `perf stat`).
   4. Fewest declined tests (`🚫`).
4. **Verified `🧾` Badge (`verified: true`)**:
   - Self-declared when a formal consistency proof exists showing that any accepted input using only `propext`, `Quot.sound`, and `Classical.choice` cannot prove `∀ (p : Prop), p` (parser/compiler/runtime may remain outside scope, with scope disclosed in `description`).
5. **Language Registration**:
   - Submitting a Pure-Taut checker also requires adding `"taut"` to `schemas/checker.json` (`language.enum`), `LANGUAGES` in `lka.py`, and `templates/static/lang/taut.svg`.

## Reproducing Locally

```bash
# 1. Download official Arena test tarball (234 bad + 258 good, 12.3 MB) & results.json
mkdir -p /tmp/lean_kernel_arena_src/arena-tests
curl -fsSL https://arena.lean-lang.org/lean-arena-tests.tar.gz -o /tmp/lean_kernel_arena_src/lean-arena-tests.tar.gz
tar -xzf /tmp/lean_kernel_arena_src/lean-arena-tests.tar.gz -C /tmp/lean_kernel_arena_src/arena-tests
curl -fsSL https://arena.lean-lang.org/results.json -o /tmp/lean_kernel_arena_src/results.json

# 2. Build an isolated taut-lean binary (Kova -O3 or LLVM -O3) outside the taut-lean repo
mkdir -p /tmp/taut_lean_arena_build_src /tmp/taut_lean_arena_bin
rsync -a --exclude='.git' --exclude='build' --exclude='.taut' \
  /path/to/taut-lean/ /tmp/taut_lean_arena_build_src/
(cd /tmp/taut_lean_arena_build_src && \
  TAUT_BACKEND=kova TAUT_OPT=O3 ./scripts/gen_prelude_tolean.sh --build /tmp/taut_lean_arena_bin/taut-lean-kova)

# 3. Build the Pure-Taut Arena evaluator & run full 492-test audit
taut build --backend kova --opt O2 arenas/lean-kernel-arena/arena_eval -o build/arena_eval

./build/arena_eval eval \
  --taut-lean /tmp/taut_lean_arena_bin/taut-lean-kova \
  --tests-dir /tmp/lean_kernel_arena_src/arena-tests \
  --mode allow-declared-axioms --threads 1 --timeout 20

./build/arena_eval eval \
  --taut-lean /tmp/taut_lean_arena_bin/taut-lean-kova \
  --tests-dir /tmp/lean_kernel_arena_src/arena-tests \
  --mode arena-safe --threads 1 --timeout 20

# Fail-closed single-file lka.py protocol wrapper mode (0=accept, 1=reject, 2=decline):
TAUT_LEAN_BIN=/tmp/taut_lean_arena_bin/taut-lean-kova TAUT_LEAN_THREADS=4 \
  ./build/arena_eval wrap /path/to/input.ndjson

# 4. Export & benchmark real Lean v4.36.0 (format 3.1.0) Init.Prelude / Init / Std corpora
TC="$(elan which lean | xargs dirname | xargs dirname)" # v4.36.0 toolchain
LEAN_PATH="$TC/lib/lean" "$TC/bin/leanexport" Init > /tmp/lean_kernel_arena_src/init_310.ndjson
/usr/bin/time -l /tmp/taut_lean_arena_bin/taut-lean-kova \
  check --verbose --allow-axiom sorryAx --threads 8 /tmp/lean_kernel_arena_src/init_310.ndjson
```
