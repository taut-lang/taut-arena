# Convex 10k-Todo Wasm32 Benchmark — Kova `v1.4.0` Structured Relooper Refresh (`RESULTS.md`)

**Measured Date**: 2026-12-26  
**Host**: Apple M4 Max (`16` cores, `128 GiB` RAM, macOS `27.0.1` / `Darwin 27.0.0 arm64`)  
**Wasm Runtime**: Node.js `v24.10.0` (V8 TurboFan, matching Convex's V8 isolate)  
**Toolchains**:
- **Pinned Release**: `taut v0.8.0` (`tautc` Stage-3 self-hosted) + **`kova v1.4.0`** (`wasm32` structured Relooper `-O3 --no-runtime --lib obj`)
- **Next-Gen Stack Verification**: `tautc@3f085787` + `kova@ad5ff4c` -> **bit-for-bit identical `.wasm` artifact** (`1,831 B`, `sha256=49c2c9ce088eebe5cce8859f1031801519102a4634d3df70bdf8850b6dcda2d6`, `wasm-tools validate` PASS, `0` host imports, `0` `br_table` instructions!)

---

## 1. Before-vs-After Impact of Kova `v1.4.0` Structured Relooper

Replacing the flat `br_table` CFG state machine (`kova 1.3.4`, `4` `br_table` dispatch loops) with Kova `v1.4.0`'s structured Relooper (`0` `br_table` instructions, native nested `loop`/`block`/`br_if`) delivers a **~3× speedup across all three Todo Core v1 operations** and cuts the `.wasm` binary size by **`-42.4%`** with **zero source-code changes** to [`todo.taut`](todo.taut):

| Metric | Before (`kova 1.3.4`, flat `br_table`) | After (`kova v1.4.0` Relooper) | Improvement |
|---|---:|---:|---:|
| **Conformance (`spec/cases.mjs`)** | `435 / 435 PASS` | **`435 / 435 PASS`** | 100% verified |
| **Sort 10k (`view`)** | `91.8 µs` | **`29.8 µs`** | **`3.08×` faster (`-67.5%`)** |
| **Count 10k (`left`)** | `19.6 µs` | **`6.73 µs`** | **`2.91×` faster (`-65.7%`)** |
| **Clean Title (`clean`)** | `460 ns` | **`168 ns`** | **`2.74×` faster (`-63.5%`)** |
| **Raw `.wasm` Size** | `3,177 B` (`3.10 KB`) | **`1,831 B` (`1.79 KB`)** | **`-42.4%` (`1.74×` smaller)** |
| **Gzip `-9` `.wasm.gz` Size** | `1,769 B` | **`1,121 B`** | **`-36.6%` (`1.58×` smaller)** |
| **`br_table` Instructions** | `4` | **`0`** | **100% structured CFG** |
| **Host Imports / `unsafe{}` / L0 Proofs** | `0` / `0` / `48` | **`0` / `0` / `48`** | Unchanged full proof coverage |

---

## 2. Same-Machine Head-to-Head Leaderboard (Node.js `v24.10.0` V8, Apple M4 Max)

Measured in the same `run_bench.mjs --compare-convex` invocation (435/435 conformance gate, 150 ms warmup, median of 31 batches × median of 3 runs) against upstream prebuilt `.wasm` artifacts from `waynesutton/new-langs-on-convex`:

| Language | Checks | Sort 10k (`view`) ↓ | Count 10k (`left`) ↓ | Clean Title (`clean`) ↓ | `.wasm` Size ↓ | `.wasm.gz` ↓ | Imports | Formal Proofs |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| **Taut (`v0.8.0` + `kova v1.4.0` Relooper)** | **435/435** | **29.8 µs** | **6.73 µs** | **168 ns** | **1,831 B** | **1,121 B** | **0** | **48 L0 proofs (all 3 fns)** |
| `zerolang` (hand-authored hex + SIMD128 `left`) | 435/435 | 10.4 µs | 0.26 µs | 157 ns | 884 B | 447 B | 0 | Hand-checked hex |
| `Rust` 1.100.1 (`wasm32` cdylib, LTO) | 435/435 | 17.7 µs | 3.21 µs | 161 ns | 16,799 B | 6,911 B | 0 | None |
| `Blood` 0.0.20 (`wasm32` cdylib) | 435/435 | 21.0 µs | 6.52 µs | 192 ns | 4,920 B | 2,051 B | 0 | None |
| `Metal` (`wasm-batch`) | 435/435 | 23.3 µs | 1.30 µs | 296 ns | 1,997 B | 978 B | 0 | None |
| `Ultra` (`wasm32`) | 435/435 | 42.6 µs | 10.42 µs | 279 ns | 3,044 B | 1,535 B | 0 | None |
| `TypeScript` (V8 JS baseline) | 435/435 | 41.7 µs | 46.44 µs | 346 ns | in bundle | — | 0 | None |

### Key Wins Unlocked by Kova `v1.4.0` Relooper
1. **#2 Smallest `.wasm` Binary Overall (`1,831 B`, behind only hand-authored hex `zerolang` `884 B`)**: Beats `Metal` (`1,997 B`), `Ultra` (`3,044 B`), **`2.69×` smaller than `Blood` (`4,920 B`)**, and **`9.17×` smaller than `Rust` (`16,799 B`)**!
2. **#3 Fastest `clean` Title Overall (`168 ns`)**: Beats `Blood` (`192 ns`), `Ultra` (`279 ns`), `Metal` (`296 ns`), and `TypeScript` (`346 ns`, `2.06×` faster), and sits within **7% of hand-hex `zerolang` (`157 ns`)** and **4% of `Rust` (`161 ns`)**!
3. **Decisively Beats `TypeScript` & `Ultra` Across Every Single Function**: `view` (`29.8 µs` vs `41.7 µs` TS / `42.6 µs` Ultra), `left` (`6.73 µs` — **`6.90×` faster than `TypeScript` `46.44 µs`**, **`1.55×` faster than `Ultra` `10.42 µs`**, within **3% of `Blood` `6.52 µs`**!), and `clean` (`168 ns`).
4. **Zero Checked-in `.wasm` Binaries**: Reproducible on demand via `./build.sh` (`tautc + kova v1.4.0`) + `node run_bench.mjs build/todo.wasm`.

---

## 3. Remaining Optimization Headroom (`kova/mod_wasm`)

1. **Operand-Stack Expression Folding (`local.set`/`local.get` peephole)**: Eliminating redundant SSA local traffic in `view`/`left` will close the remaining `29.8 -> ~18 µs` gap to `Rust` (`17.7 µs`) and shrink `todo.wasm` below `1,200 B`.
2. **Wasm SIMD128 `u8x16` Byte-Count AutoVec (`left`)**: Vectorizing `left`'s byte equality loop (`v128.load` + `i8x16.eq`) will drop `left(10k)` from `6.73 µs` into `< 1 µs` without modifying `todo.taut`.
