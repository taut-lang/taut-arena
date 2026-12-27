# Benchmarking & Competitive Comparison Decisions (`DECISIONS.md`)

Normative rules governing all comparisons, arena entries, and showcase replications in `taut-arena`.

---

## A-01. Zero Benchmark Hacks (`D-84` Alignment)
- Every compiler, runtime, and library optimization motivated by an arena or benchmark MUST be general, principled, and semantically sound across arbitrary inputs.
- Hardcoding benchmark strings, magic path/input specialization, bypassing validation/protocol rules, or loosening IEEE-754 / memory / proof soundness for a benchmark score is **strictly forbidden**.

## A-01b. Idiomatic-Source + Formal-Elimination + Compiler-Driven Victory Rule (User Mandate)
When replicating or challenging competitor benchmarks/showcases (`microgpt-taut`, `Convex 10k-Todo`, `cap-taut`, `ThinMatmul`, `HttpArena`, etc.):
1. **Clean, Concise, Idiomatic Taut First**: Write straightforward, readable, idiomatic Taut exploiting Taut's language ergonomics (`for i, x in xs`, `where` refinements, nominal `type`, algebraic `enum`/exhaustive `match`, `Finite[Float32/64]`, zero `unsafe{}` pointer tricks, zero ugly manual loop unrolling or hand-rolled bit-hack obfuscation).
2. **Formal Verification as the Primary Zero-Overhead Lever**: Use `requires` / `ensures` / loop `invariant` / `where` / `Finite` contracts to prove correctness AND statically eliminate runtime bounds checks, overflow checks, division-by-zero checks, and NaN/Inf guards.
3. **Push Remaining Speedups Into the Compiler (`tautc` + `Kova`), NOT Hacky User Code**: Whenever clean, proved Taut still trails a hand-tuned competitor (e.g., auto-vectorization, FMA, loop unrolling, register allocation, SROA, inline allocation), **log the exact gap and fix it in `tautc` / `Kova`**, rather than contorting user-level Taut code into unreadable hacks. Our thesis is that *idiomatic, formally verified Taut + a great verified compiler beats hand-hacked code*.

## A-02. Strict Parity & Disclosure Protocol
Every published benchmark table in `taut-arena` MUST record:
1. Exact hardware, OS, CPU core count / pinning, and idle-host state (never measure during background builds).
2. Exact compiler versions, git SHAs, optimization flags, and floating-point mode (strict IEEE-754 vs explicitly flagged fast-math / approximate math, e.g. Schraudolph `fast_exp` in `microGPT` MUST be compared against an identical algorithm on both sides!).
3. Bit-exact output / checksum / conformance parity (e.g. `Http11Probe` score, 435/435 Convex checks, 0 false accepts on Lean Kernel Arena, exact stdout checksums).
4. Both **latency/throughput** AND **peak RSS** (`/usr/bin/time -l` or Linux `maxrss`) AND **binary/Wasm size** AND **compile time** (plus PMU instructions/cycles via ABAB runs where available).

## A-03. Proof Checker Arena Soundness Invariant
- For `Lean Kernel Arena`, **0 false accepts** (`❌ == 0` on all negative tests) is an absolute release blocker.
- Any performance optimization in `taut-lean` MUST preserve `0 unsafe{}`, clean TCB DAG (`lean_kernel` isolated from `lean_front`), and mechanical proof compatibility.

## A-04. Active Go / No-Go Portfolio Decisions (2026-12-25)

