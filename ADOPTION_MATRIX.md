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

## Cross-Repo Adoption Matrix (11 Repositories — 6/6 Downstream Compilers Merged on `main` + `9/10 LOCKED_100`)

| ID | Mechanism (Tier) | `kova` | `taut` | `carve` | `gantry` | `pivot` | `wasmvm` | `p9ir` | `taut-lean` | `keel` | `taut-kit` | `taut-arena` | Automated Loop Gate |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **OPT-01** | **Hardware FP Intrinsics** (`FSQRT`/`FABS`/`FFLOOR`/`FCEIL`/`FTRUNC`/`FMIN`/`FMAX`, Tier 1→3) | DONE (`513b4a9 #104`) | DONE (`f57bdb15 #477`) | DONE (`acb56d7 #41`) | DONE (`fab807f #64`) | DONE (`f4d060a #35`) | DONE (`fbab236 #30`) | N/A | N/A | N/A | DONE (`243e40f #39`) | TODO | KIR/asm zero `_taut_math_sqrt` + IEEE-754 edge diff |
| **OPT-02** | **Bitmanip & Crypto Intrinsics** (`POPCNT`/`CLZ`/`CTZ`/`BSWAP`/`CRC32C`/`AES`/`SHA256`/`CLMUL`, Tier 1→3) | DONE (`513b4a9 DEF-296`) | DONE (`f57bdb15 AES/CLMUL`) | DONE (`acb56d7 #41`) | DONE (`fab807f #64`) | DONE (`f4d060a #35`) | DONE (`fbab236 #30`) | DONE (`d011fef #25`) | N/A | TODO | DONE (`243e40f #39`) | TODO | ISA disassembly audit (`hw_crypto_bits`) + 7-arch legalize |
| **OPT-03** | **Packed Scalar Containers** (`List[Float32]` 4B, `List[UInt8]` 1B, `List[Int32]` 4B, Tier 1) | DONE (`v1.5.0`) | DONE (`f57bdb15 f32`) | N/A (native C/C++) | DONE (native Go slices) | TODO | N/A | N/A | N/A | N/A | N/A | TODO | Stride `shl #2`/`#0` KIR check + zero `fcvt d<->s` |
| **OPT-04** | **Nested `record.list[i]` CoW Hoist & Ownership `noalias`** (Tier 1) | DONE (`noalias`) | DONE (`f57bdb15 DEF-305`) | DONE (`restrict` / `noalias`) | DONE (Go slices) | TODO | TODO | N/A | N/A | N/A | N/A | TODO | Zero inner-loop `rc_inc`/`index_set` + shared-alias negative controls |
| **OPT-05** | **Zero-Annotation Loop BCE, Container OSR & Checked-Overflow Elision** (Tier 1) | DONE (VRP) | DONE (`f57bdb15 rel-BCE`) | DONE (`--verify-c`) | DONE (`fab807f #64`) | DONE (`f4d060a OSR`) | DONE (`fbab236 Tier-2`) | DONE (`d011fef #25`) | DONE (`b17aaea #37`) | DONE (`92ed09d #33`) | DONE (`243e40f #39`) | STAGED (`kjq-json-cli`) | `-O0 == -O2` diff + BCE trap-count & RFC 8259 streaming parity audit |
| **OPT-06** | **Unified `TargetCaps` (Feat × Path × Cost) + Loop `if-conversion` + 7-Arch `legalize_intrin` + `[P1]` `DEF-295`/`DEF-296` + RV64 Zbb `cpop`** (Tier 2→3, `A-11 v2` Step 1 — **6/6 downstream DONE on `main`!**) | DONE (`513b4a9 #104`) | TODO (wire `TargetCaps`) | DONE (`acb56d7 #41`) | DONE (`fab807f #64`) | DONE (`f4d060a #35`) | DONE (`fbab236 v128`) | DONE (`d011fef #25`) | N/A | TODO | DONE (`243e40f #39`) | TODO | Independent `LZCNT`/`BMI1`/`POPCNT` toggle asm + single-round FMA `(1+2^-12)^2-(1+2^-11)` + 6/6 downstream `TargetCaps` gate |
| **OPT-07** | **Strict IEEE-754 Dual-Gated FMA (`math.fma` / `contract` / `Finite` / `ErrorBound` separation, `DEF-240`/`DEF-267`/`DEF-295`)** (Tier 1→3) | DONE (`513b4a9 DEF-295`) | DONE (`f57bdb15`) | DONE (`acb56d7 v0.1.0+`) | DONE (`fab807f #64`) | DONE (`f4d060a #35`) | DONE (`fbab236`) | DONE (`d011fef #25`) | N/A | N/A | N/A | DONE | 1-ULP `(1+2^-27)*(1-2^-27)-1` + `(1+2^-12)^2-(1+2^-11)` negative controls across all targets & fallbacks |
| **OPT-08** | **WASI `taut_sys_env` (`environ_sizes_get` / `environ_get`)** (Runtime Wasm32) | DONE (Wasm32) | DONE (`f57bdb15`) | N/A | N/A | N/A | DONE (WASI P1) | N/A | N/A | N/A | N/A | TODO | `wasmtime`/`wasmvm` zero `env::taut_sys_env` import test |
| **OPT-09** | **Forge-Class Build Velocity & Cold-CI Optimization (Direct-Exe `<50ms`, `.klib`, Stack Slot Coloring `DEF-301`, SWAR64 + Parallel `-j` Tier-3 Velocity)** | DONE (`513b4a9 #104`) | DONE (`f57bdb15 C1/C2`) | DONE (`acb56d7 Tier-3`) | DONE (`fab807f Tier-3`) | DONE (`f4d060a Tier-3`) | DONE (`fbab236 Tier-3`) | DONE (`d011fef`) | DONE (`b17aaea Tier-3`) | DONE (`92ed09d`) | DONE (`243e40f Tier-3`) | TODO | `verify` 0-byte diff + `<= 10m` CI + cold/warm/noop wall-time + cross-target SCC stack budget gate |
| **OPT-10** | **Proof-Carrying KIR `Facts` (SSA/Mem/CFG-Scoped + Versioned `.kbc` v2 `FACT`) & Overflow-Free Reduction** (`A-11 v2` Step 2 — **6/6 downstream DONE on `main`!**) | DONE (`513b4a9 #104`) | TODO | DONE (`acb56d7 #41`) | DONE (`fab807f #64`) | DONE (`f4d060a #35`) | DONE (`fbab236 #30`) | DONE (`d011fef #25`) | N/A | TODO | DONE (`243e40f #39`) | TODO | Positive hit + 3 negative controls + strict `.kbc` v2 wire parity across 6/6 downstream compilers/assemblers |
| **OPT-11** | **Full-Width (32/64-bit) Rule-Ingestion Proofs vs Per-Compile Premise/Receipt Check (`DEF-297`) & External ISA Encoding Ground Truth** (`A-11 v2` Step 3) | DONE (`513b4a9 #104`) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | Z3/Lean 4 32/64-bit `VerifiedRuleBundle` (4-bit `rule_prover` demoted to smoke) + official ISA vector/objdump/QEMU differential check |
| **OPT-12** | **Cross-Arch Fixed (`v256` AVX2/AVX-512) & Scalable (`vl`/mask/tail RVV/SVE) Vectorization** (`A-11 v2` Step 4) | DONE (`513b4a9 #104`) | TODO | TODO | TODO | TODO | TODO | N/A | N/A | TODO | TODO | TODO | Arbitrary lengths (`0` & sub-vector tail) non-overread + strict FP reduction order + scalar vs fixed vs scalable metrics |
| **OPT-13** | **`microgpt` Wave 4 Closure (`taut` Wave 4 SIMD/SROA/OOP `Float32x4` + `kova` Native NEON/SSE2 `v128` + Safe `benchmarks/microgpt-taut-simd/` + Same-Host M4 Max Parity)** | DONE (`513b4a9 #104`) | DONE (`f57bdb15 #469`) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | DONE (`d8c56a6 #12`) | `0 unsafe{}`, pure OOP `Float32x4`, `10/10` exact parity (`0.000003`), M4 Max Wave 4 scalar `5.05M` / SIMD `6.94M` vs Clang `8.51M` & Blood `8.62M` |

