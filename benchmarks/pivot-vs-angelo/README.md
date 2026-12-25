# Strict IEEE-754 8-Workload Python Benchmark (`Pivot` vs CPython 3.14t)

Reproducible zero-hack benchmark (`A-01`/`A-01b`) comparing Pure-Taut **Pivot 0.3.0** (`Py_GIL_DISABLED=1`, Kova Tier-2 JIT, `--opt O3`, `3.09 MiB` binary) against stock **CPython 3.14.7t** (free-threaded) and **CPython 3.14.8** (GIL) on identical unmodified Python 3.14 source with bit-exact IEEE-754 hex / SHA-256 verification.

## Environment & Provenance (`A-02`)
- **Date**: 2026-12-26 (Wave 2G, `pivot@42f3427`)
- **Host**: Apple M4 Max (16 cores, 128 GiB RAM, macOS arm64; note: captured under concurrent load avg ~6–11; re-run on idle CPU after Wave 3 JIT/sort fixes)
- **Pivot**: `Pivot 0.3.0` (`--backend kova --opt O3`, `3,244,984 B` / `3.09 MiB`, libkova ABI 710)
- **Baselines**: CPython `3.14.7` free-threaded (`python3.14t`), CPython `3.14.8` GIL (`python3.14`)
- **Methodology**: 1 warmup + 5-run median wall-clock (ms), peak RSS via `/usr/bin/time -l`, strict bit-exact IEEE-754 hex & SHA-256 parity across `Pivot JIT`, `Pivot --no-jit`, and CPython.

## Baseline Results (`pivot@42f3427` — Pre-Wave-3 Tier-2 JIT Fixes)

| Workload | CPython 3.14t (ms) | Pivot JIT (ms) | Pivot `--no-jit` (ms) | Speedup (`CPy3.14t / Pivot`) | CPython 3.14.8 GIL (ms) | CPy 3.14t RSS (MiB) | Pivot RSS (MiB) | Strict-IEEE Parity | Pivot JIT Stats |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- | :--- |
| `matmul_64` (5×) | 47.08 | 426.35 | 414.02 | **0.11×** | 41.48 | 18.7 | **10.7** | **EXACT** | `fns=0 fail=1 calls=24576 deopt=0` |
| `saxpy_f32` (200k×10) | 95.41 | 632.25 | 612.89 | **0.15×** | 89.23 | 35.5 | **11.4** | **EXACT** | `fns=0 fail=1 calls=0 deopt=0` |
| `nbody_128` (40 steps) | 74.63 | **1.03** | 602.87 | **72.28×** | 66.02 | 17.8 | **11.4** | **EXACT** | `fns=1 fail=1 calls=2 deopt=0` |
| `dot_array_d` (200k×10) | 69.01 | **1.21** | 506.06 | **57.17×** | 66.41 | 34.2 | **15.0** | **EXACT** | `fns=1 fail=0 calls=11 deopt=0` |
| `sieve_bytearray_200k` (10×) | 72.11 | 990.45 | 942.96 | **0.07×** | 62.13 | 19.3 | **7.2** | **EXACT** | `fns=0 fail=1 calls=0 deopt=0` |
| `list.sort` (100k×5) | 67.82 | 596.67 | 611.74 | **0.11×** | 68.04 | 25.7 | **12.3** | **EXACT** | `fns=0 fail=1 calls=0 deopt=0` |
| `str.split` (200k tok×5) | 16.71 | 33.76 | 34.60 | **0.49×** | 17.76 | 53.1 | **45.1** | **EXACT** | `fns=0 fail=0 calls=0 deopt=0` |
| `json.dumps` (2k rec×5) | 5.24 | 11.53 | 11.68 | **0.45×** | 5.09 | 24.9 | **18.8** | **EXACT** | `fns=3 fail=4 calls=9 deopt=0` |

### Key Takeaways & General Compiler/Runtime Root Causes (`PIVOT_JIT_TRACE=1`)
- **8/8 bit-exact strict IEEE-754 parity** and **8/8 lower peak RSS** vs CPython 3.14t (up to **3.11×** lower memory).
- Wherever Tier-2 Kova JIT compiles the kernel, Pivot crushes CPython 3.14t by **57×–72×** (`nbody_128` **72.28×**, `dot_array_d` **57.17×**).
- The 6 trailing workloads expose 4 clean, general compiler/runtime gaps (queued for Wave 3, zero benchmark hacks):
  1. **Tier-2 JIT passthrough `PyVal` return (`P1-01`)**: `matmul_64` & `saxpy_f32` return a `list` / `array('f')` object, rejecting whole-function Tier-2 compilation (`fns=0`).
  2. **Native `array('f')` float32 & `bytearray` element lowering in Tier-2/OSR**: `saxpy_f32` (`array('f')`) & `sieve_bytearray_200k` (`bytearray` alloc + `store_subscr`) fall back to the interpreter.
  3. **Type-specialized comparator & natural-run sort in `py_list_sort_full`**: avoids per-element generic `py_richcmp_lt_bool` dispatch on homogeneous `int`/`float` lists.
  4. **Compact ASCII `PyStr` single-alloc & fast JSON string escape**: closes the ~2× gap on `str.split` and `json.dumps`.

## Reproduce
```bash
python3 bench_strict_ieee_8.py /path/to/pivot /path/to/python3.14t 5
```
