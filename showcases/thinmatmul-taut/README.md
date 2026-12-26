# `thinmatmul-taut` — Formally Verified Pure-Taut Native `ThinMatmul` Showcase & Benchmark

A **100% Pure-Taut** (`0 unsafe{}`, `0` C FFI, `0` external libraries, **`915 / 915` (`100.0%`) runtime traps statically eliminated**) native implementation and reproducible head-to-head benchmark of the concrete executable bilinear matrix multiplication core from Przemysław Uznański's Lean 4 formalization [`izulin/thinmatmul`](https://github.com/izulin/thinmatmul) (*"Thin Matrix Multiplication in $O(N^2)$ Time"*, Dec 16, 2026, commit `f0ff8b1c`) — the exact Lean 4 repository whose `170 / 170` audited claims `taut-lean` independently replayed.

---

## 1. Exact Grounding in `izulin/thinmatmul` & Honest Scope Disclosure

Inspected directly from `izulin/thinmatmul` @ `f0ff8b1c08585df3914ebe0dfd036a4f5131fe49` (`main.tex` and `formalization/lean/ThinMatmul/{Joint,Block,Padding,TwoColumns,PanelTable,Narrow}.lean`):

- **Honest Asymptotic Disclosure**: The full asymptotic Theorem 1.1 construction ($O(N^2)$ field operations for $\langle N, N, N^\beta \rangle$, $0 \le \beta < 1/2$) relies on galactic narrow-panel constants (`Narrow.lean`, `PanelBlocks.lean`: alphabet $p = 2^{32}$, $t = 16m$, $d = 512t$, $\theta = 2^{-18}$), which are purely theoretical and cannot be instantiated in physical memory.
- **Exact Executable Bilinear Core Implemented Here**: Every algorithm in `thinmatmul-taut` implements the genuine, non-galactic algebraic constructions proved in `izulin/thinmatmul` over arbitrary rings (both **exact `Int64` ring $\mathbb{Z}/2^{64}\mathbb{Z}$** for zero-rounding-error algebraic verification and **strict IEEE-754 `Float64`**):

| Layer | `izulin/thinmatmul` Reference | Pure-Taut Entry Point | Exact Bilinear Product Count & Algebraic Property |
|---|---|---|---|
| **A. Exact Scalar `TwoColumns`** | Section 2, Example 2.1 (`Joint.lean`, `Block.lean`, `Padding.lean`, `TwoColumns.lean`) | `MatrixF64.thin_two_columns` / `MatrixI64.thin_two_columns` | Computes $\langle N, N, 2 \rangle$ (arbitrary odd/even $N$, padded to $2s$ with $s = \lceil N/2 \rceil$) in 6 fused `Joint` calls using **exact $6(s^2 + 2s)$ products** ($\le (3N^2 + 33N)/2$, **`25%` asymptotic reduction**; strictly fewer than $2N^2$ for all even $N \ge 14$ and all $N \ge 19$). |
| **B. Depth-2 Tensor Power `TwoColumns^(⊗2)`** | Section 3 tensor-power amplification (`TwoColumns ⊗ TwoColumns`) | `MatrixF64.thin_tensor4` / `MatrixI64.thin_tensor4` | Replaces scalar entries in outer `TwoColumns(2s₁)` by $2s_2 \times 2s_2$ blocks and calls `TwoColumns(2s₂)` at every leaf. Uses **exact $36(s_1^2 + 2s_1)(s_2^2 + 2s_2)$ products** for $\langle N, N, 4 \rangle$, **breaking the single-level $3/4$ barrier**: **`0.7119×` (`-28.81%`) at $N=1024$** and **`0.6724×` (`-32.76%`) at $N=2048$**. |
| **C. Block-Lifted General `ThinMatmul`** | Section 2 + Section 3 block-lifting + Section 5 Theorem 5.3 universal biadditive circuit (`GapUniversal.lean`) | `MatrixF64.thin_blocked` / `MatrixI64.thin_blocked` | Lifts `TwoColumns` over the **non-commutative block matrix ring** $R^{b \times b} \times R^{b \times c} \to R^{b \times c}$ using **block-transpose $B^\boxtimes$** ($(B^\boxtimes)_{ij} = B_{ji}$ with zero inner-block transposition!). Executes **$6(s^2 + 2s)$ L1-resident $(b \times b \times c)$ GEMM microkernels** instead of $8s^2$ (`-15.63%` at $s=16$, **`-20.31%` at $s=32$**), with clean zero-trap tiled GEMM remainder handling for arbitrary rectangular $(M, K, N)$ and square shapes. |
| **Baseline Reference** | Standard cache-tiled `ikj` GEMM & naive triple-loop oracle | `MatrixF64.tiled_gemm` / `MatrixI64.naive_gemm` | Matching zero-trap `ikj` cache-tiled GEMM baseline + exact `ijk` oracle for bit-exact `Int64` and IEEE-754 `Float64` audits. |

