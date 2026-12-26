# `taut-arena` — Cross-Ecosystem Goals, Frontier Radar, Benchmark Decisions & Reproducible Arenas

Canonical engineering hub tracking **Taut** (`taut`, `kova`, `taut-lean`, `carve`, `gantry`, `wasmvm`, `pivot`, `keel`, `taut-ai`/`taut-nn`/`taut-gpu`) against external public arenas, peer programming languages, proof checkers, and native toolchains under strict `D-84` zero-benchmark-hack methodology.

## Repository Map

| File / Directory | Purpose |
|---|---|
| [`GOALS.md`](GOALS.md) | Quantitative feature, conformance, formal-verification, and performance targets per compiler/engine |
| [`RADAR.md`](RADAR.md) | Curated technical radar of emerging languages, proof checkers, toolchains, and papers (with primary sources & dates) |
| [`DECISIONS.md`](DECISIONS.md) | Benchmarking & replication governance (`D-84` zero-hack rules, strict IEEE-754 parity, Go/No-Go decisions) |
| [`PROGRESS.md`](PROGRESS.md) | Live execution ledger across parallel tracks, arena submissions, and CI serialization queue |
| `arenas/http-arena/` | Official `MDA2AV/HttpArena` (`http-arena.com`) submission & local Docker `Http11Probe` / `gcannon` verification |
| `arenas/lean-kernel-arena/` | `arena.lean-lang.org` test suite integration, `0`-false-accept soundness checks, and instruction/RSS benchmarks for `taut-lean` |
| `benchmarks/microgpt-taut/` | Pure-Taut Karpathy `microGPT` (SIMD, column-packed weights, proved bounds elimination) vs `microgpt-blood` & Clang C |
| `benchmarks/convex-todo-wasm/` | Convex 10k-todo Wasm32 benchmark (435 checks + formal proofs) vs `zerolang`, `Blood`, `Rust`, `Ultra`, `Rattle` |
| `benchmarks/json-cap-taut/` | Verified RFC 8259 zero-copy JSON benchmark vs Rattle `cap`, Rust `serde_json`, and C `yyjson` |
| `benchmarks/pivot-vs-angelo/` | Strict-IEEE-754 Python numeric/runtime kernels comparing `pivot` vs stock CPython 3.14t & Angelo CPython 3.13 |
| `showcases/` | High-signal verified Taut reference implementations (`ThinMatmul`, agent-native 3D modeling, etc.) |

## Live Headline Scoreboard (Measured Locally, 2026-12-25)