| Target | Decision | Rationale & Scope |
|---|---|---|
| **HttpArena (`MDA2AV/HttpArena`)** | **GO (Ready — gated on `taut v0.8.0`)** | Already achieved `170/170` (`222/222` 0 fail) `Http11Probe` and `+9.9%` over Blood on `PIPELINED-16`. Submit clean 3-file PR immediately after `v0.8.0` release. |
| **Lean Kernel Arena (`arena.lean-lang.org`)** | **GO (Parallel Track A — Active Now)** | Highest-credibility formal verification arena globally; `taut-lean` already beats `nanoda_bin` & `leanchecker` on `ThinMatmul` with `0 unsafe{}`. Integrate Arena format/suite, verify `0` false accepts, benchmark & optimize toward verified top tier. |
| **`microgpt-taut` vs `microgpt-blood`** | **GO (Parallel Track B — Active Now)** | Directly tests Taut's core thesis ("formal proofs unlock zero-bounds-check SIMD speed") against Blood's viral showcase; also stress-tests Kova Track 1 auto-vectorization. |
| **Convex 10k-Todo Wasm32** | **GO (Parallel Track C — Active Now)** | Clean, reproducible 435-check Wasm32 benchmark comparing 10+ new languages (`zerolang`, `Blood`, `Rust`, `Ultra`, `Rattle`); showcases Taut's Wasm32 target + compile-time correctness proofs. |
| **Verified JSON (`cap-taut` vs Rattle `cap`)** | **GO (Parallel Track C — Active Now)** | Directly validates proof-driven bounds-check elimination on `std/encoding/json` RFC 8259 against Rattle `cap`, Rust `serde_json`, and C `yyjson`. |
| **`Pivot` vs Angelo CPython 3.13** | **GO (Queued Next Wave)** | High-leverage strict-IEEE-754 Python benchmark (`matmul_64`, `saxpy_f32`, `nbody_128`, `list.sort`, `json.dumps`); queue after core compiler tracks settle so `pivot` leverages Kova Track 1 NEON/AVX2 upgrades. |
| **`ThinMatmul` Verified Native Impl** | **GO (Showcase Queue)** | Uniquely combines `taut-lean` (already verified 170/170 Lean claims) + `taut-nn`/`taut-gpu` native implementation. |
| **Agent-Native 3D Engine (`taut-bob`)** | **DEFER (Evaluate after `v0.8.0`)** | High PR appeal, lower compiler-verification urgency; revisit on top of `taut-game` once `v0.8.0` & top 4 arenas land. |
| **Clone `Ultra` self-modifying runtime / `Alien` Erlang VM** | **NO-GO (Monitor Only)** | Outside Taut's static MVS + zero-GC + formal-verification core identity (`docs/DECISIONS.md`). |

---

## A-05. 4-Stage End-to-End Proof-Reach & Zero-Trust Offline Verification
To prevent Rattle-style hidden proof cliffs (`42.9%` source -> `4.3%` x86 bytes):
1. Certified receipts MUST report four separate, non-conflated reach metrics: `L_source` (Source Spec), `L_mir_tv` (`HIR <-> MIR <-> KBC` lowering equivalence), `L_kova_opt_tv` (Kova mid-end TV), and `L_mc_cert` (`kova-mc-cert-v2` Z3-free offline machine-code refinement + SAT non-vacuity witness).
2. Priority closure sequence after active tracks land: (1) extend `kova-mc-cert-v2` to loop functions via invariant-guided acyclic body splitting, then stack/typed memory, then strict/error-bounded FP; (2) extend `high_mir_pcc` to per-function `HIR <-> MIR <-> KBC` semantic equivalence; (3) ship `tautc verify-e2e --offline` replaying all layers with zero trust in `tautc`, `Kova`, or Z3.

## A-06. Controlled Rolling Bootstrap Policy (Upgrade Seed Only When Necessary)
1. **Default stability**: Keep the pinned bootstrap seed (`v0.6.1-stage0-frozen` today; `v0.8.0` Pure-Taut once released and needed) fixed across normal development — **never churn the bootstrap seed casually**.
2. **Trigger for seed upgrade**: Bump the pinned bootstrap compiler ONLY when the current seed lacks language/formal/codegen capabilities or has unfixable defects (since `taut-stage0` is frozen) that force verbose/unergonomic compiler workarounds, block 100% formal verification coverage inside `tautc`, or block major codegen wins (e.g. native `Float32`, `@embed`, `Finite`, `Wrapping[T]`, `D-80` refinements).
3. **Mandatory bootstrap-chain safety gate**: Every new bootstrap seed MUST be an immutable, 6-platform, SHA-256-pinned GitHub Release built from a verified `TrueS2ToS3Bootstrap` bit-exact fixed point (`cli_s2.{kbc,o} == cli_s3.{kbc,o}`), preserving an unbroken verifiable genesis chain (`v0.6.1-stage0-frozen -> v0.8.0 -> ...`) with zero Rust (`H23`).

