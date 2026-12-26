# `nanogpt-speedrun-taut` — Verified Pure-Taut `modded-nanoGPT` Speedrun & `DoSA` Sparse Attention

A self-contained, **100% Pure-Taut** (`0 unsafe{}`, `0` C/Python/FFI, `0` external dependencies) head-to-head replication of frontier transformer training & long-context attention speedups — comparing a standard 4-layer **Baseline GPT (AdamW)** against **Modded-NanoGPT Speedrun** (`RMSNorm` + `RoPE` + `QK-Norm` + `ReLU²` + `Logit Softcapping` + `U-Net` & `Value-Residual` skips + `Zero-Init c_proj` + `Muon` Newton-Schulz-5 optimizer) plus a formally verified **`DoSA`-style Sparse Block Top-K Causal Attention** kernel (`T = 128..512`), governed under strict `D-84` zero-hack methodology.

---

## 1. Architecture & Apples-to-Apples Parity

Both models share identical depth (`4` layers), hidden width (`d_model = 16`, `4` heads, `head_dim = 4`, `mlp_dim = 64`), context window (`T = 24`), exact IEEE-754 softmax cross-entropy loss, identical PRNG seed (`42`), identical train/val splits, identical batching order, and identical warmup + cosine decay schedule. Because `RoPE` eliminates learned positional embeddings (`wpe`, `384` parameters), **Modded-NanoGPT strictly uses `379` *fewer* parameters (`-2.8%`) than Baseline GPT** on the same vocabulary.

| Component | Baseline GPT (`model_baseline.taut`) | Modded-NanoGPT Speedrun (`model_speedrun.taut`) | Formal Guarantee (`taut check`) |
|---|---|---|---|
| **Parameters (`V = 32` / `V = 27`)** | `13,696` / `13,536` | **`13,317` / `13,157`** (`-379` params) | Exact `where` tensor-shape invariants on every buffer |
| **Positional Encoding** | Learned `wpe` (`24 × 16 = 384` params) | **RoPE** (`RopeTable`, `0` params, exact orthogonal transpose backprop) | Verified `cos`/`sin` table bounds & `0` index traps |
| **Normalization & Attention Stability** | Pre-`RMSNorm` only (unbounded `Q·K`) | Parameter-free `RMSNorm` + **Per-Head `QK-Norm`** (`QK_ATTN_SCALE = 2.0`, bounded `[-8, +8]`) + Final `RMSNorm` | `ensures result >= 0.0f32` scale; strictly finite bounded logits |
| **MLP Activation** | Standard GPT-2 `GELU` (`tanh` approx) | **`ReLU²`** (`max(0, x)^2`, `0` transcendentals) | `ensures result >= 0.0f32` (`relu_sq_f32`) |
| **Output Logits** | Raw uncapped linear `lm_head` | **Logit Softcapping** (`30 * tanh(x / 30)`) | `ensures result >= -30.0f32 && result <= 30.0f32` (`softcap_logit_f32`) |
| **Residual Topology & Init** | Standard residual, GPT-2 `0.02 / sqrt(2L)` init | **Symmetric U-Net Skips** (`enc0->L3`, `enc1->L2`) + **Value-Residual** (`v_l = (1-λ)v_l + λv_0`) + **`0.5/sqrt(d)`** hidden init + **Zero-Init** `wo`/`fc2`/`lm_head` | Exact reverse-layer backprop verified by finite-diff grad checks |
| **Optimizer** | Decoupled **AdamW** (`b1=0.9, b2=0.95, wd=0.01`, tuned peak `lr=0.025` from 7-point sweep) | **Hybrid Muon** (Nesterov `β=0.95` + **Newton-Schulz-5** `(3.4445, -4.7750, 2.0315)` + aspect-ratio scaling on all 24 2D matrices, `lr=0.010`) + **AdamW** (`b1=0.8, b2=0.95` on `wte`/`lm_head`/skips) | Exact matrix shape contracts & zero-gradient NaN guard |
| **Long-Context Sparse Kernel** | Dense causal attention (`O(T^2)`) | **`DoSA` Sparse Block Top-K Causal Attention** (`B=16`, mean-key + L2 residual envelope scoring + local window) | **`SelectedBlock.causal_new` statically proves `end_inc <= query_pos`** (`0` future leakage) |