### Why Block-Transpose $B^\boxtimes$ Works Over Non-Commutative Matrix Rings
For $s \times s$ grids of $b \times b$ matrix blocks $M_{ij} \in R^{b \times b}$ and length-$s$ block-column panels $a_j, b_i \in R^{b \times c}$:
$$P_{ij} = M_{ij}(a_j + b_i), \qquad R_i = \sum_{j=0}^{s-1} M_{ij}, \qquad C_j = \sum_{i=0}^{s-1} M_{ij}$$
$$\text{fwd}_i = \sum_j P_{ij} - R_i b_i = \sum_j M_{ij} a_j = (M a)_i, \qquad \text{bwd}_j = \sum_i P_{ij} - C_j a_j = \sum_i M_{ij} b_i = (M^\boxtimes b)_j$$
Both identities rely **solely on biadditivity** (distributivity of matrix multiplication, zero commutativity required), matching `Theorem 5.3` of `izulin/thinmatmul`. Fusing the three `Block` calls (`Direct` on $A$, `Transpose` on $B^\boxtimes$, `Combined` on $A + B^\boxtimes$) per $(i, j)$ block pair reads $A$ and $B$ from main memory **once** and keeps all scratch blocks (`a_blk`, `bt_blk`, `comb_blk`, `ab_buf`, `p_buf`) resident in L1 cache.

---

## 2. Package Architecture & Zero-Hack Discipline

Clean Go-style directory package (`D-26`, every file `<= 1,280 LOC`, `0 unsafe{}`, `0` C FFI, `0` manual loop-unrolling hacks):

- [`thinmatmul.taut`](thinmatmul.taut): Nominal domain types (`MatrixDim`, `BlockDim`), `@ffi.repr(UInt8)` enums (`AlgoKind`, `MatmulError`), `MulCountReport`, invariant-carrying scratch arenas (`TwoColsScratchF64`, `BlockedScratchF64`), and public OOP `MatrixF64` methods.
- [`kernels_f64.taut`](kernels_f64.taut): L0/L1-verified `@verify.checkfree` IEEE-754 `Float64` microkernels (`gemm_block_f64`, `gemm_block_sub_f64`, `tiled_gemm_region_f64`, `combine_and_sum_blocks_f64`, `two_columns_pass_f64`, `decode_block_row_f64`, etc.).
- [`thinmatmul_i64.taut`](thinmatmul_i64.taut): Exact `Int64` ring ($\mathbb{Z}/2^{64}\mathbb{Z}$) `MatrixI64` and `@verify.checkfree` kernels for zero-rounding-error algebraic verification.
- [`main.taut`](main.taut): CLI benchmark & numerical parity runner.
- [`thinmatmul_test.taut`](thinmatmul_test.taut): Exact `Int64` bit-for-bit tests, IEEE-754 `Float64` relative-error audit, multiplication-count proofs, and negative-control contract rejection tests.
- [`ref_gemm.c`](ref_gemm.c) & [`bench/`](bench/): Identical-algorithm C11 reference and 100% Pure-Taut reproducible benchmark harness.

---

## 3. Formal Verification, Trap Elimination & Test Gates

Measured directly via `taut check showcases/thinmatmul-taut --warn-redundant-checks --profile-proofs --report-traps`, `taut fmt --check`, `lint_style --strict --deny-warnings --max-file-loc 1450`, and `taut test`:

| Verification Gate | Verified Result |
|---|---|
| **Total formal obligations (`taut check`)** | **`4,314` proofs** (`3,317` L0-fast + `997` L1-Z3; `4,402` proofs incl. `thinmatmul_test.taut`) |
| **Residual runtime traps (`--report-traps`)** | **`915 / 915` statically eliminated (`0` residual, `100.0%`)** |
| — Bounds checks (`index[]` / `index[]=`) | **`318 / 318` eliminated (`0` residual)** |
| — Integer overflow checks | **`561 / 561` eliminated (`0` residual)** |
| — Division / modulo by zero | **`19 / 19` eliminated (`0` residual)** |
| — Narrowing / range casts | **`17 / 17` eliminated (`0` residual)** |
| **Redundant invariant checks (`--warn-redundant-checks`)** | **`0` `W0451` warnings** |
| **`unsafe{}` blocks / C FFI calls** | **`0` / `0`** |
| **Formatting (`taut fmt --check`) & Style (`lint_style --strict --deny-warnings`)** | **PASS (`0` violations across 5 `.taut` files, max 1,270 LOC)** |
| **Unit & contract suite (`taut test --backend kova`)** | **`5 / 5` PASS (`live=0` Perceus objects leaked)** |
| **Unit & contract suite (`taut test --backend aot`)** | **`5 / 5` PASS (`live=0` Perceus objects leaked)** |

