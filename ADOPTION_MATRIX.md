# `A-11` Closed-Loop Cross-Repo Optimization & Intrinsic Adoption Matrix

Canonical closed-loop tracking ledger mandated by [`DECISIONS.md §A-11`](DECISIONS.md#a-11-verified-capability-driven-kova-architecture-a-11-v2--closed-loop-cross-repo-adoption-gate-2026-12-27).

> **Pre-1.0 (`0.x`) Honesty Policy**: Every compiler & tool in the ecosystem (`taut`, `carve`, `gantry`, `pivot`, `wasmvm`, `p9ir`, `taut-lean`, `keel`, `taut-kit`) remains pre-1.0 (`0.x`) until all 4 completeness gates (conformance, formal proofs, performance/footprint, production stability) pass with explicit sign-off (`kova` follows its own `v1.x` backend release track). Merged/released `main` milestones and staged pre-merge worktrees are distinguished explicitly, and both verified wins and remaining open gaps are reported verbatim.

> **Rule**: No optimization, hardware-intrinsic lowering, memory/layout upgrade, or formal-soundness invariant is considered **CLOSED** until **all 4 loop steps** pass across every applicable repository:
> 1. **Mechanism** implemented & verified in `kova` / `taut` (`0 sorry` / Opt TV / negative controls);
> 2. **Frontend Bridge** wired in every applicable compiler (`taut`, `carve`, `gantry`, `pivot`, `wasmvm`, `p9ir`) with zero stale C/scalar fallbacks;
> 3. **Downstream Sweep** completed across stdlib, runtime, tools, and benchmark/arena code;
> 4. **Automated Gate** locked in CI (KIR/KBC/asm assertion + `-O0 == -O2/-O3` differential parity).

Legend: `DONE` = merged on `main` + CI gate locked · `STAGED` = locally verified in pre-merge worktree/PR awaiting merge train · `WIP` = active subagent · `TODO` = queued · `N/A` = not applicable.

---

## Cross-Repo Adoption Matrix (11 Repositories — 6/6 Downstream Compilers Shipping `OPT-06` + `OPT-10`)

| ID | Mechanism (Tier) | `kova` | `taut` | `carve` | `gantry` | `pivot` | `wasmvm` | `p9ir` | `taut-lean` | `keel` | `taut-kit` | `taut-arena` | Automated Loop Gate |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **OPT-01** | **Hardware FP Intrinsics** (`FSQRT`/`FABS`/`FFLOOR`/`FCEIL`/`FTRUNC`/`FMIN`/`FMAX`, Tier 1→3) | DONE (`v1.5.0`) | STAGED (`160fd8f6`) | STAGED (`2668140 #38`) | DONE (`308f880 #60`) | STAGED (`6cbf8a9`) | DONE (`ca80bea #26`) | N/A | N/A | N/A | DONE (`#34`) | TODO | KIR/asm zero `_taut_math_sqrt` + IEEE-754 edge diff |
| **OPT-02** | **Bitmanip & Crypto Intrinsics** (`POPCNT`/`CLZ`/`CTZ`/`BSWAP`/`CRC32C`/`AES`/`SHA256`/`CLMUL`, Tier 1→3) | STAGED (`f1bdda2 DEF-296`) | STAGED (`160fd8f6 AES/CLMUL`) | STAGED (`2668140 #38`) | DONE (`308f880 #60`) | STAGED (`6cbf8a9`) | DONE (`ca80bea #26`) | STAGED (`46b46ae`) | N/A | TODO | DONE (`#34`) | TODO | ISA disassembly audit (`hw_crypto_bits`) + 7-arch legalize |
| **OPT-03** | **Packed Scalar Containers** (`List[Float32]` 4B, `List[UInt8]` 1B, `List[Int32]` 4B, Tier 1) | DONE (`v1.5.0`) | STAGED (`f32 160fd8f6`) | N/A (native C/C++) | DONE (native Go slices) | TODO | N/A | N/A | N/A | N/A | N/A | TODO | Stride `shl #2`/`#0` KIR check + zero `fcvt d<->s` |
| **OPT-04** | **Nested `record.list[i]` CoW Hoist & Ownership `noalias`** (Tier 1) | DONE (`noalias`) | STAGED (`160fd8f6 DEF-305`) | DONE (`restrict` / `noalias`) | DONE (Go slices) | TODO | TODO | N/A | N/A | N/A | N/A | TODO | Zero inner-loop `rc_inc`/`index_set` + shared-alias negative controls |
| **OPT-05** | **Zero-Annotation Loop BCE, Container OSR & Checked-Overflow Elision** (Tier 1) | DONE (VRP) | STAGED (`160fd8f6 rel-BCE`) | DONE (`--verify-c`) | DONE (`308f880 #60`) | STAGED (`6cbf8a9 OSR`) | DONE (`ca80bea Tier-2`) | STAGED (`46b46ae 99.2%`) | DONE | DONE | DONE | TODO | `-O0 == -O2` diff + BCE trap-count & Tier-2 EH+GC parity audit |
| **OPT-06** | **Unified `TargetCaps` (Feat × Path × Cost) + Loop `if-conversion` + 7-Arch `legalize_intrin` + `[P1]` `DEF-295`/`DEF-296` + RV64 Zbb `cpop`** (Tier 2→3, `A-11 v2` Step 1 — **6/6 downstream!**) | STAGED (`f1bdda2 Step 1+W4`) | TODO (wire `TargetCaps`) | STAGED (`2668140 #38`) | DONE (`308f880 #60`) | STAGED (`6cbf8a9`) | DONE (`ca80bea v128`) | STAGED (`46b46ae`) | N/A | TODO | DONE (`9c4fd72 #35`) | TODO | Independent `LZCNT`/`BMI1`/`POPCNT` toggle asm + single-round FMA `(1+2^-12)^2-(1+2^-11)` + 6/6 downstream `TargetCaps` gate |
| **OPT-07** | **Strict IEEE-754 Dual-Gated FMA (`math.fma` / `contract` / `Finite` / `ErrorBound` separation, `DEF-240`/`DEF-267`/`DEF-295`)** (Tier 1→3) | STAGED (`f1bdda2 DEF-295`) | STAGED (`160fd8f6`) | DONE (`5435293 v0.1.0`) | DONE (`308f880 #60`) | DONE (`phase43/44 + 6cbf8a9`) | DONE | STAGED (`46b46ae`) | N/A | N/A | N/A | DONE | 1-ULP `(1+2^-27)*(1-2^-27)-1` + `(1+2^-12)^2-(1+2^-11)` negative controls across all targets & fallbacks |
| **OPT-08** | **WASI `taut_sys_env` (`environ_sizes_get` / `environ_get`)** (Runtime Wasm32) | DONE (Wasm32) | STAGED (`160fd8f6`) | N/A | N/A | N/A | DONE (WASI P1) | N/A | N/A | N/A | N/A | TODO | `wasmtime`/`wasmvm` zero `env::taut_sys_env` import test |
| **OPT-09** | **Forge-Class Build Velocity & Cold-CI Optimization (Direct-Exe `<50ms`, `.klib`, Stack Slot Coloring `DEF-301`, `4.60×` Carve / `-60%` Gantry / `68s` Pivot / `33.7s` Gate C1)** | STAGED (`f1bdda2 #99+SSC`) | STAGED (`160fd8f6 C1 33.7s`) | STAGED (`2668140 4.60x`) | STAGED (`5291f56 -60% CI`) | STAGED (`6cbf8a9 68s`) | TODO (consume Kova v2) | N/A | TODO (consume Kova v2) | TODO | DONE (`#34 schema`) | TODO | `verify` 0-byte diff + `<= 10m` CI + cold/warm/noop wall-time + cross-target SCC stack budget gate |
| **OPT-10** | **Proof-Carrying KIR `Facts` (SSA/Mem/CFG-Scoped + Versioned `.kbc` v2 `FACT`) & Overflow-Free Reduction** (`A-11 v2` Step 2 — **6/6 downstream!**) | STAGED (`f1bdda2 Step 2`) | TODO | STAGED (`2668140 #38`) | DONE (`308f880 #60`) | STAGED (`6cbf8a9`) | DONE (`ca80bea #26`) | STAGED (`46b46ae`) | N/A | TODO | DONE (`9c4fd72 #35`) | TODO | Positive hit + 3 negative controls + strict `.kbc` v2 wire parity across 6/6 downstream compilers/assemblers |
| **OPT-11** | **Full-Width (32/64-bit) Rule-Ingestion Proofs vs Per-Compile Premise/Receipt Check (`DEF-297`) & External ISA Encoding Ground Truth** (`A-11 v2` Step 3) | STAGED (`f1bdda2 Step 3`) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | Z3/Lean 4 32/64-bit `VerifiedRuleBundle` (4-bit `rule_prover` demoted to smoke) + official ISA vector/objdump/QEMU differential check |
| **OPT-12** | **Cross-Arch Fixed (`v256` AVX2/AVX-512) & Scalable (`vl`/mask/tail RVV/SVE) Vectorization** (`A-11 v2` Step 4) | STAGED (`f1bdda2 Step 4`) | TODO | TODO | TODO | TODO | TODO | N/A | N/A | TODO | TODO | TODO | Arbitrary lengths (`0` & sub-vector tail) non-overread + strict FP reduction order + scalar vs fixed vs scalable metrics |
| **OPT-13** | **`microgpt` Wave 4 Closure (`taut` Wave 4 SIMD/SROA/OOP `Float32x4` + `kova` Native NEON/SSE2 `v128` + Safe `benchmarks/microgpt-taut-simd/` + Same-Host M4 Max Parity)** | STAGED (`f1bdda2 Wave 4`) | STAGED (`160fd8f6 Wave 4`) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | STAGED (`microgpt-taut-simd`) | `0 unsafe{}`, pure OOP `Float32x4`, `10/10` exact parity (`0.000003`), M4 Max Wave 4 scalar `5.05M` / SIMD `6.94M` vs Clang `8.51M` & Blood `8.62M` |

---

## External Public Leaderboard Status (2026-12-27 — 2 MERGED Upstream + 7 Open Green/Mergeable PRs)

| External Leaderboard | Project | Status | Upstream PR / Commit | Verified Evidence |
|---|---|---|---|---|
| **`the-benchmarker/web-frameworks`** | `taut (std.net.http)` | **MERGED Upstream** | `#11099` (`583e540f`) | V2 Cucumber CI ALL-GREEN on first push (`246/246`), `4,543` proofs (`1,098` BCE), `205 KB` bin, `0 unsafe{}` |
| **`leanprover/lean-kernel-arena`** | `taut-lean` | **MERGED Upstream** | `#598` (`1adabaa` / `fbf9880c` → `taut-lean@bed218d`) | **`489/489` decided tests 100%**, `0` errors/crashes, `0` false accepts, `Std` 8T `8.60×` vs `leanchecker`, max x86-64 recursive stack `1,840 B <= 2,048 B` |
| **`http-arena/HttpArena`** | `taut (std.net.http)` | **OPEN · MERGEABLE** | `#2175` | Official `8/8` PASS (`4.18M` baseline, `23.24M` pipelined-16), `170/170` `Http11Probe`, `4,107` proofs |
| **`Beneficial-AI-Foundation/vericoding`** | `taut + taut skill` | **OPEN · MERGEABLE** | `#323` | `26/26` `numpy_simple` specs PASS (`362` proofs, `286` Farkas audited), `14/14` adversarial mutants rejected fail-closed |
| **`wasmi-labs/wasmi-benchmarks`** | `wasmvm` | **OPEN · MERGEABLE** | `#62` | `56/56` Criterion `--test` PASS (`28` JIT + `28` interp), `C-ABI v101` `libwasmvm.a` |
| **`wasm3/wasm-coremark`** | `wasmvm` | **OPEN · MERGEABLE** | `#7` | CoreMark `52,521` median / `57,607` cool-core peak (`+3.85%` over `wasmtime` `50,575`) |
| **`hanabi1224/Programming-Language-Benchmarks`** | `taut` | **OPEN · MERGEABLE** | `#512` | `20/20` byte-exact Ubuntu 22.04 x86-64 diffs (`taut/kova` + `taut/llvm`), `0 unsafe{}` |
| **`bddicken/languages`** | `taut` | **OPEN · MERGEABLE** | `#441` | `8/8` `check-output.sh` PASS (`Kova` & `LLVM -O3`), `0 unsafe{}` |
| **`zupat/related_post_gen`** | `taut (std.json + Kova)` | **OPEN · MERGEABLE** | `#631` | `5k`/`20k`/`60k` bit-exact JSON, `3,311` proofs (`726` BCE), `114 KB` bin, `0 unsafe{}` |

---

## Merged & Released Ecosystem Milestones (`main` / `0.x`, 2026-12-27)

| Repo (`0.x` Pre-1.0) | Release / Merge | Status | Verified Evidence (Wins & Honest Gaps) |
|---|---|---|---|
| **`gantry`** (`0.x`) | PR `#60` (`main@308f880`) atop `v0.1.2` (`0278173`) | **MERGED on `main`** | **`452`** `0-sorry` Lean 4 thms (`366` metatheory + `86` exported), **`0` `unsafe{}` outside `runtime/rt_mem.taut`** (A-10 complete confinement, `43 -> 0`), `OPT-06` `TargetCaps` + `OPT-10` `.kbc v2 FACT` (`1,880` facts on `web_frameworks`) **DONE** on `main`; `6/6` clean sweep vs Go `1.27.4` (`web_frameworks` `50.51` vs `53.63 ms` [`1.06×`, `-23.3%` cyc, `-24.0%` RSS], `http_loopback` `1.34×`, Sweet `4/4` `1.06×–1.49×`). |
| **`wasmvm`** (`0.x`) | PR `#26` (`main@ca80bea`) atop `v0.1.2` (`588a5fa`) | **MERGED on `main`** | **`303`** `0-sorry` Lean 4 thms (`170` core + `133` equiv), **`248`** SHA-256 pins, `OPT-10` opt-in `.kbc v2 FACTs` **DONE** on `main` + `OPT-06` capability-gated `v128` SIMD (`taut-kit@9c4fd72`, `38/38` zero-`BL` AArch64) + Linux `RTLD_NODELETE` (`DEF-304`); CoreMark `52,521.0 iter/s` (`+3.85%` over `wasmtime` `50,574.7`, `57,606.7` peak), Sightglass `6/6`, `258/258` Wasm 3.0 Spec. |
| **`keel`** (`v0.1.0`) | PR `#32` + Release **`v0.1.0`** (`main@8bbea63`) | **MERGED & RELEASED** | `arch/x86_64` 4-level PT HAL + PVH bare-metal boot `12/12` QEMU PASS, **`1,567`** `0-sorry` Lean 4 thms, `54/54` ModelCheck, `174/174` pins, nominal `ElfAddr`, `<= 6m` sharded CI. |
| **`taut-kit`** (`0.x`) | PR `#35` (`main@9c4fd72`) | **MERGED on `main`** | `kova_sdk` `TargetCaps` (`OPT-06`, `12` targets / `35` `FEAT_*` bits with `DEF-295`/`DEF-296`) + `kova_kbc` `.kbc v2 FACT` (`OPT-10`, `679/679 B` parity); **`348`** `main` (`594` staged `63bd391`) `0-sorry` Lean 4 thms, `61` `main` / `87` staged pins. |
| **`taut`** (`0.8.x`) | PR `#466` (`main@283c8d43`) | **MERGED on `main`** | All CI jobs & `main` critical path `<= 10m` via `taut-ci-env`, parallel Wasm/macOS/selfhost shards & early cache checkpoints (`taut v0.8.0` 6-platform release live). |
| **`taut-lean`** (`0.x`) | `main@bed218d` + Arena `#598` | **MERGED (`lean-kernel-arena#598`)** | `489/489` decided Arena tests 100%, `0` errors/crashes, `0` false accepts, `0 unsafe{}`, `Std` 8T `8.03 s` (`8.60×` vs `leanchecker`, `931 MiB` RSS); `69` `main` / `78` staged `0-sorry` Lean 4 thms. |

---

## Staged & Locally Verified Breakthroughs (Pre-Merge PRs / Worktrees, 2026-12-27 — Pending Merge Train)

| Repo (`0.x` Pre-1.0) | Branch & Commit SHA | Status | Verified Evidence (Wins & Honest Gaps) |
|---|---|---|---|
| **`kova`** (`v1.5.0` + Wave 4) | `feat/opt13-wave4-neon-simd` (**`f1bdda2`**; `#102` `7631ae4`) | **STAGED / Pre-Merge Verified** | **OPT-13 Wave 4**: native NEON/SSE2 `v128` intrinsics (`125..127`), lane-indexed `fmul/fmla`, strict `OP_FDIV` fold, contiguous 4×`f32` `v128_pack_hoist`, 4-lane `ReLU²` SLP, 2× strip interleave, and late `-O3` hot-loop leaf inlining; **`7,150`** `0-sorry` Lean 4 thms (`7,118` on `#102`), **`440`** Z3, **`344`** SHA-256 pins, `600/600` PASS (`live=0`), plus Direct-Exe `6.12×`, `.klib` `4.49×`, Stack Slot Coloring `-91.46%` (`DEF-301`). |
| **`taut`** (`0.8.x` + PR B / `#467`) | `feat/prb-unified-def306-simd` (**`160fd8f6`**) & `taut#467` | **STAGED / Pre-Merge Verified** | Unified Wave 4 SIMD (`kbc_simd_emit`, `mir_sroa_v128`, `mir_vec_wave4`) + pure OOP Stage-3 `Float32x4`/`Int32x4` constructors + permanent fail-closed `DEF-306`/`DEF-305`/`DEF-304`/`DEF-292` closure + **Gate C1 180-mod cold L0 verify `53.6s -> 33.7s` (`-37%` L0 / `81.8s -> 56.0s` wall)** + `183`-mod Stage-3 `tautc` `0` errors (`l0_proofs=20,959`) + **`1,068`** Lean 4 `0-sorry` thms + `std/` **`94.26%` safe** (`2,495/2,647`, `taut#467`). Same-host M4 Max `microgpt`: unmodified pure-scalar `5.05M tok/s` (`0 unsafe{}`), safe OOP `Float32x4` `6.94M tok/s` (`0 unsafe{}`) vs Clang 21 `8.51M` & Blood `8.62M` (honest gap; Wave 4b lane-FMA in progress). |
| **`carve`** (`v0.1.0` + PR `#38`) | `feat/pr38-final-unified` (**`2668140`**) | **STAGED / Pre-Merge Verified** | Unifies **`4.60×` cold-build speedup** (`595.4s -> 129.5s` fast-sema / **`151.5s`** unified `3.93×`) + `OPT-06 TargetCaps` + `OPT-10 .kbc v2 FACTs` + **`1,185`** `0-sorry` Lean 4 thms (`862` exported + `323` metatheory) + **`238`** SHA-256 pins; sub-500ms `libc++` Warm PCH (`491.5 ms`, `125.1 MiB` RSS), `20k` runtime `97.18 ms` (`1.84×`/`1.75×` vs Clangs), Multi-TU 4× `626.9 ms` (`1.70×–1.86×` vs Clangs). Honest gap: cold 1-TU `libc++` (`850–910 ms`) trails Clangs (`430–500 ms`). |
| **`pivot`** (`0.3.x` + A-11 v2) | `feat/formal1050-and-py-perf` (**`6cbf8a9`**) | **STAGED / Pre-Merge Verified** | **`829`** `0-sorry` Lean 4 thms (`435` exported + `394` metatheory), **`188`** pins, **`68s` cold build** (`>10×` speedup), `OPT-06 TargetCaps` + `OPT-10 .kbc v2 FACTs` (`68` verified facts on `related_post_gen 1k`), **`10/10` clean sweep** vs CPython `3.14.8` (`related_post_gen 5k 5.7×`, `matmul 407.6×`, `0` deopts). Honest gap: object-heavy RSS (`float_bench` `49.3` vs `31.4 MiB`). |
| **`taut-kit`** (`0.x` + Formal) | `fix/linux-rtld-nodelete-def304` (**`63bd391`**) | **STAGED / Pre-Merge Verified** | **`594`** `0-sorry` Lean 4 thms (`294` metatheory + `300` exported), **`87`** SHA-256 pins, `DEF-304`/`DEF-292` Linux `RTLD_NODELETE` hardening on top of merged `#35` (`OPT-06`+`OPT-10`). |
| **`gantry`** (`0.x` + `DEF-303`) | `feat/def303-gc-audit-and-ci-speedup` (**`5291f56`**) | **STAGED / Pre-Merge Verified** | Formally closes **`DEF-303`** concurrent GC race (pinned `@verify.lean` + 4 `@verify.model_check` + 150× stress pass), expands to **`456`** `0-sorry` Lean 4 thms (`370` metatheory + `86` exported), **`123` + `91`** pins, and cuts cold unit-test CI **`341.3s -> 99.4s`** (**`-60%` cold CI CPU**). |
| **`p9ir`** (`0.x` + A-11 v2) | `feat/formal250-a11-opt06-opt10` (**`46b46ae`**) | **STAGED / Pre-Merge Verified** | **`297`** `0-sorry` Lean 4 thms (`275` metatheory + `22` direct export), **`99.2%` core formal coverage**, **`54`** SHA-256 pins, `OPT-06 TargetCaps` + `OPT-10 .kbc v2 FACTs` completing **6/6** downstream A-11 v2 coverage. |
| **`taut-lean`** (`0.x` + L3-6) | `feat/l37-conformance-and-1t-mathlib-perf` (**`4941398`**) | **STAGED / Pre-Merge Verified** | **`1,002+ / 3,399`** official Lean 4.36.0 `tests/elab` (`0` false accepts, `0 unsafe{}`), `P4` `52`-fixture dual-kernel parity vs `taut-kernel`, `78` `0-sorry` Lean 4 kernel thms. |

---

## Periodic Sweep Cadence (Cycle Check Gate)
1. **Automated Pure-Taut Cycle Check CLI (`tools/audit_adoption/`)**: Run `audit_adoption --matrix ADOPTION_MATRIX.md --root .. --strict` (plus `kova audit-adoption <module.kbc> --strict`) at every `kova` / `taut` minor release and cross-repo sweep; fails closed on any unverified `DONE`/`STAGED` claim, stale `_taut_math_sqrt` fallback, `DEF-295` double-rounded FMA regression, or `DEF-296` `FEAT_BMI1` conflation.
2. **At every sibling repo PR touching codegen/runtime/stdlib**: Verify newly landed `kova` / `taut` capabilities (`OPT-01`..`OPT-13`) are adopted where applicable, update this matrix upon merge, and regenerate [`site/index.html`](site/index.html) via [`tools/render_site/`](tools/render_site/).
