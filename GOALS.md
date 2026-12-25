# Ecosystem Goals (`GOALS.md`)

Quantitative, falsifiable milestones for full feature coverage, standards compliance, formal soundness, and competitive performance across the `taut-lang` ecosystem.

---

## 0. Primary North-Star Goal: **100% Formal Verification Coverage Across `Taut`**

**Achieving genuine, non-vacuous 100% formal verification coverage (`0 NeedsProofOrSpec`, zero vacuous `ensures true`, zero coverage-gate weakening) across the entire Taut compiler, runtime, proof kernel, and standard library is the #1 primary goal of the ecosystem.**

| Scope | Current Verified Baseline (2026-12-25) | Target | Anti-Cheat / Soundness Bar |
|---|---|---|---|
| `packages/taut-kernel` (pkg + 20 modules) | **100%** (`0 NeedsProofOrSpec`) | **100%** (locked) | `--require-full-coverage` default-ON via S3 `tautc-s3` |
| `packages/taut-rt-core` (36 microkernel kernels) | `@mem.no_heap` / `@verify.checkfree` | **100%** (`0 NeedsProofOrSpec`) | Default-ON `--require-full-coverage`, `0 unsafe` leaks |
| `packages/taut-compiler/*` (`cli.taut` 5,130 fns) | **37%** (`1,926/5,130`: 1,888 Auto + 38 Lean, 3,204 NeedsProofOrSpec) | **100%** (`0 NeedsProofOrSpec`) | Genuine contracts/invariants + sound L0/HIR invariant automation (ZERO vacuous `ensures`, verified via `--spec-mutate` & negative controls, `S1->S2->S3` bit-exact) |
| `std/` (core frozen stdlib) | Partial (`std/net/http` 2,397 proofs, `std/math` / `std/io` / `std/encoding/json` verified) | **100%** (`0 NeedsProofOrSpec`, incl. `@verify.model_check` for `std/net/http` wire protocol) | Backwards-compatible `taut api check` (`ADR-0008`), zero vacuous specs |
| Downstream Compilers (`kova`, `carve`, `gantry`, `wasmvm`, `taut-lean`, `keel`) | `kova/verify` 91%, `wasmvm/core` 90.7%, `carve`/`gantry`/`taut-lean` pinned + Lean 4 `0 sorry` | **100%** across core compiler/verifier/kernel packages | Direct-production Lean 4 pins + `taut --require-full-coverage` |
| **Ecosystem Bare-`Int` Pointer Elimination (`S042`/`D-54`)** | **658 sites** (`gantry` 287, `pivot` 153, `taut` 98, `carve` 75, `kova` 32, `wasmvm` 6, `keel` 4, `taut-kit` 3, `taut-lean` 0) | **0 bare-`Int` pointers** (`Ptr`/`MutPtr`/`CStr`/`CVoid` + zero-cost nominal pointer types) | `lint_style` `S042` = 0, ABI & `gen_rt_pal.py` / `taut api check` parity |

### 0.1 End-to-End 7-Layer Proof-Reach & Gap-Closure Plan (Preventing Rattle's Proof Cliff)
Every certified build receipt (`tautc build --receipt-out`) must transparently report **4 independent proof-reach stages** (never masking backend gaps behind a green source check):
1. **`Stage 1 (Source Spec)`**: `VerifiedHir` L0/L1/L2/L3 coverage (`0 NeedsProofOrSpec`, zero vacuous specs, `taut-kernel` offline Farkas/EUF/Resolution replay + `taut-lean --strict`).
2. **`Stage 2 (Lowering HIR ↔ MIR ↔ KBC)`**: Extend `high_mir_pcc` into per-function semantic equivalence checking (`AST/HIR == MIR == KBC/KIR`, replayed by `taut-lean --strict`) to close Layer 3–4 lowering/codec silent-bug gaps.
3. **`Stage 3 (Kova Mid-End Opt TV)`**: Per-pass Lean 4 metatheory (`KovaMetatheory.lean`, `0 sorry`) + automated Alive2/Z3 Translation Validation across integer, loop, vector, and FP transforms.
4. **`Stage 4 (Machine Code Cert `kova-mc-cert-v2`)`**: Expand Z3-free offline machine-code refinement + SAT non-vacuity replay from **leaf functions** -> **(a) loop functions via loop-invariant acyclic body splitting** -> **(b) stack & typed linear memory** -> **(c) strict IEEE-754 / bounded-error FP refinement**, culminating in `tautc verify-e2e --offline` (zero trust in `tautc`, `Kova`, or Z3).