### Modular Package Layout (`0 unsafe{}`, `0 .py`, Every File `<= 910 LOC`)

| File | LOC | Responsibility |
|---|---:|---|
| [`math_ops.taut`](math_ops.taut) | 778 | Hyperparameters, nominal types (`TokenId`, `PosIdx`, `LayerIdx`, `HeadIdx`), `@ffi.repr(UInt8)` enums, strict IEEE-754 `exp`/`ln`/`tanh`, `ReLU²`, `GELU`, `softcap`, `RopeTable`, `RMSNorm`, `QK-Norm`, L0-verified matvec kernels |
| [`corpus.taut`](corpus.taut) | 482 | Deterministic Xorshift64 `Rng`, self-contained structured char-LM dataset generator (`1,024` train / `128` disjoint val docs testing long-range key echo, bracket matching, phonotactic tagging, modular arithmetic; `vocab = 32`), external text loader, `Tokenizer`, verified layouts |
| [`model_baseline.taut`](model_baseline.taut) | 664 | 4-layer Baseline GPT forward, exact softmax cross-entropy loss, zero-alloc reverse-layer backprop, grad clip, decoupled AdamW |
| [`model_speedrun.taut`](model_speedrun.taut) | 910 | 4-layer Modded-NanoGPT Speedrun forward & exact reverse-layer backprop across U-Net skips, Value-Residual, RoPE, QK-Norm, ReLU², final RMSNorm, and Logit Softcapping |
| [`optimizer_muon.taut`](optimizer_muon.taut) | 452 | Zero-alloc `MuonScratch` Newton-Schulz-5 orthogonalization (auto-transposing tall matrices so Gram matrix `A = X X^T` has minimal dimension), `ortho_residual_frob`, `HybridMuonAdamW` |
| [`sparse_attn.taut`](sparse_attn.taut) | 681 | `SelectedBlock` causal invariant, `BlockSummary` DoSA descriptors, zero-alloc `SparseAttentionEngine` (dense + sparse top-K forward) & `T = 128, 256, 512` latency/accuracy benchmark |
| [`main.taut`](main.taut) | 661 | Pure-Taut CLI driver (`--mode`, `--steps`, `--batch-size`, `--target-loss`, `--wall-ms`, `--corpus`, `--dry-run`, `--help`) |
| [`nanogpt_test.taut`](nanogpt_test.taut) | 503 | 8 `@test` suites: finite-difference gradient checks on every op & both full 4-layer models, Newton-Schulz orthogonality, causal mask future-corruption invariance, CLI negative controls |

---

## 2. Formal Verification, Trap Elimination & Numerical Gradient-Check Audit

Measured directly via `taut check benchmarks/nanogpt-speedrun-taut --profile-proofs --report-traps` and `taut test --backend kova benchmarks/nanogpt-speedrun-taut`:

| Verification Gate | Result |
|---|---|
| **Formal obligations (`taut check`)** | **`4,337` proofs** (`3,823` L0-fast + `514` L1-Z3; **`4,586` proofs** incl. `@test` suite; `317.0 ms` cold) |
| **Residual runtime traps (`--report-traps`)** | **`1,263 / 1,263` statically eliminated (`0` residual, `100.0%`)** |
| — Bounds checks (`index[]`) | **`420 / 420` eliminated (`0` residual)** |
| — Signed/unsigned integer overflow | **`773 / 773` eliminated (`0` residual)** |
| — Division / modulo by zero | **`16 / 16` eliminated (`0` residual)** |
| — Narrowing / range casts | **`54 / 54` eliminated (`0` residual)** |
| **Unit, Grad-Check & Negative Controls (`taut test --backend kova`)** | **`8 / 8` PASS, `live=0` Perceus objects leaked across all 8 tests** |
| — Finite-difference gradient checks (`\|ana - num\|`) | PASS on `ReLU²`, `GELU`, `Logit Softcap`, `RMSNorm16`, `QK-Norm4`, `RoPE` (plus L2 norm preservation), AND **full 4-layer end-to-end backprop** across `wte`, `wpe`, `lm_head`, `unet_skip[0..1]`, `v_lamb[0..2]`, `wq/wk/wv/wo/fc1/fc2` |
| — Newton-Schulz-5 orthogonality & zero-grad safety | PASS on square (`16×16`), tall (`64×16`), wide (`16×64`) matrices (`||X X^T - I||_F < 5e-3` under exact NS; KJ-5 bounded finite; zero matrix returns exact `0.0f32`, `0` NaNs) |
| — `DoSA` causal mask & dense equivalence | PASS: `0.0f32` exact delta on prefix `0..35` when all future `K/V` (`t >= 36`) are corrupted to `±1e5`; `max_abs < 1e-5` vs dense attention when `top_k >= num_blks` |
| **`unsafe{}` / `.py` files / `lint_style` / `taut fmt --check`** | **`0` / `0` / `0` violations / PASS** |

