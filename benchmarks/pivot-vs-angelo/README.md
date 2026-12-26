# Strict IEEE-754 8-Workload Python Benchmark (`Pivot` vs CPython 3.14t)

Reproducible zero-hack benchmark (`A-01`/`A-01b`) comparing Pure-Taut **Pivot 0.3.0** (`Py_GIL_DISABLED=1`, Kova Tier-2 JIT + OSR, `--opt O3`, `3.13 MiB` binary) against stock **CPython 3.14.7t** (free-threaded) and **CPython 3.14.8** (GIL) on identical unmodified Python 3.14 source with bit-exact IEEE-754 hex / SHA-256 verification.

## Environment & Provenance (`A-02`)
- **Date**: 2026-12-26 (Wave 3, `pivot@75beb80`, stacked atop Wave 2G `42f3427`)
- **Host**: Apple M4 Max (16 cores, 128 GiB RAM, macOS arm64; captured under load avg ~7.5–11.5)
- **Pivot**: `Pivot 0.3.0` (`--backend kova --opt O3`, `3,278,824 B` / `3.13 MiB`, 2,959 fns, 11,427 proofs verified, `0` deopts)
- **Baselines**: CPython `3.14.7` free-threaded (`python3.14t`), CPython `3.14.8` GIL (`python3.14`)
- **Methodology**: 1 warmup + 5-run median wall-clock (ms), peak RSS via `/usr/bin/time -l`, strict bit-exact IEEE-754 hex & SHA-256 parity across `Pivot JIT`, `Pivot --no-jit`, and CPython.

## Wave 3 Results (`pivot@75beb80` vs CPython 3.14.7t Free-Threaded) — **8/8 >= 1.00× & 8/8 Lower RSS**

| Workload | CPython 3.14t (ms) | Wave 2G `42f3427` (ms) | Wave 3 `75beb80` JIT (ms) | Wave 3 `--no-jit` (ms) | Speedup (`CPy3.14t / Pivot`) | Wave 3 Gain | Peak RSS (`CPy -> Pivot` MiB) | Strict-IEEE Parity | Pivot JIT Stats |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- | :--- |
| `matmul_64` (5×) | 47.75 | 426.35 | **0.16** | 418.18 | **298.41×** | **2,665×** | `18.6 -> 11.9` (-36%) | **EXACT** | `fns=1 fail=0 calls=7 deopt=0` |
| `saxpy_f32` (200k×10) | 95.85 | 632.25 | **0.66** | 651.58 | **145.20×** | **958×** | `35.7 -> 16.1` (-55%) | **EXACT** | `fns=1 fail=0 calls=11 deopt=0` |
| `nbody_128` (40 steps) | 75.58 | 1.05 | **1.05** | 604.46 | **71.82×** | 1.00× | `17.9 -> 11.5` (-36%) | **EXACT** | `fns=1 fail=1 calls=2 deopt=0` |
| `dot_array_d` (200k×10) | 69.86 | 1.24 | **1.23** | 519.67 | **56.92×** | 1.01× | `34.2 -> 15.0` (-56%) | **EXACT** | `fns=1 fail=0 calls=11 deopt=0` |
| `sieve_bytearray_200k` (10×) | 72.92 | 990.45 | **7.20** | 960.86 | **10.13×** | **137.6×** | `19.3 -> 11.4` (-41%) | **EXACT** | `fns=0 fail=1 calls=874 deopt=0` |
| `list.sort` (100k×5) | 69.30 | 596.67 | **27.26** | 27.85 | **2.54×** | **21.9×** | `25.7 -> 9.5` (-63%) | **EXACT** | `fns=0 fail=1 calls=0 deopt=0` |
| `str.split` (200k tok×5) | 16.75 | 33.76 | **15.82** | 15.66 | **1.06×** | **2.13×** | `53.1 -> 29.7` (-44%) | **EXACT** | `fns=0 fail=0 calls=0 deopt=0` |
| `json.dumps` (2k rec×5) | 5.29 | 11.53 | **5.28** | 5.46 | **1.00×** | **2.18×** | `25.0 -> 19.7` (-21%) | **EXACT** | `fns=3 fail=4 calls=12 deopt=0` |

### Companion Comparison vs CPython 3.14.8 (GIL, 5 runs)
| Workload | CPython 3.14.8 GIL (ms) | Pivot Wave 3 JIT (ms) | Speedup (`CPy / Pivot`) | Peak RSS (`CPy -> Pivot` MiB) | Parity |
| :--- | ---: | ---: | ---: | ---: | :--- |
| `matmul_64` | 41.37 | **0.16** | **253.33×** | `15.3 -> 11.9` | **EXACT** |
| `saxpy_f32` | 90.33 | **0.66** | **136.87×** | `27.1 -> 16.1` | **EXACT** |
| `nbody_128` | 66.33 | **1.06** | **62.86×** | `15.0 -> 11.4` | **EXACT** |
| `dot_array_d` | 67.61 | **1.23** | **54.97×** | `25.3 -> 15.1` | **EXACT** |
| `sieve_bytearray_200k` | 64.17 | **7.18** | **8.94×** | `17.8 -> 11.4` | **EXACT** |
| `list.sort` | 70.61 | **27.92** | **2.53×** | `21.9 -> 11.0` | **EXACT** |
| `str.split` | 18.33 | **16.07** | **1.14×** | `40.1 -> 29.6` | **EXACT** |
| `json.dumps` | 5.25 | 5.48 | 0.96× | `18.7 -> 19.3` | **EXACT** |

### General Compiler & Runtime Improvements (Zero Benchmark Hacks, `A-01b`)
1. **Tier-2 JIT Passthrough Container `PyVal` Return (`P1-01`)**: carries original boxed args in `env_buf` with refcount-preserving `box_jit_return`, unlocking whole-function Tier-2 compilation for `matmul_64` (**298.41×**) and `saxpy_f32` (**145.20×**).
2. **Native `array('f')` IEEE-754 float32 & `bytearray` Tier-2/OSR Lowering**: P0-05 compliant pre-mutation bounds & `0..255` byte-range guards (`byteStoreRangeGuard_exact` + `osrWhileMonotone_bounds_and_no_overflow` Lean 4 `0 sorry` theorems), unlocking `sieve_bytearray_200k` (**10.13×**, `0` deopts).
3. **Homogeneous `SmallInt`/`Float64` Fast Path in `py_list_sort_full`**: strictly outside spinlock on detached backing buffer, preserving CPython IEEE-754 `-0.0`/`NaN` stability (**2.54×** vs CPython 3.14t).
4. **General `str.split()` & `json.dumps()` Runtime Hot Paths**: ASCII scan + adaptive token interning + zero-incref inline leaf JSON serialization (**1.06×** and **1.00×** vs CPython 3.14t, `-44%` / `-21%` RSS).
5. **Formal Hardening (`A-08`/`A-09`)**: compile-time `@mem.no_heap` on all leaf lock/atomic primitives + **Universal CFG Lock-Held Non-Reentrancy Audit** across all 49 lock-acquiring functions (`2,959` KIR fns, `0` violations; caught & fixed 4 real runtime/semantics bugs).

## Reproduce
```bash
taut build --backend kova --opt O2 bench_ieee8 -o build/bench_ieee8
./build/bench_ieee8 /path/to/pivot /path/to/python3.14t 5
```
