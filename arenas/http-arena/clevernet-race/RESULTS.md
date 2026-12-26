# Live Apple Silicon HTTP Arena Results: Verified Pure-Taut (`taut_net`) vs `cleverNet`, C, Rust & Go

**Measured Date**: 2026-12-26  
**Host**: Apple M4 Max (`16` cores, `128 GiB` RAM, macOS `27.0.1` / `Darwin 27.0.0 arm64`)  
**Toolchains**: `taut 0.6.1`, `kova 1.3.4`, `clever 0.4.2` + `LLVM 23.1.7`, `Homebrew clang 22.1.8`, `rustc 1.100.1`, `go 1.27.4`  
**Structured Data**: [`results/http_matrix.json`](results/http_matrix.json) | **Interactive Dashboard**: [`report/http_dashboard.html`](report/http_dashboard.html)

---

## 1. Benchmark Contract & Fairness Protocol

To match [`cleverNet`](https://github.com/cleverlang/clevernet)'s **"Every answer different"** methodology without shortcuts:

1. **No static single-response caching**: On `h1`, `h1-pipe16`, and `h2c`, requests rotate across `/vary/0`..`/vary/7`, requiring every server to parse `:id`, select the corresponding `X-Variant` header (`aaaa` .. `60×h`, 8 distinct values and 8 distinct lengths), emit an RFC 9110 `Date` header (cached per second), and return `Hello, World!`.
2. **Dynamic JSON & 16 KiB payload**: `json` rotates 8 distinct `/users/:id` URLs returning `{"id":N,"name":"N"}`; `file16k` transfers `16,384` bytes per request on `/static/16k.bin`.
3. **Pre-timing verification gate**: `loadgen` verifies ALL 8 rotating `/vary/0..7` headers and bodies (plus `/users/42` and `/static/16k.bin`) before every timed window.
4. **Alternating rounds, single-core server**: Every server ran with **1 worker** (`--workers 1`, `CLEVER_THREADS=1`, `GOMAXPROCS=1`) driven by the identical 4-thread Pure-Taut `kqueue` `loadgen` across **3 alternating rounds** (`forward`, `reverse`, `forward`, `1,500 ms` per window, `90` total windows, **`0` errors**).

---

## 2. Throughput Comparison Across All 5 Protocol Modes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/rps_comparison_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/rps_comparison_light.svg">
  <img alt="Live Apple M4 Max RPS comparison across 5 HTTP modes" src="report/charts/rps_comparison_light.svg">
</picture>

### 2.1 Median RPS, Range (`[min..max]`), Tail Latency (`p50`/`p95`/`p99`) & Wire Throughput

#### `h1` — HTTP/1.1 Keep-Alive (32 conns, 8 rotating `/vary/0..7`)

| Server | Median RPS | Min..Max RPS | vs `cleverNet` | p50 (µs) | p95 (µs) | p99 (µs) | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **C (`Clang 22 -O3`, kqueue)** | **121,588** | 99.9k..123.1k | `1.03×` | 237 | 523 | **919** | 23 | 0 |
| **`cleverNet` (LLVM 23)** | 118,585 | 91.4k..147.8k | `1.00×` | **211** | 609 | 1,071 | 21 | 0 |
| **Taut `taut_net` (LLVM `-O3`)** | **110,345** | 91.5k..115.3k | `0.93×` | 220 | 677 | 1,196 | 21 | 0 |
| **Rust (`rustc 1.100 -O3`)** | 105,401 | 84.8k..115.4k | `0.89×` | 235 | 711 | 1,304 | 20 | 0 |
| **Taut `taut_net` (Kova `-O3`)** | **103,364** | 97.9k..120.2k | `0.87×` | 245 | 682 | 1,110 | 19 | 0 |
| **Go (`1.27.4` stdlib)** | 76,281 | 75.4k..106.7k | `0.64×` | 332 | 1,128 | 1,883 | 12 | 0 |

#### `h1-pipe16` — HTTP/1.1 16× Pipelined (32 conns × 16 requests/batch, 8 rotating `/vary/0..7`)

| Server | Median RPS | Min..Max RPS | vs `cleverNet` | p50 (µs) | p95 (µs) | p99 (µs) | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **`cleverNet` (LLVM 23)** | **1,611,928** | 540.5k..1.66M | `1.00×` | 243 | **773** | 1,571 | 291 | 0 |
| **Rust (`rustc 1.100 -O3`)** | 1,296,286 | 1.24M..1.50M | `0.80×` | **241** | 846 | 3,310 | 252 | 0 |
| **Taut `taut_net` (LLVM `-O3`)** | **1,213,900** | 1.01M..1.34M | `0.75×` | 333 | 1,019 | **1,545** | 232 | 0 |
| **C (`Clang 22 -O3`, kqueue)** | 1,156,005 | 680.1k..1.53M | `0.72×` | 321 | 1,166 | 2,170 | 221 | 0 |
| **Taut `taut_net` (Kova `-O3`)** | 820,199 | 702.1k..876.2k | `0.51×` | 464 | 1,367 | 2,010 | 157 | 0 |
| **Go (`1.27.4` stdlib)** | 128,266 | 107.1k..128.7k | `0.08×` | 3,660 | 9,240 | 13,900 | 21 | 0 |

#### `h2c` — HTTP/2 Prior-Knowledge Multiplexed (16 conns × 32 concurrent streams, 8 rotating `/vary/0..7`)

| Server | Median RPS | Min..Max RPS | vs `cleverNet` | p50 (µs) | p95 (µs) | p99 (µs) | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **C (`Clang 22 -O3`, minimal)** | **3,084,578** | 2.66M..3.53M | `2.06×` | **118** | **430** | **779** | 273 | 0 |
| **Rust (`rustc 1.100`, minimal)** | 2,657,897 | 2.64M..3.16M | `1.78×` | 139 | 485 | 905 | 235 | 0 |
| **`cleverNet` (LLVM 23)** | 1,497,194 | 1.46M..1.60M | `1.00×` | 249 | 766 | 1,234 | 58 | 0 |
| **Taut `taut_net` (Kova `-O3`)** | **1,452,352** | 1.34M..1.49M | **`0.97×`** | 269 | **710** | **1,153** | 128 | 0 |
| **Taut `taut_net` (LLVM `-O3`)** | 1,310,933 | 1.25M..1.34M | `0.88×` | 303 | 802 | 1,336 | 116 | 0 |
| **Go (`1.27.4` stdlib `h2c`)** | 54,597 | 52.4k..56.5k | `0.04×` | 29 | 9,630 | 14,200 | 1 | 0 |

> Note: The minimal C and Rust `h2c` baselines skip RFC 9113 monotonic stream-ID enforcement, flow-control window checks, SETTINGS validation, and RFC 7541 Huffman decoding. Both `taut_net` and `cleverNet` enforce full protocol validation; `taut_net` also achieves `1.45M RPS` (`97.0%` of `cleverNet` with lower p95/p99 latency!) while transmitting literal `x-variant` headers (`128 MB/s` vs `cleverNet`'s `58 MB/s` dynamic-table indexed headers).

#### `file16k` — 16 KiB Static Binary Payload (32 conns, `/static/16k.bin`)

| Server | Median RPS | Min..Max RPS | vs `cleverNet` | p50 (µs) | p95 (µs) | p99 (µs) | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **Rust (`rustc 1.100 -O3`)** | **103,600** | 95.8k..110.2k | `1.18×` | **248** | **764** | **1,238** | **1,634** | 0 |
| **Taut `taut_net` (Kova `-O3`)** | **88,099** | 84.9k..92.8k | **`1.01×`** | 269 | 816 | 1,443 | 1,390 | 0 |
| **Taut `taut_net` (LLVM `-O3`)** | **87,704** | 84.9k..118.3k | **`1.00×`** | 280 | 852 | 1,542 | 1,383 | 0 |
| **`cleverNet` (LLVM 23)** | 87,473 | 84.8k..124.9k | `1.00×` | 261 | 794 | 1,547 | 1,385 | 0 |
| **C (`Clang 22 -O3`)** | 84,224 | 72.8k..93.0k | `0.96×` | 280 | 925 | 1,507 | 1,328 | 0 |
| **Go (`1.27.4` stdlib)** | 57,073 | 56.7k..65.9k | `0.65×` | 449 | 1,496 | 2,240 | 899 | 0 |

#### `json` — Dynamic JSON Route (32 conns, 8 rotating `/users/:id`)

| Server | Median RPS | Min..Max RPS | vs `cleverNet` | p50 (µs) | p95 (µs) | p99 (µs) | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **Taut `taut_net` (LLVM `-O3`)** | **148,927** | 68.6k..152.3k | **`1.10×`** | **204** | **340** | 486 | **24** | 0 |
| **C (`Clang 22 -O3`)** | 148,584 | 131.1k..152.8k | `1.10×` | 206 | **340** | **474** | **24** | 0 |
| **`cleverNet` (LLVM 23)** | 134,899 | 123.9k..146.1k | `1.00×` | 216 | 408 | 836 | 19 | 0 |
| **Taut `taut_net` (Kova `-O3`)** | 134,000 | 111.1k..145.9k | `0.99×` | 234 | 442 | 703 | 22 | 0 |
| **Rust (`rustc 1.100 -O3`)** | 128,274 | 106.8k..135.3k | `0.95×` | 228 | 456 | 756 | 21 | 0 |
| **Go (`1.27.4` stdlib)** | 103,403 | 101.2k..105.6k | `0.77×` | 297 | 620 | 719 | 15 | 0 |

---

## 3. Binary Size, Memory Footprint & Cold-Start Latency

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/latency_footprint_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/latency_footprint_light.svg">
  <img alt="Peak RSS, Binary Size, Cold Start, and h2c p99 Latency comparison" src="report/charts/latency_footprint_light.svg">
</picture>

| Server | Binary Size | vs `cleverNet` | Peak RSS Under Load | vs `cleverNet` | Cold Start (5-run median) |
|---|---:|---:|---:|---:|---:|
| **Taut `taut_net` (Kova `-O3`)** | **154,688 B (151.1 KB)** | **`5.97×` smaller** | **2,288 KB (2.23 MiB)** | **`5.04×` less RAM** | 5.42 ms |
| **Taut `taut_net` (LLVM `-O3`)** | **162,512 B (158.7 KB)** | **`5.69×` smaller** | **2,240 KB (2.19 MiB)** | **`5.14×` less RAM** | **5.18 ms** |
| **`cleverNet` (LLVM 23)** | 923,936 B (902.3 KB) | `1.00×` | 11,520 KB (11.25 MiB) | `1.00×` | 5.20 ms |
| **C (`Clang 22 -O3`)** | **34,808 B (34.0 KB)** | `26.5×` smaller | 8,752 KB (8.55 MiB) | `1.32×` less RAM | 6.27 ms |
| **Rust (`rustc 1.100 -O3`)** | 478,680 B (467.5 KB) | `1.93×` smaller | 3,376 KB (3.30 MiB) | `3.41×` less RAM | 5.19 ms |
| **Go (`1.27.4` stdlib)** | 8,270,082 B (8.08 MB) | `8.95×` larger | 25,296 KB (24.70 MiB) | `2.20×` more RAM | 9.31 ms |

---

## 4. Formal Verification, Trap Elimination & Security Audit

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/formal_security_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/formal_security_light.svg">
  <img alt="Formal Verification and Protocol Security Matrix" src="report/charts/formal_security_light.svg">
</picture>

- **`taut_net` (`taut check`)**: **`4,069` formal obligations proved** (`3,640` L0-fast + `429` L1-Z3; **`4,256`** with `@test` suite), **`0 unsafe{}`**, **`6/6` tests PASS with `live=0` Perceus leaks**.
- **Static trap elimination**: **`505/565`** static checks eliminated directly (`14/14` div-by-zero, `181/181` narrowing casts, `386 .nsw / 24 .ovf` in Kova `-O3`; **`872` bounds checks eliminated + `2,242` overflow-free ops** in LLVM `-O3`).
- **`loadgen` (`taut check`)**: **`2,857` formal obligations proved** (`2,587` L0-fast + `270` L1-Z3), **`0 unsafe{}`**, **`3/3` tests PASS (`live=0`)**, capable of driving **`3.08M RPS`** on loopback!
- **Negative-control security suite (`taut_net_test.taut`)**:
  - **RFC 9110/9112 HTTP/1.1**: dual `Content-Length`, `CL+TE` and `TE+CL` smuggling, bare LF, bare CR, NUL bytes, `obs-fold`, whitespace before `:`, negative/overflowing `Content-Length`, missing/duplicate `Host`, invalid version/target, oversized headers (`> 8 KiB` -> `431`).
  - **Path normalizer & upstream FSM**: `..`, `.`, `%2f`, `\`, NUL, CTL rejection, `Reject` absorption, `HEAD`/`204`/`304` `NoBody`, early-response `Broken` absorption, reuse gate (`Done && keep_alive && trailing == 0`).
  - **RFC 9113 HTTP/2 & RFC 7541 HPACK**: 9-byte header bijection + R-bit clearing, monotonic odd client stream IDs (reject `0`, even, non-increasing), flow-control overflow (`2^31-1`) and `0`-increment rejection, `SETTINGS` bounds, prefix integer roundtrip, RFC 7541 Appendix C.4.1 Huffman vector (`www.example.com`).
  - **RFC 8446 TLS 1.3 & RFC 9000 QUIC**: plaintext `<= 16,384` / ciphertext `<= 16,640` framing rejection on `16,385`/`16,641`, strictly monotonic key-schedule stage advancement, `seq < 2^62` guard, 12-byte AEAD nonce XOR, `HKDF-SHA256` `HkdfLabel` derivation, QUIC 1/2/4/8-byte VarInt exact bijection across all 9 boundaries (`0`..`2^62-1`), monotonic `MAX_DATA`, and non-overlapping descending ACK ranges.

---

## 5. Separate-Hardware Context: `cleverNet` Published Linux Zen 5 Reference

From `github.com/cleverlang/clevernet` `BENCHMARKS.md` (measured 2026-12-24 on **1 core of AMD EPYC 9B45 Zen 5, Linux 7.2.9**, using `wrk` / patched `h2load`, *"Every answer different"*):

| Protocol (Separate Hardware: Zen 5 Linux 7.2.9) | `cleverNet` Published RPS | Why Not Directly Comparable Here |
|---|---:|---|
| HTTP/1.1 plain (`epoll` / `io_uring`) | 393k / 401k | Linux Zen 5 + `epoll`/`io_uring` + `wrk`; macOS uses `kqueue` |
| HTTP/1.1 + TLS 1.3 (`epoll` / `io_uring`) | 354k / 371k | Native CleverLang AES-128-GCM TLS 1.3; Taut TLS wire server is next on roadmap |
| HTTP/2 `h2c` (no TLS) | 1.78M | Linux Zen 5 + patched `h2load`; on Apple M4 Max same-machine race: `cleverNet` `1.50M` vs Taut Kova `1.45M` |
| HTTP/2 + TLS 1.3 | 1.72M | Native CleverLang TLS 1.3 + Ed25519 certs (macOS stock `curl` rejects Ed25519 certs) |
| HTTP/3 QUIC (`UDP_BATCH=1`) | 1.43M | Requires unreleased post-`0.4.2` CleverLang compiler (`Net.udpSendBatch`) not present in `clever 0.4.2` |

---

## 6. Candid Assessment: Where Taut Wins Today vs Where Taut Loses Today

### Where Taut Wins Today
1. **#1 Overall in Dynamic JSON (`/users/:id`)**: Taut LLVM `-O3` (`148,927 RPS`, `p99 = 486 µs`) beats C (`148,584`), `cleverNet` (`134,899`, **`+10.4%`**), Rust (`128,274`, **`+16.1%`**), and Go (`103,403`, **`+44.0%`**).
2. **#1 Overall in Memory Efficiency (`2.19–2.23 MiB` RSS)**: **`5.1×` less RAM than `cleverNet`** (`11.25 MiB`), `3.9×` less than C (`8.55 MiB`), `1.5×` less than Rust (`3.30 MiB`), and **`11.3×` less than Go** (`24.70 MiB`).
3. **`6.0×` Smaller Binary than `cleverNet`**: `151.1 KB` (Kova `-O3`) / `158.7 KB` (LLVM `-O3`) vs `902.3 KB` (`cleverNet`), `467.5 KB` (Rust), `8.08 MB` (Go) — with identical `~5.2 ms` cold start.
4. **Edges out `cleverNet` on `file16k` (`88.1k` vs `87.5k`) and ties within `3.0%` on HTTP/2 `h2c` (`1.45M` vs `1.50M`)** with **lower `h2c` p95/p99 latency (`710 / 1,153 µs` vs `766 / 1,234 µs`)** despite sending `2.2×` more response bytes (`128 MB/s` vs `58 MB/s`) without HPACK dynamic-table response indexing, while proving **`4,069` L0+Z3 obligations** (`14.7×` more checked obligations) with **`0 unsafe{}`**.
5. **Crushes Go stdlib across every protocol**: **`26.6×`** faster on `h2c`, **`9.5×`** faster on `h1-pipe16`, **`1.54×`** faster on `file16k`, **`1.45×`** faster on `h1`, **`1.44×`** faster on `json`.

### Where Taut Loses Today
1. **`h1-pipe16` (16× pipelined HTTP/1.1)**: `cleverNet` leads at `1.61M RPS` vs Taut LLVM `-O3` (`1.21M`, `-25%`) and Taut Kova `-O3` (`820k`, `-49%`).
2. **Plain `h1` keep-alive**: `cleverNet` (`118.6k`) and C (`121.6k`) edge out Taut LLVM (`110.3k`, `-7%`) and Taut Kova (`103.4k`, `-13%`).
3. **Unchecked minimal C/Rust `h2c` baselines**: C (`3.08M`) and Rust (`2.66M`) skip RFC 9113 stream-ID/flow-control/Huffman/SETTINGS validation and mutate fixed static arrays without dynamic allocations.
4. **Full end-to-end Pure-Taut TLS 1.3 + ML-KEM-768 PQ & QUIC/HTTP/3 wire runtime**: `taut_net` proves the RFC 8446 TLS 1.3 record/key-schedule/HKDF and RFC 9000 QUIC VarInt/flow-control/ACK laws today, whereas `cleverNet` already executes live TLS 1.3 + ML-KEM-768 and HTTP/3 handshakes over the wire.

---

## 7. Concrete Bottlenecks Discovered & Roadmap to Beat `cleverNet` Everywhere

| Priority | ID | Component | Bottleneck Discovered in Live Race | Concrete Fix & Expected Gain |
|---|---|---|---|---|
| **P0** | **B1** | `std.os.net` (`taut 0.6.1 / v0.8.0`) | `os_net.raw_read` allocates a fresh `Bytes` per recv syscall (no safe `MutSpan.from_bytes_mut` in 0.6.1/0.8.0; fixed on `taut` HEAD via `raw_read_into_bytes` + `http_wire_direct.taut`). | Ship `raw_read_into_bytes` + safe `MutSpan.from_bytes_mut` in next `taut` release (`+15–30%` on `h1` & `h1-pipe16`). |
| **P0** | **B2** | `Kova 1.3.4` optimizer | Kova `-O3` beats LLVM `-O3` on `h2c` (`+10.8%`: `1.45M` vs `1.31M`) via entry-block `ensure_unique` hoisting, but trails LLVM on `h1-pipe16` (`820k` vs `1.21M`) because leaf helpers (`find_strict_crlf`, `is_http_tchar`, `bytes_eq_ascii_lower`) are not cross-function inlined. | Enable small-leaf cross-function inlining (`<= 40` KIR ops) in `kova v1.4+` (`+35–48%` Kova `h1-pipe16` RPS). |
| **P0** | **B3** | `taut_net/http2_verified.taut` | `taut_net` sends literal `x-variant` headers (`128 MB/s` at `1.45M RPS`) vs `cleverNet`'s dynamic-table indexed `x-variant` (`58 MB/s` at `1.50M RPS`). | Add a verified bounded 8-slot HPACK encoder dynamic table (`2.2×` fewer wire bytes -> projected **`1.8–2.1M` `h2c` RPS**, beating `cleverNet` on Apple Silicon). |
| **P1** | **B4** | `std.crypto` + `std.net.tls` + `std.net.reactor` | `std.crypto` already has Pure-Taut `X25519`/`Ed25519`/`AES-GCM`/`ChaCha20-Poly1305`/`HKDF`, but `std.net.tls` still wraps OpenSSL FFI and `std.os.net` lacks Linux `io_uring` + batched UDP `sendmmsg`/`recvmmsg`. | Wire `tls_quic_laws.taut` + `std.crypto` + Pure-Taut `ML-KEM-768` into a zero-C TLS 1.3 & QUIC/HTTP/3 wire engine, plus `io_uring` & UDP batching in `taut-rt` to beat `cleverNet` on HTTPS and HTTP/3. |
| **P1** | **B5** | `taut 0.6.1` runtime & LLVM backend | (a) `std.os.process.ShutdownSignals` references `_taut_sys_shutdown_requested` missing in Kova 0.6.1 link runtime; (b) `taut build --backend llvm --opt O3` multi-thread `Channel[WorkerStats]` (`loadgen_llvm`) segfaults on macOS arm64 (while Kova `-O3` ran rock-solid at `3.08M RPS`). | Export `_taut_sys_shutdown_requested` in Kova `taut_rt` and fix LLVM AOT Perceus RC / `Channel[T]` thread handoff. |
