# Ecosystem Goals (`GOALS.md`)

Quantitative, falsifiable milestones for full feature coverage, standards compliance, formal soundness, and competitive performance across the `taut-lang` ecosystem.

---

## 0. Primary North-Star Goal: **100% Formal Verification Coverage Across `Taut`**

**Achieving genuine, non-vacuous 100% formal verification coverage (`0 NeedsProofOrSpec`, zero vacuous `ensures true`, zero coverage-gate weakening) across the entire Taut compiler, runtime, proof kernel, and standard library is the #1 primary goal of the ecosystem.**

| Scope | Current Verified Baseline (2026-12-25) | Target | Anti-Cheat / Soundness Bar |
|---|---|---|---|
| `packages/taut-kernel` (pkg + 20 modules) | **100%** (`0 NeedsProofOrSpec`) | **100%** (locked) | `--require-full-coverage` default-ON via S3 `tautc-s3` |
| `packages/taut-rt-core` (36 microkernel kernels) | **100.0%** (`53/53`, `0 NeedsProofOrSpec`, `ac16b45f`) | **100%** (locked) | Default-ON `--require-full-coverage`, `@mem.no_heap`/`@verify.checkfree`, `0 unsafe` leaks |
| `packages/taut-compiler/{loader,syntax,comptime,mir,verify}` | **100.0%** (`3,718/3,718`, `0 NeedsProofOrSpec`, `ac16b45f`: `loader` 103, `syntax` 315, `comptime` 498, `mir` 729, `verify` 2,073) | **100%** (locked) | Genuine contracts/invariants + sound L0 automation + 24 new Lean 4 `0 sorry` thms (ZERO vacuous `ensures`) |
| `packages/taut-compiler/driver/cli.taut` (full 214-file self-hosting compiler) | **94.4%** (`5,018/5,316`: 4,923 Auto + 95 Lean, only 298 gaps — `-90.7%` from `3,204`; only 36 pure fns left in `driver`, 152 impure CLI I/O) | **100%** (`0 NeedsProofOrSpec`) | Genuine contracts/invariants + sound L0/HIR invariant automation (ZERO vacuous `ensures`, verified via `--spec-mutate` & negative controls, `S1->S2->S3` bit-exact) |
| `std/` (core frozen stdlib) | Auto-boosted w/ 0 edits (`std/math` `27.7%`, `std/encoding/json` `26.6%`, `std/io` `41.5%`, `std/net/http` `20.1%` + **4/4 `@verify.model_check`** wire protocol proof!) | **100%** (`0 NeedsProofOrSpec`) | Backwards-compatible `taut api check` (`ADR-0008`), zero vacuous specs |
| Downstream Compilers (`kova`, `carve`, `gantry`, `wasmvm`, `taut-lean`, `keel`) | `kova/verify` 91%, `wasmvm/core` 90.7%, `carve`/`gantry`/`taut-lean` pinned + Lean 4 `0 sorry` | **100%** across core compiler/verifier/kernel packages | Direct-production Lean 4 pins + `taut --require-full-coverage` |
| **Ecosystem Bare-`Int` Pointer Elimination (`S042`/`D-54`)** | **9/9 repos DONE locally**: `taut-rt` 0, `wasmvm` 0, `keel` 0, `taut-kit` 0, `taut-lean` 0, `kova` 0 (`5903b90`), `carve` 0 (`0f64c21`), `gantry` 304->27 (`ptr`-only 4), `pivot` 153->17 (31/32 files 0) | **0 bare-`Int` pointers** (`Ptr`/`MutPtr`/`CStr`/`CVoid` + zero-cost nominal pointer types) | `lint_style` `S042` = 0, ABI & `gen_rt_pal.py` / `taut api check` parity |