## A-07. Scoped Memory & Verification Policy Attributes (`D-88`)
- Adopted **`D-88` (Option A + `@file(...)`)**: file-top `@file(mem.no_heap, mem.no_cow, verify.checkfree, mem.max_stack(N), deny(...))` (zero `!` negation ambiguity, zero new hard keywords), `impl`-block attribute propagation (`@mem.no_heap impl T { ... }`), and `taut.toml` directory-level `[[policy]]` mandatory enforcement gates (never silent injection; monotonic tightening only; `unsafe`/`verify.trusted`/`verify.assume` strictly forbidden at file/block scope).
- Scheduled for implementation in Pure-Taut `tautc` immediately after `v0.8.0` release, enabling downstream `keel` (`726` `@mem.no_heap` / `197` `@verify.checkfree` repeats) and `taut-rt-core` to switch from opt-in per-function boilerplate to deny-by-default verified boundaries.

## A-08. Mandatory Defect-to-Formal-Gap Attribution & Cross-Ecosystem Propagation Protocol
Every real bug found in any `taut-lang` repository MUST be audited before closure against **three mandatory questions** and propagated across all sibling repos (`taut`, `kova`, `gantry`, `carve`, `wasmvm`, `pivot`, `taut-lean`, `keel`, `taut-kit`):
1. **Formal Coverage Gap?** Did the bug escape because a spec, invariant, nominal type, or opt-level equivalence proof was missing? -> Encode the invariant formally (`requires`/`ensures`/`where`, Lean 4 `0 sorry`, `opt_tv`, or nominal pointer type `S042`).
2. **Verifier / Certifier Soundness Bug?** Did a verifier or certifier itself miss an invalidation, conflate heuristics with bijection, or allow silent UB? -> Add a **Red-Formal mutated negative control** proving the verifier now fails closed on the whole bug class.
3. **Cross-Repo Propagation**: Audit sibling compilers/verifiers for the same bug pattern and upgrade shared gates/smoke tests.

