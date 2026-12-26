# Convex 10k-Todo Wasm32 Benchmark — Pure Taut (`tautc` + Kova `wasm32`)

Faithful Pure-Taut replication of [`waynesutton/new-langs-on-convex`](https://github.com/waynesutton/new-langs-on-convex) ([live site](https://tremendous-rook-16.convex.site)): the exact 3 Todo Core v1 functions (`clean`, `view`, `left`) compiled to zero-import freestanding `wasm32`, verified against all **435** shared test cases in **Node.js V8** and **`wasmvm-kova`**, plus a 100% full-proof-coverage pure safe native Kova `-O3` counterpart (`todo_native.taut`).

---

## 1. Environment & Disclosure (`A-02` / `D-84`)

| Field | Value |
|---|---|
| **Hardware / OS** | Apple M4 Max (16 cores: 12P + 4E), 128 GiB RAM, macOS 27.0.1 (Build 26A434, `arm64`) |
| **Taut Pure Compiler** | `tautc` v0.8.0 (D-75 Stage 3 self-hosted Pure-Taut driver) + **`kova v1.4.0`** (`wasm32` structured Relooper & `aarch64-macos` backends; bit-for-bit identical `.wasm` on next-gen `3f085787 + ad5ff4c`) |
| **Wasm Runtimes** | Node.js `v24.10.0` (V8 TurboFan, matching Convex's V8 isolate) & `taut-wasmvm 0.5.0` (`wasmvm-kova`, native AArch64 JIT, Core 3) |
| **Build Command (Wasm32)** | `tautc build --allow-partial-coverage --target wasm32 --opt O3 --no-runtime --lib obj -o build/todo.wasm todo.taut` |
| **Build Command (Native)** | `tautc build --opt O3 -o build/todo_native todo_native.taut` (`coverage=FullCertified`, 8/8 `AutoProvedByKernel`) |
| **Code Policy (`D-84`)** | Clean, idiomatic Pure Taut: `0` `unsafe{}` blocks, zero-cost nominal refined types (`TitleLen`, `CleanLen`, `TodoLen`), `@ffi.repr(Int32)` `FilterKind` enum with exhaustive `match`, `0` hand-unrolled/SWAR hacks. |
| **Style Gate** | `taut fmt --check`: **PASS** · `lint_style`: **0 violations** across all `.taut` files |

---

## 2. Formal Verification Summary

Unlike Rattle's Convex playground submission (which proved only `left` and ran `clean`/`view` unproved) and `zerolang` (which checked loop/bounds properties on 350 lines of hand-authored Wasm hex), Taut verifies **all 3 functions** (`clean`, `view`, `left`) plus `is_ascii_ws` fail-closed at compile time in `19.4 ms` with **0 Z3 queries**:

| Artifact | User Functions Proved | L0 Proofs | Farkas Certified | BV Certified | Contract Clauses Proved | `unsafe{}` |
|---|---:|---:|---:|---:|---:|---:|
| `todo.taut` (Wasm32) | **4/4** (`AutoProvedByKernel`; 3 `__mir_ptr_*` freestanding intrinsics marked extern boundary) | **48** | **44** | **3** | **9** (0 refuted, 0 unsupported) | **0** |
| `todo_native.taut` (Native) | **8/8** (**100% `FullCertified`**, 0 `NeedsProofOrSpec`) | **Full L0** | **Yes** | **Yes** | **14** (0 refuted, 0 unsupported) | **0** |

Properties statically proved by Taut L0 before codegen:
- `clean`: `0 <= result <= 120`, zero `Int32` arithmetic overflow, UTF-8 continuation-byte backtrack loop `0 <= cut <= 120`, strict output cap `<= 121` bytes.
- `view`: `0 <= result <= 100000`, `n * 4` byte-offset overflow freedom, exhaustive `FilterKind` (`All | Open | Done`) dispatch, disjoint pass termination.
- `left`: `0 <= result <= 100000`, zero `Int32` overflow on counter & index, zero runtime overflow traps emitted in Wasm32 loop body.

---

## 3. Measured Results — Same-Machine Node.js V8 (`v24.10.0`, Apple M4 Max)

> **Full Kova `v1.4.0` Relooper refresh report**: see [`RESULTS.md`](RESULTS.md).

Measured via [`run_bench.mjs`](run_bench.mjs) using the exact `new-langs-on-convex` protocol (435/435 conformance check, 150 ms warmup, median of 31 batches × median of 3 runs) against the upstream prebuilt `.wasm` artifacts from `waynesutton/new-langs-on-convex`:

| Language | Checks | Sort 10k (`view`) | Count 10k (`left`) | Clean title | `.wasm` Size | `.wasm.gz` | Imports | Clean Build | Source Lines (Tokens) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **Taut (`v0.8.0` + `kova v1.4.0` Relooper)** | **435/435** | **29.8 µs** | **6.73 µs** | **168 ns** | **1,831 B (1.8 KB)** | **1,121 B** | **0** | **19.4 ms** | **129** (`853` tok) |
| *Taut (prior `kova 1.3.4`, flat `br_table`)* | *435/435* | *91.8 µs* | *19.6 µs* | *460 ns* | *3,177 B (3.1 KB)* | *1,769 B* | *0* | *19.4 ms* | *129* |
| `zerolang` (hand-authored hex + SIMD128 `left`) | 435/435 | 10.4 µs | 0.26 µs | 157 ns | 884 B | 447 B | 0 | 57.8 ms* | 350 |
| `Rust` 1.100.1 (`wasm32` cdylib, LTO) | 435/435 | 17.7 µs | 3.21 µs | 161 ns | 16,799 B (16.4 KB) | 6,911 B | 0 | 397 ms* | 63 |
| `Blood` 0.0.20 (`wasm32` cdylib) | 435/435 | 21.0 µs | 6.52 µs | 192 ns | 4,920 B (4.8 KB) | 2,051 B | 0 | 659 ms* | 61 |
| `Metal` (`wasm-batch`) | 435/435 | 23.3 µs | 1.30 µs | 296 ns | 1,997 B (2.0 KB) | 978 B | 0 | — | 62 |
| `TypeScript` (V8 JS baseline) | 435/435 | 41.7 µs | 46.4 µs | 346 ns | in bundle | — | 0 | — | 31 |
| `Ultra` (`wasm32`) | 435/435 | 42.6 µs | 10.4 µs | 279 ns | 3,044 B (3.0 KB) | 1,535 B | 0 | — | 90 |

*\*Upstream clean build medians reported in `new-langs-on-convex/langs/*/NOTES.md` (Apple Silicon). Taut clean build measured locally via `tautc build --no-cache`.*

### Published Convex Cloud Leaderboard Reference (`tremendous-rook-16.convex.site`)
For cross-reference against Convex's cloud V8 mutation timings: `zerolang` `32.0 µs` / `427 ns` / `592 ns` (`884 B`), `Blood` `46.1 µs` / `8.7 µs` / `598 ns` (`4.9 KB`), `Rust` `50.4 µs` / `6.7 µs` / `574 ns` (`16.8 KB`), `Metal` `75.8 µs` / `3.6 µs` / `995 ns` (`2.0 KB`), `TypeScript` `85.2 µs` / `36.7 µs` / `812 ns`, `Ultra` `145 µs` / `25.6 µs` / `824 ns` (`3.0 KB`).

### Headline Wins Achieved on Kova `v1.4.0` Structured Relooper
1. **3.08× Faster `view`, 2.91× Faster `left`, 2.74× Faster `clean` & -42.4% Smaller `.wasm` (`0` `br_table`)**: `view` dropped `91.8 -> 29.8 µs` (beating TypeScript `41.7 µs` & Ultra `42.6 µs`), `left` dropped `19.6 -> 6.73 µs` (`6.90×` faster than TypeScript, within 3% of Blood `6.52 µs`), and `clean` dropped `460 -> 168 ns` (beating Blood, Ultra, Metal & TypeScript, within 7% of hand-hex `zerolang` `157 ns`)!
2. **#2 Smallest `.wasm` Binary Overall (`1,831 B` raw / `1,121 B` gz, `0` imports)**: Smaller than `Metal` (`1,997 B`), `Ultra` (`3,044 B`), **`2.69×` smaller than `Blood`** (`4,920 B`), and **`9.17×` smaller than `Rust`** (`16,799 B`).
3. **#1 Clean Build Time (`19.4 ms`) & Full Formal Proofs on All 3 Functions**: `48` L0 proofs (`44` Farkas + `3` BV), `0` runtime overflow traps in Wasm loop bodies, `0` `unsafe{}`.

---

## 4. `wasmvm-kova` (Wasm 3.0 Native AArch64 JIT) & Native Kova `-O3` Results

| Execution Target | Validation / Check | Sort 10k (`view`) | Count 10k (`left`) | Clean title | Binary Size | Peak RSS / JIT Code |
|---|---|---:|---:|---:|---:|---:|
| **`wasmvm-kova 0.5.0` (`--backend native`, AArch64 JIT)** | `core3` valid, `wasmvm_self_check == 0` | **94.2 µs** (`127.3 µs` incl. `33.1 µs` init) | **16.95 µs** (`50.05 µs` incl. `33.1 µs` init) | verified (`clen == 8`) | `5,658 B` (harness `.wasm`) | `11,428 B` JIT code (`0.97 ms` compile+validate) |
| **Native Kova `-O3` (`todo_native.taut`, safe `Bytes`/`List`)** | **100% `FullCertified` (8/8)**, `open_10k == 5941` | **47.5 µs** (allocating `List[UInt32]`) | **7.34 µs** | **237 ns** | `68 KB` Mach-O | `2.53 MiB` Peak RSS (`2.06 MiB` footprint) |

---

## 5. Compiler & Wasm32 Optimization Opportunities Surfaced (`kova/mod_wasm` & `tautc`)

Direct inspection of `wasm-tools print build/todo.wasm` pinpoints **why** clean verified Taut currently takes `91.8 µs` (`view`) / `19.6 µs` (`left`) in V8 (and `94.2 µs` / `16.95 µs` in `wasmvm-kova`) despite having zero runtime overflow traps and Kova already if-converting `left` to Wasm `select` and strength-reducing `n * 4` to `i32.shl 2`:

1. **[CLOSED in `kova v1.4.0` — Achieved `3.08×` `view` / `2.91×` `left` / `2.74×` `clean` + `-42.4%` size!] Structured CFG Lowering (Relooper)**:
   Kova `v1.4.0` replaced the flat `br_table` loop dispatcher with structured nested `loop`/`block`/`br_if` (`4 -> 0` `br_table` instructions), cutting `view(10k)` `91.8 -> 29.8 µs`, `left(10k)` `19.6 -> 6.73 µs`, `clean` `460 -> 168 ns`, and `.wasm` size `3,177 -> 1,831 B`.
2. **[P1 — Size & Local Pressure] Stack-Machine Expression Folding & Dead-Local Pruning in `kova/mod_wasm`**:
   Every KIR SSA instruction currently emits `local.set $k; local.get $k` plus double-copies on block-parameter edges (`local.set 21; local.get 21; local.set 4`) and declares unused `i64` scratch locals in every function header. Folding single-use values directly onto the Wasm operand stack eliminates ~50% of bytecode instructions.
3. **[P1 — Codegen Peephole] Redundant `i32.load8_u` + `i32.const 255; i32.and`**:
   `i32.load8_u` already zero-extends to `[0, 255]`; eliding the trailing `& 255` removes 2 instructions from every byte-load loop.
4. **[P1 — Binary Size < 1 KB] Private Export & Indirect-Table Trimming**:
   `mod_wasm` currently exports private helpers (`is_ascii_ws`) and emits a `funcref` table + `elem` section even when no indirect calls (`call_indirect`) exist. Pruning non-`@ffi.export` exports and unused `table`/`elem` sections plus structured CFG lowering will shrink `todo.wasm` from `3,177 B` (or `1,958 B` without `FilterKind.from_tag` `Option` block) toward **`< 900 B`**, rivaling hand-coded hex `zerolang` (`884 B`).
5. **[P2 — Wasm 2.0 SIMD128 Auto-Vectorization (`left` < 0.5 µs)]**:
   `kova/mod_wasm` already models `v128` locals and `0xFD` SIMD128 opcodes (`wasm32_opt_caps`), with `has_v128_u8x16 = false`. Enabling `u8x16` byte-count auto-vectorization (`v128.load` + `i8x16.eq` + lane reduction) in Kova Track 1 will bring clean scalar Taut `left(10k)` into `zerolang`'s `< 500 ns` tier with zero source changes.
6. **[P2 — Stage-3 L0 Relational & Bounds Synthesis]**:
   In `tautc`'s Stage-3 L0 verifier, propagating transitive `n <= i && i <= count => n <= count` across conditional-increment `if` joins (and `len(result) <= CONST` after bounded `push` loops) will allow proving `ensures result <= count` directly without requiring the redundant `&& n < total` loop guard.

---

## 6. Reproduce

```bash
cd benchmarks/convex-todo-wasm
./build.sh
node run_bench.mjs build/todo.wasm
# Optional side-by-side against upstream new-langs-on-convex clone:
node run_bench.mjs build/todo.wasm --compare-convex /tmp/arena_track_c_refs/new-langs-on-convex
```
