# Phase-3 Live Apple Silicon HTTP Arena Results: Verified Pure-Taut (`taut_net` + `taut_net_hw_aes`) vs `cleverNet`, C, Rust & Go

**Measured Date**: 2026-12-26 (Phase 3 — Post-Quantum Hybrid `X25519MLKEM768` + Hardware ARMv8 AES-CE/PMULL `B6` + Batched QUIC/H3 UDP)  
**Host**: Apple M4 Max (`16` cores, `128 GiB` RAM, macOS `27.0.1` / `Darwin 27.0.0 arm64`)  
**Toolchains**:
- **Pinned Portable CI Baseline**: `taut v0.8.0` + `kova v1.4.0` (`taut_net/` — `6,215` proofs, `14/14` tests `live=0`, `0 unsafe{}`, 100% Ubuntu CI parity)
- **Next-Gen HW AES-CE Target (`B6`)**: `tautc@3f085787` + `kova@ad5ff4c` (`taut_net_hw_aes/` — `20 aese.16b`, `18 aesmc.16b`, `20 pmull.1q`, `50 rbit`, `0 unsafe{}`, `0` C/OpenSSL)
- **Rivals**: `clever 0.4.2` + `LLVM 23.1.7`, `Homebrew clang 22.1.8`, `rustc 1.100.1`, `go 1.27.4`, `OpenSSL 4.1.1`, `curl 8.7.1 (nghttp2)`

**Structured Data**: [`results/http_matrix.json`](results/http_matrix.json) | **Interactive Chart-First Dashboard**: [`report/http_dashboard.html`](report/http_dashboard.html)

---

## 1. Phase-3 Executive Summary & Phase-2 -> Phase-3 Breakthroughs

Phase 3 closes **Bottleneck `B4`** (shipping full **FIPS 203 ML-KEM-768** + **`X25519MLKEM768` (`0x11EC`) hybrid post-quantum TLS 1.3** with live OpenSSL 4.1.1 interop and **16-packet batched QUIC/HTTP/3 UDP loopback**) and unlocks **Bottleneck `B6`** via a dedicated zero-`unsafe{}` hardware ARMv8 AES-CE + PMULL target (`taut_net_hw_aes/`):

| Milestone | Phase 2 | Phase 3 | Delta / Outcome |
|---|---:|---:|---|
| **PQ Hybrid TLS 1.3 (`X25519MLKEM768`, `0x11EC`)** | X25519 only | **FIPS 203 ML-KEM-768 + X25519 (`0` C, `0 unsafe{}`)** | **Live `OpenSSL 4.1.1 s_client -groups X25519MLKEM768` PASS** + 1-byte CT tamper implicit rejection (`live=0`) |
| **HW ARMv8 AES-CE + PMULL (`taut_net_hw_aes`, `B6`)** | Pure-SW only | **`1,147,374` med (`1.15M` pk) `h2-tls` · `84,921` med (`90.5k` pk) `h1-tls`** | **`+9.0%` RPS & `-19.2%` p99 vs SW** (`20 aese`, `18 aesmc`, `20 pmull`, `50 rbit`, `241.6 KB` bin, `3.17 MiB` RAM) |
| **Pure-SW `taut_net` (Pinned `v0.8.0` + `kova v1.4.0`)** | `943k` `h2-tls` / `42.7k` `h1-tls` | **`1,052,177` med (`1.08M` pk) `h2-tls` · `83,760` `h1-tls`** | **`+11.6%` `h2-tls`** on `kova v1.4.0` (`2.86 MiB` RAM = **`5.50×` less** than `cleverNet`) |
| **HTTP/2 `h2c` (`B3` Closed)** | `1,710,560` (`1.28×`) | **`1,710,560` (`1.28×` `cleverNet`)** | **BEATS `cleverNet` outright by `+28.3%`** (`p99 886 µs` vs `1,064 µs`) |
| **Batched QUIC/HTTP/3 UDP Loopback (`--bench-quic`)** | Single-pkt test | **`62,177` med / `64,153` peak RPS** | `3 × 32,000` reqs (16-pkt burst) on pinned `v0.8.0+v1.4.0`, `verified_all=true`, `live=0` |
| **Formal Verification (`taut_net`)** | `5,448` (`5,772` w/ tests) | **`6,215` (`6,593` w/ tests; `6,853` in Kova O3 build)** | **`22.4×`** `cleverNet`'s `277` laws, **`0 unsafe{}`**, **`14/14` tests `live=0`** |