### Active Cross-Ecosystem Lessons Ledger (2026-12-25)
| Real Defect Caught | Classification | Root Formal / Gate Blind Spot | Cross-Repo Propagation Action |
|---|---|---|---|
| **Kova `-O2`/`-O3` stale load-forwarding** (`kova_p0_stale_load_repro.taut`, broke `taut-lean` nightly `#print`/`#check`) | Formal gap + CI gate gap | 3 coupled `OP_LOAD` `FLAG_INVARIANT` holes: `opt/inline.taut` copied callee-scoped `load.invariant` into mutating callers, flow-insensitive `opt/aegraph_ops.taut` trusted `load.invariant` when `!fn_mem_readonly`, and `opt/licm.taut` skipped barrier/mut-call/store clobber checks via `is_inv_non_stack`; plus `taut-lean` CI tested `-O0`, not `-O3` `#print axioms` | **FIXED (`232554f`)**: pinned `inline_sanitize_callee_flags`, `ae_load_gvn_eligible`, `licm_load_clobber_safe` + 4 Lean 4 `0 sorry` thms + 3 SHA-256 pins (`298/298`) + cross-arch AArch64/x86_64/RV64 FTDD tests + `taut-lean` `-O3` nightly smoke (`1949cd7`); propagated A-08 `FLAG_INVARIANT`/callee-immutability audit to `tautc`/`carve`/`gantry`/`wasmvm`/`pivot` |
| **Kova default NEON `V128_MUL_F64 + V128_ADD_F64 -> fmla`** (1-ULP IEEE-754 violation caught by Pivot `phase43`/`phase44`) | Formal gap | TestFloat/Lean 4 verified individual FP ops, not strict 2-rounding preservation during autovec/peephole FMA fusion | **FIXED (`1dae084`)**: gated all 3 FMA contraction sites (`autovec_general`, `peephole_narrow`, `peephole`) behind explicit `FLAG_FAST_FP` (OFF by default), verified `265,132/265,132` TestFloat `-O2`/`-O3` + Pivot 1-ULP regression + Lean 4 `kova_strict_ieee_fma_contraction_gate_sound` |
| **`gantry/mir/cert_gc.taut` `LazyPush` heuristic bug** (caught on `issue27829.go`) | **Verifier soundness bug** | Certifier matched arbitrary user `bool` instead of proving bijection `Load(flag)==1 <=> gc_frame pushed` | Fixed with 2-way bijection proof + mutated negative control; mandate bi-directional mutated negative controls on all IR/runtime certifiers across `kova`, `carve`, `gantry`, `wasmvm`, `pivot`, `tautc` |
| **`pivot/runtime/weakref.taut` passing NaN-boxed `PyVal` as `PyObjPtr`** (caught by Track B pointer typing) | Type/formal gap | Bare `Int` erased domain distinction between tagged values and heap pointers | Complete `S042`/`D-54` bare-`Int` pointer elimination across all 9 repos (0 editable in `taut-rt`/`wasmvm`/`keel`/`taut-kit`/`kova`, `-89%` in `pivot`, `-91%` in `gantry`, remaining in `carve`) |
| **`tautc` `L0Env` element-equality fact (`src[pos] == 46u8`) not invalidated on `pos += 1`** (caught by Verified JSON benchmark) | **Verifier soundness bug** | `L0Env.invalidate_var` cleared scalar facts on `pos`, not index-dependent array element facts keyed by `pos` | Track 0 fixing via canonical `L0Env.invalidate_var` + negative control; audit all symbolic/range/path-fact tables in `tautc`, `carve` (`--verify-c`), `gantry`, and `kova` VRP/GVN for dependent-key invalidation |
| **`carve` `--verify-c` `BvPtrSlice` branch merge & `opt_alias` CABI `is_invariant` hoist** (caught by A-08 cross-repo audit in Track 3 `d55da77`) | **Verifier soundness bug** + opt soundness bug | (1) `BvPtrSlice` branch join didn't fail closed when base pointer or elem type diverged; (2) `hoist_readonly_cabi_param_loads` set `is_invariant` on stack-passed `cabi(@S)` params & inliner preserved callee `is_readonly`/`is_noalias` (same bug class as Kova `232554f`) | **FIXED (`d55da77`)**: `spec.verify_c_ptr_merge_ok` + Lean 4 `verify_c_ptr_merge_ok_iff` + negative control `vc34`; restricted `K_FLAG_INVARIANT` strictly to `.rodata`/vtable constants & stripped callee `is_readonly`/`is_noalias` on inline |
| **`gantry` ZST slice `clear`/`copy` 128B overflow past `zerobase` + dropped `f.noinline` + MT STW finalizer lock** (caught by A-09 immutable `.rodata` `zerobase` & 5-color audit in Wave 2D `84bbc96`) | Memory-safety + concurrency + codegen gap | (1) `type_byte_size(struct{}) == 8` caused ZST `clear`/`copy` to overwrite past 8B `zerobase` in `__DATA`; (2) `kbc_emit` dropped `f.noinline` (`K_SYM_NONE` hardcoded); (3) `gc_finalizers` lacked MT `gc_stw_safepoint()` before mutex lock | **FIXED (`84bbc96`)**: immutable `.rodata` `@__gantry_zerobase` + 0-write ZST slice ops, `K_SYM_NO_INLINE` forwarding, MT-safe finalizer lock discipline, and `52/52` permanent `-O0`/`-O2` 5-Color Runtime Gate |

---

## A-09. Cross-Ecosystem Runtime Effect-Coloring, Closed-World ABI/RTTI DCE & Build/Alloc Roadmap (2026-12-25)
Adopted six high-ROI architectural upgrades across `taut`, `kova`, `gantry`, `carve`, `pivot`, and `keel`:
1. **Two-Sided Runtime Effect-Coloring Gate & Cold-Path `noinline` Bloat Audit (`gantry/runtime`, `taut-rt`, `pivot/runtime`, `keel`)**:
   - Audit compiled `-O0` and `-O2`/`-O3` IR & disassembly across targets with **both upper-bound and lower-bound assertions**:
     - *Upper bound*: `PureLeaf` / `LeafLock` / `Engine` runtime functions MUST NOT acquire unexpected heap allocations, lock nesting, coroutine switches, or cold-path inlining bloat (enforce Top-N code-size / `noinline` regression gate on init/panic/error helpers).
     - *Lower bound*: `Blocking` / `Safepoint` / ARMv8.3-A Dekker fence primitives MUST retain their required suspend/safepoint/barrier effects after `-O2`/`-O3` (never silently stripped by the optimizer).
