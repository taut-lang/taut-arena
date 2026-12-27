# `microgpt-taut-simd` — Safe `0 unsafe{}` Pure-OOP `std.simd.Float32x4` `microGPT`

An idiomatic, **100% memory-safe (`0 unsafe{}`, `0` C/FFI, `0` raw `simd_*` intrinsics)** explicit-SIMD companion to the unmodified pure-scalar [`benchmarks/microgpt-taut/`](../microgpt-taut/README.md), using pure OOP `std.simd.Float32x4` / `Int32x4` constructors (`Float32x4.new`, `Float32x4.splat`, `Int32x4.new`, `Int32x4.splat`) and a register-resident `V16` (4 × `Float32x4`) column-packed interleaved-head decoder — apples-to-apples with [`vixhal-baraiya/microgpt-blood`](https://github.com/vixhal-baraiya/microgpt-blood) (`4047c58`).

> **Epistemic Honesty & Staging Disclosure**:
> - **Unmodified pure-scalar `benchmarks/microgpt-taut/`** (`0 unsafe{}`, zero explicit SIMD) is kept **100% untouched** and tracked separately (`5.05M tok/s` in Wave 4).
> - **Safe explicit `Float32x4` `benchmarks/microgpt-taut-simd/`** (`0 unsafe{}`, pure OOP `Float32x4`) reaches **`6.94M tok/s`** Wave 4 median (**`7.13M tok/s`** verified OOP peak on Apple M4 Max), **still trailing** same-machine Apple Clang 21 `-O3 -ffp-contract=off` (`8.51M tok/s`, `0.82×`) and same-machine `microgpt-blood` (`8.62M tok/s`, `0.81×`). **Wave 4b lane-FMA optimization is in progress.**
> - Wave 4 native `v128` NEON/SSE2 lowering & Stage-3 OOP `Float32x4` constructors are **verified locally on staging branches** (`taut@160fd8f6` + `kova@f1bdda2`, pending merge train).

---

## 1. Architecture & Zero-Hack Discipline

- **Exact algorithmic parity with `microgpt-taut` & `microgpt-blood`**: `n_layer = 1`, `n_head = 4`, `n_embd = 16`, `head_dim = 4`, `mlp_dim = 64`, `block_size = 16`, `vocab = 27`, `4,192` FP32 parameters, Xorshift64 (`seed = 42`), `20,000` Adam + cosine LR steps on Karpathy `names.txt`, `5,000,000`-token autoregressive sampling (`T = 0.5`).
- **Pure OOP `std.simd` (`0 unsafe{}`, `0` `StdIntrinsic` leaks)**:
  - `load4` constructs `Float32x4.new(xs[off], xs[off + 1], xs[off + 2], xs[off + 3])` under L0-proved `requires off >= 0 && off + 4 <= xs.len()`, letting Kova Wave 4 (`opt/v128_pack_hoist.taut`) coalesce all 4 loads into a single zero-bounds-check 128-bit NEON `ldr q` vector load.
  - `V16` packs four `Float32x4` registers (`a, b, c, d`) for zero-spill register-resident attention, fused `wo + RMSNorm + fc1 -> ReLU² -> fc2` MLP, 2-way unrolled column-packed `lm_head` strips, and SIMD softmax sampling.
- **Formatting & Style**: `taut fmt --check` clean, **`0` `lint_style` violations** (`--strict --deny-warnings --max-file-loc 1450`), all 4 files `<= 920 LOC`.

---

## 2. Same-Machine Apple M4 Max Results (`OPT-13` Wave 4, `fast-exp`, `5M` Tokens)

| Implementation | Mode & Safety | Same-Machine M4 Max (`tok/s`) | vs `Clang 21` (`8.51M`) | Status |
|---|---|---:|---:|---|
| **`microgpt-blood`** (same-host M4 Max) | Explicit SIMD, native LLVM | **8.62M tok/s** | `1.01×` | Same-host peer baseline |
| **Apple Clang 21 `-O3 -ffp-contract=off`** | C11 NEON (`ref_microgpt.c`) | **8.51M tok/s** | `1.00×` | Same-host strict-FP C baseline |
| **`microgpt-taut-simd` (Wave 4, Pure OOP `Float32x4`)** | **`0 unsafe{}`**, explicit `Float32x4`, Kova `-O3` | **6.94M tok/s** *(7.13M OOP run)* | `0.82×` *(trailing — Wave 4b in progress)* | **Staged (`taut@160fd8f6` + `kova@f1bdda2`)** |
| **`microgpt-taut` (Wave 4, Pure Scalar Unmodified)** | **`0 unsafe{}`**, 100% pure scalar, Kova `-O3` | **5.05M tok/s** | `0.59×` *(trailing — `3.04×` over Wave 1)* | **Staged (`taut@160fd8f6` + `kova@f1bdda2`)** |
| `microgpt-taut` (Wave 3, Pure Scalar) | `0 unsafe{}`, pure scalar | `2.90M tok/s` | `0.34×` | Historical progression |
| `microgpt-taut` (Wave 1, Pure Scalar) | `0 unsafe{}`, pure scalar | `1.66M tok/s` | `0.20×` | Historical progression |

---

## 3. Verified Numerical & Output Parity

Verified with unified Stage-3 `tautc` (`taut@160fd8f6`) + `kova` (`kova@f1bdda2`, `ext=2`) on `names.txt` (`32,033` docs, `27` vocab, `4,192` params, `20,000` steps):

- **10/10 exact generated sample names**: `leyley`, `marrie`, `nayan`, `sayley`, `azari`, `shayan`, `avian`, `amari`, `adela`, `nackyn`
- **`final_avg`**: `2.226192` · **`final_loss`**: `2.316485`
- **`decoder_vs_trainer_max_abs`**: **`0.000003`** (`< 2e-5` gate)
- **`fast_vs_strict_logit_max_abs`**: `0.050587` · **`fast_vs_strict_prob_max_abs`**: `0.022248`
- **Stage-3 L0 gate**: `GatePassed` (`l0_proofs=684`, `farkas=319`, `bv=329`, `clauses_proved=33`, `0` `unsafe{}`)

---

## 4. Reproduce Locally (Stage-3 `tautc` + Wave 4 `kova`)

```bash
TAUT_STD_DIR=<path-to-taut-std> KOVA_BIN=<path-to-kova-wave4> \
  tautc build --opt O3 --backend kova --allow-partial-coverage \
  benchmarks/microgpt-taut-simd -o /tmp/microgpt_simd

/tmp/microgpt_simd data/names.txt --steps 20000 --tokens 5000000 --verify-parity --quiet
```