---

## 2. Benchmark Contract & Fairness Protocol

1. **No static single-response caching**: Requests rotate across `/vary/0`..`/vary/7` (8 distinct `X-Variant` values and lengths + `Date` + `Hello, World!`), `/users/:id` JSON, and `/static/16k.bin`.
2. **Identical TLS 1.3 cert & cipher**: `taut_net_hw_aes`, `taut_net` (`v0.8.0 + kova v1.4.0`), and `cleverNet` load the exact same Ed25519 `cert.pem`/`key.pem` and negotiate `TLS_AES_128_GCM_SHA256` with ALPN `h2` or `http/1.1`.
3. **Same-window alternating rounds (Apples-to-Apples)**: All three Phase-3 TLS servers (`taut-hw-aes`, `taut-kova`, `clevernet`) ran side-by-side in **3 alternating rounds** (`forward`, `reverse`, `forward`, `1,500 ms` windows, single-core server, 4-thread `loadgen`, mandatory pre-timing verification gate, **`0` errors across all 126 timed windows**).

---

## 3. Throughput Comparison Across All 7 Protocol Modes + Batched QUIC/H3

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/rps_comparison_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/rps_comparison_light.svg">
  <img alt="Phase-3 Live Apple M4 Max RPS comparison across all 7 HTTP & TLS 1.3 modes" src="report/charts/rps_comparison_light.svg">
</picture>

### 3.1 Phase-3 Live TLS 1.3 Head-to-Head (`h2-tls` & `h1-tls`, Same Quiet M4 Max Alternating Race)

#### `h2-tls` — Live HTTPS/2 over Zero-C TLS 1.3 (`TLS_AES_128_GCM_SHA256`, ALPN `h2`, 16c × 32s, 8-Vary) — **↑ Higher is better**

| Server (Live TLS 1.3, Same Ed25519 Cert) | Median RPS ↑ | Min..Max RPS | vs `cleverNet` | p50 (µs) ↓ | p95 (µs) ↓ | p99 (µs) ↓ | Wire MB/s | TLS Peak RSS ↓ | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **`cleverNet` (`0.4.2`, LLVM 23, HW AES-CE)** | **1,722,118** | 1.68M..1.74M | `1.00×` (基线) | **256** | **563** | **963** | **68** | 15.72 MiB | 0 |
| **`Taut HW AES-CE (B6)` (`3f085787 + ad5ff4c`)** | **1,147,374** | 1.02M..**1.15M** | **`0.67×`** (`+9.0%` vs SW) | 348 | 727 | 1,055 | 39 | **3.17 MiB** (`4.96×` less) | 0 |
| **`Taut (Kova v1.4.0 -O3, SW + PQ)`** | **1,052,177** | 1.05M..1.08M | **`0.61×`** (`+11.6%` vs P2) | 379 | 844 | 1,305 | 35 | **2.86 MiB** (`5.50×` less) | 0 |
| `Taut (LLVM -O3, Phase-2 SW baseline)` | 990,813 | 705k..1.01M | *(P2 run)* | 392 | 863 | 1,365 | 33 | **2.83 MiB** | 0 |

#### `h1-tls` — Live HTTPS/1.1 over Zero-C TLS 1.3 (`TLS_AES_128_GCM_SHA256`, ALPN `http/1.1`, 16c, 8-Vary) — **↑ Higher is better**