2. **Closed-World ABI / RTTI Deep Pruning (`gantry`, `pivot`)**:
   - Add closed-world negative `TypeAssert` / `type switch` folding in `gantry/mir/opt_devirt.taut` (certified by `DevirtCert`): concrete types `T` never boxed in the closed world fold `x.(T)` directly to `(zero, false)`, eliminating dead `fmt`/`encoding/json` branches.
   - Prune `StructType.Fields` (field names/tags/child chains) for non-reflection-observable structs (GC reads bitmaps only), tighten 3-tier reflection method pruning, and verify global RTTI/typelinks tables never retain dead types.
3. **`unnamed_addr` + Read-Only `LinkOnceODR` Constant ICF (`kova`, `gantry`, `carve`, `tautc`)**:
   - Add `unnamed_addr` / read-only `LinkOnceODR` constant semantics & constant-level ICF in `kova` so cross-CGU `$fval`/RTTI/vtable/monomorphized tables are never promoted to `weak_odr` in shared data sections (allowing per-CGU DCE after inlining without back-retaining dead functions or `$resume` frames).
   - In `gantry`: emit package-level Go `func` dispatch tables statically (zero `pkg$init` writes, unreachable tables do not retain targets), reuse static zero-env closures for zero-byte captures (e.g. `struct{}` method values), and split escaping closures into `NoScan` vs pointer-bearing allocations.
4. **Non-Escaping Small-Container Stack Promotion & `O(1)` Deep-Stack Coroutine Cursor (`gantry`, `tautc`)**:
   - In `gantry`: stack-allocated small maps (`<= 8` keys, zero heap allocs, seamless heap spill), zero-size interface boxing to static `zerobase`, and unified per-P `cframe` pool + `O(1)` `activeFrame` deep-stack resume cursor.
   - In `tautc`: leverage **L0 formal capacity upper-bound proofs + escape analysis** to auto-stack-allocate short-lived bounded `Bytes`/`List`/`TextBuilder` buffers with zero Perceus `malloc`/`free` or RC overhead.
5. **Compile-Time & Incremental Build Throughput (`gantry`, `carve`, `tautc`)**:
   - Emit static composite globals directly into `.rodata`/`.data` (eliminating giant `init` functions), schedule parallel CGUs with **LPT (Longest Processing Time first)**, and avoid whole-package deep-copy/re-verification on hot incremental single-function edits (read-only lazy shard planning).
6. **Resident Service Efficiency (`gantry`, `taut-rt`)**:
   - Implement `0Hz` idle `os/signal` waiting and lock-free idle heap scavenging to minimize resident RSS and idle wakeups in long-lived services.

---

## A-10. Hard Pre-1.0 Release Gate (`0.x` Only Until 4-Gate Completeness + Explicit User Sign-Off, 2026-12-27)
All `taut-lang` compilers and toolchains currently below `1.0` (`taut`, `carve`, `gantry`, `pivot`, `wasmvm`, `taut-lean`, `keel`, `taut-kit`, `p9ir`) MUST remain strictly on **`0.x.y`** release lines (`taut v0.9.x`, `carve v0.1.x`, `gantry v0.1.x`, `pivot v0.1.x`, `wasmvm v0.1.x`, etc.). Promoting any compiler to `v1.0.0` is **strictly prohibited** until ALL FIVE gates pass simultaneously:
1. **100% Formal Coverage**: Genuine, non-vacuous formal verification coverage (`0` vacuous specs, `0 sorry` Lean 4 proofs, end-to-end proof chain closed).
2. **Full Correctness Verification Coverage**: Official language/spec conformance suites, `-O0 == -O2 == -O3` differential parity, negative controls, and cross-platform CI green.
3. **Complete & Compatible Language Implementation**: Production-complete language semantics and compatibility with target ecosystems without critical missing features.
4. **Decisive Performance Leadership**: Reproducible, `D-84` zero-hack performance victory over mainstream competitors by a wide margin across representative workloads.
5. **Explicit User Confirmation**: No `v1.0.0` (or `kova v2.0.0`) tag, release, or public announcement may be cut without explicit sign-off from the project owner.

