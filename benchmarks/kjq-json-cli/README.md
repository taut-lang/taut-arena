# `kjq-json-cli` — 100% Pure-Taut Contract-Verified Streaming JSON Query CLI

Clean, reproducible **100% Pure-Taut** (`0 unsafe{}`, `0 .py`, `<= 1,450 LOC`/file) streaming JSON filter/query CLI and head-to-head parity harness targeting [`kovalang-org/kjq`](https://github.com/kovalang-org/kjq), `jq`, and `jaq` under strict **`D-84` Zero-Benchmark-Hack** discipline.

## Architecture & Formal Verification

| File | LOC | Role |
|---|---:|---|
| [`query.taut`](query.taut) | 1,249 | Single-pass strict RFC 8259 streaming validator & cursor, typed `QueryPlan` parser, nested field/array projection (`.user.profile.region`, `.tags[0]`), `select(...)` filtering (`==`, `!=`, `>=`, `>`, `<=`, `<`), overflow-checked `count`/`sum(...)` aggregation, and deterministic synthetic NDJSON corpus generator (`CorpusGen`) |
| [`main.taut`](main.taut) | 350 | CLI driver (`-r`/`--raw-output`, `--validate-only`, `--gen`, `--bench`, `--dry-run`, `--help`) |
| [`query_test.taut`](query_test.taut) | 228 | Unit tests, `std.encoding.json` differential parity, 14 strict RFC 8259 malformed-JSON negative controls, checked overflow guards, and CLI flag negative controls (`live=0`) |

- **Static Verification (`taut v0.8.0` + `kova v1.4.0`)**: **`3,306` compile-time proofs verified** (`2,936` L0-fast + `370` L1-Z3; `241 .nsw` / `30 .ovf` ops, `0 unsafe{}`), **`5/5` unit tests PASS with `live=0`**, **`0` `lint_style` violations**.
- **Strict RFC 8259 Validation**: Rejects leading zeros (`01`), trailing dots (`1.`), incomplete exponents (`1e`), trailing commas, unescaped control bytes `< 0x20`, invalid escapes, unpaired UTF-16 surrogates (`\uD800`, `\uDC00`), non-standard literals (`NaN`), truncated containers, and nesting exceeding `MAX_JSON_DEPTH = 64`.

---

## Live Apple M4 Max Measurements (2026-12-30)

- **Host**: Apple M4 Max (`arm64-apple-darwin`, macOS)
- **Toolchain**: `taut v0.8.0` + `kova v1.4.0` (`--backend kova --opt O3`) vs installed Homebrew **`jq 1.8.2`**
- **Corpus**: Deterministic 10,000-record NDJSON generated via `--gen --count 10000` (`1,927,676 bytes` / `1.93 MB`, SHA-256 `70c7d0b2a1e9e03efc987f37fdc321489c7bc73b5083b7beae896150799de7bd`)
- **Output Parity**: **4/4 byte-for-byte identical** against `jq 1.8.2` (`W1` 5,000 lines exact, `W2` 693 lines exact, `W3` count=`1046` exact, `W4` sum=`505670` exact)
- **Footprint**:
  - `kjq-json-cli` (Kova `-O3`, `strip`ped, self-contained Mach-O, `0` third-party dylibs): **`138,408 B` (`135.2 KiB`)** (`149,352 B` unstripped)
  - `jq 1.8.2` (Homebrew dynamic): `54,272 B` (`53.0 KiB`) executable + `364,672 B` (`libjq.1.dylib`) + `624,800 B` (`libonig.5.dylib`) = `1,043,744 B` (`1,019.3 KiB` total non-system footprint)

### 1. End-to-End CLI Wall-Time, Throughput & Peak RSS (Interleaved 7-Run Median via `/usr/bin/time -l`)

| Workload (10,000 NDJSON records, 1.93 MB) | Taut Kova `-O3` Wall | Taut Throughput | Taut Peak RSS | `jq 1.8.2` Wall | `jq` Throughput | `jq` Peak RSS | Speedup vs `jq` | RSS vs `jq` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **W1**: `select(.active == true) \| .user.profile.region` (`-r`) | **35.10 ms** | **54.9 MB/s** | 5.94 MiB | 58.42 ms | 33.0 MB/s | **3.19 MiB** | **1.66× faster** | 1.86× higher |
| **W2**: `select(.metrics.score >= 80) \| select(.user.tier == "pro") \| .id` | **38.15 ms** | **50.5 MB/s** | 5.73 MiB | 56.59 ms | 34.1 MB/s | **3.17 MiB** | **1.48× faster** | 1.81× higher |
| **W3**: `select(.active == true) \| select(.metrics.score >= 80) \| count` | **35.95 ms** | **53.6 MB/s** | **5.73 MiB** | 67.44 ms (`-s`) | 28.6 MB/s | 32.28 MiB | **1.88× faster** | **5.63× lower** |
| **W4**: `select(.active == true) \| select(.metrics.score >= 80) \| sum(.metrics.amount)` | **34.24 ms** | **56.3 MB/s** | **5.77 MiB** | 61.26 ms (`-s`) | 31.5 MB/s | 32.30 MiB | **1.79× faster** | **5.60× lower** |
| **W5**: `--validate-only` (strict RFC 8259) vs `jq empty` | **24.75 ms** | **77.9 MB/s** | 5.73 MiB | 45.04 ms | 42.8 MB/s | **3.09 MiB** | **1.82× faster** | 1.85× higher |

### 2. In-Process Streaming Kernel Throughput (`--bench --iters 11`, Warm Buffer, 1.93 MB)

| Workload | Median Time | Best Time | Median Throughput | Peak Throughput | Verified Result |
|---|---:|---:|---:|---:|---|
| **W1** (`filter + nested projection`) | **15.35 ms** | 14.28 ms | **125.6 MB/s** | 135.0 MB/s | `5,000` matched |
| **W3** (`filtered count`) | **13.72 ms** | 13.31 ms | **140.5 MB/s** | 144.9 MB/s | `1046` |
| **W4** (`filtered sum`) | **14.16 ms** | 13.55 ms | **136.1 MB/s** | 142.2 MB/s | `505670` |
| **W5** (`--validate-only`) | **9.75 ms** | 9.61 ms | **197.8 MB/s** | 200.6 MB/s | `10,000` valid |

### Honest Gaps & Queued Peers

- **Non-slurp Peak RSS (`5.73–5.94 MiB` vs `jq` `3.09–3.19 MiB`)**: `main.taut` currently reads the input file via `fs.read` into a contiguous `Text` buffer before scanning, whereas `jq` reads line-by-line on non-slurp streaming filters. On slurped aggregations (`count`/`sum`), our zero-DOM streaming scanner already beats `jq -s` by **`5.6×` lower Peak RSS** (`5.77` vs `32.30 MiB`). Adding chunked line-buffered file streaming in `main.taut` will bring non-slurp RSS below `3 MiB`.
- **Queued Peers (`kjq`, `jaq`)**: Neither `kjq` nor `jaq` was preinstalled on the benchmark host; both remain explicitly marked **Queued** until measured live on the same Apple M4 Max host on this exact SHA-256-pinned corpus.

---

## Reproduction

```bash
# 1. Verify formatting, style lint, L0/Z3 proofs & unit tests (live=0)
taut fmt --check benchmarks/kjq-json-cli
lint_style --strict --deny-warnings --max-file-loc 1450 benchmarks/kjq-json-cli
taut check benchmarks/kjq-json-cli
taut test --backend kova benchmarks/kjq-json-cli/query_test.taut

# 2. Build optimized native CLI & verify output parity against jq
taut build --backend kova --opt O3 benchmarks/kjq-json-cli -o /tmp/kjq-json-cli
/tmp/kjq-json-cli --gen /tmp/kjq_10k.ndjson --count 10000
diff -u \
  <(/tmp/kjq-json-cli -r 'select(.active == true) | .user.profile.region' /tmp/kjq_10k.ndjson) \
  <(jq -r 'select(.active == true) | .user.profile.region' /tmp/kjq_10k.ndjson)

# 3. Run in-process streaming benchmark
/tmp/kjq-json-cli --bench --iters 11 'select(.active == true) | select(.metrics.score >= 80) | sum(.metrics.amount)' /tmp/kjq_10k.ndjson
```