---

## External Public Leaderboard Status (2026-12-30 — 2 MERGED Upstream + 7 Open Green/Mergeable PRs + 2 New Planned Boards)

| External Leaderboard | Project | Status | Upstream PR / Commit | Verified Evidence |
|---|---|---|---|---|
| **`the-benchmarker/web-frameworks`** | `taut (std.net.http)` | **MERGED Upstream (`2026-12-27`)** | `#11099` (`583e540f`, `@waghanza`) | V2 Cucumber CI 4/4 ALL-GREEN (`1m19s` on 1st push, `246/246`), `4,543` proofs (`1,098` BCE), `205 KB` bin, `0 unsafe{}` |
| **`leanprover/lean-kernel-arena`** | `taut-lean` | **MERGED Upstream & LIVE (`2026-12-27`)** | `#598` (`arena.lean-lang.org/checker/taut-lean/`) | **LIVE telemetry**: Soundness **`233/234` (`0` false accepts)**, Corner **`12/12`**, Completeness **`259/268`**; honest live gaps (`cedar` `1 ❌`, `mathlib` `💥`, `std` `2.78 min`) tracked in `taut-lean#32`; `0 unsafe{}` |
| **`http-arena/HttpArena`** | `taut (std.net.http)` | **OPEN · MERGEABLE** | `#2175` | Official `8/8` PASS (`4.18M` baseline, `23.24M` pipelined-16), `170/170` `Http11Probe`, `4,107` proofs |
| **`Beneficial-AI-Foundation/vericoding`** | `taut + taut skill` | **OPEN · MERGEABLE** | `#323` | `14/20` CI checks green (all Taut checks green: `26/26` `numpy_simple` specs PASS, `362` proofs, `14/14` mutants killed; 6 failures are pre-existing upstream ruff/OpenAI-key failures) |
| **`wasmi-labs/wasmi-benchmarks`** | `wasmvm` | **OPEN · MERGEABLE** | `#62` | `56/56` Criterion `--test` PASS (`28` JIT + `28` interp), `C-ABI v101` `libwasmvm.a` |
| **`wasm3/wasm-coremark`** | `wasmvm` | **OPEN · MERGEABLE** | `#7` | CoreMark `52,521` median / `57,607` cool-core peak (`+3.85%` over `wasmtime` `50,575`) |
| **`hanabi1224/Programming-Language-Benchmarks`** | `taut` | **OPEN · MERGEABLE** | `#512` | `20/20` byte-exact Ubuntu 22.04 x86-64 diffs (`taut/kova` + `taut/llvm`), `0 unsafe{}` |
| **`bddicken/languages`** | `taut` | **OPEN · MERGEABLE** | `#441` | `8/8` `check-output.sh` PASS (`Kova` & `LLVM -O3`), `0 unsafe{}` |
| **`zupat/related_post_gen`** | `taut (std.json + Kova)` | **OPEN · MERGEABLE** | `#631` | `5k`/`20k`/`60k` bit-exact JSON, `3,311` proofs (`726` BCE), `114 KB` bin, `0 unsafe{}` |