---

## A-11. Verified Capability-Driven Kova Architecture (`A-11 v2`) & Closed-Loop Cross-Repo Adoption Gate (2026-12-27)
All `taut-lang` compilers (`taut`, `kova`, `carve`, `gantry`, `pivot`, `wasmvm`, `taut-lean`, `keel`, `taut-kit`) follow one unified three-tier optimization boundary AND a mandatory **closed-loop cross-repo adoption gate**. The core design rationale for Kova's independent architecture is concrete and verifiable: **track semantic commitments from all 5 frontends (`tautc`/`carve`/`gantry`/`pivot`/`wasmvm`) all the way down to target machine code, and explain with machine-checkable evidence why each optimization fired or fell back.**

### 1. Strict Three-Tier Boundary (Separating Soundness, Executability, and Profitability)
Never conflate "a rewrite is semantically sound", "this target can execute it", and "executing it is faster on this microarchitecture":
1. **Tier 1 — Per-Frontend Pre-MIR / MIR (Language Semantics & Formal-Proof Layer)**:
   - Formal eliminations (L0/Z3 BCE, `.nsw`/`.nuw` overflow, `Finite[T]`, `x >= 0`), ownership-derived `noalias`/`readonly`, MVS CoW hoisting, `D-84` stack promotion, packed value layouts (`List[Float32]` 4B, `List[UInt8]` 1B, `List[Int32]` 4B), and lowering of language/stdlib math/bits/crypto/SIMD APIs to typed MIR opcodes (zero `std` path coupling in MIR) -> Kova KIR abstract intrinsics.
2. **Tier 2 — Shared Kova KIR Opt (Proof-Carrying KIR + Target-Independent Algebra + Read-Only `TargetCaps`)**:
   - **Proof-Carrying KIR `Facts`**: Every optimization-enabling fact MUST specify (a) which SSA value or memory version it constrains, (b) on which CFG path it holds, and (c) its checkable evidence source. Inlining rebinds facts; CFG joins keep only the intersection guaranteed by all incoming paths; potentially memory-writing calls invalidate dependent memory facts.
   - **Strict Semantic Separation for FP & Refinement**:
     - Explicit `INTRIN_FMA` mandates IEEE-754 single rounding; `contract` is a source-language fusion authorization; `Finite` is a value property (NEVER authorizes fusing or splitting rounding!); `ErrorBound` is an explicit error budget.
     - Refinements over KIR `poison`, `freeze`, and checked traps MUST have explicit refinement relations.
   - **AEGraph Soundness Boundary**: Existing `AEGraph` is a single-pass, dominance-scoped acyclic optimizer for local pure expressions. Loop reductions/dot-products are first recognized by loop analysis into portable KIR, then AEGraph compares legal candidates, and the target layer picks instructions. **ONLY expressions bidirectionally equivalent under current premises may share an e-class**; one-way refinements and error-bounded replacements MUST be tracked separately so extraction can never apply a rule in reverse.
3. **Tier 3 — Kova `Legalize -> ISel -> Peephole` (Capability-Driven Hardware Lowering & Fallback)**:
   - **Split Capability Matrix**: `TargetCaps` separates (a) required ISA feature bits (e.g., independent `FEAT_LZCNT`, `FEAT_BMI1`, `FEAT_POPCNT` on x86-64 — NEVER conflate under `FEAT_BMI1`, `DEF-296`), (b) implemented backend lowering path, and (c) microarchitecture latency/throughput cost.
   - **Single-Rounding Preservation (`DEF-295`)**: Explicit `INTRIN_FMA` may ONLY register fallbacks that preserve single rounding (verified against finite `(1 + 2^-12) * (1 + 2^-12) - (1 + 2^-11) == 2^-24` vs double-rounded `0` across all target fallbacks); double-rounded `FMUL + FADD` is forbidden as an `INTRIN_FMA` fallback.
   - **Verified ISA Specs (Extending `TargetPack` / `IselRule` / `InstEncodingDesc` / `CiscEncDesc`)**: Encoding, feature requirements, and register clobbers share one declarative descriptor; latency/throughput are measured per processor. `decode(encode(i)) == i` only checks self-consistency and MUST be paired with at least one independent external ground truth (official ISA encoding test vectors, independent disassembler/emulator, or hardware differential tests). Adding a similar instruction to an existing ISA targets local descriptor changes; adding a new ISA additionally delivers ABI, register constraints, relocations, and call lowering.
   - **Width-Parametric Vectorization**: Explicitly separate fixed-lane SIMD (NEON/SSE2/AVX2/AVX-512) from runtime-`vl` scalable vectors with mask & tail policy (RVV/SVE). First acceptance requires arbitrary lengths (including `0` and sub-vector tails) matching scalar results with zero out-of-bounds reads, plus strict FP reduction order verification. GPU/NPU address spaces, synchronization, and data movement are modeled separately.