### Test Coverage Highlights (`thinmatmul_test.taut`)
1. **Exact `Int64` Ring Parity (`0` rounding error)**: Bit-for-bit equality against naive triple-loop GEMM for `thin_two_columns` (odd & even $N \in \{1,2,3,5,7,12,13,14,16,19,31,32,64\}$ + `TwoColumns.products_bound`), `thin_tensor4` ($N \in \{4,8,12,16,24,32,64\}$ + sub-`3/4` rank checks at $N=1024, 2048$), and `thin_blocked` across rectangular thin, odd-remainder `(70×70×15)`, non-square `(80×64×18)`, `(64×96×20)`, and square `(128×128×128)` shapes.
2. **IEEE-754 `Float64` Relative Error Audit**: Full 53-bit pseudo-random inputs (`SplitMix64`, `[-0.5, 0.5)`) achieve `max |C_thin - C_ref| / (||A||_F ||B||_F) < 1e-17` across all kernels.
3. **Negative-Control Contract Tests**: Inner dimension mismatches, non-square left inputs, wrong column widths, invalid block sizes (`0`, `65`), out-of-range dimensions (`0`, `4097`), and buffer length mismatches cleanly return typed `Err(MatmulError.*)` variants.

---

## 4. Environment, Toolchain & Cold Build Provenance (`A-02`)

- **Hardware**: Apple M4 Max (16 cores, 128 GiB RAM), macOS `Darwin 27.0.0 arm64`
- **Execution guard**: Single-threaded under `run_guarded.py` (`nice +10`), 5-run median with 1 warmup run, full 53-bit IEEE-754 `Float64` inputs (bit-identical `SplitMix64` seed across Taut and C).
- **Exact toolchain versions & build footprints**:

| Target & Flags | FP Semantics | Cold Compile | Binary Size |
|---|---|---:|---:|
| **`taut 0.6.1` + `kova 1.3.4` (`--backend kova --opt O3`)** | Strict IEEE-754 (no FMA contraction) | **379.4 ms** | **128.5 KiB** (`131,600 B`) |
| **`taut 0.6.1` LLVM (`--backend llvm --opt O3`)** | Strict IEEE-754 | 850.4 ms | 137.7 KiB (`141,008 B`) |
| **Apple Clang 21.0.0 (`-O3 -mcpu=native -ffp-contract=off`)** | Strict IEEE-754 (matches Kova) | 312.3 ms | 49.2 KiB (`50,416 B`) |
| **Apple Clang 21.0.0 (`-O3 -mcpu=native`)** | FMA contraction enabled | 309.2 ms | 49.2 KiB (`50,408 B`) |
| **Apple Clang 21.0.0 (`-DUSE_ACCELERATE -framework Accelerate`)** | Hardware AMX `cblas_dgemm` | 594.4 ms | 49.3 KiB (`50,456 B`) |

---

## 5. Head-to-Head Benchmark Results (5-Run Median, Full 53-Bit IEEE-754 `Float64`)

Effective GFLOP/s is reported using the standard $2 M K N / t$ metric so lower latency directly yields higher effective throughput. Across **all 6 shapes**, Pure-Taut Kova matches C Clang strict IEEE-754 to **`|frob(Kova) - frob(C)| = 0.00e+00`** (exact 10-digit Frobenius parity).

### 5.1 Exact `izulin/thinmatmul` Section 2 Example 2.1 — `TwoColumns` (`1024 × 1024 × 2`, `s = 512`, `-24.71%` mults)

