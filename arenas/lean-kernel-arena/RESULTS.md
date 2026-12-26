# `taut-lean` on Official Lean Kernel Arena — Measured Results (`RESULTS.md`)

## 1. Environment, Toolchains & Disclosure (`DECISIONS.md` A-02)

| Dimension | Measured Configuration |
|---|---|
| **Date** | 2026-12-25 |
| **Hardware & OS** | Apple M4 Max (16 cores, ARM64), 128 GB RAM, macOS Darwin 27.0.0 (`arm64`) |
| **`taut-lean` revision** | `taut-lang/taut-lean` @ `0e4aafd9c853d5700e3b613aa6b573a1b90ba517` (read-only isolated build in `/tmp/taut_lean_arena_bin/`, `0 unsafe{}`, `46,723` formal proofs verified) |
| **Taut compiler & backends** | `taut 0.6.1`: Kova `-O3` (`14.37 MB` binary) and LLVM AOT `-O3` (`18.70 MB` binary) |
| **Official Arena snapshot** | `leanprover/lean-kernel-arena` @ `933727a80eb6ea4bc733122b8e2f4f34bb61100d` (`results.json` timestamp `2026-12-24 22:16:59 UTC`: `514` total tests = `234` neg + `268` pos + `12` `either`; `29` checkers) |
| **Downloadable Arena tarball** | `https://arena.lean-lang.org/lean-arena-tests.tar.gz` (`492` `.ndjson` tests `<= 10 MB`: **all `234` negative tests** + **`258` of `268` positive tests**; `490` are format `3.2.0` / Lean `v4.38.0-rc1`, `2` are format `3.1.0`) + `6` static `.ndjson` `corner-cases/` (`either`) tests |
| **Local Lean `v4.36.0` (`3.1.0`) peer baselines** | `leanexport 3.1.0`, `leanchecker` (`v4.36.0` C++), `con-ron` (`--verified`, Rust), `con-leche` (`--verified`, Lean), `nanoda_bin` (`0.4.17`, Rust) from `~/.elan/toolchains/leanprover--lean4---v4.36.0/bin/` |
| **Measurement method** | All builds/runs executed under 5-limit `run_guarded.py` (`--slots 2 --max-threads 256 --max-procs 64 --max-rss-mb 4096 --nice 10`); wall time, peak RSS (`maximum resident set size`), and `instructions retired` captured via macOS `/usr/bin/time -l`. Note: other sibling agent tracks shared host compute slots during some runs; `instructions retired` is architecture-deterministic and immune to host contention. |

---

## 2. Official Arena Test Suite Conformance (`234` Neg + `258` Pos + `6` Static `either`)

Evaluated with the Pure-Taut evaluator ([`arena_eval/`](arena_eval/)) against `taut-lean` (Kova `-O3`):

### 2.1 Mode Comparison Summary

