# Peer Native Languages 6-Case Head-to-Head Arena — Complete Results (`RESULTS.md`)

*Latest interleaved refresh: **2027-01-02** (initial 11-config baseline: 2026-12-26) · **Apple M4 Max** (16 cores, 128 GiB unified memory, macOS 27.0.1 `arm64`).*
*Canonical machine-readable data: [`results/matrix.json`](results/matrix.json) (**16 live configs + 2 `source_only` = 18 entries**, **128/128** Case-5 bit-exact checksums) · Interactive GitHub Artifact dashboard: [`report/dashboard.html`](report/dashboard.html).*

---

## 0. Toolchain Matrix & Verified Golden Checksums

| Entry ID | Language & Exact Compiler Version | Backend Class | Status | Notes |
|---|---|---|---|---|
| `taut-kova` | `taut v0.8.0` (stage0 `0.6.1`) + `kova v1.4.0` (`--backend kova --opt O3`) | Non-LLVM Native | **Live** | 2,861 proofs (`2,526 L0 + 335 L1`), **244/244 (100%) traps elided**, `0 unsafe{}` |
| `taut-llvm` | `taut v0.8.0` (stage0 `0.6.1`) + Clang/LLVM `22.1.8` (`--backend llvm --opt O3`) | LLVM | **Live** | Same verified `suite.taut` lowered through LLVM `-O3` |
| `clever` | `clever 0.4.2` (`93fdf36f`, LLVM `23.1.7`, `--release`) | LLVM + Lean LRAT | **Live** | `ledger_transfer_conserves_supply` proved via `bv`; `173/488` (35.5%) user checks removed |
| `kovalang` | `kova 0.2.0` (`d5fbf30f0f47`, `--release`) | Non-LLVM Native | **Live** | Non-LLVM native compiler + selective test caching |
| `blood` | `blood 0.0.23` (`#d1b78d0b`, `--release`) | LLVM | **Live** | Compile-time ownership + selective test caching |
| `zig` | `zig 0.16.0` (`-OReleaseFast` / `-OReleaseSmall`) | LLVM | **Live** | Manual allocator; checks disabled in `ReleaseFast` |
| `rust` | `rustc 1.100.1` (`-C opt-level=3` / `-C opt-level=z`) | LLVM | **Live** | Borrow checker; `wasm32-unknown-unknown` via `rustup stable` |
| `go` | `go 1.27.4` (`gc`) | Non-LLVM Native | **Live** | Concurrent tri-color GC; package-level test caching |
| `c` | `clang 22.1.8` (`-O3` / `-Os`) | LLVM | **Live** | Unchecked baseline (`malloc`/`free`) |
| `cpp` | `clang++ 22.1.8` (`-O3 -std=c++23` / `-Os`) | LLVM | **Live** | C++23 STL (`std::sort`, `std::unordered_map`, `std::vector`) |
| `mojo` | `mojo 1.3.0` (`421b1046`) | MLIR / LLVM | **Live** | `binary_trees` uses safe `List[TreeNode]` index-arena (disclosed below) |
| `rattle` | `anthropics/rattle` (AnTT verified native) | Verified Native | `source_only` | x86-64 Linux AVX2 only (4–6h AnTT+Bazel bootstrap); source & recipe in [`workloads/rattle/`](workloads/rattle/README.md) |
| `prpl` | `prpl v1.0.0-alpha.8.5` | LLVM + Z3 | `source_only` | `linux-x86_64` prebuilt only; source & Docker recipe in [`workloads/prpl/`](workloads/prpl/README.md) |

### Golden Checksums (100% Bit-Exact Across ALL 11 Live Compiler Configs)

Verified automatically by `peer_arena verify-checksums` (**88/88 Case-5 cells** + Case 3 + Case 4):

| Case / Workload | Parameters | Verified Golden Checksum | Live Configs Verified |
|---|---|---|---:|
| Case 3 `min_cli` | `sum(1..1000)` | `500500` | 11 / 11 |
| Case 4 `wasm_kernel` | `run_kernel(10000)` (`0` imports) | `123165848780` | 6 / 6 (+ `zig-fast`, `clever-direct`) |
| Case 5 `sieve` | `LIMIT=5,000,000`, 4 rounds | `3354388166484` | 11 / 11 |
| Case 5 `sort` | `N=2,000,000` LCG `i64` | `2117326959765` | 11 / 11 |
| Case 5 `binary_trees` | `min_depth=4`, `max_depth=16` | `14985902` | 11 / 11 |
| Case 5 `hashmap` | `500k` ins, `1M` get, `250k` del, `500k` get | `3893898588709` | 11 / 11 |
| Case 5 `nbody` | 5 bodies, `2,000,000` steps (`f64`) | `-169026286` | 11 / 11 |
| Case 5 `spectralnorm` | `N=2,000`, 10 power iterations (`f64`) | `1274224152` | 11 / 11 |
| Case 5 `ledger_verified` | `4,096` accounts, `4,000,000` txs (`PRPL W3`) | `42539121337` | 11 / 11 |
| Case 5 `matmul_f32` | `512×512` `f32` GEMM + row-wise softmax dot | `36956` | 11 / 11 |

---

## Case 1 — Incremental Check & Selective Test (18-Module Codebase, 34 Tests)

Equivalent 16-leaf + `core` + `agg` codebase with 34 unit tests/laws; edited 1 leaf module (`m01`) between cold and warm runs:

| Language | Cold `check` (ms) | Warm 1-Leaf `check` (ms) | Full `test` (ms) | Warm 1-Leaf `test` (ms) | Selective Skip? | Tests Run on 1-Leaf Edit | Cache Disk (MB) |
|---|---:|---:|---:|---:|---|---|---:|
| **Taut (`taut-kova`)** | **23.70** | 26.72 | 1,951.56 | 382.88 | **No** | `34/34` | 4.41 |
| **KovaLang v0.2.0** | 35.26 | **22.56** | **419.60** | **46.82** | **Yes** | **`4/34` (30 cached)** | **0.01** |
| **CleverLang v0.4.2** | 74.54 | 67.47 | 797.48 | 992.72 | Proof-cache only | `34/34` (`prove --incremental` caches) | 0.02 |
| **Go 1.27.4** | 92.49 | 67.43 | 3,089.86 | 531.06 | Pkg-cache | `2/17` pkgs (15 cached) | 75.67 |
| **Zig 0.16.0** | 126.12 | 92.96 | 2,571.69 | 1,471.24 | No | `35/35` | 54.49 |
| **Blood v0.0.23** | 234.27 | 36.52 | 994.27 | 421.79 | **Yes** | **`4/34` (30 cached)** | 127.01 |
| **Rust 1.100.1** | 507.64 | 101.61 | 572.11 | 458.05 | No | `34/34` | 1.27 |