| Implementation | Median (ms) | Eff. GFLOP/s | Mult Reduction | Max Rel Err | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **Pure-Taut Kova `ThinMatmul` (`-O3`, 0 `unsafe`, 0 traps)** | **0.788** | **5.32** | **-24.71%** | `8.20e-18` | 11.28 MiB |
| Pure-Taut Kova Tiled GEMM (`-O3`) | 1.496 | 2.80 | 0.00% | `0.00e+00` | 11.20 MiB |
| Pure-Taut LLVM `ThinMatmul` (`-O3`) | 2.135 | 1.97 | -24.71% | `8.20e-18` | 11.27 MiB |
| Pure-Taut LLVM Tiled GEMM (`-O3`) | 1.272 | 3.30 | 0.00% | `0.00e+00` | 11.20 MiB |
| **C Clang strict `ThinMatmul` (`-O3 -ffp-contract=off`)** | **0.784** | **5.35** | **-24.71%** | `8.20e-18` | 9.89 MiB |
| C Clang strict Tiled GEMM | 2.350 | 1.78 | 0.00% | `0.00e+00` | 9.81 MiB |
| C Clang FMA `ThinMatmul` (`-O3`) | 0.784 | 5.35 | -24.71% | `7.68e-18` | 9.89 MiB |
| C Clang FMA Tiled GEMM | 2.177 | 1.93 | 0.00% | `0.00e+00` | 9.81 MiB |
| *Ref: Apple Accelerate `cblas_dgemm` (AMX coprocessor)* | *0.139* | *30.18* | *0.00%* | *`0.00e+00`* | *14.00 MiB* |

- **Pure-Taut Kova `ThinMatmul` achieves `99.5%` of Apple Clang 21 `-O3 -mcpu=native` (`0.788 ms` vs `0.784 ms`)**, beats Pure-Taut Kova Tiled GEMM by **`1.898×`**, beats Pure-Taut LLVM `ThinMatmul` by **`2.71×`**, and beats Apple Clang 21 FMA Tiled GEMM by **`2.76×`**.

### 5.2 Wide Thin Panel — `2048 × 2048 × 128` (`s = 32, b = 32, c = 64`, `-20.31%` mults)

| Implementation | Median (ms) | Eff. GFLOP/s | Mult Reduction | Max Rel Err | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **Pure-Taut Kova `ThinMatmul` (`-O3`, 0 `unsafe`, 0 traps)** | **82.309** | **13.04** | **-20.31%** | `7.31e-19` | 48.39 MiB |
| Pure-Taut Kova Tiled GEMM (`-O3`) | 92.508 | 11.61 | 0.00% | `0.00e+00` | 41.28 MiB |
| Pure-Taut LLVM `ThinMatmul` (`-O3`) | 180.941 | 5.93 | -20.31% | `7.31e-19` | 52.98 MiB |
| Pure-Taut LLVM Tiled GEMM (`-O3`) | 224.446 | 4.78 | 0.00% | `0.00e+00` | 41.28 MiB |
| **C Clang strict `ThinMatmul` (`-O3 -ffp-contract=off`)** | **57.270** | **18.75** | **-20.31%** | `7.31e-19` | 45.91 MiB |
| C Clang strict Tiled GEMM | 77.551 | 13.85 | 0.00% | `0.00e+00` | 39.81 MiB |
| C Clang FMA `ThinMatmul` (`-O3`) | 54.926 | 19.55 | -20.31% | `7.31e-19` | 45.91 MiB |
| C Clang FMA Tiled GEMM | 75.326 | 14.26 | 0.00% | `0.00e+00` | 39.81 MiB |
| *Ref: Apple Accelerate `cblas_dgemm` (AMX coprocessor)* | *1.365* | *786.62* | *0.00%* | *`0.00e+00`* | *47.31 MiB* |

- **Pure-Taut Kova `ThinMatmul` beats Pure-Taut Kova Tiled GEMM by `1.124×` (`+12.4%`)** and **Pure-Taut LLVM `ThinMatmul` by `2.20×`** (`13.04` vs `5.93 GFLOP/s`); identical C `ThinMatmul` beats C Tiled GEMM by **`1.354×`** (strict) / **`1.371×`** (FMA).

### 5.3 Square Matrix — `1024 × 1024 × 1024` (`s = 16, b = 32, c = 64`, `-15.63%` mults)

| Implementation | Median (ms) | Eff. GFLOP/s | Mult Reduction | Max Rel Err | Peak RSS |
|---|---:|---:|---:|---:|---:|
| **Pure-Taut Kova `ThinMatmul` (`-O3`, 0 `unsafe`, 0 traps)** | **170.891** | **12.57** | **-15.63%** | `4.06e-19` | 89.11 MiB |
| Pure-Taut Kova Tiled GEMM (`-O3`) | 328.797 | 6.53 | 0.00% | `0.00e+00` | 84.50 MiB |
| Pure-Taut LLVM `ThinMatmul` (`-O3`) | 368.392 | 5.83 | -15.63% | `4.06e-19` | 78.77 MiB |
| Pure-Taut LLVM Tiled GEMM (`-O3`) | 487.130 | 4.41 | 0.00% | `0.00e+00` | 76.48 MiB |
| **C Clang strict `ThinMatmul` (`-O3 -ffp-contract=off`)** | **119.521** | **17.97** | **-15.63%** | `4.06e-19` | 36.94 MiB |
| C Clang strict Tiled GEMM | 226.639 | 9.47 | 0.00% | `0.00e+00` | 33.83 MiB |
| C Clang FMA `ThinMatmul` (`-O3`) | 115.495 | 18.59 | -15.63% | `4.47e-19` | 36.94 MiB |
| C Clang FMA Tiled GEMM | 227.029 | 9.46 | 0.00% | `0.00e+00` | 33.81 MiB |
| *Ref: Apple Accelerate `cblas_dgemm` (AMX coprocessor)* | *2.552* | *841.49* | *0.00%* | *`0.00e+00`* | *48.88 MiB* |

