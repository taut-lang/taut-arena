# `A-11` Closed-Loop Cross-Repo Optimization & Intrinsic Adoption Matrix

Canonical closed-loop tracking ledger mandated by [`DECISIONS.md §A-11`](DECISIONS.md#a-11-three-tier-target-capability-optimization-architecture--closed-loop-cross-repo-adoption-gate-2026-12-27).

> **Rule**: No optimization, hardware-intrinsic lowering, memory/layout upgrade, or formal-soundness invariant is considered **CLOSED** until **all 4 loop steps** pass across every applicable repository:
> 1. **Mechanism** implemented & verified in `kova` / `taut` (`0 sorry` / Opt TV / negative controls);
> 2. **Frontend Bridge** wired in every applicable compiler (`taut`, `carve`, `gantry`, `pivot`, `wasmvm`) with zero stale C/scalar fallbacks;
> 3. **Downstream Sweep** completed across stdlib, runtime, tools, and benchmark/arena code;
> 4. **Automated Gate** locked in CI (KIR/KBC/asm assertion + `-O0 == -O2/-O3` differential parity).

Legend: `DONE` = merged + CI gate locked · `STAGED` = verified in worktree awaiting merge train · `WIP` = active subagent · `TODO` = queued · `N/A` = not applicable.

---

## Cross-Repo Adoption Matrix

| ID | Mechanism (Tier) | `kova` | `taut` | `carve` | `gantry` | `pivot` | `wasmvm` | `taut-lean` | `keel` | `taut-kit` | `taut-arena` | Automated Loop Gate |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **OPT-01** | **Hardware FP Intrinsics** (`FSQRT`/`FABS`/`FFLOOR`/`FCEIL`/`FTRUNC`/`FMIN`/`FMAX`, Tier 1→3) | DONE (`v1.5.0`) | STAGED (`a1cd74fe`) | STAGED (`6a783e65`) | STAGED (`2c1ebdd`) | WIP (Slot 2) | STAGED (`faf522c`) | N/A | N/A | STAGED (`kova_kbc`) | TODO | KIR/asm zero `_taut_math_sqrt` + IEEE-754 edge diff |
| **OPT-02** | **Bitmanip & Crypto Intrinsics** (`POPCNT`/`CLZ`/`CTZ`/`BSWAP`/`CRC32C`/`AES`/`SHA256`/`CLMUL`, Tier 1→3) | STAGED (`c122f6a` `DEF-296`) | STAGED (`ae9802d6` AES/CLMUL; bits TODO) | STAGED (`6a783e65`) | STAGED (`2c1ebdd`) | WIP (Slot 2) | STAGED (`faf522c`) | N/A | TODO | DONE (`#34`) | TODO | ISA disassembly audit (`hw_crypto_bits`) + 7-arch legalize |
| **OPT-03** | **Packed Scalar Containers** (`List[Float32]` 4B, `List[UInt8]` 1B, `List[Int32]` 4B, Tier 1) | DONE (`v1.5.0`) | STAGED (`f32` `ae9802d6`; `u8/i32` TODO) | N/A (native C/C++) | DONE (native Go slices) | TODO | N/A | N/A | N/A | N/A | TODO | Stride `shl #2`/`#0` KIR check + zero `fcvt d<->s` |
| **OPT-04** | **Nested `record.list[i]` CoW Hoist & Ownership `noalias`** (Tier 1) | DONE (`noalias`) | STAGED (`a1cd74fe`) | DONE (`restrict` / `noalias`) | DONE (Go slices) | TODO | TODO | N/A | N/A | N/A | TODO | Zero inner-loop `rc_inc`/`index_set` + shared-alias negative controls |
| **OPT-05** | **Zero-Annotation Loop BCE & Checked-Overflow Elision** (Tier 1) | DONE (VRP) | STAGED (`ae9802d6` + `xs.len()` TODO) | DONE (`--verify-c`) | DONE (`#57`) | TODO | DONE (Tier-2 JIT) | DONE | DONE | DONE | TODO | `-O0 == -O2` diff + BCE trap-count audit |
| **OPT-06** | **Unified `TargetCaps` (Feat × Path × Cost) + Loop `if-conversion` + 7-Arch `legalize_intrin` + `[P1]` `DEF-295`/`DEF-296` + RV64 Zbb `cpop` Slice** (Tier 2→3, `A-11 v2` Step 1) | STAGED (`c122f6a`) | TODO (wire `TargetCaps`) | TODO | TODO | TODO | TODO | N/A | TODO | TODO (`kova_sdk`) | TODO | Independent `LZCNT`/`BMI1`/`POPCNT` toggle asm + single-round FMA `(1+2^-12)^2-(1+2^-11)` + RV64 `+/-zbb` dual-track (`cpop` intrinsic vs plain code) + `relu2` AutoVec |
| **OPT-07** | **Strict IEEE-754 Dual-Gated FMA (`math.fma` / `contract` / `Finite` / `ErrorBound` separation, `DEF-240`/`DEF-267`/`DEF-295`)** (Tier 1→3) | STAGED (`c122f6a`) | STAGED (`ae9802d6`) | STAGED (`a803ec8`) | DONE (`#57`) | DONE (`phase43/44`) | DONE | N/A | N/A | N/A | DONE | 1-ULP `(1+2^-27)*(1-2^-27)-1` + `(1+2^-12)^2-(1+2^-11)` negative controls across all targets & fallbacks |
| **OPT-08** | **WASI `taut_sys_env` (`environ_sizes_get` / `environ_get`)** (Runtime Wasm32) | DONE (Wasm32) | STAGED (`a1cd74fe`) | N/A | N/A | N/A | DONE (WASI P1) | N/A | N/A | N/A | TODO | `wasmtime`/`wasmvm` zero `env::taut_sys_env` import test |
| **OPT-09** | **Forge-Class Build Velocity (CoW Store, Domain Cache, Fast `-O0`, Per-Fn Cache, Object ICF)** | STAGED (`5a43f35`) | STAGED (`1aa0340f`) | TODO (consume Kova v2) | TODO (consume Kova v2) | TODO (consume Kova v2) | TODO (consume Kova v2) | TODO (consume Kova v2) | TODO | DONE (`#34` schema) | TODO | `verify` 0-byte diff + `<= 10m` CI + cold/warm/noop wall-time gate |
| **OPT-10** | **Proof-Carrying KIR `Facts` (SSA/Mem/CFG-Scoped + Versioned `.kbc`) & Overflow-Free Reduction** (`A-11 v2` Step 2) | STAGED (`ceebc90`) | TODO | TODO | TODO | TODO | TODO | N/A | TODO | TODO (`kova_kbc`) | TODO | Positive hit + 3 negative controls (missing fact, stale SSA, widened range) + strict `.kbc` version compatibility |
| **OPT-11** | **Full-Width (32/64-bit) Rule-Ingestion Proofs vs Per-Compile Premise/Receipt Check (`DEF-297`) & External ISA Encoding Ground Truth** (`A-11 v2` Step 3) | STAGED (`ceebc90`) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | N/A | Z3/Lean 4 32/64-bit `VerifiedRuleBundle` (4-bit `rule_prover` demoted to smoke) + official ISA vector/objdump/QEMU differential check |
| **OPT-12** | **Cross-Arch Fixed (`v256` AVX2/AVX-512) & Scalable (`vl`/mask/tail RVV/SVE) Vectorization** (`A-11 v2` Step 4) | WIP (Slot 3) | TODO | TODO | TODO | TODO | TODO | N/A | N/A | TODO | TODO | Arbitrary lengths (`0` & sub-vector tail) non-overread + strict FP reduction order + scalar vs fixed vs scalable metrics |
| **OPT-13** | **`microgpt-taut` Closure (`tautc` Relational Slice BCE + Cross-Fn Inline / `ExpMode` Spec + Stack `[Float32; N]` + M4 Max Live `microgpt-blood` vs Clang C Parity)** | WIP (Slot 3 `if-cvt`) | WIP (Slot 1) | N/A | N/A | N/A | N/A | N/A | N/A | N/A | QUEUED | `0` checked `list_get/set` without `--skip-verify` + NEON `fmla.4s`/`fmax.4s` + same-host M4 Max `microgpt-taut` vs `microgpt-blood v0.0.23` vs Apple Clang `-O3` 5M-tok report |

---

## Adjacent Ecosystem Staged & Active Milestones (2026-12-27)

| Repo | Track / Milestone | Status | Verified Evidence |
|---|---|---|---|
| `wasmvm` | `OPT-01` & `OPT-02` HW FP/Bitmanip/`v128` Intrinsics | **STAGED (`faf522c`)** | `38/38` zero-BL AArch64 disassembly + 4-way parity + `9` Lean 4 `0 sorry` theorems + CoreMark `48,433.97 iter/s` + `v128` SIMD `1.39×` |
| `pivot` | Layout Constants (`0` magic offsets) & CPython 3.14 `Lib/test`; `OPT-01`/`OPT-02` | **STAGED (`879238f`)** · `OPT-01/02` **WIP (Slot 2)** | `3,829 -> 0` magic struct byte offsets (`T.type.offset_of`), **`171`** official CPython 3.14 `Lib/test` suites (`0 FAIL`), `0` `lint_style 0.9.0` violations |
| `taut` | Layer-3 `P2/P3` Proofs & `std/` Formal Coverage; Layer-3 `P4/P5a` | **STAGED (`708274fd`, `fed63a6d`)** · `P4/P5a` **WIP (Slot 4)** | `708274fd`: P2 checked proof steps/`calc` + P3 dependent types (`Nat`/`Fin[N]` + offline kernel replay); `fed63a6d`: genuine `std/` formal coverage expansion |
| `kova` | `OPT-12` (`A-11 v2` Step 4 Fixed `v256` & Scalable RVV/SVE Vectorization) | **WIP (Slot 3)** | Building on staged `c122f6a` (`DEF-295`/`DEF-296`, RV64 `cpop`) + `ceebc90` (`DEF-297`, `KirFact`, `FullWidthRuleCert`) |

---

## Periodic Sweep Cadence (Cycle Check Gate)
1. **Automated Pure-Taut Cycle Check CLI (`tools/audit_adoption/`)**: Run `audit_adoption --matrix ADOPTION_MATRIX.md --root .. --strict` (plus `kova audit-adoption <module.kbc> --strict`) at every `kova` / `taut` minor `0.x` release and cross-repo sweep; fails closed on any unverified `DONE`/`STAGED` claim, stale `_taut_math_sqrt` fallback, `DEF-295` double-rounded FMA regression, or `DEF-296` `FEAT_BMI1` conflation.
2. **At every sibling repo PR touching codegen/runtime/stdlib**: Verify newly landed `kova` / `taut` capabilities (`OPT-01`..`OPT-13`) are adopted where applicable, update this matrix upon merge, and regenerate [`site/index.html`](site/index.html) via [`tools/render_site/`](tools/render_site/).