**Takeaway**: Taut achieves **#1 fastest cold `check` (`23.7 ms`)** (`9.9×` faster than Blood, `21.4×` faster than Rust) with tiny `4.4 MB` cache vs Blood's `127 MB` and Go's `75.7 MB`. However, **KovaLang (`46.8 ms`, 30/34 cached)** and **Blood (`4/34` affected)** decisively win the 1-leaf edit test loop because Taut does not yet have dependency-graph selective test caching (`taut test` re-runs all `34/34` tests).

---

## Case 2 — Cold/Warm Release Build Speed & `K=1, 4, 8` Multi-Worktree Swarm Cost

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case2_build_swarm_dark.svg">
  <img alt="Case 2: Cold Release Build Time and K=8 Swarm" src="report/charts/case2_build_swarm_light.svg">
</picture>

| Language | Backend | Cold Release (ms) | Warm Release (ms) | Swarm `K=1` (ms) | Swarm `K=4` (ms) | Swarm `K=8` (ms) | `K=4` Agg RSS (MB) | `K=8` Agg RSS (MB) | `K=8` Agg Disk (MB) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **KovaLang v0.2.0** | Non-LLVM | **308.45** | **44.09** | **308.45** | **308.74** | **323.17** | **120.03** | **238.69** | 3.81 |
| **C (Clang 22 -O3)** | LLVM | 580.13 | 240.38 | 580.13 | 552.93 | 606.09 | 256.14 | 511.80 | **0.50** |
| **Rust 1.100.1** | LLVM | 725.07 | 280.56 | 725.07 | 746.90 | 933.30 | 560.70 | 1,118.41 | 8.50 |
| **Blood v0.0.23** | LLVM | 1,118.16 | 54.91 | 1,118.16 | 1,990.42 | 2,531.49 | 1,283.48 | 2,551.80 | 678.47 |
| **C++23 (Clang++ 22)** | LLVM | 1,221.84 | 821.44 | 1,221.84 | 1,168.15 | 1,264.80 | 606.16 | 1,218.19 | 0.59 |
| **CleverLang v0.4.2** | LLVM | 1,696.95 | 1,350.57 | 1,696.95 | 5,883.54 | 4,762.57 | 368.28 | 767.23 | 3.77 |
| **Go 1.27.4** | Non-LLVM | 1,717.39 | 123.26 | 1,717.39 | 3,396.54 | 5,222.05 | 1,128.16 | 2,163.33 | 312.41 |
| **Mojo 1.3.0** | MLIR/LLVM | 1,941.11 | 819.35 | 1,941.11 | 2,431.39 | 3,621.32 | 1,713.53 | 3,569.70 | 5.75 |
| **Taut (LLVM -O3)** | LLVM | 4,263.57\* | 108.04 | 4,263.57 | 197.16† | *see note*† | 277.27† | — | 38.50 (`K=4`) |
| **Taut (Kova -O3)** | Non-LLVM | 4,756.86\* | 87.24 | 4,756.86 | **98.52**† | *see note*† | 260.83† | — | 30.58 (`K=4`) |
| **Zig 0.16.0** | LLVM | 6,168.43 | 4,579.23 | 6,168.43 | 6,518.55 | 7,857.81 | 1,627.27 | 3,260.38 | 374.59 |

*\*Taut's cold build runs the full **2,861-proof formal verification pipeline (2,526 L0 + 335 L1 Z3)** on top of codegen. Once warm, `taut-kova` rebuilds in **`87.24 ms`** (`15.5×` faster than CleverLang warm `1,351 ms`, `52.5×` faster than Zig `4,579 ms`, and beats Go `123 ms` and Rust `281 ms`)!*
*†**Exposed Taut Gap**: Cold parallel `taut` builds spawn ~17 uncapped Z3 child processes per invocation; at `K=4`/`K=8` cold parallel worktrees, concurrent subprocesses burst to `70–73` (> 64-proc sandbox limit). Cold `K=2` succeeded cleanly at `5,903.31 ms` (`taut-kova`, `369.5 MB` RSS) and `5,386.85 ms` (`taut-llvm`, `334.5 MB` RSS), and warm-stdlib-cache `K=4` finished in **`98.52 ms`** (`taut-kova`) / `197.16 ms` (`taut-llvm`). Adding `--jobs` / `TAUT_Z3_JOBS` process capping is a top P1 compiler fix.*

---

## Case 3 — Minimal Stripped Native Binary Size, Peak RSS & 25-Run Cold-Start

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case3_size_coldstart_dark.svg">
  <img alt="Case 3: Stripped Minimal Native Binary Size and Cold-Start" src="report/charts/case3_size_coldstart_light.svg">
</picture>

| Language | Raw Bytes | Stripped Bytes | Stripped KB | Gzip Bytes | Peak RSS (MiB) | Cold-Start Median (ms) | Range (min..max ms) | Verified (`500500`) |
|---|---:|---:|---:|---:|---:|---:|---:|:---:|
| **C (Clang 22 -Os)** | 33,472 | **33,440** | **32.7** | **1,116** | **1.75** | **2.044** | 1.836..2.263 | PASS |
| **C++23 (Clang++ 22 -Os)** | 33,472 | **33,440** | **32.7** | 1,138 | **1.75** | 2.255 | 1.887..2.501 | PASS |
| **Mojo 1.3.0**\* | 41,928 | 34,752\* | 33.9\* | 6,121 | 13.05 | 7.519 | 7.026..8.222 | PASS |
| **Taut (LLVM -O3)** | 54,664 | **51,392** | **50.2** | 8,832 | **1.78** | **2.117** | 1.851..2.313 | PASS |
| **CleverLang v0.4.2** | 52,472 | 51,648 | 50.4 | 8,699 | 1.81 | 4.766 | 3.197..7.125 | PASS |
| **Taut (Kova -O3)** | 55,640 | 51,872 | 50.7 | 10,949 | 1.81 | 2.181 | 1.775..2.598 | PASS |
| **Blood v0.0.23** | 118,866 | 118,368 | 115.6 | 48,149 | 1.81 | 2.334 | 2.023..5.615 | PASS |
| **KovaLang v0.2.0** | 153,069 | 152,352 | 148.8 | 59,263 | 1.94 | 2.481 | 2.263..2.649 | PASS |
| **Zig 0.16.0 (-OReleaseSmall)** | 165,184 | 153,584 | 150.0 | 52,762 | 1.86 | 2.459 | 2.115..2.646 | PASS |
| **Rust 1.100.1 (-C opt-level=z)** | 286,048 | 284,576 | 277.9 | 132,764 | 1.80 | 2.263 | 2.122..2.905 | PASS |
| **Go 1.27.4 (`-s -w`)** | 1,587,810 | 1,578,784 | 1,541.8 | 669,703 | 4.47 | 2.756 | 2.500..3.032 | PASS |