| Arena / Benchmark | Taut Ecosystem Result | Peer Baseline | Status |
|---|---|---|---|
| **HttpArena (`http-arena.com`)** | `Http11Probe` **170/170** (`222/222` 0 fail); Docker 16-core `gcannon`: `2.15M` baseline / **`23.24M` req/s pipelined-16** | Blood `v0.0.22`: `2.15M` baseline / `21.15M` pipelined-16 (**Taut +9.9%**) | **Submitted** ([HttpArena#2175](https://github.com/http-arena/HttpArena/pull/2175), CI green) |
| **Lean Kernel Arena (`arena.lean-lang.org`)** | `taut-lean`: **`56/56` `bugs/` 100% rejected (`0` false accepts)**; Export `3.1.0` & `3.2.0`; `Std` (532 MB, 96k decls) 8T: **8.41s / `925 MB` RSS** (LLVM, **8.21× vs `leanchecker`**, **3.55× vs `con-ron`**) & **9.32s / 545.8B insts** (Kova) | Arena leaders (`mathlib` 6.74 GB): `bee-lean` (`12.3s / 74B`), verified AWS `Doppio` (`16.5s / 99.1B`), `aitp` (`39.6s / 815.7MB`) | **Submitted** ([lean-kernel-arena#598](https://github.com/leanprover/lean-kernel-arena/pull/598), awaiting CI approval) |
| **`microGPT` Single-Core (`microgpt-taut`)** | `0 unsafe{}`, **3,382 proofs**, **704/704 (100%) traps eliminated**, 10/10 exact name parity; Kova `-O3` **631.5k tok/s** (**2.03× faster** than Taut LLVM `311.7k`, **1.44× faster compile** than Clang) | Apple Clang 21 `-O3` NEON: `8.30M tok/s` (`fast-exp`) / `5.45M` (`strict-exp`); `microgpt-blood`: `10.04M` (M5 Pro). Root causes isolated in `tautc` (`f32->f64` lowering) & Kova (NEON auto-vec) | **Baseline Landed (`benchmarks/microgpt-taut/`)** — compiler fixes queued |
| **Convex 10k-Todo Wasm32** | **`435/435` PASS**, `48` L0 proofs (`0` Z3), **`3.10 KB`** `.wasm` (`0` imports — `5.29×` < Rust, `1.55×` < Blood), **#1 build `19.4 ms`** (`34×` < Blood, `20×` < Rust); V8 `left` `19.6µs` (`2.26×` < TS), `view` `91.8µs` (root-caused to Kova Wasm `br_table` CFG) | Local M4 Max V8: `zerolang` `10.6µs / 884B`, `Rust` `20.3µs / 16.8KB`, `Blood` `25.5µs / 4.92KB`, `TS` `41.5µs / 44.1µs left`, `Ultra` `46.3µs / 3.04KB` | **Baseline Landed (`benchmarks/convex-todo-wasm/`)** — re-bench on Kova `v1.4.0` Relooper queued |
| **Verified JSON (`cap-taut`)** | **`318/318` JSONTestSuite**, `0 unsafe{}`, `295` L0 proofs (`std/json` `3,224` proofs / `703` BCE), **#1 lowest Peak RSS** (`3.08/9.19/4.59 MiB` — `2.5×` < `yyjson`/`serde_json`); `std/json` LLVM `528.9 MB/s` (`92%` of `serde_json`), Kova scalar `359–460 MB/s` (`1.16–1.56×` > Python `_json`) | Local M4 Max: Python `_json` `291 MB/s`, Rust `serde_json` `574 MB/s`, Node V8 `973 MB/s`, `yyjson` `4.56 GB/s`, `simdjson` `4.83 GB/s`. Root-caused to `kbc_emit` BCE wiring & `std.simd` lowering | **Baseline Landed (`benchmarks/json-cap-taut/`)** — `kbc_emit` BCE + SIMD queued |
| **WasmVM (Wasm 3.0 + WASI)** | **82,374/82,374 (100%)** 12/12 specs; CoreMark **52,503** on `main` (**56,094** on queued branch); Sightglass **1.38–1.89×** vs Wasmtime | Wasmtime (`50,228`), Node V8 (`52,150`), Bun JSC (`54,634`) | **Verified on `main`** (PR queued -> release -> `wasm-coremark` PR) |
| **Carve (C89–C23 / C++98–C++26)** | **109/109** upstream LLVM `libc++` headers, `220/220` `c-testsuite`, `312` `c-torture -O2`, `288` `g++.dg`, `SQLite 3.7.17`, `0` bare-Int ptrs; compile **1.53–5.10×** vs Clang 21 | Apple Clang 21 (`-O2`): beats Clang on compile speed & majority of runtime suites | **Verified on `main`** (`carve#35` merged) |
| **Gantry (Go 1.24–1.28)** | `179/179` stdlib, `2,485/2,509` `$GOROOT/test`, wins **14/19** vs Go 1.27, #1 size (`36–246 KB`), `A-09` 5-color + ABI/RTTI DCE + static `funcval` | Lags Go 1.27 on `string_parse_alloc`, `wasmvm_exec`, `sha256` | **Verified on `main`** (`gantry#55` merged) |
| **Pivot (Python 3.14)** | `152` CPython 3.14 `Lib/test` PASS, `50/50` unit (`live=0`), `550` `0-sorry` Lean 4 theorems (`306` exported + `244` metatheory), `A-08`/`A-09` 5-color & universal lock-CFG gates | Matches/beats CPython 3.14.8 on `18/19` strict-IEEE-754 benchmarks | **Verified on `main`** (`pivot#30` merged) |
