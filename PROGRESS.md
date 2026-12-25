# Live Execution Progress (`PROGRESS.md`)

*Last updated: 2026-12-25 11:53 CST*

---

## 1. Serialized 1-at-a-Time `macos-latest` CI Merge Train

| Order | Repo | Branch / Commit | Local Gates | Remote CI / Merge Status |
|---:|---|---|---|---|
| 1 | `taut-lang/kova` | PR #85 (`f6f8ace`) | PASS | **MERGED & RELEASED** |
| 2 | `taut-lang/taut-kit` | PR #29 (`22521fc`) | PASS | **MERGED (`main` CI 4/4 GREEN)** |
| 3 | `taut-lang/taut-lean` | PR #28 (`0e4aafd`) | PASS | **MERGED (`main` CI + Nightly GREEN)** |
| 4 | `taut-lang/kova` | PR #86 (`8826b0f`, P0 AArch64 `FusionPlan` fix) | PASS (`502/502`, Lean 4 `0 sorry`) | **MERGED (`main` CI 13/13 + 5-platform Release `51675095974` GREEN)** |
| 5 | `taut-lang/wasmvm` | PR #21 (`60bf430`, 3.27× cold verify speedup) | PASS | **MERGED (`main` CI `51692090868` GREEN)** |
| 6 | `taut-lang/carve` | PR #34 (`f6b15d6`, ARCH-2F + watchdog) | PASS (`252/252` E2E, SQLite `-O2`, `0` lint) | **MERGED (`PR #34 4/4` & `main` CI `51703621578` GREEN)** |
| 7 | `taut-lang/gantry` | PR #54 (`75dd222`, ARCH-2C + ARCH-2F) | PASS (`54/54` Kova+AOT, clean-HOME `26k` proofs, `<=1450L`, `0` lint) | **MERGED (`PR #54 4/4` & `main` CI `51712540733` GREEN)** |
| 8a | `taut-lang/kova` | PR #87 (`5903b90`, unified P0 Stale-Load + Track 1 AutoVec + strict IEEE-754 FMA + `32->0` ptrs) | PASS (298/298 pins, 19 Lean 4 `0 sorry`, 265,132 TestFloat, 404 Z3, 225+123 Z3-free cert, `-O3` `taut-lean` `#print axioms` smoke PASS) | **MERGED (`PR #87 13/13 GREEN`, `main` CI & 5-platform Release running)** — next: sync `~/.local` -> `taut-lean#29` Nightly -> `taut#460` |
| 8b | `taut-lang/taut` | PR #460 (`feat/phase2-phase3-unified-train` @ `e52836f5`, incl. `D-88` + `tautc skill` + GPU/pyext fixes) | PASS (`S1->S2->S3` bit-exact `5,431` fns, `23/23 skill`, `S3` `taut-kernel` 20/20 100%, `H1-H24`, `Http11Probe 170/170`, `linear_relu`/`two_layer_mlp`/`0` pyext fwd-refs) | **11/15 GREEN**; local `e52836f5` ready to push immediately after `kova#87` Release + `taut-lean#29` Nightly refresh |
| 9 | `MDA2AV/HttpArena` | `frameworks/taut` (3 files pinned to `taut v0.8.0`) | `170/170` `Http11Probe`, `23.24M` pipelined-16 | Queued immediately after `taut v0.8.0` release |

---

## 2. Parallel Compiler & Primary Formal Coverage Tracks (Local Isolated Worktrees)