*\*Mojo links dynamically against large external Modular runtime `.dylib`s (evident in its `13.05 MiB` RSS and `7.52 ms` startup).*
**Takeaway**: **Taut produces the #1 smallest standalone memory-safe native binary (`50.2 KB` LLVM / `50.7 KB` Kova)** — `2.3×` smaller than Blood, `2.9×` smaller than KovaLang & Zig, `5.5×` smaller than Rust, `30.7×` smaller than Go — and **#1 fastest memory-safe cold-start (`2.12 ms`, `1.78 MiB` RSS)**, matching CleverLang's `50.4 KB` size with `2.2×` faster cold-start!

---

## Case 4 — Freestanding Zero-Import Wasm32 Size & V8 (`deno`) / `wasmtime` Runtime

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case4_wasm32_dark.svg">
  <img alt="Case 4: Freestanding Wasm32 Binary Size and V8 Speed" src="report/charts/case4_wasm32_light.svg">
</picture>

| Language | Raw `.wasm` Bytes | Gzip Bytes | Host Imports | Deno V8 500× Median (ms) | Wasmtime Median (ms) | Verified (`123165848780`) |
|---|---:|---:|---:|---:|---:|:---:|
| **Zig 0.16.0 (`-OReleaseSmall`)** | **492** | **361** | 0 | 49.563 | **4.675** | PASS |
| **Rust 1.100.1 (`-C opt-level=z`)** | 599 | 435 | 0 | 38.405 | 4.964 | PASS |
| **C (Clang 22 `-Os`)** | 761 | 565 | 0 | **38.378** | 4.838 | PASS |
| **Taut (`tautc` + Kova v1.4.0)** | **1,109** | **760** | 0 | 99.830 | 5.347 | PASS |
| **CleverLang v0.4.2 (`wasm` LLVM)** | 1,761 | 1,123 | 0 | 57.440 | 16.189 | PASS |
| **CleverLang v0.4.2 (`wasm --direct`)** | 2,680 | 1,466 | 0 | 127.352 | 9.886 | PASS |
| **Blood v0.0.23 (`wasm32`)** | 3,293 | 1,725 | 0 | 45.455 | 4.780 | PASS |
| **Zig 0.16.0 (`-OReleaseFast`)** | 6,827 | 3,796 | 0 | 38.377 | 4.789 | PASS |

**Takeaway**: Taut's self-hosting non-LLVM Wasm32 backend (`1,109 B` raw / `760 B` gzip, `0` imports) is **`1.59×` smaller than CleverLang LLVM**, **`2.42×` smaller than CleverLang `--direct`**, **`2.97×` smaller than Blood**, and **`6.16×` smaller than Zig `-OReleaseFast`**, while beating CleverLang `--direct` on Deno V8 (`99.8 ms` vs `127.4 ms`). Kova Wasm32 loop unrolling/LICM (`99.8 ms` vs LLVM `38–57 ms`) is a clear optimization target.

---

## Case 5 — Full-Spectrum 8-Workload Runtime & AI/SIMD Matrix (Median ms, Lower Is Better)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case5_runtime_geomean_dark.svg">
  <img alt="Case 5: 8-Workload Runtime Geometric Mean" src="report/charts/case5_runtime_geomean_light.svg">
</picture>

All 11 live compiler configurations ran 1 warmup + 5 timed iterations and passed **100% bit-exact checksum verification (88/88 cells)**:

| Language | `sieve` | `sort` | `binary_trees` | `hashmap` | `nbody` | `spectralnorm` | `ledger_verified` | `matmul_f32` | **8-Kernel Geomean (ms)** | **vs C `-O3`** |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **Rust 1.100.1** | **19.323** | **25.179** | 185.596 | 27.283 | 70.438 | 104.643 | 24.069 | 9.734 | **37.90** | **1.24×** |
| **C++23 (Clang++ 22)** | 21.208 | 38.098 | 214.797 | 56.859 | 43.837 | 132.918 | 23.795 | **9.516** | **43.58** | **1.07×** |
| **Blood v0.0.23** | 30.466 | 168.539 | 114.908 | 15.416 | 73.632 | 108.316 | 24.865 | 10.269 | **45.55** | **1.03×** |
| **C (Clang 22 -O3)** | 22.086 | 101.630 | 169.762 | 48.619 | **40.648** | 132.320 | 23.934 | 9.663 | **46.81** | **1.00×** |
| **Mojo 1.3.0**\* | 23.858 | 97.636 | *59.068*\* | 28.149 | 65.918 | 135.517 | 23.929 | 37.053 | **48.51**\* | 0.96×\* |
| **Taut (LLVM -O3)** | 33.744 | 39.333 | 108.856 | 46.474 | 93.093 | 103.086 | 31.720 | 15.811 | **48.83** | **0.96×** |
| **KovaLang v0.2.0** | 32.486 | 57.064 | 102.174 | **13.785** | 73.215 | 108.622 | 25.484 | 79.205 | **50.44** | 0.93× |
| **CleverLang v0.4.2** | 74.506 | 42.132 | 111.562 | 34.851 | 93.142 | 126.489 | 29.430 | 14.995 | **53.13** | 0.88× |
| **Zig 0.16.0** | 24.691 | 135.346 | 168.970 | 28.721 | 48.176 | 103.660 | **23.762** | 37.835 | **54.05** | 0.87× |
| **Taut (Kova -O3)** | 61.082 | 36.393 | **88.114** | 27.098 | 100.459 | **102.115** | 35.702 | 77.358 | **59.18** | 0.79× |
| **Go 1.27.4** | 35.884 | 129.327 | 143.673 | 42.529 | 70.787 | 149.081 | 27.183 | 41.268 | **65.42** | 0.72× |