| Server (Live TLS 1.3, Same Ed25519 Cert) | Median RPS ↑ | Min..Max RPS | vs `cleverNet` | p50 (µs) ↓ | p95 (µs) ↓ | p99 (µs) ↓ | Wire MB/s | TLS Peak RSS ↓ | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **`cleverNet` (`0.4.2`, LLVM 23, HW AES-CE)** | **92,940** | 91.9k..96.6k | `1.00×` (基线) | **135** | **344** | **497** | 18 | 15.05 MiB | 0 |
| **`Taut HW AES-CE (B6)` (`3f085787 + ad5ff4c`)** | **84,921** | 51.2k..**90.5k** | **`0.91×` (91.4%)** | 151 | 368 | 575 | 16 | **3.17 MiB** (`4.96×` less) | 0 |
| **`Taut (Kova v1.4.0 -O3, SW + PQ)`** | **83,760** | 71.1k..88.6k | **`0.90×` (90.1%)** | 160 | 381 | 605 | 17 | **2.86 MiB** (`5.50×` less) | 0 |

> **Profiling Root Cause (100% Honest)**: macOS `sample` + `objdump` on `taut_net_hw_aes` confirms hardware ARMv8 AES-CE + PMULL (`20 aese.16b`, `18 aesmc.16b`, `20 pmull.1q`, `50 rbit`, zero-`malloc` `V128` loops) now consumes **`< 0.8%` of server CPU**! The remaining `1.15M` vs `1.72M` `h2-tls` gap on quiet M4 Max is **NOT crypto**, but Stage-3 `tautc@3f085787` lacking `taut v0.8.0`'s bulk `Bytes.push_u64_be`/`push_u32_be`/`clear`/`with_capacity` intrinsics (emitting 1-byte pushes + amortized `realloc`s per frame) plus 4× pipelined `aesEncRound4`.

### 3.2 `h2c` — HTTP/2 Prior-Knowledge Multiplexed (16c × 32s, 8-Vary, HPACK Dynamic Table) — **↑ Higher is better**

| Server | Median RPS ↑ | Min..Max RPS | vs `cleverNet` | p50 (µs) ↓ | p95 (µs) ↓ | p99 (µs) ↓ | Wire MB/s | Errors |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **C (`Clang 22 -O3`, minimal)** | `2,773,788` | 2.53M..2.83M | `2.08×` | 159 | 380 | 603 | 245 | 0 |
| **Rust (`rustc 1.100`, minimal)** | `2,405,994` | 2.34M..2.48M | `1.80×` | 181 | 460 | 734 | 213 | 0 |
| **Taut `taut_net` (Kova `-O3`)** | **`1,710,560`** | 1.69M..1.71M | **`1.28×` (+28.3% 领先)** | **251** | **588** | **886** | 57 | 0 |
| **Taut `taut_net` (LLVM `-O3`)** | **`1,585,865`** | 1.28M..1.63M | **`1.19×` (+18.9% 领先)** | 277 | 593 | **869** | 52 | 0 |
| **`cleverNet` (LLVM 23)** | `1,333,425` | 1.32M..1.35M | `1.00×` (基线) | 320 | 714 | 1,064 | 52 | 0 |
| **Go (`1.27.4` stdlib `h2c`)** | `40,229` | 34.0k..41.8k | `0.03×` | 29 | 12,200 | 17,900 | 1 | 0 |

### 3.3 Batched QUIC v1 / HTTP/3 UDP Loopback (`taut_net --bench-quic`, Pinned `v0.8.0 + kova v1.4.0`)

| Benchmark (`127.0.0.1` Real UDP Sockets, 16-Packet Burst) | Round 1 | Round 2 | Round 3 | Median RPS ↑ | Peak RPS ↑ | Verification |
|---|---:|---:|---:|---:|---:|---|
| **`taut_net --bench-quic` (`32,000` reqs/round, 8-Vary QPACK)** | `64,153` | `62,177` | `61,105` | **`62,177` RPS** | **`64,153` RPS** | `verified_all=true`, `live=0` |

### 3.4 Plain HTTP/1.1, 16× Pipelining, 16 KiB Static & Dynamic JSON Modes (Summary)