| Track | Repo & Worktree Branch | Goal | Status |
|---|---|---|---|
| **P0 Hotfix** | `kova` (`fix/p0-midend-stale-load-forwarding` @ `232554f`) | Fix P0 cross-arch Kova `-O2`/`-O3` mid-end stale load-forwarding miscompilation (`kova_p0_stale_load_repro.taut`: `-O0` PASS vs `-O2/-O3` FAIL; broke `taut-lean` nightly `#print`/`#check`) + Lean 4 `0 sorry` & Opt TV regression | **DONE (`232554f`, unifying onto Track 1 for single `kova#87` PR!) — Closed 3 coupled `FLAG_INVARIANT` holes (`opt/inline.taut`, `opt/aegraph_ops.taut`, `opt/licm.taut`), 4 Lean 4 `0 sorry` thms, 298/298 pins, `fuzz-opt 80` + `tck 40`, `-O0`/`-O2`/`-O3` repro `61 #print main()=>0` PASS!** |
| **PRIMARY Track 0** | `taut` (`feat/taut-100pct-formal-coverage`) | **#1 Primary Goal**: Drive `taut` formal coverage from `37%` (`1,926/5,130`) toward **100% (`0 NeedsProofOrSpec`)** via genuine L0 loop/summary automation + non-vacuous contracts across `packages/taut-compiler/*`, `taut-rt-core`, and `std/` (incl. `std/net/http` `@verify.model_check`) | **Running (Subagent)** |
| **DX Track (`skill`)** | `taut` (`feat/tautc-skill-subcmd` @ `c7b6a034`) | Add `tautc skill` subcommand (using `skills/*/SKILL.md` as Single Source of Truth) with `--list`/`--topic`/`--json`/`--verify-examples` delivering CI-verified exact syntax, 100% formal-coverage best practices, and pitfalls with 0% drift | **DONE (`c7b6a034`) — 7 upgraded/new `skills/*/SKILL.md`, 23/23 `--verify-examples` PASS, 15/15 FTDD negative controls, Lean 4 `0 sorry`, 103/103 driver tests; cherry-picked into `taut v0.8.0` train (`74fc57c7`, S1->S2->S3 bit-exact)!** |
| **Pointer Closure A** | `taut-rt` (`7865b898`), `wasmvm` (`eee005f8`), `keel` (`de933b75`), `taut-kit` (`88ebe237`) | Eliminate bare `Int`-as-pointer (`taut` 95, `wasmvm` 6, `keel` 4, `taut-kit` 3 -> `0`) via `Ptr`/`MutPtr`/`CStr`/nominal types (`S042`/`D-54`) | **DONE (108/108 editable -> `0`, 0 `S042`, all `H1-H24`/`gen_rt_pal`/Kova `live=0` PASS; queued for serialized CI)** |
| **Pointer Closure B** | `pivot` (`refactor/typed-ptrs-and-nominal-addrs` @ `804d765a`) | Eliminate all 153 bare `Int`-as-pointer sites across `pivot` (`runtime/`, `capi/`, `jit/`, `vm/`) via `Ptr`/`MutPtr`/`CStr`/nominal types (`S042`/`D-54`) | **DONE (`804d765a`) — 153 -> 17 (-89.4%, 31/32 files at 0, 0 `S042–S045` across 143 files, caught real `weakref.taut` NaN-box bug + real Kova default `fmla` 1-ULP IEEE-754 bug forwarded to Kova Track 1; Lean 4 `281+231` `0 sorry`, 52/52 Py 3.14t)** |
| **Compiler Track 1** | `kova` (`feat/multiarch-loop-autovec` @ `9f2bdc3`) | Multi-arch NEON/AVX2 auto-vectorization, loop opt, tiled interleaved stores, cold-call loop split + strict-IEEE `fmla` opt-in + Lean 4 `0 sorry` proofs + 32 bare-`Int` ptr cleanup | **DONE (`1dae084` + `9f2bdc3`) — Strict IEEE-754 FMA opt-in (`265,132/265,132` TestFloat `-O2`/`-O3` bit-exact, fixes Pivot 1-ULP), `saxpy_f32_64` `1.77×` wall / `-59.6%` insns, `bench_gemm -O3` `20.93 ms` (`1.12×` vs Clang 21), `rw07_mdspan -O2` `-11.0%` insns vs Clang 21, `bench_sha256_sort -O3` `-13.3%` (`-7.7%` insns vs Clang 21); 13 new Lean 4 `0 sorry` thms, 295/295 pins, 7,734 QF_BV, 225+123 Z3-free cert; bare-`Int` ptrs `32 -> 0` (0 `S045` / 0 lint across 64 files)!** |
| **Compiler Track 2** | `gantry` (`feat/perf-alloc-and-goroot-tail` @ `9f340d6e`) | Fix `string_parse_alloc` (`0.35×`), `wasmvm_exec` (`0.58×`), `sha256_pure_go` (`0.79×`), `http_loopback` (`0.83×`) + clear last 24 `$GOROOT/test` + 304 bare-`Int` ptr cleanup | **DONE (`9f340d6e`) — ALL 4 perf gaps now BEAT Go 1.27.4 (`string_parse_alloc 1.15×`, `wasmvm_exec 1.30×`, `sha256 1.57×`, `http_loopback 1.21×`; 18/18 non-EH `>=1.00×`, 19/19 lower RSS!), `$GOROOT/test` 2,485/2,509 (`100%` non-upstream-`types2Failures` + fixed real `cert_gc.taut` `LazyPush` bijection bug), ptrs `304 -> 27` (`ptr`-only `265 -> 4`, 0 `S042`)!** |
| **Compiler Track 3** | `carve` (`feat/libcxx-cxx23-expansion` @ `0f64c21`) | Expand unmodified upstream LLVM 23.1.7 `libc++` headers & C++20/23 runtime parity past 43 headers + A-08 soundness + bare-`Int` ptr closure | **DONE (`d55da77` + `0f64c21`) — Unmodified LLVM 23.1.7 `libc++` C++23 `5/109 -> 109/109 (100.0%, 0 errors)` & C++20 `109/109`, `16` runtime parity suites (`-O0 == -O2 == clang++ -O2`, incl. `<unordered_map>`/`<deque>`/`<list>`/`<tuple>`/`<expected>`/`<mdspan>`/IEEE-754 STL), `10×–36.7×` `libc++` compile speedup (`259/259` E2E in `179.7s`), `823` Lean 4 `0 sorry`, `169/169` pins, A-08 caught & fixed `--verify-c` branch-merge + `is_invariant` CABI hoist bugs, bare-`Int` ptrs `90 -> 0`!** |
| **Compiler Track 4** | `taut-lean` (`feat/lean436-frontend-expansion` @ `1949cd7`) | Expand official Lean 4.36.0 conformance (`602/3,399` -> major leap, `0` false accepts, `0 unsafe{}`) + A-08 `-O3` smoke hardening | **DONE (`1949cd7`) — Lean 4.36 `tests/elab` `602 -> 768` (`+166` / `+27.6%`, `0` lost, `768/768` vs `lean v4.36.0`, `0` false accepts; decls `+45%` to `2,891`, thms `+26.5%` to `1,068`; `FrontParseError -36.1%`), `0` TCB edits, `0 unsafe{}`, Workspace-58 `58/58` (`7,862` thms), `148/148` Kova+AOT (`live=0`), A-08 `-O3` `#print`/`#check`/`worker` smoke PASS!** |