### 0.1 End-to-End 7-Layer Proof-Reach & Gap-Closure Plan (Preventing Rattle's Proof Cliff)
Every certified build receipt (`tautc build --receipt-out`) must transparently report **4 independent proof-reach stages** (never masking backend gaps behind a green source check):
1. **`Stage 1 (Source Spec)`**: `VerifiedHir` L0/L1/L2/L3 coverage (`0 NeedsProofOrSpec`, zero vacuous specs, `taut-kernel` offline Farkas/EUF/Resolution replay + `taut-lean --strict`).
2. **`Stage 2 (Lowering HIR ↔ MIR ↔ KBC)`**: Extend `high_mir_pcc` into per-function semantic equivalence checking (`AST/HIR == MIR == KBC/KIR`, replayed by `taut-lean --strict`) to close Layer 3–4 lowering/codec silent-bug gaps.
3. **`Stage 3 (Kova Mid-End Opt TV)`**: Per-pass Lean 4 metatheory (`KovaMetatheory.lean`, `0 sorry`) + automated Alive2/Z3 Translation Validation across integer, loop, vector, and FP transforms.
4. **`Stage 4 (Machine Code Cert `kova-mc-cert-v2`)`**: Expand Z3-free offline machine-code refinement + SAT non-vacuity replay from **leaf functions** -> **(a) loop functions via loop-invariant acyclic body splitting (`8c1bee5`, DONE locally: 50/50 real `-O0`/`-O2` loop binaries across 5 targets + 71 adversarial mutations + 7 Lean 4 `0 sorry` thms, 0 Z3!)** -> **(b) stack & general typed linear memory** -> **(c) strict IEEE-754 / bounded-error FP refinement**, culminating in `tautc verify-e2e --offline` (zero trust in `tautc`, `Kova`, or Z3).

### 0.2 Controlled Rolling Bootstrap (`taut-stage0` -> Pinned Pure-Taut Release Seed)
- Once **`taut v0.8.0`** ships with 6-platform SHA-256-pinned binaries and verified `TrueS2ToS3Bootstrap` bit-exact fixed point (`cli_s2.{kbc,o} == cli_s3.{kbc,o}`), `taut-lang/taut` may graduate from frozen Rust `v0.6.1-stage0-frozen` to a **controlled rolling Pure-Taut bootstrap seed** (`genesis v0.6.1 -> v0.8.0 -> ...`) **only when necessary** to remove Stage-0 limitations/defects that force verbose compiler workarounds or block 100% formal verification & performance in `tautc` itself.

---

## 1. Core Compilers & Proof Engines