---

## 3. Environment & Toolchain Versions (`D-84` / `A-02`)

- **Hardware**: Apple M4 Max (16 cores, 128 GiB RAM), macOS `Darwin 27.0.0 arm64`
- **Execution**: Single-threaded, idle host, wrapped under `run_guarded.py` (`nice +10`), PMU counters & RSS via `/usr/bin/time -l`
- **Toolchain**: `taut 0.6.1`, `kova 1.3.4`, `lint_style 0.7.0`
- **Floating-Point Mode**: Strict IEEE-754 binary32 (`strict_exp_f32`, exact `tanh_f32`, `ln_f64`) — zero `-ffast-math`, zero approximate exp hacks
- **Build & Binary Comparison**:
  - `taut build --backend kova --opt O3`: **`495 ms`** warm (`746 ms` cold), **`202,736 B` (`198.0 KB`)** binary (`127` fns, `1,080 .nsw / 8 .ovf`)
  - `taut build --backend llvm --opt O3`: **`1,202 ms`** warm (`1,952 ms` cold), **`294,336 B` (`287.4 KB`)** binary (`1,087` BCE, `2,436` overflow-free ops)
  - **Kova compiles `2.43–2.62×` faster and emits a `31.1%` smaller binary than LLVM `-O3`.**

---

## 4. Apples-to-Apples Training & Sparse-Attention Results

### 4.1 Experiment A — Fixed Step Budget (`1,000` Steps, `batch = 8`, Built-In Structured Char-LM, `vocab = 32`, Target `val_loss <= 1.15`)

Baseline AdamW was swept across 7 learning rates (`0.003, 0.006, 0.010, 0.015, 0.020, 0.025, 0.035`); its best configuration (`lr = 0.025, wd = 0.01`) is reported below alongside Modded-NanoGPT (`muon_lr = 0.010, embed_lr = 0.08, head_lr = 0.08, wd = 0.01`).

| Model & Backend | Params | Steps to `<= 1.15` | Wall to `<= 1.15` | Best Val (1k Steps) | Final Val | Total Wall (1k) | Throughput | Retired Insts | Peak RSS (Footprint) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **Baseline-GPT (AdamW)** — Kova `-O3` | 13,696 | 875 | 5,661.0 ms | 1.0697 | 1.0697 | 6,509.2 ms | 16,798 tok/s | 128.90B | 3.08 MiB (2.55 MiB) |
| **Modded-NanoGPT (Muon)** — Kova `-O3` | **13,317** | **275 (`3.18×`)** | **2,029.7 ms (`2.79×`)** | **1.0328** | **1.0356** | 7,640.1 ms | 14,312 tok/s | 159.59B | 3.38 MiB (2.83 MiB) |
| **Baseline-GPT (AdamW)** — LLVM `-O3` | 13,696 | 875 | 5,780.7 ms | 1.0697 | 1.0697 | 6,643.2 ms | 16,460 tok/s | 151.48B | 2.73 MiB (2.14 MiB) |
| **Modded-NanoGPT (Muon)** — LLVM `-O3` | **13,317** | **275 (`3.18×`)** | **2,170.6 ms (`2.66×`)** | **1.0328** | **1.0356** | 8,171.5 ms | 13,381 tok/s | 194.10B | 2.91 MiB (2.28 MiB) |