---

## 3. Parallel Arena & Competitive Benchmark Tracks (`taut-arena`)

| Track | Subdirectory | Goal | Status |
|---|---|---|---|
| **Arena Track A** | `arenas/lean-kernel-arena/` | Fetch & run `arena.lean-lang.org` 492-test suite + `Init`/`Std` head-to-head benchmarks for `taut-lean` | **DONE (`5faa8f7`)** — `56/56` `bugs/` 100% rejected, `Std` 8T **`8.41s / 925 MB`** (`8.21×` vs `leanchecker`, `3.55×` vs `con-ron`, `nanoda_bin` OOMed!); mapped exact P0 (`3.1.0` 4 bugs + `3.2.0` flags) & P1 (`Trans.noConfusion` 1T cliff + worker stack + `let` memo) submission checklist |
| **Arena Track B** | `benchmarks/microgpt-taut/` | Implement clean `0 unsafe{}` `microgpt-taut` & benchmark single-core vs `microgpt-blood` + Clang C | **DONE (`7d7a809`)** — **704/704 (100%) traps eliminated**, 10/10 exact parity, Kova `631.5k tok/s` (`2.03×` vs Taut LLVM `311.7k`); root-caused 13× gap to Clang (`8.30M`) into 3 general compiler fixes (`tautc` native `f32`/packed `List[Float32]`, Kova NEON auto-vec, cross-fn inline) |
| **Arena Track C** | `benchmarks/convex-todo-wasm/` + `benchmarks/json-cap-taut/` | Implement clean `0 unsafe{}` Convex 10k-Todo Wasm32 (435 checks + proofs) & RFC 8259 JSON (`cap-taut`) vs peers | **DONE (`f052f3d`)** — Convex: `435/435`, `3.10 KB` zero-import `.wasm`, #1 build `19.4 ms`, `left` `2.26×` < TS (`view` `91.8µs` traced to Kova Wasm `br_table` -> Relooper `5–8×`); JSON: `318/318`, #1 lowest RSS (`3.08 MiB`), `std/json` LLVM `92%` of `serde_json`, Kova `359–460 MB/s` (traced to `kbc_emit` BCE wiring + `std.simd` lowering + `L0Env` index-fact bug forwarded to Track 0!) |
| **Arena Track D** | `arenas/http-arena/` | Maintain official `frameworks/taut` reference mirror, `Http11Probe` 170/170 evidence, and `gcannon` comparison vs Blood | **Ready (waiting `taut v0.8.0`)** |
| **Queued Wave 2** | `benchmarks/pivot-vs-angelo/`, `showcases/thinmatmul-taut/` | Strict-IEEE Python benchmark (`pivot` vs CPython 3.14t & Angelo 3.13) + verified native `ThinMatmul` in `taut-nn`/`taut-gpu` | **Queued** |
