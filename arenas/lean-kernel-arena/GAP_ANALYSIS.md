# `taut-lean` Lean Kernel Arena Gap Analysis & Submission Roadmap (`GAP_ANALYSIS.md`)

**Baseline audited**: `taut-lang/taut-lean` @ `0e4aafd9c853d5700e3b613aa6b573a1b90ba517` (`taut 0.6.1`, Kova `-O3` & LLVM `-O3`, Lean `v4.36.0` / `leanexport 3.1.0` kernel)
**Target arena**: [`arena.lean-lang.org`](https://arena.lean-lang.org/) (`leanprover/lean-kernel-arena` @ `933727a8`, 2026-12-24 snapshot: `514` tests = `234` negative + `268` positive + `12` `either`; Lean `v4.38.0-rc1` / `leanexport 3.2.0`)

---

## 1. Executive Verdict

`taut-lean` (`0 unsafe{}`, isolated Pure-Taut `lean_kernel` TCB) already demonstrates remarkable real-world kernel integrity and speed:
- **100% (`56/56`) rejection of real-world kernel soundness bugs** (`bugs/`, including cases `leap-kernel` declines such as `closure-level-subst` and `pi-closure-context`) and **100% (`8/8`) rejection of negative `perf/` tests**.
- **Already faster than `official` (`leanchecker`) and verified Rust `con-ron` on real full Lean `v4.36.0` (`3.1.0`) corpora**: verifies full 532 MB `Std` (`10.12M` NDJSON records, `96,627` decls, `68,728` theorems) in **`9.32 s`** (`545.8 B` instructions, `1.26 GB` peak RSS at `--threads 8`), beating `leanchecker` by **`7.41×` wall / `14.2%` fewer instructions** and `con-ron --verified --jobs=4` by **`3.20×` wall / `34.6%` fewer instructions / `23.3%` lower RSS** (while Rust `nanoda_bin` OOM'd past `4,248 MiB`).

However, **unmodified `taut-lean` CANNOT yet be submitted directly to `arena.lean-lang.org`** because:
1. **4 genuine `3.1.0` validation bugs** cause false accepts on 2 invalid-UTF-8 tests (`other/`) and 2 misnamed-recursor tests (`tutorial/`).
2. **Lean `v4.38.0-rc1` (`leanexport 3.2.0` kernel renovation, issue #14977)** accounts for `20` false accepts (silently ignored `inductive.types` flags) and `106` of `112` positive false rejects (`PProd`/`PSigma` predicative `Sort (max u v)`, `rules: []` on `hasLargeElim: false` recursors, `Quot : Sort (max 1 u)`, extended eta, and `byteArrayVal`).
3. **21 `bad-prelude/*` false accepts** occur because `taut-lean` currently trusts canonical prelude definitions for `Nat`/`String`/`Quot`/`Nat.*` native arithmetic (the exact same assumption for which `official` declines all 27 `bad-prelude/*` tests).
4. **3 critical runtime/performance cliffs** were uncovered by this audit:
   - A **`1,587×` single-threaded cliff on `Trans.noConfusion`** (`20.6s` / `372,039` levels at `--threads 1` vs `13ms` at `--threads 2`!).
   - A **macOS `SIGBUS` worker-thread stack overflow** (`exit=-10` on 7 deep-recursion tests at `--threads 4` due to macOS 512 KiB default pthread stack vs `MAX_DEF_EQ_REC_DEPTH = 4096`).
   - **Shared-DAG exponential blowup** (`perf/shared-type-let` & `perf/shared-type-nested` time out >20s; `perf/shared-subterm` takes `0.48s`) plus eager De Bruijn allocation keeping instructions `8×–50×` above top Arena leaders (`leap-kernel` `474 B`, `aitp` `238 B`, `doppio` `99 B`, `bee-lean` `74 B`).
5. **Verified `🧾` badge gap**: `proofs/lean4/DefEqFragmentSpec.lean` currently proves soundness only for a fixed `def_eq` fragment + prefix-capped parallel visibility, not full end-to-end kernel consistency (`no proof of ∀ p : Prop, p`).

---

## 2. Exact Wire-Format Delta (`leanexport 3.1.0` -> `3.2.0`)

Audited programmatically across all 492 downloadable Arena `.ndjson` files (`490` are `3.2.0`, `2` are `3.1.0`):

| Schema / Semantic Surface | `leanexport 3.1.0` (`v4.36.0`, current `taut-lean`) | `leanexport 3.2.0` (`v4.38.0-rc1`, Arena target) | Observed Impact on Raw `taut-lean` |
|---|---|---|---|
| **Top-level expression record `byteArrayVal`** (Lean PR #16917) | Not present (`ParseError: unsupported NDJSON record key`) | `{"byteArrayVal": "<lowercase-hex>", "ie": id}` (must reject uppercase hex, odd length, non-hex, `0x` prefix; types as `ByteArray` and reduces `ByteArray.size` / `get` / `data` / `mk` / `String.toByteArray`) | `11` positive false rejects (`renovation/148..164`); `10` negative tests currently reject via `ParseError` |
| **Per-inductive feature flags on `inductive.types[]`** (Lean PR #16595) | `isReflexive` only; `loader.taut` silently skips unknown keys (`skip_value()`) | Adds explicit input flags: `isImpredicative`, `isK`, `hasProjections`, `hasEta`, `hasLargeElim` (removes `isReflexive`). Kernel MUST validate each flag's side-conditions and enforce them — NEVER ignore or silently recompute! | **`20` FALSE ACCEPTS** in `bad/renovation/*` + **`39` positive false rejects** (`PProd`/`PSigma`/`MaybeProp`/`PSigmaLike`/`MaybePropBox` now use predicative `Sort (max u v)` with `isImpredicative=false, hasLargeElim=true`) |
| **`Prop`-only recursor `rules`** (Lean PR #16595) | Non-empty `rules` (one per ctor) even for `Prop`-eliminating recursors | `"rules": []` on `hasLargeElim: false` recursors (`Exists.rec`, `Or.rec`, `Nat.le.rec`, `BoolProp.rec`, `ByteArray.IsValidUTF8.rec`, etc.) | **`37` positive false rejects** (`InvalidRecursor: could not match exported recursor to inductive type`) |
| **Quotient sort universe** (Lean PR #15023) | `Quot : {α : Sort u} → (α → α → Prop) → Sort u` (`typecheck.taut:711`) | `Quot : {α : Sort u} → (α → α → Prop) → Sort (max 1 u)` (quotients of `Prop` live in `Type 0`) | **`8` positive false rejects** (`tutorial/123..128`, `renovation/142, 146`) |
| **Extended Eta Rules** (Lean PRs #15371–#15374, #16896) | Standard function eta + structure eta + simple unit eta | Unit-like eta across `Pi`/nested/proof-field structures (`hasEta=true`), structure eta on recursor major premises (`And.rec`), partial-application eta for constructors and recursors (`other/rec-k-partial-eta`, `renovation/091,095,128..138`) | **`11` positive false rejects** (`TypeMismatch`) + `1` WHNF step-limit (`renovation/092_andMajorNoWhnf`) |
| **Exported `axiom` declarations vs axiom-budget auditing** | `taut-lean check` defaults to `--strict` (rejects `sorryAx` or custom axioms at post-check `audit_axioms`) | Kernel arena accepts any well-typed `axiom` declaration (e.g. `Init.Prelude` declares `sorryAx`). Needs an explicit `--arena` (or `--no-axiom-budget`) mode plus exact exit-code `2` for declined unsupported features. | `init-prelude` needs `--allow-axiom sorryAx`; `bad-prelude/nat-as-axiom-lit` was masked in raw `--strict` mode |

---

## 3. Root-Cause Inventory of All `45` Raw False Accepts (Priority P0)

**Non-negotiable invariant (`DECISIONS.md` A-03)**: **ZERO false accepts (`❌ == 0`)** before submission.

### P0-A. Genuine `3.1.0` Validation Bugs (`4` false accepts — fix immediately in `taut-lean`)
1. **Strict UTF-8 byte validation in NDJSON loader (`2` false accepts: `other/name-invalid-byte`, `other/name-utf8-surrogate`)**:
   - **Root cause**: `cli/main.taut:stream_parse_bundle_file` converts raw file bytes via `chunk.to_text()` without rejecting invalid UTF-8 lead/continuation bytes (`0xFF`) or UTF-8-encoded UTF-16 surrogates (`0xED 0xA0 0x80` = `U+D800`). (`other/name-lone-surrogate` via `\uD800` is already rejected by `formal_base/ndjson.taut`.)
   - **Fix**: Validate strict RFC 3629 UTF-8 over incoming `Bytes` chunks in `formal_base/ndjson.taut` (or `stream_parse_bundle_file`), rejecting invalid byte sequences and surrogate code points `U+D800..U+DFFF` with `ParseError`.
2. **Canonical recursor naming & collision enforcement (`2` false accepts: `tutorial/133_misnamed_rec_user`, `tutorial/134_dup_rec_def2`)**:
   - **Root cause**: `lean_kernel/inductive_rec.taut` verifies recursor type/rules without enforcing that the recursor for inductive `I` MUST be named `Name.str(I, "rec")` (it accepted `misnamed_rec.not_rec` and `dup_rec_def2.not_rec`).
   - **Fix**: Enforce `rec.name == names.mk_str(ind_name, "rec")` (and standard mutual recursor naming for mutual blocks) plus duplicate-name rejection in `inductive_rec.taut`.

### P0-B. Export `3.2.0` Per-Inductive Feature Flag Validation (`20` false accepts)
- **Affected tests**: `renovation/{009,015,023,025,026,027,031,043,058,059,060,061,073,074,075,081,082,084,094,103}_*`.
- **Root cause**: `lean_kernel/loader.taut:parse_ind_type_obj` skips unknown keys (`isImpredicative`, `isK`, `hasProjections`, `hasEta`, `hasLargeElim`), so `inductive.taut` never validates flag legality and never disables projections/eta/K/large-elim when a flag is explicitly `false`.
- **Fix (fail-closed Dual 3.1/3.2 Support)**:
  - Reject unknown JSON fields fail-closed on `3.1.0` bundles (never silently skip unknown security-critical keys!).
  - When `meta.format.version == "3.2.0"`, require all 5 explicit boolean flags on `inductive.types[]`, verify every Lean PR #16595 legality condition (`!isImpredicative => field_u <= res_level`, `isImpredicative => !hasLargeElim`, `hasLargeElim` rules for `Prop`/predicative `Sort (max u v)`, mutual blocks agreeing on `hasLargeElim`, `hasProjections => 1 ctor & 0 indices`, `hasEta => hasProjections & !isRec & !nested`, `isK => 1 ctor & 0 fields`), store the flags in `IndInfo`, and gate `Proj` typing, structure/unit eta, major-premise eta, and K-reduction strictly on those flags.

### P0-C. Prelude Integrity / `bad-prelude/*` Soundness (`21` false accepts)
- **Affected tests**:
  - `12` forged `Nat.*` native arithmetic ops (`forged-nat-{beq,div,gcd,land,mod,mul,pow,shiftleft,sub,xor}-false`, `nat-add-native`, `nat-lor-sampled`).
  - `6` forged `Nat` type shapes (`nat-as-axiom-lit`, `nat-as-def-lit`, `nat-one-ctor-lit`, `nat-swapped-ctor-order-lit`, `nat-wrong-ctor-names-lit`, `nat-zero-ctors-lit`).
  - `2` forged `String` type shapes (`str-empty-type-lit`, `str-wrong-ctor-lit`).
  - `1` forged `def Quot` (`forged-quot-def-prereq`).
- **Two valid Arena options**:
  - **Option 1 (Fastest path, matches `official` / `doppio`)**: Add `bad-prelude/*` validation OR decline non-canonical prelude definitions (`exit 2`), **after** fixing `forged-quot-def-prereq` (`check_quot` MUST check `env.decl_kinds[quot_idx] == DK_QUOT`, a 2-line fix in `typecheck.taut:768`!).
  - **Option 2 (Gold-standard `234/234` like `aitp` / `nano-lean` / `kefir`)**:
    1. Validate canonical `Nat` inductive (`DK_IND`, `Type 0`, 0 params, 0 indices, exact ctors `[Nat.zero : Nat, Nat.succ : Nat → Nat]`) before enabling `natVal` typing/reduction.
    2. Validate canonical `String` inductive/backing (`String.ofList` / `String.mk` / `ByteArray` / `Char`) before enabling `strVal` typing/reduction.
    3. Validate `DK_QUOT` provenance on `Quot` and `Quot.mk` in `check_quot` (`typecheck.taut:768`).
    4. Symbolically verify each of the 14 `Nat.*` definitions against Lean's canonical recursive equations (with native arithmetic disabled during that check, exactly as `aitp`, `bee-lean`, and `leap-kernel` do) before enabling native `BigNat` shortcuts in `whnf.taut`!

---

## 4. Root-Cause Inventory of All `112` Positive False Rejects + `2` Timeouts (Priority P1)

| Bucket | Count | Root Cause & Exact `taut-lean` Location | Fix Summary |
|---|---:|---|---|
| **1. `PProd`/`PSigma`/`MaybeProp` predicative `Sort (max u v)` large elim** | **39** | `lean_kernel/inductive.taut:841–874` requires `is_not_zero(res_level)` for general large elim; Lean 4.38 moved `PProd`/`PSigma` to `Sort (max u v)` (`isImpredicative=false, hasLargeElim=true`) | Implement PR #16595 flag-gated large-elim rule: when `!isImpredicative`, field universe `<= res_level` already implies all fields live in `Prop` whenever `res_level = 0`. |
| **2. `hasLargeElim=false` recursors with `"rules": []`** | **37** | `lean_kernel/inductive_rec.taut` expects `rules.len() == ctors.len()` on all recursors | When `!hasLargeElim` (Prop-only motive in `3.2.0`), accept `"rules": []` (and verify no bogus non-empty rules are provided). |
| **3. `byteArrayVal` record & reduction** | **11** | `lean_kernel/loader_driver.taut` rejects `"byteArrayVal"` key | Add `TAG_BYTE_ARRAY_VAL`, strict lowercase-hex parser (`renovation/165..169`), `ByteArray` typing, and `ByteArray.{size,get,data,mk}` / `String.toByteArray` reduction. |
| **4. Extended Eta (unit-like, major-premise, partial ctor/rec)** | **11 + 1** | `lean_kernel/def_eq.taut` & `whnf.taut` lack Lean PRs #15371–#15374 / #16896 (`renovation/091,092,095,128..138`, `perf/unit-like-eta-nested`, `other/rec-k-partial-eta`) | Add major-premise structure eta before stuck iota/K (`091,092,095`), unit-like eta under `Pi`/nested/proof-fields (`128..131`), and partial ctor/rec eta (`136..138`, `rec-k-partial-eta`). |
| **5. `Quot : Sort (max 1 u)`** | **8** | `lean_kernel/typecheck.taut:711` checks `Sort u` (Lean 4.36) instead of `Sort (max 1 u)` (Lean 4.38 PR #15023) | Dispatch on format version (`3.1.0` -> `Sort u`, `3.2.0` -> `Sort (max 1 u)`). |
| **6. `is_def_eq` recursion depth cap (`4096`)** | **3** | `lean_kernel/def_eq.taut:11` (`MAX_DEF_EQ_REC_DEPTH = 4096`) hits `FuelExhausted` on `perf/{args-before-unfold-tree,church-numerals,discarded-argument-chain}` | Convert deep spine/successor comparisons (`is_def_eq_args`, `App` spine walking) to iterative loops + explicit heap work-stack so depth isn't bounded by C/ARM64 call stack. |
| **7. Mutual structure projection & mutual nested container** | **2** | `lean_kernel/typecheck.taut:416` (`other/mutual-structure-member`) and `lean_kernel/inductive.taut` (`other/nested-via-second-mutual`) | Allow projections on single-ctor non-indexed members of a mutual block when `hasProjections=true` and support nested recursion via any member of a mutual inductive container. |
| **8. Shared-DAG timeouts (`>20s`)** | **2** | `perf/shared-type-let`, `perf/shared-type-nested` (plus slow `0.48s` on `perf/shared-subterm`) | Preserve DAG sharing across `let`/`forallE`/`lam` typechecking and `instantiate` (avoid re-checking identical closed subterms under new `FVar`s; see P2 below). |

---

## 5. Critical Performance & Runtime Bugs Uncovered (Priority P2)

### P2-1. **1,587× Single-Threaded Cliff on `Trans.noConfusion` (`Init.Prelude` 3.1.0)**
- **Observed**: On `init_prelude_310.ndjson` (prefix through decl #623 `Trans.noConfusion`, 7 universe params `['u_4', 'u', 'v', 'w', 'u_1', 'u_2', 'u_3']`):
  - `--threads 1`: **`20.67 s`** (`check=20,628 ms`, **`372,039` levels** created — jumping `+349,506` levels on ONE declaration; full `Init.Prelude` took `16.21 s` / `118.86 B` instructions!).
  - `--threads 2`: **`0.035 s`** (`check=13 ms`, **`1,587×` faster**; full `Init.Prelude` took `0.043 s` / **`1.128 B` instructions** — `105×` fewer instructions — while catching tampered `Trans.noConfusion` identically in `0.038 s`!).
- **Diagnosis**: `formal_base/level.taut:is_geq_norm` splits `imax` parameters recursively ($2^k$ branching across 7 params) without memoizing `(l1, l2)` or resetting/bounding transient `LevelArena` growth between declarations in `threads=1`. Furthermore, `LevelArena.atom_cmp` orders `IMax` atoms by raw `LevelId` (`field_a`/`field_b`), causing normalization order and duplicate-elimination behavior to vary with prior `LevelArena` history (`22,533` accumulated levels in 1T vs `473` clean levels in 2T worker clones!).
- **Fix**: (a) Add a per-`KernelState` `(l1, l2)` memoization cache on `LevelArena.is_geq_norm` and `normalize`, (b) make `LevelArena.atom_cmp` structurally deterministic (compare normalized structure, never arbitrary `LevelId` allocation order), and (c) seal/watermark `LevelArena` per declaration just like `ExprArena.rollback_to_base()`.

### P2-2. **macOS `SIGBUS` (`exit=-10`) Worker-Thread Stack Overflow under `--threads 4`**
- **Observed**: Across the 492 Arena tests, `--threads 1` had **0 crashes**, while `--threads 4` crashed with `SIGBUS` (`exit=-10`) on **7** deep-recursion tests (`bugs/binder-local-reuse-deferred`, `perf/{args-before-unfold-tree,church-numerals,discarded-argument-chain,folded-constant-first,folded-constant-last,shared-subterm}`).
- **Root cause**: On macOS ARM64, the main thread gets an 8 MiB stack, while spawned `pthread` worker threads (`std.sync.LinearTaskScope`) default to **512 KiB** — overflowing the stack on deep recursive `infer_type_k` / `is_def_eq` frames well before `MAX_DEF_EQ_REC_DEPTH = 4096`.
- **Fix**: (a) Configure `pthread_attr_setstacksize` (e.g. `8–16 MiB`) in `taut-rt` thread spawn (macOS/Linux parity), AND (b) convert deep recursive `whnf`/`is_def_eq`/`infer_type` spine traversals to iterative worklists.

### P2-3. **Closing the `8×–50×` Instruction Gap vs `leap-kernel` / `aitp` / `doppio` / `bee-lean`**
Measured on full Lean `v4.36.0` `Std` (`532 MB`, `10.12M` records): `taut-lean` (`545.8 B` insts, `9.32 s` wall @ 8T, `1.26 GB` RSS) already beats `leanchecker` (`635.8 B`, `69.03 s`) and verified Rust `con-ron` (`834.3 B`, `29.85 s`, `1.64 GB` RSS). To jump from "~`0.86×` of `official`" to the Arena top tier (`aitp` `238 B` / `816 MB`, `leap-kernel` `474 B`, `doppio` `99 B`, `bee-lean` `74 B` on `mathlib`):
1. **Closure-based / zero-alloc application typing & conversion** (avoid eager `instantiate` allocations in `ExprArena` on every `App`/`Lam`/`ForallE`, following `bee-lean` & `aitp` / `leap-kernel` NbE).
2. **Preserve DAG sharing across `let`/binder checks** (fixes `perf/shared-type-{let,nested}` timeouts and `perf/shared-subterm` `0.48s` -> `<0.01s`).
3. **Parallel chunked NDJSON parsing**: on `Std` (532 MB) at 8T, single-threaded NDJSON parsing (`3.87 s`) is already **42% of total wall time** (`9.26 s`). Parallelizing line-chunk lexing/interning (like `aitp`) cuts wall time nearly in half.
4. **Compact expression arena for 6.7 GB `mathlib`**: `taut-lean` used `1.10 GB` RSS on 532 MB `Std` (`~2.07×` file size). Scaling linearly to 6.74 GB `mathlib` projects `~14 GB` RSS unless `ExprArena` uses compact 16-byte nodes / paged blocks / streaming per-module GC (like `aitp`'s `815.7 MB` paged arena!).

---

## 6. Path to the Official Verified `🧾` Badge (`verified: true`)

Per `lean-kernel-arena/schemas/checker.json`:
> *"there is a formal proof of its consistency, i.e. that an input it accepts that uses no axioms besides `propext`, `Quot.sound` and `Classical.choice` cannot prove a theorem of type `∀ (p : Prop), p`. The proof need not cover the input parser, compiler and runtime."*

**What `taut-lean` has today**:
- `proofs/lean4/DefEqFragmentSpec.lean` (1,543 LOC, Lean `v4.36.0`, `0 sorry`, standard axioms only): proves cache-aware soundness for a core structural+delta+beta `def_eq` fragment, prefix-capped parallel visibility (`envLookupCapped` vs `envLookupPrefix`), and `SplitArena` base/overlay isolation.

**What is still needed to honestly claim `verified: true` (`🧾`)**:
1. **Full Lean 4 typing & conversion refinement specification** (covering universes/complete `imax` comparison, inductive/mutual/nested positivity, PR #16595 per-inductive flags, recursors, projections, `Quot`, extended eta, proof irrelevance, and `Nat`/`String`/`ByteArray` literal soundness) — either targeting [`metalean`](https://github.com/intgrah/metalean) (as `leap-kernel` did) or refining [`con-leche`](https://github.com/leanprover/con-leche)'s set-theoretic model (as `doppio` and `con-ron` did).
2. **Mechanical correspondence from `packages/taut-lean/lean_kernel/*.taut`** (via `taut --export-lean4` / Taut's own 3-surface proof receipts + Lean 4 extraction) to that declarative specification, yielding an explicit machine-checked `TautLean.kernel_consistent` theorem (`0 sorry`, standard axioms + inaccessible cardinals) proving no accepted safe environment using only `{propext, Quot.sound, Classical.choice}` contains a closed term of type `∀ (p : Prop), p`.
3. **Clear scope disclosure** in `checkers/taut-lean.yaml` (explicitly stating which modules are covered, which trust boundary remains — parser/Kova/runtime — and linking the exact pinned theorem & `VERIFY.md` instructions, matching `doppio.yaml` and `leap-kernel.yaml`).

---

## 7. Prioritized Action Checklist for Official `arena.lean-lang.org` Submission

| Priority | Milestone | Target Files / Repos | Acceptance Gate |
|---|---|---|---|
| **P0.1** | Fix strict UTF-8 validation (`0xFF`, surrogates) & canonical `<ind>.rec` naming | `taut-lean`: `formal_base/ndjson.taut`, `lean_kernel/inductive_rec.taut`, `lean_kernel/typecheck.taut` (`DK_QUOT` provenance) | `other/name-*`, `tutorial/133..134`, `bad-prelude/forged-quot-def-prereq` all REJECTED (`0` false accepts on all `3.1.0` tests) |
| **P0.2** | Implement full `leanexport 3.2.0` + Lean PR #16595 flags & `rules: []` + `Quot : Sort (max 1 u)` + `byteArrayVal` + extended eta | `taut-lean`: `lean_kernel/{loader,loader_driver,inductive,inductive_rec,typecheck,whnf,def_eq}.taut` | `20/20` `bad/renovation` false accepts eliminated -> **`0` false accepts on non-prelude tests**; `good/` jumps from `144/258` -> `~250/258` |
| **P0.3** | Add `--arena` CLI mode (`0` accept / `1` reject / `2` decline, accept well-typed `axiom` decls) + fix `bad-prelude` symbolic verification of `Nat`/`String`/`Nat.*` | `taut-lean`: `cli/main.taut`, `lean_kernel/{whnf,typecheck}.taut` | **`234/234` neg (`0 ❌`), `258/258` pos (`0 ❌`)** on Arena tarball |
| **P1.1** | Fix `Trans.noConfusion` 1T cliff (deterministic `LevelArena.atom_cmp` + memoized `is_geq_norm` + watermark reset) & macOS pthread 8–16 MiB stack size + iterative `is_def_eq` spine | `taut-lean`: `formal_base/level.taut`, `lean_kernel/def_eq.taut`; `taut`: `packages/taut-rt/` | `Init.Prelude` 1T `< 0.1s` (`< 1.5B` insts); `0` `SIGBUS` crashes at `--threads 4/8`; `perf/{args-before-unfold-tree,church-numerals,discarded-argument-chain}` pass |
| **P1.2** | Fix shared-DAG memoization (`perf/shared-type-{let,nested}`, `perf/shared-subterm`) & compact paged `ExprArena` for 6.7 GB `mathlib` | `taut-lean`: `lean_kernel/{expr,typecheck,def_eq}.taut` | `0` timeouts on `perf/*`; full `mathlib` (6.74 GB) completes cleanly under `< 4 GB` RSS (stretch: `< 1 GB` like `aitp`) |
| **P1.3** | Open PR to `leanprover/lean-kernel-arena` adding `taut` language (`schemas/checker.json`, `lka.py`, `templates/static/lang/taut.svg`) + `checkers/taut-lean.yaml` | `leanprover/lean-kernel-arena` | CI green, **`0` wrong verdicts**, beats `official`, `con-leche`, `con-ron` on day 1 |
| **P2.1** | Closure / NbE / symbolic comparison engine + parallel NDJSON chunk loader | `taut-lean`: `lean_kernel/` | Challenge `leap-kernel` (`474 B`), `aitp` (`238 B`, `816 MB`), and `doppio` (`99 B`) on `mathlib` |
| **P2.2** | Machine-checked full `TautLean.kernel_consistent` proof in Lean 4 (`0 sorry`) via `metalean`/`con-leche` model + `taut --export-lean4` extraction | `taut-lean/proofs/lean4/` | Flip `verified: true` in `checkers/taut-lean.yaml` to earn the official `🧾` badge! |