---

## Merged Ecosystem Formal & Velocity Milestones (`main` / `0.x`, 2026-12-30 — `26,153` Merged `0-sorry` Lean 4.36.0 Theorems · `9/10` Full-Repo `100.00% LOCKED_100`)

| Repo (`0.x` Pre-1.0) | Merged `main` Commit | Full-Repo `LOCKED_100` | Merged Lean 4 Thms (`0 sorry`) | Verified Evidence (Wins & Honest Gaps) |
|---|---|---|---:|---|
| **`kova`** (`v1.5.x`) | PR `#104` (`main@513b4a9`) | **42/42 `LOCKED_100`** (`0 ALLOWLIST`) | **10,848** | `8,827/8,827` safe (`100.00%`), `421` pins, `440` Z3, `628` Kova tests `live=0`, Direct-Exe `6.12×`, `.klib` `4.49×`, SSC `-91.46%` (`DEF-301`), `OPT-01..13` DONE on `main`. |
| **`gantry`** (`v0.1.2+`) | PR `#64` (`main@fab807f`) | **17/17 `LOCKED_100`** (`0 ALLOWLIST`) | **2,546** | `4,295/4,295` safe (`100.00%`), Tier-3 SWAR64 Go lexer, P0 STW C-boundary (`1.33×` MT blocking, `5.50×` leaf `C.abs`), `PureLeaf` beats `clang -O2`, deterministic `-j` parallel build, `6/6` sweep vs Go `1.27.4`. |
| **`pivot`** (`0.3.x`) | PR `#35` (`main@f4d060a`) | **19/19 `LOCKED_100`** (`0 ALLOWLIST`) | **2,529** | `4,268/4,268` safe (`100.00%`), `500` pins, compact inline `__slots__` cutting `float_bench` Peak RSS **`-53.0%`** (`50.0 -> 23.5 MiB`, `-25.4%` below CPython `31.5 MiB`!), `fannkuch` `9.4×`, `richards` `3.9×`, `171/171` CPython `Lib/test`. |
| **`carve`** (`v0.1.0+`) | PR `#41` (`main@acb56d7`) | **25/25 `LOCKED_100`** (`0 ALLOWLIST`) | **2,253** | `3,293/3,293` safe (`100.00%`), `468` pins, Tier-3 `libc++` SROA (`bench_mdspan_2d3d` `15.98` vs Clang `22.27/27.52 ms`), SWAR64 preproc/lexer, `6.0×` faster Sema, parallel `-j <N>` 4-TU `2.91×–6.05×` faster than Clangs. |
| **`taut`** (`0.8.x`) | PR `#477` (`main@f57bdb15`) | `82/82` `packages/*`+`std/*` `LOCKED_100` *(tools/apps open)* | **2,249** | `39/39 packages/*` + `43/43 std/*` (`2,704/2,704` safe, `0 ALLOWLIST`), `cli.taut` `7,096/7,096`, `--audit-ffi-boundary` (B1–B5), Sprint C1/C2 SWAR64 + `.tautmeta.bin` + `tautd`, Tier-3 M:N scheduler + Darwin `fstatat64` + pthread TLS. |
| **`keel`** (`v0.1.0+`) | PR `#33` (`main@92ed09d`) | **15/15 `LOCKED_100`** (`0 ALLOWLIST`) | **2,019** | `100.0%` safe full-repo coverage, `289` SHA-256 pins, `54/54` ModelCheck, `arch/x86_64` PVH bare-metal boot `12/12` QEMU PASS. |
| **`wasmvm`** (`v0.1.2+`) | PR `#30` (`main@fbab236`) | **23/23 `LOCKED_100`** (`0 ALLOWLIST`) | **1,436** | `2,045/2,045` safe (`100.00%`), `572+` pins, Tier-3 SWAR64 UTF-8/LEB128, zero-CoW validator/exec/JIT, parallel ARM64 JIT (`--jobs`), CoreMark `52.5k` (`+3.85%` vs `wasmtime`), `258/258` Wasm 3.0 Spec. |
| **`taut-kit`** (`0.x`) | PR `#39` (`main@243e40f`) | **14/14 `LOCKED_100`** (`0 ALLOWLIST`) | **924** | `1,781/1,781` safe (`100.00%`), `184` pins, Layer-0 `swar_scan/`, anti-boilerplate lint `S065–S067` (`lint_style 0.12.0`), `OPT-06` + `OPT-10` SDK locked. |
| **`p9ir`** (`0.x`) | PR `#25` (`main@d011fef`) | **13/13 `LOCKED_100`** (`0 ALLOWLIST`) | **761** | `100.0%` full-repo proof coverage (`691 -> 0` traps), `158` pins, `OPT-06 TargetCaps` + `OPT-10 .kbc v2 FACTs` merged on `main`. |
| **`taut-lean`** (`0.x`) | PR `#37` (`main@b17aaea`) | **9/9 `LOCKED_100`** (`0 ALLOWLIST`) | **588** | `2,251/2,251` safe (`100.00%`), `239` pins, Tier-3 SWAR64 NDJSON/lexer + dynamic work-stealing; live on `arena.lean-lang.org/checker/taut-lean/` (`233/234` Soundness, `12/12` Corner, `259/268` Completeness; gaps `taut-lean#32`). |
| **TOTAL (10 Repos)** | **All Merged on `main`** | **`9/10` Full-Repo `LOCKED_100`** (`259` locked pkgs!) | **26,153** | Zero `sorry`, standard axioms `[propext, Classical.choice, Quot.sound]` only; pre-1.0 targeted invariants (not full end-to-end equivalence). |