### 0.2 Controlled Rolling Bootstrap (`taut-stage0` -> Pinned Pure-Taut Release Seed)
- Once **`taut v0.8.0`** ships with 6-platform SHA-256-pinned binaries and verified `TrueS2ToS3Bootstrap` bit-exact fixed point (`cli_s2.{kbc,o} == cli_s3.{kbc,o}`), `taut-lang/taut` may graduate from frozen Rust `v0.6.1-stage0-frozen` to a **controlled rolling Pure-Taut bootstrap seed** (`genesis v0.6.1 -> v0.8.0 -> ...`) **only when necessary** to remove Stage-0 limitations/defects that force verbose compiler workarounds or block 100% formal verification & performance in `tautc` itself.

---

## 1. Core Compilers & Proof Engines

### 1.1 `Taut` (`tautc`) & `std`
- [x] Genuine `S1 -> S2 -> S3` bit-exact self-hosting fixed point (`cli_s2.{kbc,o} == cli_s3.{kbc,o}`, `5,387` fns) — verified locally on `feat/phase2-phase3-unified-train@148fead5`.
- [x] `packages/taut-kernel` 100% default-ON proof coverage across package + all 20 modules (`0 NeedsProofOrSpec`).
- [x] RFC 9110/9112 HTTP/1.1 compliance (`Http11Probe` **170/170** scored / **222/222** total, 0 fail).
- [ ] Merge unified train & publish **`taut v0.8.0`** 6-platform release.
- [ ] Raise full-compiler (`cli.taut`) proof coverage from `37%` (`1,926/5,130`) upward via systematic contract/invariant coverage.

### 1.2 `Kova` (Multi-Arch Verified Backend)
- [x] Zero-Z3 offline machine-code refinement & non-vacuity replay (`kova-mc-cert-v2`, 5 ISAs) + P0 AArch64 `FusionPlan` liveness proved in Lean 4 (`0 sorry`).
- [ ] **Track 1 (Active)**: Multi-arch capability-registered (`AArch64` NEON/FMADD + `x86_64` SSE2/AVX2/FMA) loop optimization, auto-vectorization, tiled interleaved stores, cold-call loop splitting, and strict IEEE-754 contraction rules — close Carve's `1.37×` gap on `bench_gemm` & `rw07_cxx23_mdspan` to **`<= 1.00×`** vs Apple Clang 21 (bit-exact, 0 `-ffast-math`).
- [ ] **Phase Next**: Formal FP approximate-equivalence error-bound certification (inspired by `NoCompiler v0.1.6`) & RV32 ELF lifting cross-check (`rv2lean` class).

### 1.3 `Carve` (ISO C89–C23 / C++98–C++26, Zero LLVM)
- [x] `c-testsuite` 220/220, GCC `c-torture` 257/257, `g++.dg` 225/225, unmodified `SQLite 3.7.17` / `zlib` / `lz4` / `cJSON`, 43 unmodified LLVM 23.1.7 `libc++` headers + 8/8 runtime suites, `run_e2e` 252/252, compile speed **1.53–5.10×** faster than Apple Clang 21.
- [ ] **Track 3 (Active)**: Expand unmodified upstream LLVM `libc++` coverage (`<map>`, `<set>`, `<unordered_map>`, `<deque>`, `<list>`, `<optional>`, `<variant>`, `<memory>`, `<functional>`, `<sstream>`, `<chrono>`, etc.) with bit-exact runtime parity vs `clang++ -O2` and real single-header C++20 library compilation.
- [ ] Beat or tie Apple Clang 21 (`-O2` / `-O3`) on **8/8** benchmark workloads once Kova Track 1 lands.

### 1.4 `Gantry` (Go 1.24–1.28, Zero Go Toolchain / Zero C / Zero LLVM)
- [x] `179/179` (`100%`) `llgo2/test/std`, `2,485/2,509` (`99.0%`) `$GOROOT/test`, #1 binary size (`36–246 KB`), #1 compile speed, beats Go 1.27 on 14/19 workloads (6/6 concurrency sweep).
- [ ] **Track 2 (Active)**: Eliminate runtime gaps vs Go 1.27 on `string_parse_alloc` (`0.35× -> >= 1.0×`), `wasmvm_exec` (`0.58× -> >= 1.0×`), `sha256_pure_go` (`0.79× -> >= 1.0×`), `http_loopback` (`0.83× -> >= 1.0×`) without regressing existing wins.
- [ ] **Track 2 (Active)**: Clear remaining 24 `$GOROOT/test` failures toward `2,509/2,509` (strictly honest `xfail`/`notapplicable`).