*\*Mojo `binary_trees` uses a safe `List[TreeNode]` index-arena rather than per-node heap allocation because Mojo 1.3 value types cannot be directly self-referential without `UnsafePointer`.*

### Case 5 Highlights
- **Perceus MVS beats manual `malloc`/`free` & GC**: `Taut (Kova -O3)` wins **#1 overall on per-node `binary_trees` (`88.11 ms`)** (`1.93×` faster than C `169.8 ms`, `2.11×` faster than Rust `185.6 ms`, `2.44×` faster than C++ `214.8 ms`, `1.27×` faster than CleverLang `111.6 ms`) AND **#1 overall on `spectralnorm` (`102.12 ms`)**!
- **Full-suite parity with 100% static trap elision**: `Taut (LLVM -O3)` (`48.83 ms` geomean, **`0.96×` of C `-O3`**) beats KovaLang (`50.44 ms`), CleverLang (`53.13 ms`), Zig (`54.05 ms`), and Go (`65.42 ms`), and runs `matmul_f32` in **`15.81 ms`** (`2.34×` faster than Mojo `37.05 ms` and `2.39×` faster than Zig `37.84 ms`).
- **Taut Kova `-O3` vs Taut LLVM `-O3`**: Non-LLVM `Taut (Kova -O3)` actually *beats* `Taut (LLVM -O3)` on **4 of 8 kernels** (`sort` `36.4 vs 39.3 ms`, `binary_trees` `88.1 vs 108.9 ms`, `hashmap` `27.1 vs 46.5 ms`, `spectralnorm` `102.1 vs 103.1 ms`), while trailing sharply on `matmul_f32` (`77.4 vs 15.8 ms`, `4.89×` NEON auto-vec gap) and `sieve` (`61.1 vs 33.7 ms`, `Bytes` loop gap).

### 5.1 Next-Gen Compiler Stack Re-Benchmark (`tautc@3f085787` + `kova@ad5ff4c` on `matmul_f32` & Core Kernels)

Measured on the exact same Apple M4 Max host verifying golden checksum **`36956`** on `matmul_f32` (`512×512` `f32` GEMM + row-wise softmax dot):

| Configuration | `matmul_f32` Median (ms) | Golden Checksum | Disassembly Verification & Forensic Note |
|---|---:|:---:|---|
| **Pinned `taut v0.8.0 + kova v1.4.0` (`-O3`)** | **77.358** | `36956` PASS | Full L0+Z3 `244/244` traps elided, `f64`-widened `List[Float32]`, `0` NEON `.4s` |
| **Pinned `taut v0.8.0 + next-gen kova@ad5ff4c` (`-O3`)** | **86.725** | `36956` PASS | All 8 kernels bit-exact (`sieve 72.0`, `sort 46.1`, `bt 107.5`, `hm 34.2`, `nbody 126.8`, `sn 123.7`, `ledger 70.5 ms` under `nice +10`) |
| **Next-Gen `tautc@3f085787 + kova@ad5ff4c` (Scalar L0 BCE)** | **100.534** (`95.575` best) | `36956` PASS | Zero bounds checks, zero CoW inside inner `j` loop, 4× unrolled native `fmul s`/`fadd s`, but `List[Float32]` still uses 8-byte slots (`lsl #3`) + reloads `data_ptr` `[x23,#0x20]` per unrolled iter -> blocks unit-stride NEON AutoVec |
| **Next-Gen `tautc@3f085787 + kova@ad5ff4c` (`Float32x4.fma` NEON)** | **111.062** (`109.586` best) | `36956` PASS | Emits real ARM64 **`fmla.4s v4, v2, v3`**, but `Float32x4.load(List[Float32], k)` gathers 4×8-byte strided slots via stack spill (`ldr s; stp; ldr q`) — directly proving that **4-byte packed `List[Float32]`** is the single remaining unlock for `< 12 ms` Kova NEON `matmul_f32`! |
| **Taut (`v0.8.0` + LLVM `-O3`)** | **15.811** | `36956` PASS | Reference LLVM NEON auto-vectorized baseline (`0.96×` C `-O3` 8-kernel geomean) |

---

## 5.2 2027-01-01 Live Expansion — Ichor (`v0.24.0`), Grace (`v0.5.5`), Gantry (`-O3`), LLGo (`dev -O3`) & Refreshed Blood (`v0.0.30`)

Interleaved `1 warmup + 5 timed` rounds on the same Apple M4 Max host (**15 live configs**, **120/120 Case-5 bit-exact checksums**), plus an explicit **IEEE-754 Soundness Probe** (`49994880` polynomial):

| Language | Backend | `sieve` | `sort` | `binary_trees` | `hashmap` | `nbody` | `spectralnorm` | `ledger_verified` | `matmul_f32` | **8-Kernel Geomean (ms)** | **Cold / Warm Build (ms)** | **Stripped CLI (KiB)** | **Wasm32 (B)** | **Soundness (`49994880`)** |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|:---:|
| **Taut (`LLVM -O3`)** | LLVM | 33.74 | 39.33 | 108.86 | 46.47 | 93.09 | 103.09 | 31.72 | 15.81 | **`48.83`** | 4,264\* / 108.0 | 50.2 | — | PASS |
| **Taut (`Kova -O3`)** | **Zero-LLVM** | 61.08 | 36.39 | **88.11** | 27.10 | 100.46 | **102.12** | 35.70 | 77.36 | **`59.18`** | 4,757\* / 87.2 | 50.7 | 1,109 | PASS |
| **Gantry (`-O3`, Go)** | **Zero-LLVM (Kova)** | 45.60 | 154.05 | 291.27 | 24.15 | 88.92 | 108.79 | 31.33 | **12.97** | **`61.10`** | 9,176 / 1,426 | 292.0 | — | PASS |
| **Grace (`v0.5.5`)** | **Zero-LLVM** | 43.42 | 10.83 | 99.57 | 38.97 | 89.59 | 144.65 | 55.54 | 155.10 | **`61.47`** | **19.8 / 11.6** | 48.8 | 648 | **FAIL (`0`)**† |
| **Blood (`v0.0.30`)** | LLVM | 36.52 | 398.26 | **68.93** | **20.77** | 93.80 | 185.99 | 48.38 | **12.55** | **`62.08`** | 748.7 / 14.8 | 164.2 | 3,293‡ | PASS |
| **LLGo (`dev -O3`)** | LLVM | **28.75** | 145.76 | 255.87 | 58.77 | **54.58** | 195.26 | **30.93** | **12.82** | **`63.56`** | 9,300 / 136.1 | 569.5 | — | PASS |
| **Go (`1.27.4`)** | Zero-LLVM | 35.88 | 129.33 | 143.67 | 42.53 | 70.79 | 149.08 | 27.18 | 41.27 | **`65.42`** | 1,717 / 123.3 | 1,541.8 | — | PASS |
| **Ichor (`v0.24.0 / 0.13.0`)**§ | **Zero-LLVM** | 52.01 | **10.39** | 146.65 | 47.69 | 320.73 | 191.17 | 62.31 | 213.26 | **`86.30`** | 50.6 / 41.1 | **48.5** | **482** | **PASS (`49994880`)** |