- **Bit-exact backend parity**: `|val_kova - val_llvm| = 0.0000` on BOTH Baseline (`1.0697`) and Modded-NanoGPT (`1.0356` / `1.0328`).
- **Kova `-O3` beats LLVM `-O3`** in wall throughput (`+2.1%` Baseline, **`+7.0%` Modded-NanoGPT**), retires **`14.9%–17.8%` fewer CPU instructions**, compiles `2.43×` faster, and ships a `31.1%` smaller binary.
- **Robustness across LRs**: All tested Speedrun Muon LRs (`0.006`, `0.008`, `0.010`) reached `<= 1.15` in `275–400` steps (`2.19–3.18×` fewer steps than Baseline's best LR `875`) and converged to `1.0328–1.0352` best val loss.

### 4.2 Experiment B — Identical Wall-Clock Budget (`3,000 ms`, Built-In Structured Char-LM, `batch = 8`)

| Model & Backend | Steps in 3.0s | Tokens Seen | Target `<= 1.15` Hit? | Best Val in 3.0s | Final Val in 3.0s | Val Loss Gain |
|---|---:|---:|---|---:|---:|---:|
| **Baseline-GPT (AdamW)** — Kova `-O3` | 411 | 44,940 | No (`best = 1.4976`) | 1.4976 | 1.5185 | — |
| **Modded-NanoGPT (Muon)** — Kova `-O3` | 359 | 39,254 | **Yes (step 350, `2,903.5 ms`)** | **1.1309** | **1.1309** | **`-0.3667 nats`** |
| **Baseline-GPT (AdamW)** — LLVM `-O3` | 449 | 49,096 | No (`best = 1.4976`) | 1.4976 | 1.5247 | — |
| **Modded-NanoGPT (Muon)** — LLVM `-O3` | 361 | 39,472 | **Yes (step 350, `2,903.3 ms`)** | **1.1365** | **1.1365** | **`-0.3612 nats`** |

Even after paying the full Newton-Schulz-5 per-step orthogonalization cost (`12.7%` fewer steps completed inside `3.0 s`), **Modded-NanoGPT delivers `-0.367 nats` lower held-out validation loss in the exact same 3.0-second wall-clock budget.**

### 4.3 Experiment C — Real External Corpus (Karpathy `names.txt`, `31,905` Train / `128` Val, `vocab = 27`, `800` Steps, `batch = 16`, Kova `-O3`)

| Model | Params | Init Val | Best Val (800 Steps) | Target `<= 2.20` | Wall (800 Steps) | Throughput |
|---|---:|---:|---:|---|---:|---:|
| **Baseline-GPT (AdamW, `lr=0.02`)** | 13,536 | 3.2944 | 2.2284 | Not reached | 5,161.0 ms | 17,632 tok/s |
| **Modded-NanoGPT (Muon, `lr=0.012`)** | **13,157** | 3.2958 | **2.1985 (`-0.0299 nats`)** | **Step 775 (`5,917.0 ms`)** | 6,120.8 ms | 14,868 tok/s |

### 4.4 Experiment D — `DoSA` Sparse Block Top-K Causal Attention vs Dense Causal Attention (`B = 16, H = 4, D = 8`, 10 Iters)

Evaluated on block-structured causal KV caches (attention-sink block 0 + semantic anchor block 3 + Gaussian background), comparing exact Dense Causal Attention against `DoSA` Top-K Causal Block Selection (`top_k` prior blocks + local causal block):

| Context `T` | `top_k` (+local) | KV Dots Saved | Dense Kova `-O3` | Sparse Kova `-O3` | Kova Speedup | Dense LLVM `-O3` | Sparse LLVM `-O3` | LLVM Speedup | Cosine Sim | `max_abs` |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **128** | 2 | 46.5% | 847.6 µs | 510.6 µs | **1.66×** | 789.6 µs | 516.7 µs | 1.53× | `0.989275` | `0.11205` |
| **128** | 4 | 18.6% | 874.4 µs | 727.8 µs | **1.20×** | 769.4 µs | 785.6 µs | 0.98× | `0.997401` | `0.05548` |
| **256** | 2 | 70.8% | 3,580.6 µs | 1,175.1 µs | **3.05×** | 2,975.3 µs | 1,138.4 µs | 2.61× | `0.961111` | `0.17004` |
| **256** | 4 | 51.4% | 3,382.0 µs | 1,831.5 µs | **1.85×** | 3,025.1 µs | 1,941.9 µs | 1.56× | `0.981103` | `0.11560` |
| **512** | 2 | **84.8%** | 13,322.7 µs | **2,556.7 µs** | **5.21×** | 11,827.6 µs | 2,371.6 µs | **4.99×** | `0.907174` | `0.20323` |
| **512** | 4 | **73.7%** | 13,884.3 µs | **4,151.6 µs** | **3.34×** | 12,458.3 µs | 4,043.7 µs | **3.08×** | `0.934069` | `0.15033` |

---

## 5. Compiler Optimization Opportunities Surfaced for `tautc` / `Kova` / `taut-ai`

Consistent with our `D-84` idiomatic-source-first mandate, every runtime trap (`1,263/1,263`) is already statically eliminated without `unsafe{}`; remaining CPU throughput headroom (`~6–12×` projected on Apple Silicon / x86-64) belongs strictly in general compiler/backend passes:

1. **P0 — Native 4-byte `Float32` `List` Storage & `KirScalar::F32` Lowering (`tautc` MIR -> `kova` & `llvm`)**:
   - In `taut 0.6.1`, `List[Float32]` elements still widen through 8-byte `f64` slots with redundant `fcvt` pairs on every inner-loop MAC (`matvec_row`, `matvec_bwd_row`, Newton-Schulz-5 `A = X X^T` / `A^2` / `B @ X`, and `dot8_at`). Native 4-byte `f32` storage halves L1 cache traffic and eliminates `~6` `fcvt` instructions per FMA.
2. **P0 — Multi-Arch NEON / AVX2 `f32x4` Auto-Vectorization on Verified Zero-Trap Loops (`kova v1.4.0+`)**:
   - All inner loops in `matvec_row`, `matvec_bwd_row`, `axpy_slice`, `MuonScratch.orthogonalize_into`, and `SparseAttentionEngine` have statically proved bounds, unit stride, and zero heap allocations — ideal targets for Kova Track 1 `f32x4` / `f32x8` SIMD auto-vectorization.
3. **P1 — Hoist `ensure_unique` on `inout List` Handles in `taut-llvm` + Cross-Function Kernel Inlining**:
   - Kova already beats LLVM by `-17.8%` retired instructions (`159.6B` vs `194.1B`) and `+7.0%` wall speed on Modded-NanoGPT because Kova hoists `ensure_unique` out of inner loops. Porting entry-block `ensure_unique` hoisting to `taut-llvm` and inlining leaf `dot4_at`/`dot8_at`/`axpy_slice` into callers will benefit both backends.
4. **P1 — Pure-Taut `taut-ai` / `taut-nn` Integration**:
   - Promote `MuonScratch` (Newton-Schulz-5), `RopeTable`, `qknorm4_at`, `softcap_f32`, and `BlockSummary` (`DoSA` causal sparse attention with `SelectedBlock` proof invariants) into reusable `packages/taut-nn/` / `packages/taut-ai/` primitives accelerated by `taut-gpu` Metal/CUDA kernels.

---

## 6. Reproduce Locally

```bash
# 1. Verify 0 diagnostics, 4,337 proofs, and 1,263/1,263 (100%) trap elimination
taut check benchmarks/nanogpt-speedrun-taut --profile-proofs --report-traps

# 2. Run all 8 unit, finite-difference gradient-check, NS-5 & causal-invariance tests (live=0)
taut test --backend kova benchmarks/nanogpt-speedrun-taut

# 3. Build optimized native binary (Kova -O3) and run default full suite (1000 steps + sparse attn)
taut build --backend kova --opt O3 benchmarks/nanogpt-speedrun-taut -o /tmp/nanogpt_speedrun
/tmp/nanogpt_speedrun --mode all

# 4. Fixed 3-second wall-clock apples-to-apples race
/tmp/nanogpt_speedrun --mode compare --steps 2000 --wall-ms 3000

# 5. Optional external corpus (e.g. Karpathy names.txt)
/tmp/nanogpt_speedrun --mode compare --corpus path/to/names.txt --steps 800 --batch-size 16 --target-loss 2.20
```