---

## Active Staged Milestones (Pre-Merge Verified, 2026-12-30)

| Repo | Branch & Commit SHA | Status | Verified Evidence (Wins & Honest Gaps) |
|---|---|---|---|
| **`taut`** (`@verify.model_check`) | `feat/modelcheck-kova-flat-row` (**`50a610eb`**) | **STAGED / Pre-Merge Verified** | **33× Compiled `@verify.model_check` Flat-Row Engine**: zero-heap-per-state unboxed `UInt64` state-row table (`mc_flat_row.taut`), compiled transition bytecode (`mc_bytecode_compiler.taut` / `mc_bytecode_step.taut`), compiled BFS runner (`mc_compiled_exec.taut`), Kova native oracle (`mc_kova_oracle.taut`), and `ModelCheckCompiledRowSoundness.lean` (`0-sorry` Lean 4 proofs). |
| **`taut-arena`** (`kjq-json-cli`) | `feat/sync-26k-formal-and-kjq-harness` | **STAGED / Pre-Merge Verified** | **100% Pure-Taut `benchmarks/kjq-json-cli/`** (`0 unsafe{}`, `0 .py`, `3,306` L0/Z3 proofs, `135.2 KiB` stripped binary, `5/5` `live=0` tests): **4/4 exact parity vs `jq 1.8.2`** on 10,000 NDJSON records (`1.93 MB`); **`1.48×–1.88×` faster end-to-end** (`24.75–38.15 ms` vs `45.04–67.44 ms`), **`5.6×` lower Peak RSS on aggregations** (`5.73–5.77` vs `32.28–32.30 MiB`), and **`125.6–197.8 MB/s`** in-process streaming. Honest gap: non-slurp RSS (`5.73–5.94` vs `3.09–3.19 MiB`) awaits chunked line-buffered reading; `kjq`/`jaq` marked Queued. |

---

## Periodic Sweep Cadence (Cycle Check Gate)
1. **Automated Pure-Taut Cycle Check CLI (`tools/audit_adoption/`)**: Run `audit_adoption --matrix ADOPTION_MATRIX.md --root .. --strict` (plus `kova audit-adoption <module.kbc> --strict`) at every `kova` / `taut` minor release and cross-repo sweep; fails closed on any unverified `DONE`/`STAGED` claim, stale `_taut_math_sqrt` fallback, `DEF-295` double-rounded FMA regression, or `DEF-296` `FEAT_BMI1` conflation.
2. **At every sibling repo PR touching codegen/runtime/stdlib**: Verify newly landed `kova` / `taut` capabilities (`OPT-01`..`OPT-13`) are adopted where applicable, update this matrix upon merge, and regenerate [`site/index.html`](site/index.html) via [`tools/render_site/`](tools/render_site/).