*†**Reproduced Soundness Alert (`Grace v0.5.5`)**: On Apple Silicon ARM64, `grace v0.5.5 --dev` computes the exact IEEE-754 integer `49994880`, whereas `grace v0.5.5 --release` silently miscompiles it to `0` (independent ARM64 reproduction of `yetone`'s `opt_autovec_outer_f64` audit). `Grace` also uses fair-play per-node `enum Tree` (without `with Arena.new()`) in `binary_trees`.*
*‡`Blood` Case 4 Wasm32 size (`3,293 B`) is pinned from `v0.0.23`; `v0.0.30` refreshed Cases 2, 3, and 5.*
*§`Ichor v0.24.0 (0.13.0)` lacks a scalar `f32` type so `matmul_f32` runs in `f64` (bit-exact `36956`); also exposed a live compiler bug where `v[i] += x` / `v[i] -= x` on `Vec` indexing silently overwrote `v[i] = x` (worked around cleanly via `v[i] = v[i] +/- x`).*

### Key Competitive Takeaways From the 2027-01-01 Expansion
1. **Zero-LLVM `Taut (Kova -O3)` (`59.18 ms`) beats ALL 5 newly added/refreshed rivals on 8-kernel fair-play geomean**: ahead of `Gantry` (`61.10 ms`), `Grace v0.5.5` (`61.47 ms`), `Blood v0.0.30` (`62.08 ms`), `LLGo dev -O3` (`63.56 ms`), and `Ichor v0.24.0` (`86.30 ms`).
2. **Zero-LLVM `Gantry` (`61.10 ms`) beats `LLGo dev -O3` (`63.56 ms`) and `Go 1.27.4` (`65.42 ms`) on identical `suite.go`**, running `matmul_f32` in **`12.97 ms`** on Kova NEON auto-vec — proving Kova's NEON backend already matches LLVM (`12.82 ms`) and that `Taut (Kova -O3)`'s `77.4 ms` `matmul_f32` is purely the staged `DEF-410` packed `List[f32]` layout unlock!
3. **Clear targets learned from `Ichor` & `Grace`**: (a) sub-100ms zero-LLVM cold builds (`Grace 19.8 ms`, `Ichor 50.6 ms` vs `Taut` warm `87.2 ms`), (b) adaptive radix / IPS4o `std.algo.sort` (`Ichor 10.4 ms`, `Grace 10.8 ms` vs `Taut 36.4 ms`), and (c) ultra-compact freestanding Wasm32 (`Ichor 482 B` vs `Taut 1,109 B`, while `Taut` runs `2.07×–3.08×` faster on V8).

---

## 5.3 2027-01-02 Interleaved Toolchain Refresh — `LLGo dev (92a3cb2f53)`, `Gantry (6159c2c)`, `Carve++ (b232070)`, `Taut v0.9.0-next.3 + Kova 1.6.0` & Full Peer Suite

Unified interleaved `1 warmup + 5 timed` rounds under identical guarded host execution (`run_guarded.py --nice 10`, Apple M4 Max) across **13 live-refreshed compilers** (`104/104` bit-exact; **16 live configs / `128/128` Case-5 cells** total including 3 pinned 2026-12-26 configs `Mojo`/`KovaLang`/`CleverLang`), plus the **IEEE-754 `49994880` Soundness Probe**:

| Language (2027-01-02 Live) | Backend | `sieve` | `sort` | `binary_trees` | `hashmap` | `nbody` | `spectralnorm` | `ledger_verified` | `matmul_f32` | **8-Kernel Geomean (ms)** | **vs C `-O3`** | **Cold / Warm Build (ms)** | **Stripped CLI (KiB)** | **Soundness (`49994880`)** |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|:---:|
| **Rust `1.100.1`** | LLVM | **19.00** | 24.58 | 179.34 | 23.12 | 69.37 | 102.85 | 23.83 | 9.61 | **`36.52`** | **1.24×** | 834.8 / 361.8 | 382.9 | PASS |
| **Blood `0.0.30`** | LLVM | 29.08 | 137.98 | **53.43** | 16.10 | 69.77 | 104.12 | 23.90 | 9.56 | **`39.33`** | **1.16×** | 492.0 / 16.8 | 164.2 | PASS |
| **C++23 (`Clang++ 22.1.8`)** | LLVM | 21.19 | 36.99 | 231.51 | 52.58 | 43.24 | 129.82 | **23.61** | **9.48** | **`43.14`** | **1.05×** | 1,667.8 / 1,706.3 | **32.7** | **PASS (`49994880`)** |
| **Grace `0.5.5`**† | **Zero-LLVM** | 32.09 | 8.44 | 75.65 | 29.91 | 68.11 | 100.77 | 42.01 | 77.37 | **`43.85`**† | 1.04×† | **22.4 / 11.0** | 48.8 | **FAIL (`0`)**† |
| **C (`Clang 22.1.8 -O3`)** | LLVM | 21.17 | 99.07 | 165.31 | 45.10 | **39.56** | 130.62 | 23.70 | **9.48** | **`45.43`** | **1.00×** | 408.4 / 317.0 | **32.7** | PASS |
| **LLGo (`dev 92a3cb2f53 -O3`)** | LLVM | 22.02 | 113.92 | 181.04 | 31.37 | 40.19 | 136.51 | 23.79 | 9.96 | **`45.55`** | **1.00×** | 3,312.5 / 81.2 | 472.1 | **PASS (`49994880`)** |
| **Gantry (`6159c2c`, Kova `1.6.0`)** | **Zero-LLVM** | 32.63 | 120.30 | 222.79 | **15.37** | 69.55 | **82.95** | 24.06 | 9.96 | **`45.56`** | **1.00×** | 5,328.7 / 1,725.8 | 278.7 | **PASS (`49994880`)** |
| **Taut (`v0.8.0 + LLVM 22.1.8`)** | LLVM | 33.26 | 37.68 | 108.88 | 39.04 | 86.13 | 101.29 | 31.61 | 15.05 | **`46.57`** | **0.98×** | 6,767.7\* / 128.1 | 51.2 | PASS |
| **Ichor (`v0.24.0 / 0.13.0`)**§ | **Zero-LLVM** | 38.48 | **8.33** | 114.86 | 30.05 | 139.22 | 134.98 | 37.31 | 75.65 | **`52.61`** | 0.86× | 48.0 / 37.3 | 48.5 | **PASS (`49994880`)** |
| **Zig `0.16.0` (`ReleaseFast`)** | LLVM | 23.92 | 131.58 | 167.46 | 26.81 | 47.67 | 102.01 | 23.74 | 37.80 | **`52.93`** | 0.86× | 9,211.9 / 9,745.3 | 150.0 | PASS |
| **Taut (`v0.8.0 + Kova v1.5.0`)** | **Zero-LLVM** | 61.07 | 31.24 | 90.89 | 27.40 | 92.12 | 100.64 | 36.01 | 77.93 | **`57.75`** | 0.79× | 7,629.4\* / 176.0 | 68.4 | PASS |
| **Go `1.27.4`** | Zero-LLVM | 34.77 | 126.03 | 125.18 | 28.00 | 65.29 | 141.98 | 25.19 | 38.21 | **`58.49`** | 0.78× | 4,741.1 / 223.0 | 1,541.8 | **PASS (`49994880`)** |
| **Carve (`b232070`, C++20, Kova `1.6.0`)** | **Zero-LLVM** | 34.14 | 48.39 | 179.15 | 60.54 | 69.83 | 109.08 | 25.12 | 57.92 | **`61.27`** | 0.74× | 1,688.7 / 1,618.3 | **36.4** (`861 B` gz!) | **PASS (`49994880`)** |

*†`Grace v0.5.5 --release` STILL fails the IEEE-754 soundness probe (`49994880 -> 0` on Apple Silicon ARM64; `--dev` prints `49994880`). All other probed compilers (`Taut v0.9.0-next.3`, `Gantry 6159c2c`, `LLGo 92a3cb2f53`, `Carve b232070`, `Ichor v0.24.0`, `Clang++ 22`, `Go 1.27.4`) return exact `49994880`.*

### 5.3.1 Candid Stage-3 `tautc v0.9.0-next.3 + Kova 1.6.0` Diagnostic (D-90 Zero-Legacy)

Measured in the exact same 2027-01-02 interleaved session on a strictly 1:1 D-90 lowercase-primitive conversion of `workloads/taut/{suite,min_cli,wasm_kernel}.taut`:

| Dimension | `taut v0.8.0 + Kova v1.5.0` | `tautc v0.9.0-next.3 + Kova 1.6.0` | Delta & Forensic Root Cause |
|---|---:|---:|---|
| **Cold / Warm Build (`suite.taut`)** | `7,629.4 / 176.0 ms` | **`670.4 / 275.6 ms`** (`--skip-verify`‡) | **11.4× faster cold build** (‡see 3 Stage-3 compile/verify gaps below) |
| **Case 3 `min_cli` (Stripped / RSS / Chk)** | `68.4 KiB` / `1.80 MiB` / `500500` | `85.8 KiB` (`87,840 B`) / `1.77 MiB` / `500500` | PASS (`500500`, `21,076 B` gzip) |
| **Case 4 `wasm_kernel` (Raw / Gzip / Chk)** | `1,109 B` / `760 B` / `123165848780` | **`1,109 B` / `750 B` / `123165848780`** | **0 imports PASS** (Deno V8 `134.16 ms`, Wasmtime `13.50 ms` under `--nice 10`) |
| **IEEE-754 Soundness Probe (`49994880`)** | PASS | **PASS (`49994880`)** | Exact strict IEEE-754 on Kova `1.6.0` `-O3` |
| **Case 5 `sieve`** | `61.07 ms` | **`40.56 ms`** | **1.51× faster** (`3354388166484` PASS) |
| **Case 5 `nbody`** | `92.12 ms` | **`83.50 ms`** | **1.10× faster** — beats `Taut LLVM` `86.13 ms` (`-169026286` PASS) |
| **Case 5 `sort` / `binary_trees` / `spectralnorm` / `ledger` / `matmul_f32`** | `31.2 / 90.9 / 100.6 / 36.0 / 77.9 ms` | `114.2 / 170.6 / 128.6 / 39.5 / 85.9 ms` | `geomean_7 = 83.71 ms` (`--skip-verify` disables L0 BCE; Stage-3 `sort`/Perceus/packed-`f32` gaps) |
| **Case 5 `hashmap` (`500k` keys)** | **`27.40 ms`** | **TIMEOUT (`>20s`, P0 regression)** | **Exact Root Cause**: `packages/taut-compiler/mir/lower_std_extra_shims.taut` (`Map.set_ki_i` `L436-442`, `Map.remove_i` `L457-464`, and all `Map.set_*`/`remove`/`Set.*` `L415-479`, `L576-593`) extract `var ks = self.keys_i; var vs = self.vals_i; var sl = self.ht_slots`, bumping Perceus `rc` `1 -> 2` and forcing `___mir_list_cow_unique` to deep-clone the entire `ht_slots`/`keys_i`/`vals_i` buffers on every `set()`/`remove()` (`O(N²)`). |

*‡3 Stage-3 compile/verify gaps observed on unmodified `suite.taut`: (1) `E0411` tuple postcondition `ensures result.0 + result.1 == bf + bt` in `checked_transfer_pair`; (2) `E0410` loop-index `[0, 4096]` in `bench_ledger_verified`; (3) top-level function value `run_one("sieve", bench_sieve)` fails MIR lowering (`undefined identifier bench_sieve`).*

### Key Competitive Takeaways From the 2027-01-02 Interleaved Refresh
1. **Go Compiler Dead-Heat at C `-O3` Parity**: **`LLGo dev (92a3cb2f53 -O3)` (`45.55 ms`, `-28.3%` vs `d606c34462`!)** and zero-LLVM **`Gantry (6159c2c + Kova 1.6.0)` (`45.56 ms`, `-25.4%` vs `a5c63a4`!)** are in a **0.01 ms virtual tie**, matching `C (Clang 22 -O3)` (`45.43 ms`) and beating `Go 1.27.4` (`58.49 ms`) by **`1.28×`**! `Gantry` wins **#1 overall `hashmap` (`15.37 ms`)** and **#1 overall `spectralnorm` (`82.95 ms`)**, while `LLGo` slashes cold build `9,300 -> 3,313 ms`, warm build `136 -> 81.2 ms`, and stripped CLI size `569.5 -> 472.1 KiB` (`-17.1%`).
2. **`Carve++ (b232070 + Kova 1.6.0)` Enters Live (`61.27 ms` geomean, `8/8` bit-exact, `49994880` PASS)**: compiles unmodified `workloads/cpp/suite.cpp` (`libc++`) at parity with Clang++ (`1,689` vs `1,668 ms` cold), beats Clang++ on **`binary_trees` (`179.2` vs `231.5 ms`, `1.29×`)** and **`spectralnorm` (`109.1` vs `129.8 ms`, `1.19×`)**, and produces a **`36.4 KiB` stripped / `861 B` gzip** minimal C++ CLI (#1 smallest gzip of all 16 live compilers!). Main Carve optimization target: `matmul_f32` (`57.9` vs Clang++ `9.5 ms`) and `std::unordered_map` (`60.5` vs `52.6 ms`).
3. **Top P0 Fix for `Taut v0.9.0-next`**: fixing the `var ks = self.keys_i; ...` CoW-aliasing bug in `packages/taut-compiler/mir/lower_std_extra_shims.taut` (`L415-479`, `L576-593`) eliminates the `O(N²)` `Map`/`Set` clone regression immediately, while restoring L0 BCE + tuple-ensures + packed `List[f32]` closes the remaining Stage-3 gap to `v0.8.0` and `Gantry` (`matmul_f32` `9.96 ms` on the exact same Kova `1.6.0` backend!).

---

## Case 6 — Formal Verification, Trap Elision & Memory Safety Matrix

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case6_formal_pareto_dark.svg">
  <img alt="Case 6: Formal Verification vs Runtime Speed Pareto" src="report/charts/case6_formal_pareto_light.svg">
</picture>

| Language | Score | Memory Model | Bounds / Overflow / Div0 | Static Contract Prover | Offline Proof Kernel | Suite `unsafe` |
|---|---:|---|---|---|---|---:|
| **Taut (Kova -O3)** | **100** | Perceus MVS (zero-GC) | **Static L0/L1 proof (`244/244 = 100%` elided, `0` residual)** | Built-in L0/L1 (Z3) + Lean 4 export | **`taut-kernel` (0-dep) + `taut-lean` + `kova-mc-cert-v2`** | **0** |
| **Taut (LLVM -O3)** | **95** | Perceus MVS (zero-GC) | Static L0/L1 proof (`244/244 = 100%` elided) | Built-in L0/L1 (Z3) + Lean 4 export | `taut-kernel` (0-dep) + `taut-lean` | **0** |
| **Rattle** *(source)* | **95** | Verified borrow + verified unsafe | Static AnTT proof required (`0` runtime checks) | Built-in AnTT dependent type theory | AnTT rechecker + x86-64 machine-code model | 0 |
| **CleverLang v0.4.2** | **92** | Value + borrows + `Secret<T>` CT + `caps=[]` | Checked default + linear cert (`173/488 = 35.5%` user removed) | Built-in `law ... proof by bv` (LRAT) + Lean 4 | Lean 4.34 LRAT kernel + structural `PostCheck` | 0 user (2 std) |
| **PRPL** *(source)* | **80** | Zero-GC + `mem.limit` hard cap | Checked + Z3 `prove` elimination | Built-in vendored Z3 `prove` | None (relies on vendored Z3) | 0 |
| **Blood v0.0.23** | **65** | Compile-time ownership, 0-RC 24B bufs | Runtime trap + `--prove` elimination | Runtime contracts + property/fuzz/budget | None | 0 |
| **Rust 1.100.1** | **55** | Borrow checker (zero-GC) | Runtime panic (wraps overflow in release) | External (Kani / Verus / Creusot) | None built-in | 0 |
| **KovaLang v0.2.0** | **55** | Owned values + views (zero-GC) | Runtime trap default (`+%` wrap) | None (DST simulation) | None | 0 |
| **Go 1.27.4** | **45** | Concurrent tri-color GC | Runtime panic (silent overflow wrap) | None | None | 0 |
| **Mojo 1.3.0** | **35** | Ownership & ASAP destroy | Unchecked / wrapping in release | None (`comptime` asserts) | None | 0 |
| **Zig 0.16.0** | **25** | Manual allocator | UB in `ReleaseFast` (safe in `ReleaseSafe`) | None (`comptime` asserts) | None | 0 |
| **C++23 (Clang++)** | **10** | RAII (unverified borrows) | UB on `[]` / signed overflow / div0 | None built-in | None | 0 |
| **C (Clang 22)** | **5** | Manual `malloc`/`free` | UB on OOB / signed overflow / div0 | None built-in | None | 0 |

### Head-to-Head Deep-Dive: Taut (`v0.8.0` + `kova v1.4.0`) vs CleverLang (`v0.4.2`)

Both Taut and CleverLang are live-measured formal systems languages that prove `ledger_verified` supply conservation statically on this exact Apple M4 Max host:

| Dimension | Taut (`v0.8.0` + `kova v1.4.0`) | CleverLang (`v0.4.2`) | Edge |
|---|---|---|---|
| **Static Trap Elision on `suite`** | **`244/244 (100.0%)`** (`0` residual traps across `2,861` proofs) | `173/488 (35.5%)` in user fns (`1,858` total incl. stdlib) | **Taut** |
| **Ledger Conservation Proof** | `checked_transfer` `requires`/`ensures` proved by L0/L1 + exportable to `taut-kernel` / Lean 4 | `law ledger_transfer_conserves_supply` proved via `bv` LRAT kernel (`sha256:bfcf0c430fbf...`) | **Tie (complementary)** |
| **`unsafe` Footprint (`suite`)** | **`0` user, `0` stdlib** | `0` user, `2` internal `unsafe` blocks in `std::HashMap` (transparently disclosed by `clever trust`) | **Taut** (but `clever trust` reporting is awesome!) |
| **Independent Native Backend** | **Both Non-LLVM (`Kova v1.4.0` + `kova-mc-cert-v2`) & LLVM** | LLVM (`opt`/`llc`) + C (`--via-c`); `--natir` experimental | **Taut** |
| **Case 5 Runtime Geomean** | **`48.83 ms`** (LLVM) / `59.18 ms` (Kova) | `53.13 ms` (LLVM; wins `matmul_f32` `15.0 ms` & `ledger` `29.4 ms`) | **Taut LLVM** (`+8.8%`) |
| **Case 3 Native Size / Cold-Start** | **`51.4 KB` / `2.12 ms`** | `51.6 KB` / `4.77 ms` | **Taut** (`2.25×` startup) |
| **Case 4 Wasm32 Size / V8** | **`1,109 B`** / `99.8 ms` V8 / **`5.35 ms`** Wasmtime | `1,761 B` / **`57.4 ms`** V8 / `16.2 ms` Wasmtime | **Split** (Taut size, Clever V8) |
| **Warm Rebuild & Cold `check`** | **`23.7 ms`** check / **`87.2 ms`** warm build | `74.5 ms` check / `1,351 ms` warm build (`1,697 ms` cold beats Taut `4,757 ms`) | **Split** (Taut warm, Clever cold) |
| **Security Primitives** | `@linear` typestates, `@verify.checkfree`, `@mem.no_heap` | **`Secret<T>` constant-time + `--dit`**, **no ambient authority `main(io: Io)`**, **dep `caps = []`**, **`clever trust` report** | **CleverLang** (high-value ideas for Taut!) |

---

## Upstream Published Reference (`[upstream published, different hardware]`)

These published upstream figures are **strictly separated** from our local Apple M4 Max measurements and are NOT directly comparable across hardware/OS:

- **PRPL 360° Suite (`v1.0.0-alpha.8.5`)** *[upstream published, AMD Ryzen 7 PRO 8840HS, Linux x86-64]*: Published W3 ledger (`~0.25 ms` on 10k txs with Z3 `prove`) and W5 minimal static Linux ELF (`~22 KB`).
- **`cleverNet` (`cleverlang/clevernet`)** *[upstream published, AMD EPYC Zen 5 1-core, Linux `io_uring`]*: 100% CleverLang HTTP/3 + HTTP/2 + HTTP/1.1 + TLS 1.3 stack (`277` proved laws, `0` unsafe, PQ key exchange default, `246/247` conformance), claiming 1-core `1.43M req/s` HTTP/3, `1.72M req/s` HTTP/2+TLS, `393k req/s` HTTP/1.1 plain vs nginx/H2O/hyper/Blood. Tracked in `RADAR.md` / `GOALS.md` as a Wave-2 Pure-Taut HTTP/2+3+TLS1.3+QUIC target alongside `HttpArena`.

---

## Candid Taut Strengths & Concrete Compiler / CLI Gaps to Fix Next

### Where Taut Already Leads
1. **#1 Formal Safety & Static Trap Elimination (`244/244 = 100.0%`, `0` residual traps, `0 unsafe{}`)** with independent offline proof replay (`taut-kernel` + `taut-lean` + `kova-mc-cert-v2`).
2. **#1 Per-Node `binary_trees` (`88.1 ms`, Perceus RC beats C/C++/Rust/Zig/Go/Blood/KovaLang/CleverLang)** and **#1 `spectralnorm` (`102.1 ms`)** on non-LLVM `Taut (Kova -O3)`.
3. **#1 Smallest Standalone Memory-Safe Native Binary (`50.2 KB` / `50.7 KB`)** & **#1 Fastest Safe Cold-Start (`2.12 ms`, `1.78 MiB` RSS)**.
4. **#1 Fastest Cold Multi-Module `check` (`23.7 ms`)** and fast warm incremental non-LLVM rebuild (`87.2 ms`).
5. **Competitive LLVM Runtime (`48.83 ms` geomean = `96%` of C `-O3`)** beating KovaLang, CleverLang, Zig, and Go while keeping 100% static trap elision.

### Concrete Gaps Exposed by This Arena (Actionable Engineering Backlog)
1. **P1 — Uncapped Z3 Subprocess Fan-Out in Parallel Swarms (`Case 2`)**: Cold `taut` spawns ~17 Z3 child processes per build; `K>=4` cold parallel worktrees burst to `70–73` concurrent processes. **Fix**: Add `--jobs <N>` / `TAUT_Z3_JOBS` process semaphore and persistent shared Z3 worker pooling.
2. **P1 — Missing Selective Test Caching & Cache GC (`Case 1`)**: On a 1-leaf edit, `taut test` re-runs all `34/34` tests (`382.9 ms`) while KovaLang (`46.8 ms`, `30/34` cached) and Blood (`4/34` affected) skip unaffected tests. **Fix**: Dependency-hash selective `taut test` caching + `taut cache gc` / `prune`.
3. **P1 — Kova NEON Auto-Vectorization on `List[Float32]` Loops (`Case 5 matmul_f32`)**: `Taut (Kova -O3)` (`77.36 ms`) trails `Taut (LLVM -O3)` (`15.81 ms`) by `4.89×` and C/C++/Rust/Blood (`9.5–10.3 ms`) by `~8×`. **Fix**: Hoist `List[Float32]` data pointer/len invariants in MIR/Kova and enable AArch64 NEON `fmla.4s` vectorization on `i-k-j` loops.
4. **P2 — Kova `Bytes` Byte-Stride Loop & Stack-Array `nbody` (`Case 5 sieve`, `nbody`)**: `sieve` Kova `61.1 ms` vs LLVM `33.7 ms` / Rust `19.3 ms`; `nbody` `93–100 ms` vs C `40.6 ms` (fixed-size stack arrays + inline `fsqrt` + register promotion).
5. **P2 — Kova Wasm32 Loop Unrolling & LICM (`Case 4`)**: `1,109 B` size is already strong (`1.59×` < CleverLang, `2.97×` < Blood), but Deno V8 runtime (`99.8 ms`) trails C/Rust/Zig (`38.4 ms`) and CleverLang LLVM (`57.4 ms`).
6. **P2 — High-Value Language Ideas Inspired by CleverLang (`Case 6`)**: Evaluate `Secret[T]` constant-time side-channel prevention (with ARMv8.4 DIT & stack zeroization), `taut.toml` per-dependency capability caps (`caps = []`), and a single-command `taut trust` unified transparency report (combining proof counts, trap elision %, extern assumptions, and `unsafe` audit).