- **Pure-Taut Kova `ThinMatmul` (`170.9 ms`) beats Pure-Taut Kova Tiled GEMM (`328.8 ms`) by `1.924×` AND beats Apple Clang 21 `-O3 -mcpu=native` FMA Tiled GEMM (`227.0 ms`) by `1.329×`!**
- *Honest attribution*: On `1024 × 1024 × 1024`, the `1.90×–1.92×` win over un-packed Tiled GEMM combines BOTH the **`15.63%` bilinear multiplication reduction** AND **cache-set conflict-miss elimination** from contiguous panel packing on power-of-2 stride `N = 1024` (8 KiB row stride). On `2048 × 2048 × 128` (where Tiled GEMM already runs at its full `13.85–14.26 GFLOP/s` non-aliased speed), `ThinMatmul` still achieves a clean `1.124×` (Kova) / `1.354×` (C) algorithmic speedup.

### 5.4 Narrower Thin Panels & Depth-2 Tensor Power (Crossover Audit)

| Shape & Algorithm | Mult Reduction | Kova Thin (ms) | Kova Tiled (ms) | C Strict Thin (ms) | C Strict Tiled (ms) | Rel Err |
|---|---:|---:|---:|---:|---:|---:|
| **`1024 × 1024 × 64` (`s=16, b=32, c=32`)** | `-15.63%` | 14.678 | 12.090 | 10.320 | 9.865 | `1.10e-18` |
| **`2048 × 2048 × 64` (`s=32, b=32, c=32`)** | `-20.31%` | 55.293 | 47.288 | 40.054 | 38.563 | `1.09e-18` |
| **`1024 × 1024 × 4` (`Tensor4 16×16`)** | **`-28.81%`** | 3.331 | 2.421 | **1.920** | 2.862 | `4.64e-18` |

- **Crossover behavior**: At `c = 32` (`N = 64`), the `O(b^2)` block copies and `O(bc)` panel sums consume ~12–15% overhead, putting `ThinMatmul` near break-even (`0.956–0.963×` in C, `0.824–0.855×` in Kova). At `c = 64` (`N >= 128`), matrix-side overhead halves per column and `ThinMatmul` wins decisively in both Taut and C.
- **Compiler gap (`A-01b`)**: Pure-Taut Kova `ThinMatmul` currently achieves `70%–99.5%` of Apple Clang 21 strict IEEE-754 (`0.995×` on `TwoCols`, `0.70×` on `gemm_block_f64`) while beating Taut LLVM by `1.70×–2.71×` and compiling `2.24×` faster (`379 ms` vs `850 ms`). Closing the final `~30%` gap on `gemm_block_f64` is purely a general Kova `f64x2` multi-accumulator NEON loop-unrolling / vector-scheduling upgrade (already tracked in Kova Track 1) — zero user-level `unsafe{}` or manual unrolling hacks needed.

---

## 6. Reproduce Locally

```bash
# 1. Verify all 4,314 proofs, 0 residual runtime traps, formatting, and strict style lint
taut fmt --check showcases/thinmatmul-taut
lint_style --strict --deny-warnings --max-file-loc 1450 showcases/thinmatmul-taut
taut check showcases/thinmatmul-taut --warn-redundant-checks --profile-proofs --report-traps

# 2. Run exact Int64 ring, IEEE-754 Float64, and negative-control tests (live=0)
taut test --backend kova showcases/thinmatmul-taut
taut test --backend aot showcases/thinmatmul-taut

# 3. Build & run full 5-run median head-to-head benchmark (Taut Kova, Taut LLVM, Clang strict/FMA, optional Accelerate)
taut build --backend kova --opt O2 showcases/thinmatmul-taut/bench -o build/thinmatmul_bench
./build/thinmatmul_bench --runs 5 --warmup 1 --include-accelerate
```