### 1.1 `Taut` (`tautc`) & `std`
- [x] Genuine `S1 -> S2 -> S3` bit-exact self-hosting fixed point (`cli_s2.{kbc,o} == cli_s3.{kbc,o}`, `5,387` fns) — verified locally on `feat/phase2-phase3-unified-train@148fead5`.
- [x] `packages/taut-kernel` 100% default-ON proof coverage across package + all 20 modules (`0 NeedsProofOrSpec`).
- [x] RFC 9110/9112 HTTP/1.1 compliance (`Http11Probe` **170/170** scored / **222/222** total, 0 fail).
- [x] Merge unified train & publish **`taut v0.8.0`** 6-platform release (`https://github.com/taut-lang/taut/releases/tag/v0.8.0` LIVE: Linux x64/ARM64, macOS ARM64/x64, Windows x64/ARM64, `.deb`/`.rpm`, `SHA256SUMS.txt`, Homebrew tap, WinGet PR) + submit official **`http-arena/HttpArena#2175`**!
- [x] **CI & Self-Host Speed Gate (Wave 2F MERGED `51a2086c` + Kova macOS CI `ab0c460` — Direct Optimization, Zero Sharding Hacks)**: Eliminated O(N²) bundler/comptime/verifier/SHA-256 bottlenecks in Pure-Taut `tautc` (**`17.2×` faster frontend `385s -> 22.40s`, `6.93×` faster `S1->S2` `445s -> 64.2s`, `12.06×` fewer CPU insns**, verified LIVE on GitHub Actions cutting Linux `S1->S2->S3` CI from **`46m52s -> 4m48s` (`9.76×`!)** and `101-Mod` from **`22m34s -> 10m19s` (`2.19×`)**, `timeout-minutes: 20` merged in PR #461); Kova `macos-aarch64` CI cut from `25–35 min -> < 12 min` (`ab0c460`, zero lost coverage).
- [x] Raise full-compiler (`cli.taut`) proof coverage from `37.5%` (`1,926/5,130`) to **`94.4%` (`5,018/5,316`)** with **100.0% (`4,238/4,238`, `0 NeedsProofOrSpec`) across all 7 core packages** (`taut-rt-core`, `taut-kernel`, `loader`, `syntax`, `comptime`, `mir`, `verify`) (`ac16b45f` — next: rebase onto `51a2086c` + close final `36` pure `driver` fns!).
- [ ] **Wave 2–3 (`A-09`)**: Add two-sided `-O2`/`-O3` IR/disasm effect-coloring & cold-`noinline` bloat gate for `packages/taut-rt*` (incl. ARMv8.3-A Dekker fence lower-bound check), L0-proved bounded non-escaping small-container (`Bytes`/`List`/`TextBuilder`) stack promotion, LPT parallel build scheduling, and `0Hz` signal wait + idle scavenging.
- [ ] **Wave 3 DX & Security Language Proposals (from Peer Arena & `CleverLang` / `KovaLang` / `Blood` Benchmarks)**:
  - Add `--jobs` / `TAUT_Z3_JOBS` cap & shared Z3 daemon so `K=4..8` parallel multi-worktree agent swarms do not spawn `K × N_cpu` uncapped Z3 subprocesses.
  - Add content-addressed selective test caching (`taut test` skipping unaffected test modules on 1-leaf edits, matching Blood/KovaLang `4/34` re-execution) and `taut cache gc` / `prune`.
  - Evaluate **`Secret<T>` constant-time side-channel typing** (statically forbidding secret-dependent branches/table indices in `std/crypto` & TLS) and **dependency capability caps (`caps = []` in `taut.toml`)** alongside `D-88` scoped policies.

### 1.2 `Kova` (Multi-Arch Verified Backend — LLVM Gap-Closure & ISA Completeness Plan)
- [x] Zero-Z3 offline machine-code refinement & non-vacuity replay (`kova-mc-cert-v2`, 5 ISAs) + P0 AArch64 `FusionPlan` liveness proved in Lean 4 (`0 sorry`).
- [ ] **P0 Soundness Closure (Active)**:
  - [x] **Cross-Arch `-O2`/`-O3` Stale Load-Forwarding (`232554f`, DONE locally)**: Closed 3 coupled `OP_LOAD` `FLAG_INVARIANT` soundness holes (`opt/inline.taut` stripping callee-scoped `FLAG_INVARIANT`, `opt/aegraph_ops.taut` flow-insensitive load-GVN gate, `opt/licm.taut` removing `is_inv_non_stack` clobber bypass), proved 4 Lean 4 `0 sorry` theorems + 3 SHA-256 pins (`298/298`) + cross-arch AArch64/x86_64/RV64 FTDD tests.
  - [x] **Strict IEEE-754 FMA Gating (`1dae084`, DONE locally)**: Gated NEON `fmla` / AVX2 `vfmadd` / scalar `fmadd` contraction strictly behind explicit `FLAG_FAST_FP` opt-in (OFF by default under strict IEEE-754; fixes Pivot `phase43`/`phase44` 1-ULP divergence; verified `265,132/265,132` TestFloat `-O2`/`-O3` + Lean 4 `kova_strict_ieee_fma_contraction_gate_sound`).
  - Add mandatory `-O0` vs `-O2`/`-O3` differential fuzzing & release-binary (`-O3`) end-to-end smoke gates across `kova` and downstream nightlies (`taut-lean`, `carve`, `gantry`, `wasmvm`, `pivot`).
- [x] **Track 1 (`1dae084` + `9f2bdc3`, DONE locally)**: Multi-arch capability-registered (`AArch64` NEON/indexed-elem FMLA + `x86_64` SSE2/AVX2/FMA) `f32x4`+`f64x2` auto-vectorization, 1-vector remainder cleanup, rotated `v128` LSR, multi-width zero-fill idiom, boolean distributive factoring, coinductive GFP non-poison, 13 new Lean 4 `0 sorry` theorems, and **`32 -> 0` bare-`Int` pointer elimination**: `bench_gemm -O3` **1.12× faster than Clang 21**, `rw07_mdspan -O2` **beats Clang 21 on wall/insns/cycles** (strict IEEE-754), `bench_sha256_sort -O3` **-13.3%** (`-7.7%` insns vs Clang 21), `saxpy_f32_64 -O3` **1.77× faster / -59.6% insns**. (256-bit AVX2 RA/spill & SLP follow-up remain in Wave 2.)
- [x] **Wave 2 — Wasm32 Relooper / Stackifier, SIMD128 & Tail Calls (`1ad4a69`, DONE locally)**: Replaced flat `br_table` CFG state machine in `mod_wasm/` with Ramsey dominator-tree structured control flow (fail-closed `br_table` fallback on irreducible loops), 131 Wasm 2.0 SIMD128 ops (`0` relaxed-SIMD FMA), `return_call`/`return_call_indirect` tail calls (50k depth), and 20 Lean 4 `0 sorry` theorems (`KovaWasmMetatheory.lean`). Convex 10k-Todo Wasm32: **`view` `114.7 µs -> 21.8 µs` (`5.27×`, beating `zerolang` `32 µs`, `Blood` `46.1 µs`, `Rust` `50.4 µs`)**, `left` `5.1 µs` (`2.96×`), `.wasm` **`1,831 B`** (`-42.4%`, `0` `br_table`, `435/435`). (Wasm Atomics/Threads remain in Wave 3.)
- [ ] **Wave 2–3 — Per-ISA Instruction Completeness Closure**:
  - `AArch64`: add PAC/BTI (`ARMv8.3/8.5`), full NEON `tbl`/saturating ops, and SVE/SVE2 opt-in pack.
  - `x86_64`: [x] **OS/Privileged System Encoders (`4db03e2a`, DONE locally)**: `target/x86_64/ext_x64_sys.taut` (`syscall`/`sysretq`/`iretq`/`swapgs`/`rdmsr`/`wrmsr`/`lgdt`/`lidt`/`sgdt`/`sidt`/`ltr`/`invlpg`/`mov cr0,2,3,4,8`/`cpuid`/`rdtsc`/`rdtscp`/`cli`/`sti`/`hlt`/`pause`/`ud2`/`in`/`out`/`mfence`/`lfence`/`sfence`/`wbinvd` — 49/49 insns 129/129B `llvm-mc` exact + Z3 `X64-TOT` + Lean 4 `0 sorry`), unblocking `keel` `arch/x86_64` on `qemu-system-x86_64`; remaining: 256-bit AVX2 RA/autovec & AVX-512/EVEX.
  - `x86` 32-bit (`i686` / `x86_32`): [x] **Declarative Target Pack, Codegen, ELF32 (`EM_386`) & Live ISA Sim (`4db03e2a`, DONE locally)**: `target/x86_32/x86_32.taut` (`i686-linux-gnu`/`i686-elf`/`i686-windows`, 11/11 `pack-check`, `cdecl`, `legalize_soft64`, SSE2 FP, protected-mode OS ops, `EM_386` ELF32 + static Linux `ET_EXEC`, `sim_x86_32` `-O0`/`-O2` parity, Lean 4 `0 sorry`); remaining: PE32 Windows x86_32 object emission.
  - `RISC-V 64`: wire RVV 1.0 (`+v`) into `TargetOptCaps`, vector RA, and autovec; add `Zfh` (FP16) & `Zicond` codegen.
  - `ARM32` (`thumbv7m`): add hardware `VFPv4/FPv5` hard-float overlay (`+vfp`) & `ARMv8-M`.
  - `RISC-V 32`: add `+C` (compressed density), `+A` (atomics), `+F` (single-precision hard-float), and privileged CSR overlays.
  - `Xtensa`: wire MAC16 DSP & ESP32-S3 PIE SIMD encoders into `TargetOptCaps` / IR intrinsics lowering.
- [ ] **Wave 3 — Toolchain & Formal Long-Tail**: `unnamed_addr` + read-only `LinkOnceODR` constant-level ICF / per-section COMDAT (`A-09`, preventing cross-CGU `weak_odr` back-retention of dead functions across `gantry`/`carve`/`tautc`), TSan/MSan sanitizers, Windows `.pdb` generation, expanded GNU linker script support, formal FP approximate-equivalence error-bound certification (`NoCompiler` class), and RV32 ELF lifting cross-check (`rv2lean` class).

### 1.3 `Carve` (ISO C89–C23 / C++98–C++26, Zero LLVM)
- [x] `c-testsuite` 220/220, GCC `c-torture` **312/312**, `g++.dg` **288/288**, `cfuzz` 60/60, unmodified `SQLite 3.7.17` / `zlib` / `lz4` / `cJSON`, **109/109 (`100%`)** unmodified LLVM 23.1.7 `libc++` headers in BOTH C++20 & C++23, `32/32` std_parity, `run_e2e` **`265/265`**, **`880` Lean 4 `0 sorry`**, **`185/185` pins**, `20/20` DPOR, compile speed **1.41–6.22×** faster than Apple Clang 21 (`10×–36.7×` `libc++` speedup, `sqlite3.c` **1.53–1.55×** faster & **-17.6%..-20.9%** smaller stripped binary).
- [x] **Track 3 + Perf & `A-08`/`A-09` Hardening (`0709213`, DONE locally)**: Expanded unmodified upstream LLVM `libc++` C++23 `5/109 -> 109/109 (100%)`, eliminated `90 -> 0` bare-`Int` pointers, added static composite global & C++ `_ZTV`/`_ZTI` static reloc emission (`0` `.rodata` relocs, O(N) overlap verifier), general condition/range folding, `*p++` load-before-store, jump-chain threading, multi-block leaf inliner, sound sibling tail-calls (`22/22` bit-exact bench: `bench_gemm 0.91×/0.94×` strict IEEE-754 beating Clang 21, `bench_json_scan -O3 -12.1%`, `bench_cxx_oop -O2 0.98×`), and caught & permanently killed **5 real soundness bugs** (`DEF-267`..`DEF-271`: implicit `V128FmaF64`, dropped `noinline`/`always_inline`, same-block store-after-assume, plain `const T*` aliasing + inlined `is_invariant`, C99 §6.7.8p19 designated-init/union static reloc override)!
- [ ] **Wave 3 (`A-09`)**: LPT parallel CGU scheduling and lazy incremental shard reuse for multi-TU `libc++` builds.

### 1.4 `Gantry` (Go 1.24–1.28, Zero Go Toolchain / Zero C / Zero LLVM)
- [x] `179/179` (`100%`) `llgo2/test/std`, `2,485/2,509` (`99.04%`, `100%` of all applicable non-upstream-`types2Failures` tests) `$GOROOT/test`, #1 binary size (`36–246 KB`), #1 compile speed (`11.1×` cold vs Go).
- [x] **Track 2 (`9f340d6e`, DONE locally)**: Eliminated ALL 4 runtime gaps vs Go 1.27.4 (`string_parse_alloc 1.15×`, `wasmvm_exec 1.30×`, `sha256_pure_go 1.57×`, `http_loopback 1.21×`; **18/18 non-EH `>= 1.00×`**, **19/19 lower RSS**), fixed real `mir/cert_gc.taut` `LazyPush` bijection verifier bug, and reduced bare-`Int` pointers `304 -> 27` (`ptr`-only `265 -> 4`, `S042 = 0`).
- [ ] Merge Track 2 (`9f340d6e`) through serialized CI after `taut v0.8.0`.
- [x] **Wave 2D (`A-09` @ `84bbc96`, DONE locally atop rebased Track 2 `2dbb8ac`)**:
  - Two-sided `-O0`/`-O2` runtime 5-color effect-coloring gate (`52/52` exports) + cold-`noinline` bloat audit (fixed dropped `f.noinline` in `kbc_emit`, MT STW finalizer deadlock hazard, lock-free `ChanPtr.len`, `-91.9%` `rt_key_size_overflow_fail`, `-31.8%` `gc_push_frame`).
  - Closed-world ABI/RTTI deep pruning: negative `TypeAssert` folding (`DevirtCert` verified), non-reflection `StructType.Fields` pruning, reachable itab/method/RTTI table pruning (**`fmt_printf_struct -47.4%`, `16_goroot_syntax -40.4%`, `hello -32.9%`, `http_json -29.7%`**).
  - Static global Go `funcval` tables (zero `pkg$init`, joint fn+`.rodata` DCE), zero-byte capture closure `.rodata` reuse, immutable `.rodata` `zerobase` boxing (which also caught & fixed a real ZST slice `clear`/`copy` 128B overflow bug!), 4 new Lean 4 `0 sorry` theorems (`156` total), `500/500` `$GOROOT/test`.
- [ ] **Wave 3 (`A-09` Remaining)**: Non-escaping small map stack allocation (`<= 8` keys), unified per-P `cframe` pool + `O(1)` deep-stack `activeFrame` cursor, LPT + lazy incremental shard planning, and `0Hz` signal wait + idle GC scavenging.

### 1.5 `WasmVM` (Wasm 3.0 + WASI P1/P2/P3)
- [x] 12/12 official Wasm 3.0 spec suites (`82,374/82,374`, 100%), WASI P1 (`72/72`), `wasi-threads` (`126/126` stress), WASI P2/P3 (`153/155` non-mock 100%), beats Wasmtime (`1.38–1.89×`), V8 (`3.80–11.9×`), AND **Bun JSC OMG (`54,634`)** on CoreMark (**`56,094 iter/s` 5-run median, peak `56,898`, `-4.30%` PMU insns, `2.05 MiB` binary, `3.33 MiB` warm RSS**, `57b6f67`), plus permanent `A-08`/`A-09` Universal CFG Lock-Held Non-Reentrancy Audit (`5` real concurrency/UAF/`atomic.fence` bugs caught & fixed, `14/14` DPOR, `3` new Lean 4 `0 sorry` thms)!
- [ ] Complete WasmGC/P3 Tier-2 parity.

### 1.6 `Taut-Lean` (Independent Proof Kernel & Native Lean 4 Frontend)
- [x] `58/58` Workspace-58, `49/49` zero-axiom ecosystem metatheory, `12/12` `TautSpecDefs*.lean` (`1.29–3.43×` faster & `3.20–6.24×` lower RSS vs `lean v4.36.0`), `170/170` `ThinMatmul` (`1.73×` vs `nanoda_bin`, `2.77×` vs `leanchecker`), `0 unsafe{}`.
- [x] **Track 4 (`1949cd7`, DONE locally)**: Expanded official Lean 4.36.0 `tests/elab` conformance **`602 -> 768` (`+166` / `+27.6%`, `0` false accepts verified vs `lean v4.36.0`, decls `+45%` to `2,891`, thms `+26.5%` to `1,068`)**, `0` TCB edits, `0 unsafe{}`, Workspace-58 `58/58`, `148/148` Kova+AOT `live=0`, plus A-08 `-O3` `#check`/`#print axioms`/`worker` nightly smoke gate.
- [x] **Arena Track A P0/P1 Kernel Hardening (`b3ea0d6`, DONE locally)**: Zero wrong verdicts (`45 -> 0` false accepts, `112 -> 0` false rejects, `7 -> 0` `SIGBUS` across all `492` `arena.lean-lang.org` tests!), full Export `3.1.0`+`3.2.0` + universal symbolic prelude verification (`27/27` `bad-prelude/` caught), `Init.Prelude` 1T **`16.21s -> 0.08s` (`203×` faster)**, `Std` 1T **`33.90s / 558 MiB`** (`2.04×` faster than C++ `leanchecker` even at 1T!) & 8T **`8.03s / 931 MiB`** (`8.60×` vs `leanchecker`, `< 1 GB` RSS), 22 new Lean 4 `0 sorry` theorems (`ArenaKernelSoundness.lean`), `0 unsafe{}`, `0` edits in `lean_front/`. Ready to merge & submit to `arena.lean-lang.org`!

### 1.7 `Pivot` (Free-Threaded Python 3.14t+ Runtime & Tier-2 JIT)
- [x] **Wave 2G + Wave 3 (`42f3427` + `75beb80`, DONE locally)**: Permanent `A-09` two-sided 5-color runtime effect-coloring (`96/96` `-O0`/`-O2` KIR roots, `10/10` mutated neg controls) + `@mem.no_heap` on leaf lock/atomic primitives + **Universal CFG Lock-Held Non-Reentrancy Audit** (`49/49` lock-acquiring fns across `2,959` KIR fns, `0` violations; caught & fixed **10 real runtime/semantics bugs total**!) + general Tier-2 JIT passthrough `PyVal` returns (`P1-01`), native `array('f')` float32 & `bytearray` Tier-2/OSR lowering (P0-05 compliant), SmallInt/Float `list.sort` fast path, and `str.split`/`json.dumps` hot-path closure. **Strict-IEEE 8-workload benchmark: 8/8 >= 1.00× vs CPython 3.14.7t, 8/8 lower peak RSS (-21% to -63%), 8/8 bit-exact, 0 deopts** (`matmul_64 298.41×`, `saxpy_f32 145.20×`, `nbody_128 71.82×`, `dot_array_d 56.92×`, `sieve_bytearray_200k 10.13×`, `list.sort 2.54×`, `str.split 1.06×`, `json.dumps 1.00×`); `244`+`305` Lean 4 `0 sorry`, `50/50` Kova+AOT `live=0`, `59/59` E2E, `52/52` Py 3.14t.

### 1.8 `Keel` (Formally Verified Zero-Heap Capability Microkernel OS)
- [x] Verified zero-heap microkernel (`arch/{aarch64,riscv64,armv7em,riscv32}`), 0 bare-`Int` pointers (`de933b75`), `qemu-system-{aarch64,riscv64}` & `qemu-arm` Cortex-M4 boot verified.
- [ ] **Wave 2 — `x86_64` Bare-Metal Kernel (`arch/x86_64`)**: Build on Kova `target/x86_64/ext_x64_sys.taut` (GDT/IDT/TSS, 4-level PML4 paging, `invlpg` TLB shootdown, LAPIC/IOAPIC, `syscall`/`sysret`/`swapgs`, Multiboot2/Limine boot) with Lean 4 `0 sorry` proofs & `qemu-system-x86_64` CI boot gate.
- [ ] **Wave 3 — `x86` 32-bit (`i686`) Support** (if prioritized): Protected-mode 32-bit x86 / Multiboot1 boot & `qemu-system-i386` parity once Kova `target/x86_32` lands.

---

## 2. Public Arenas & Competitive Showcases

| Target | Primary Goal | Acceptance Criteria |
|---|---|---|
| **HttpArena (`MDA2AV/HttpArena`) & Wave-2 `cleverNet` Stack** | Official merged HTTP/1.1 submission (`frameworks/taut`) + Wave-2 Pure-Taut HTTP/2 + HTTP/3 + TLS 1.3 + QUIC (`std/net` / `taut-web`) | 3 clean files (`Dockerfile`, `meta.json`, `main.taut`) using pinned `taut v0.8.0`, `170/170` `Http11Probe`, `>= 23M req/s` pipelined-16; Wave-2: 100% Pure-Taut zero-`unsafe` TLS 1.3 + PQ (`ML-KEM-768`/`ML-DSA-65`) + HTTP/2 + HTTP/3 stack competing head-to-head with `cleverNet` |
| **Peer Native Languages 6-Case Arena (`benchmarks/peer-languages-arena/`)** | Reproducible 100% Pure-Taut data-driven 6-case head-to-head across 12 native/formal languages + interactive CSP dashboard & light/dark SVGs | Live verified bit-exact checksums across all 11 live compiler configs (`Taut` Kova+LLVM, `CleverLang`, `KovaLang`, `Blood`, `Zig`, `Rust`, `Go`, `C`, `C++`, `Mojo`) + honest recipes for `Rattle`/`PRPL`; close exposed Kova `matmul_f32`/`sieve`/Wasm32 & `taut` swarm/selective-test gaps |
| **Lean Kernel Arena (`arena.lean-lang.org`)** | Verified Pure-Taut checker entry (`taut-lean`) | `0` false accepts on all 234 negative tests, full pass on positive/Mathlib exports, competitive wall time / instructions / RSS |
| **`microgpt-taut` vs `microgpt-blood`** | Verified SIMD microGPT head-to-head | Identical model/prompt/token semantics, single-core Apple Silicon tok/s parity or win vs `microgpt-blood` & Clang C, L0-proved bounds elimination |
| **Convex 10k-Todo Wasm32** | Wasm32 speed + size + formal proofs | All 435 checks passing + compile-time correctness proofs; compete with `zerolang` (`32µs`), `Blood` (`46.1µs`), `Rust` (`50.4µs`, `16.8 KB`) |
| **Verified JSON (`cap-taut`)** | Proof-enabled zero-check JSON speed | Full RFC 8259 conformance + head-to-head MB/s vs Rattle `cap`, Rust `serde_json`, C `yyjson` |
| **`ThinMatmul` Verified Native Impl** | First verified Taut CPU/Metal `ThinMatmul` | Matches Lean-verified `izulin/thinmatmul` algorithm & demonstrates measurable speedup over baseline GEMM |