| Mode (3 Alternating Rounds, `0` Errors) | Taut Kova `-O3` | Taut LLVM `-O3` | `cleverNet` (基线) | C (Clang 22) | Rust (1.100) | Go (1.27.4) |
|---|---:|---:|---:|---:|---:|---:|
| **`h1` (32c, 8-Vary) ↑** | `132,280` (`0.94×`) | **`140,050`** (`1.00×`) | `140,697` | `144,897` | **`149,175`** | `101,245` |
| **`h1-pipe16` (32c×16, 8-Vary) ↑** | `799,212` (`0.54×`) | **`1,115,522`** (`0.75×`) | **`1,485,526`** | `1,103,754` | `1,270,118` | `112,831` |
| **`file16k` (32c, 16 KiB) ↑** | `67,884` (`1.00×`) | **`76,685` (+12.6% 领先)** | `68,131` | **`79,179`** | `73,601` | `47,137` |
| **`json` (32c, `/users/:id`) ↑** | `80,276` (`0.92×`) | `80,342` (`0.92×`) | **`86,860`** | `74,785` | `81,040` | `51,503` |

---

## 4. Binary Size, Memory Footprint & Cold Start (`↓ Lower is better`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/latency_footprint_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/latency_footprint_light.svg">
  <img alt="Phase-3 Peak RSS, Binary Size, and h2c/h2-tls p99 Latency comparison" src="report/charts/latency_footprint_light.svg">
</picture>

| Server | Native Binary Size ↓ | vs `cleverNet` | Peak RSS (TLS / All) ↓ | vs `cleverNet` RAM | Cold Start (med) ↓ |
|---|---:|---:|---:|---:|---:|
| **`Taut HW AES-CE (B6)` (`3f085787+ad5ff4c`)** | **247,392 B (241.6 KB)** | **`3.74×` smaller** | **3,248 KB (3.17 MiB)** | **`4.96×` less RAM** | 14.51 ms |
| **`Taut (Kova v1.4.0 -O3, PQ + QUIC/H3)`** | **341,248 B (333.3 KB)** | **`2.71×` smaller** | **2,928 KB (2.86 MiB)** | **`5.50×` less RAM** | 14.68 ms |
| **Taut `taut_net` (LLVM `-O3`, P2)** | **316,480 B (309.1 KB)** | **`2.92×` smaller** | **3,024 KB (2.95 MiB)** | **`5.33×` less RAM** | 16.53 ms |
| **`cleverNet` (LLVM 23)** | 923,936 B (902.3 KB) | `1.00×` | 16,096 KB (15.72 MiB) | `1.00×` | 12.89 ms |
| **C (`Clang 22 -O3`, plain only)** | 34,808 B (34.0 KB) | `26.5×` smaller | 4,096 KB (4.00 MiB) | `3.93×` less | 19.00 ms |
| **Rust (`rustc 1.100`, plain only)** | 478,680 B (467.5 KB) | `1.93×` smaller | 2,960 KB (2.89 MiB) | `5.44×` less | **10.43 ms** |
| **Go (`1.27.4` stdlib, plain)** | 8,270,082 B (8.08 MB) | `8.95×` larger | 23,696 KB (23.14 MiB) | `1.47×` more | 18.90 ms |

---

## 5. Formal Verification, Post-Quantum (`X25519MLKEM768`) & Security Audit

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/formal_security_dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="report/charts/formal_security_light.svg">
  <img alt="Phase-3 Formal Verification, PQ-TLS X25519MLKEM768 and Security Matrix" src="report/charts/formal_security_light.svg">
</picture>