### 1.5 `WasmVM` (Wasm 3.0 + WASI P1/P2/P3)
- [x] 12/12 official Wasm 3.0 spec suites (`82,374/82,374`, 100%), WASI P1 (`72/72`), `wasi-threads` (`15/15`), WASI P2/P3 (`153/155` non-mock 100%), beats Wasmtime (`1.38–1.89×`) & V8 (`3.80–11.9×`) on Sightglass and CoreMark (`52,503` at `2.67 MiB`).
- [ ] Close remaining ~4% CoreMark gap vs Bun JSC OMG (`54,634`) and complete WasmGC/P3 Tier-2 parity.

### 1.6 `Taut-Lean` (Independent Proof Kernel & Native Lean 4 Frontend)
- [x] `58/58` Workspace-58, `49/49` zero-axiom ecosystem metatheory, `12/12` `TautSpecDefs*.lean` (`1.29–3.43×` faster & `3.20–6.24×` lower RSS vs `lean v4.36.0`), `170/170` `ThinMatmul` (`1.73×` vs `nanoda_bin`, `2.77×` vs `leanchecker`), `0 unsafe{}`.
- [ ] **Track 4 (Active)**: Drive official Lean 4.36.0 conformance suite up substantially from `602/3,399` with **0 false accepts**.
- [ ] **Arena Track A (Active)**: Benchmark & qualify `taut-lean` on the official **Lean Kernel Arena** (`arena.lean-lang.org`: 234 neg + 268 pos + Mathlib export), targeting **0 wrong verdicts**, low RSS (`< 1 GB` class like `aitp`), and top-tier verified-checker speed (challenging `leap-kernel` / `Doppio`).

### 1.7 `Pivot` (Free-Threaded Python 3.14t+ Runtime & Tier-2 JIT)
- [ ] Benchmark & verify `pivot` against stock CPython 3.14t and Angelo CPython 3.13 (`call-me-sensei-app`) on strict IEEE-754 numeric/runtime kernels (`matmul_64`, `saxpy_f32`, `nbody_128`, `dot_array_d`, `sieve_bytearray_200k`, `list.sort`, `str.split`, `json.dumps`).

---

## 2. Public Arenas & Competitive Showcases

| Target | Primary Goal | Acceptance Criteria |
|---|---|---|
| **HttpArena (`MDA2AV/HttpArena`)** | Official merged submission (`frameworks/taut`) | 3 clean files (`Dockerfile`, `meta.json`, `main.taut`) using pinned `taut v0.8.0`, `170/170` `Http11Probe`, `validate-frag`/`validate-json` clean, `>= 23M req/s` pipelined-16 |
| **Lean Kernel Arena (`arena.lean-lang.org`)** | Verified Pure-Taut checker entry (`taut-lean`) | `0` false accepts on all 234 negative tests, full pass on positive/Mathlib exports, competitive wall time / instructions / RSS |
| **`microgpt-taut` vs `microgpt-blood`** | Verified SIMD microGPT head-to-head | Identical model/prompt/token semantics, single-core Apple Silicon tok/s parity or win vs `microgpt-blood` & Clang C, L0-proved bounds elimination |
| **Convex 10k-Todo Wasm32** | Wasm32 speed + size + formal proofs | All 435 checks passing + compile-time correctness proofs; compete with `zerolang` (`32µs`), `Blood` (`46.1µs`), `Rust` (`50.4µs`, `16.8 KB`) |
| **Verified JSON (`cap-taut`)** | Proof-enabled zero-check JSON speed | Full RFC 8259 conformance + head-to-head MB/s vs Rattle `cap`, Rust `serde_json`, C `yyjson` |
| **`ThinMatmul` Verified Native Impl** | First verified Taut CPU/Metal `ThinMatmul` | Matches Lean-verified `izulin/thinmatmul` algorithm & demonstrates measurable speedup over baseline GEMM |