| Evaluation Mode | Threads | Neg (`234`) `✅ / ❌ / 🚫` | Pos (`258`) `✅ / ❌ / 🚫` | Crashes / Timeouts | Notes |
|---|---:|---|---|---:|---|
| **`raw`** (`taut-lean check --strict` unmodified) | 1 | `190 ✅ / 44 ❌ / 0 🚫` | `144 ✅ / 112 ❌ / 2 🚫` | `0` crash, `2` timeout | `bad-prelude/nat-as-axiom-lit` rejected by `audit_axioms` (`UnpermittedAxiom`), masking missing `Nat` literal validation |
| **`allow-declared-axioms`** (pure kernel audit) | 1 | **`189 ✅ / 45 ❌ / 0 🚫`** | **`144 ✅ / 112 ❌ / 2 🚫`** | `0` crash, `2` timeout | True unmasked kernel verdict on every test (passes declared `axiom` names via `--allow-axiom` so kernel validates types) |
| **`allow-declared-axioms`** (4T parity check) | 4 | `188 ✅ / 45 ❌ / 1 🚫` | `141 ✅ / 109 ❌ / 8 🚫` | **`7` `SIGBUS` (`-10`)**, `2` timeout | Exposed macOS 512 KiB pthread worker stack overflow on 7 deep-recursion tests |
| **`arena-safe`** (fail-closed feature decline wrapper) | 1 | **`21 ✅ / 0 ❌ / 213 🚫`** | **`43 ✅ / 0 ❌ / 215 🚫`** | **`0` crash, `0` timeout** | **ZERO false accepts (`❌ == 0`) & ZERO false rejects (`❌ == 0`)**; declines strictly on unsupported 3.2.0 flags, `byteArrayVal`, non-UTF-8 bytes, and non-canonical prelude |
| **`arena-310-only`** (strict `3.1.*` format boundary) | 1 | **`2 ✅ / 0 ❌ / 232 🚫`** | `0 ✅ / 0 ❌ / 258 🚫` | **`0` crash, `0` timeout** | `2/2` format-`3.1.0` Arena negative tests rejected (`bugs/closure-level-subst`, `bugs/pi-closure-context`); `0` `3.1.0` positive tests exist in tarball (`Init.Prelude`/`Init`/`Std` `3.1.0` are `3/3 ✅` below) |

- **Static `corner-cases/` (`either`, 6 `.ndjson` files in `lean-kernel-arena/tests/corner-cases/`)**: **`6 / 6` clean verdicts (`0` crashes, `0` declines)** — `4` accepted (`level-index-out-of-order`, `nested-arg-names-ctor`, `proof-param-swap`, `sparse-name-index`), `2` rejected (`let-value-type-mismatch`, `positivity-whnf`).

### 2.2 Category Breakdown (`allow-declared-axioms`, 1T — Pure Unmasked Kernel)

| Category | Expected | Total | Correct `✅` | Wrong `❌` | Declined / TO `🚫` | Root Cause of Wrong / TO |
|---|---|---:|---:|---:|---:|---|
| **`bugs/`** | `reject` | 56 | **56 (100%)** | **0** | 0 | All 56 real-world soundness bugs caught! |
| **`perf/`** | `reject` | 8 | **8 (100%)** | **0** | 0 | All 8 negative perf proofs caught! |
| **`tutorial/`** | `reject` | 47 | 45 | **2** | 0 | `133_misnamed_rec_user`, `134_dup_rec_def2` (missing `<ind>.rec` name check) |
| **`other/`** | `reject` | 26 | 24 | **2** | 0 | `name-invalid-byte` (`0xFF`), `name-utf8-surrogate` (`ED A0 80`) — missing strict UTF-8 byte validation |
| **`renovation/`** | `reject` | 70 | 50 | **20** | 0 | Format `3.2.0` per-inductive flags (`isImpredicative`/`isK`/`hasProjections`/`hasEta`/`hasLargeElim`) skipped by `3.1.0` loader |
| **`bad-prelude/`** | `reject` | 27 | 6 | **21** | 0 | `12` forged `Nat.*` native ops + `6` forged `Nat` + `2` forged `String` + `1` forged `def Quot` (`official` declines all `27`) |
| **`<top-level>` (`init-prelude`)** | `accept` | 1 | 0 | 1 | 0 | Format `3.2.0` `PProd.rec` predicative `Sort (max u v)` (`init_prelude_310.ndjson` passes `✅`!) |
| **`bugs/`** | `accept` | 4 | 1 | 3 | 0 | `1` `PProd.rec` + `2` `3.2.0` `rules: []` on `Prop`-only recursors |
| **`other/`** | `accept` | 20 | 5 | 15 | 0 | `8` `PProd.rec` + `4` `rules: []` + `1` `rec-k-partial-eta` + `1` `mutual-structure-member` + `1` `nested-via-second-mutual` |
| **`perf/`** | `accept` | 44 | 13 | 29 | 2 TO | `17` `PProd.rec` + `8` `rules: []` + `3` `is_def_eq` depth >4096 + `1` `unit-like-eta-nested` + `2` shared-DAG timeouts (`shared-type-let`, `shared-type-nested`) |
| **`renovation/`** | `accept` | 98 | 50 | 48 | 0 | `17` `rules: []` + `11` `byteArrayVal` + `9` extended eta + `8` predicative `MaybeProp`/`PSigmaLike` + `2` `Quot` `Sort (max 1 u)` + `1` `andMajorNoWhnf` WHNF limit |
| **`tutorial/`** | `accept` | 91 | 75 | 16 | 0 | `6` `Quot` `Sort (max 1 u)` + `6` `rules: []` + `4` `PProd`/`PSigma` predicative `Sort (max u v)` |