### 2. `A-11 v2` 4-Step Vertical Execution Sequence (Tracked Independently of `kova#99`)
1. **Step 1 — Single-Instruction Vertical Slice (RV64 Zbb `cpop`) + `[P1]` Fixes (`DEF-295`, `DEF-296`)**:
   - Fix x86-64 `FEAT_LZCNT` / `FEAT_BMI1` / `FEAT_POPCNT` separation with independent feature-toggle machine-code tests (`DEF-296`) and remove double-rounding `INTRIN_FMA` fallback (`DEF-295`).
   - Run RV64 `cpop` end-to-end under `+zbb` and `-zbb`, checking semantics & emitted machine code separately for (a) direct intrinsic and (b) plain source code recognized by optimizer.
2. **Step 2 — Single Proof-Driven Optimization + Versioned `.kbc` `Facts`**:
   - Example: prove integer accumulation loop overflow-free to authorize trap elimination or reduction reordering. Positive case must fire; all 3 negative controls (missing fact, fact attached to stale SSA value, widened input range) must preserve original semantics. Lock strict `.kbc` versioned `Facts` serialization & legacy artifact handling.
3. **Step 3 — Separate Rule-Ingestion Full-Width Proofs from Per-Compile Verification (`DEF-297`)**:
   - Prove rewrite rules once at ingestion time at true 32/64-bit width (Z3 / Lean 4); demote 4-bit enumeration in `verify/rule_prover.taut` explicitly to bounded fast smoke checks (never signing general 64-bit certificates). Per-compile verification checks rule-instance premises and replays machine-code refinement receipts (preserving code-binding, decode coverage, and non-vacuity checks).
4. **Step 4 — Cross-Architecture Vectorization Benchmark & Second Extension**:
   - Compare scalar vs fixed-width vs scalable (RVV/SVE) on the same loop (throughput, code size, compile time, files touched) and measure adding a second independent ISA extension before making engineering velocity claims.

### 3. Mandatory Closed-Loop Cross-Repo Adoption Gate (循环检查门禁)
Whenever a new compiler/runtime optimization or hardware-intrinsic lowering mechanism lands in `kova` or `taut`, it is **NOT considered closed** until ALL 4 loop checks pass across every affected repo (`taut`, `carve`, `gantry`, `pivot`, `wasmvm`, `taut-lean`, `keel`, `taut-kit`, `taut-arena`, `taut-leaderboards`):
1. **Capability Registry Entry**: Register the mechanism in `ADOPTION_MATRIX.md` (intrinsic/pass ID, minimum `kova`/`taut` version, affected sibling repos, required code updates).
2. **Compiler/Frontend Bridge Audit**: Verify every sibling compiler emits the canonical abstract intrinsic / layout / attribute (zero stale C fallback calls like `_taut_math_sqrt`, zero dropped flags like `noinline`/`noalias`).
3. **Downstream Code & Stdlib Sweep**: Update affected stdlib/runtime/benchmark source code across sibling repos to remove obsolete workarounds and adopt the canonical idiomatic form.
4. **Automated Regression & Disassembly Gate**: Add a permanent CI check (KIR/KBC or emitted-asm assertion + `-O0 == -O2/-O3` differential parity + negative controls) preventing backsliding in every updated repo, then tick off the repo in `ADOPTION_MATRIX.md`.