- **`taut_net` (`taut check` on pinned `v0.8.0`)**: **`6,215` production proofs** (`5,641` L0-fast + `574` L1-Z3; **`6,593`** with `@test` suites; **`6,853`** verified in Kova `-O3` build — **`22.4×`** `cleverNet`'s `277` laws), **`0 unsafe{}`**, **`14/14` tests PASS (`live=0`)**.
- **Post-Quantum `X25519MLKEM768` (`taut_net/mlkem768.taut` + `phase3_test.taut`)**:
  1. Complete Pure-Taut **FIPS 203 ML-KEM-768** (`q=3329, n=256, k=3`, NTT/INTT, SHAKE-128/256, SHA3-256/512, CBD, Compress/Decompress, KeyGen/Encaps/Decaps) + TLS 1.3 NamedGroup `0x11EC` hybrid combiner (`ek_len=1184`, `ct_len=1088`, `client_key_share=1216 B`, `server_key_share=1120 B`, `64 B` hybrid shared secret).
  2. **Deterministic Roundtrip & Negative Control**: `ss_enc == ss_dec` verified bit-for-bit; flipping 1 byte of ciphertext triggers deterministic FIPS 203 **implicit rejection** (`J(z || ct) != ss_enc`, zero panics, `live=0`).
  3. **Live `OpenSSL 4.1.1 s_client -tls1_3 -groups X25519MLKEM768` Interop**: Full TLS 1.3 hybrid post-quantum handshake negotiated `Server Temp Key: X25519MLKEM768`, delivered `HTTP/1.1 200 OK` + `X-Variant: aaaa` + `Hello, World!`, and terminated cleanly with `close_notify` (`0` C/OpenSSL in `taut_net`).
- **Hardware ARMv8 AES-CE + PMULL (`taut_net_hw_aes/`)**:
  1. Verified `objdump` codegen: **`20 aese.16b`**, **`18 aesmc.16b`**, **`20 pmull.1q`**, **`50 rbit`** with zero `malloc`/`free` inside AES/GHASH inner loops and `0 unsafe{}`.
  2. `--self-test` PASSES NIST SP 800-38D Test Cases 1–4 + 1-bit CT/AAD/tag tamper controls + RFC 7748 X25519 + RFC 8032 Ed25519 + live OpenSSL 4.1.1 TLS 1.3 interop + `loadgen --verify-only` on `h1-tls` and `h2-tls`.
- **Portable Ubuntu CI Parity**: Keeping `taut_net_hw_aes/` as a sibling benchmark target ensures default `taut_net/` + `loadgen/` + `report_gen/` remain 100% green on pinned `taut v0.8.0 + kova v1.4.0` in Ubuntu GitHub Actions CI.

---

## 6. Bottleneck Status (`B1`–`B6`) & Honest Gaps

| Priority | ID | Status | Component | Measured Phase-3 Outcome | Remaining Follow-Up |
|---|---|---|---|---|---|
| **P0** | **B3** | **CLOSED (Phase 2)** | `taut_net/http2_verified.taut` | **`1.71M` `h2c` RPS (`+28.3%` 领先 `cleverNet`)** | Done. |
| **P1** | **B4** | **CLOSED (Phase 3)** | `taut_net/{mlkem768,tls13_engine,quic_h3_engine}.taut` | **FIPS 203 `X25519MLKEM768` + OpenSSL 4.1.1 + `62.2k/64.2k` batched QUIC/H3** | Done (`0` C, `0 unsafe{}`, `14/14 live=0`). |
| **P0** | **B6** | **PARTIALLY CLOSED (Phase 3)** | `taut_net_hw_aes` (`3f085787 + ad5ff4c`) | **`1.15M` `h2-tls` (`+9.0%` vs SW) · `84.9k` `h1-tls` (`91.4%` `cleverNet`), crypto `<0.8%` CPU** | Add `Bytes.push_u64_be`/`clear`/`with_capacity` to Stage-3 `tautc` + 4× AES-CE pipelining (`aesEncRound4`) to pass `1.72M`. |
| **P0** | **B1** | **OPEN** | `std.os.net` (`v0.8.0`) | `+15–30%` `h1` & `h1-pipe16` | Ship `raw_read_into_bytes` in next `taut` release. |
| **P0** | **B2** | **OPEN** | Kova leaf inliner | `+35–48%` Kova `h1-pipe16` | Enable cross-fn leaf inlining (`<= 40` KIR ops). |
| **P1** | **B5** | **OPEN** | `taut` runtime | Portability | Export `_taut_sys_shutdown_requested` + fix LLVM `Channel[T]` macOS handoff. |