### 2.3 Selected Accepted Arena `perf/` Tests (`taut-lean` 1T vs Arena Peers)

| Arena `perf/` Test | Size | `taut-lean` Kova `-O3` 1T (M4 Max wall) | `official` (Arena wall / inst) | `doppio` (Arena inst) | `aitp` (Arena inst) | `bee-lean` (Arena inst) |
|---|---:|---:|---:|---:|---:|---:|
| `perf/discarded-argument` | 16.0 KB | **`0.0050 s`** | `0.315 s` (`4.51 B`) | `<0.01 B` | `<0.01 B` | `0.01 B` |
| `perf/level-max-imax` *(note: `leap-kernel` TO)* | 16.7 KB | **`0.0050 s`** | `0.064 s` (`0.18 B`) | `<0.01 B` | `0.02 B` | `0.01 B` |
| `perf/shift-cascade` | 256.4 KB | **`0.0110 s`** | `0.064 s` (`0.22 B`) | `0.01 B` | `0.01 B` | `0.01 B` |
| `perf/args-before-unfold` | 44.7 KB | **`0.0075 s`** | `0.064 s` (`0.21 B`) | `<0.01 B` | `0.02 B` | `0.01 B` |
| `perf/unroll-versus-evaluate` | 44.7 KB | **`0.0102 s`** | `0.064 s` (`0.19 B`) | `<0.01 B` | `<0.01 B` | `0.01 B` |
| `perf/many-universe-instances` | 8.6 KB | `0.0284 s` | `0.061 s` (`0.58 B`) | `0.02 B` | `0.21 B` | `0.03 B` |
| `perf/shared-subterm` *(DAG-sharing hotspot)* | 50.3 KB | `0.4832 s` | `0.114 s` (`0.76 B`) | `0.01 B` | `0.03 B` | `0.01 B` |

---

## 3. Head-to-Head M4 Max Benchmarks on Full Lean `v4.36.0` (`leanexport 3.1.0`) Corpora

Exported cleanly via `~/.elan/toolchains/leanprover--lean4---v4.36.0/bin/leanexport` and measured identically on Apple M4 Max with `/usr/bin/time -l` (`Virtual CPU` uses Arena's `6.0 Ginstr/s` conversion):

### 3.1 `Init.Prelude` (`3.6 MB`, `65,406` records, `1,840` decls, `161` thms)

| Checker (M4 Max, `v4.36.0` `Init.Prelude`) | Wall Time | User CPU | Instructions Retired | Virtual CPU @ 6G/s | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **`taut-lean` LLVM `-O3` (`--threads 4`)** | **`0.03 s`** | `0.05 s` | `1.215 B` | `0.203 s` | `14.22 MB` |
| **`taut-lean` Kova `-O3` (`--threads 4`)** | **`0.04 s`** | `0.07 s` | **`1.123 B`** | **`0.187 s`** | **`13.95 MB`** |
| **`taut-lean` Kova `-O3` (`--threads 2`)** | **`0.05 s`** | `0.05 s` | `1.128 B` | `0.188 s` | **`11.89 MB`** |
| **`taut-lean` Kova `-O3` (`--threads 8`)** | **`0.04 s`** | `0.07 s` | `1.128 B` | `0.188 s` | `17.72 MB` |
| `nanoda_bin` (Rust, 1T) | `0.10 s` | `0.09 s` | `0.959 B` | `0.160 s` | `8.89 MB` |
| `con-ron` 🧾 (`--verified --jobs=1`, Rust) | `0.38 s` | `0.36 s` | `3.609 B` | `0.602 s` | `34.56 MB` |
| `leanchecker` (`v4.36.0`, C++) | `0.44 s` | `0.24 s` | `2.942 B` | `0.490 s` | `61.45 MB` |
| `con-leche` 🧾 (`--verified --jobs=1`, Lean) | `0.44 s` | `0.41 s` | `4.545 B` | `0.758 s` | `23.89 MB` |
| `taut-lean` Kova `-O3` (`--threads 1`, **1T bug!**) | `16.21 s` | `15.27 s` | `118.857 B` | `19.810 s` | `36.55 MB` |

> **Critical 1T finding**: Single-threaded `--threads 1` hits a `1,587×` regression on decl #623 `Trans.noConfusion` (`7` universe params -> `+349,506` levels created in `LevelArena`, `20.6s` vs `13ms` at `--threads 2`, verified via tamper injection on `Trans.noConfusion`). See [`GAP_ANALYSIS.md` §5](GAP_ANALYSIS.md#p2-1-1587-single-threaded-cliff-on-transnoconfusion-initprelude-310).

### 3.2 Full Lean `Init` (`332 MB`, `6,495,296` records, `58,547` decls, `42,451` thms)

| Checker (M4 Max, `v4.36.0` `Init`) | Wall Time | Parse / Check | Instructions Retired | Virtual CPU @ 6G/s | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **`taut-lean` Kova `-O3` (`--threads 8`)** | **`5.29 s`** (**6.51×** vs `leanchecker`) | `1.73 s / 3.54 s` | **`396.6 B`** (`0.97×` `leanchecker`, `0.72×` `con-ron`) | **`66.1 s`** | `1,021.8 MB` |
| **`taut-lean` LLVM `-O3` (`--threads 8`)** | **`5.38 s`** (**6.40×** vs `leanchecker`) | `1.36 s / 4.01 s` | `402.5 B` | `67.1 s` | **`738.8 MB`** |
| **`taut-lean` LLVM `-O3` (`--threads 4`)** | **`7.07 s`** (**4.87×** vs `leanchecker`) | `1.30 s / 5.76 s` | `402.3 B` | `67.0 s` | **`630.5 MB`** |
| `nanoda_bin` (Rust, 4T) | `6.61 s` | — | `232.0 B` | `38.7 s` | `614.5 MB` |
| `taut-lean` Kova `-O3` (`--threads 4`) | `12.08 s` | `1.70 s / 10.36 s` | `397.0 B` | `66.2 s` | `878.8 MB` |
| `con-ron` 🧾 (`--verified --jobs=4`, Rust) | `21.40 s` | — | `553.6 B` | `92.3 s` | `1,123.2 MB` |
| `leanchecker` (`v4.36.0`, C++) | `34.43 s` | — | `407.1 B` | `67.9 s` | `557.5 MB` |
| `con-ron` 🧾 (`--verified --jobs=1`, Rust) | `45.53 s` | — | `549.2 B` | `91.5 s` | `1,001.3 MB` |

### 3.3 Full Lean `Std` (`532 MB`, `10,123,010` records, `96,627` decls, `68,728` thms)

| Checker (M4 Max, `v4.36.0` `Std`) | Wall Time | Parse / Check | Instructions Retired | Virtual CPU @ 6G/s | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **`taut-lean` LLVM `-O3` (`--threads 8`)** | **`8.41 s`** (**8.21×** vs `leanchecker`, **3.55×** vs `con-ron`) | `2.13 s / 6.27 s` | `555.3 B` | `92.6 s` | **`925.4 MB`** (**`< 1 GB`!**) |
| **`taut-lean` Kova `-O3` (`--threads 8`)** | **`9.32 s`** (**7.41×** vs `leanchecker`, **3.20×** vs `con-ron`) | `3.87 s / 5.39 s` | **`545.8 B`** (**`-14.2%`** vs `leanchecker`, **`-34.6%`** vs `con-ron`) | **`91.0 s`** | `1,289.9 MB` |
| **`taut-lean` Kova `-O3` (`--threads 4`)** | **`15.61 s`** (**4.42×** vs `leanchecker`, **1.91×** vs `con-ron`) | `5.94 s / 9.63 s` | `546.1 B` | `91.0 s` | `1,121.3 MB` |
| `con-ron` 🧾 (`--verified --jobs=4`, Rust) | `29.85 s` | — | `834.3 B` | `139.1 s` | `1,681.2 MB` |
| `leanchecker` (`v4.36.0`, C++) | `69.03 s` | — | `635.8 B` | `106.0 s` | `880.9 MB` |
| `nanoda_bin` (Rust, 4T) | **OOM KILLED** | — | — | — | **`> 4,248 MiB`** (exceeded 4 GiB guard) |

> **Backend takeaway (Kova `-O3` vs LLVM `-O3`)**: Kova `-O3` produces a **`23%` smaller binary** (`14.37 MB` vs `18.70 MB`) and retires **`1.5%–7.6%` FEWER instructions** than LLVM `-O3` across all three corpora (`1.123 B` vs `1.215 B`, `396.6 B` vs `402.5 B`, `545.8 B` vs `555.3 B`), and wins wall time on `Init` 8T (`5.29 s` vs `5.38 s`). LLVM `-O3` achieves **`28%` lower peak RSS** (`925 MB` vs `1,290 MB` on `Std` 8T) and faster single-threaded NDJSON parsing (`2.13 s` vs `3.87 s` on `Std`).

---

## 4. Direct Comparison Against Live `arena.lean-lang.org` Leaderboard (`rev 933727a8`, 2026-12-24)

Reference numbers extracted verbatim from `https://arena.lean-lang.org/results.json` (Linux x86-64 `perf stat`, virtual CPU = `instructions / 6.0e9`):

| Checker | 🧾 | Lang / Thr | Neg (`234`) `✅/❌/🚫` | Pos (`268`) `✅/❌/🚫` | Arena `Init` (397 MB) | Arena `Std` (699 MB) | Arena `Mathlib` (6.74 GB) |
|---|---|---|---:|---:|---:|---:|---:|
| **`doppio`** | 🧾 | x86-64 / 1T | `223 / 0 / 11` | `267 / 0 / 1` | `0.8 s` (`4.6 B` / `1.66 GB`) | `1.3 s` (`7.7 B` / `2.58 GB`) | **`16.5 s` (`99.1 B` / `10.7 GB`)** |
| **`aitp`** | | Rust / 8T | **`234 / 0 / 0`** | **`268 / 0 / 0`** | `2.2 s` (`12.9 B` / **`162 MB`**) | `3.8 s` (`22.5 B` / **`201 MB`**) | **`39.6 s` (`237.6 B` / `815.7 MB`)** |
| `nano-lean` | | Rust / 4T | `234 / 0 / 0` | `267 / 0 / 1` | `3.7 s` (`22.0 B` / `1.58 GB`) | `6.5 s` (`39.0 B` / `1.72 GB`) | `55.4 s` (`332.7 B` / `5.7 GB`) |
| `kefir` | | Rust / 8T | `234 / 0 / 0` | `268 / 0 / 0` | `4.5 s` (`26.7 B` / `367 MB`) | `9.3 s` (`55.5 B` / `629 MB`) | `106.8 s` (`640.7 B` / `2.4 GB`) |
| `con-ron` | 🧾 | Rust / 4T | `223 / 0 / 11` | `266 / 0 / 2` | `32.3 s` (`194.1 B` / `490 MB`) | `51.2 s` (`307.2 B` / `725 MB`) | `582.5 s` (`3,495 B` / `4.4 GB`) |
| `con-leche` | 🧾 | Lean / 4T | `223 / 0 / 11` | `267 / 0 / 1` | `55.0 s` (`329.9 B` / `573 MB`) | `87.8 s` (`526.7 B` / `781 MB`) | `1,034.2 s` (`6,205 B` / `5.2 GB`) |
| **`official`** | | C++ / 1T | `207 / 0 / 27` | `263 / 0 / 5` | `43.0 s` (`257.7 B` / `453 MB`) | `70.8 s` (`425.0 B` / `749 MB`) | `1,207.5 s` (`7,245 B` / `5.7 GB`) |
| **`bee-lean`** | | Rust / 1T | `233 / 0 / 1` | `267 / 1 / 0` | **`0.7 s` (`4.4 B` / `1.00 GB`)** | **`1.2 s` (`7.3 B` / `1.72 GB`)** | **`12.3 s` (`74.0 B` / `10.9 GB`)** |
| `lean-meat` | | Rust / 1T | `234 / 0 / 0` | `267 / 1 / 0` | `0.7 s` (`4.5 B` / `1.00 GB`) | `1.2 s` (`7.3 B` / `1.49 GB`) | `12.6 s` (`75.7 B` / `9.1 GB`) |
| **`leap-kernel`** | 🧾 | Rust / 4T | `231 / 0 / 3` | `261 / 1 / 6` | `5.9 s` (`35.4 B` / `491 MB`) | `9.4 s` (`56.7 B` / `657 MB`) | `79.1 s` (`474.4 B` / `3.3 GB`) |
| `slean` | | Rust / 8T | `233 / 1 / 0` | `262 / 1 / 5` | `3.5 s` (`21.1 B` / `652 MB`) | `6.0 s` (`36.1 B` / `949 MB`) | `54.3 s` (`325.8 B` / `3.5 GB`) |
| **`taut-lean` *(local M4 Max ARM64 `3.1.0`, NOT Arena x86-64)*** | *(in prog.)* | **Taut / 8T** | `21/0/213` *(safe)*; `189/45/0` *(raw-ax)* | `43/0/215` *(safe)*; `144/112/2` *(raw-ax)* | `66.1 s` (`396.6 B` / `0.72–1.00 GB`; `0.97×` local `official`) | `91.0 s` (`545.8 B` / `0.90–1.26 GB`; `0.86×` local `official`) | *(pending `3.2.0` + paged arena)* |

### Positioning Summary
1. **Today (`v4.36.0` / `3.1.0` kernel)**: On identical local M4 Max `Init` & `Std` workloads, `taut-lean` (`0 unsafe{}`) already outperforms **official C++ `leanchecker`** (`6.5×–8.2×` wall, `0.86×–0.97×` instructions), **verified Lean `con-leche` 🧾**, and **verified Rust `con-ron` 🧾** (`3.2×–4.0×` wall, `0.65×–0.72×` instructions, `9%–45%` lower RSS).
2. **Distance to Arena leaders**: `taut-lean`'s current instruction ratio (`~0.86×` of `official` on `Std`) projects to `~6,200 B` instructions on `mathlib` (`~17 min` virtual CPU, `~1.5–2 min` wall at 8T), which beats `official` (`7,245 B`) and ties/beats `con-leche` (`6,205 B`), while remaining `~13×` above `leap-kernel` (`474 B`), `~26×` above `aitp` (`238 B`), `~62×` above `doppio` (`99 B`), and `~84×` above `bee-lean` (`74 B`) until closure/NbE conversion, DAG-preserving typechecking, and parallel NDJSON parsing land (see [`GAP_ANALYSIS.md`](GAP_ANALYSIS.md)).
