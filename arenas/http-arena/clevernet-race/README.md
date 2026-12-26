# `clevernet-race` — Verified Pure-Taut Network Stack (`taut_net` + `taut_net_hw_aes`) vs `cleverNet`, C, Rust & Go

A **100% Pure-Taut**, **zero-`unsafe{}`**, **zero-C-library**, **zero-Python** network stack arena challenging [`cleverNet`](https://github.com/cleverlang/clevernet) on its exact **"Every answer different" 8-rotating-response contract** across **HTTP/1.1**, **HTTP/2 (`h2c` with verified HPACK dynamic table)**, **live Pure-Taut zero-C TLS 1.3 (`h1-tls` & `h2-tls` — both Pure-SW + Post-Quantum `X25519MLKEM768` AND Hardware ARMv8 AES-CE/PMULL `B6`)**, and **16-packet batched QUIC v1 / HTTP/3 UDP loopback** — alongside zero-dependency single-core baselines in **C (Clang 22 `-O3`)**, **Rust (`rustc 1.100 -O3`)**, and **Go (`1.27.4` stdlib `net/http`)**.

> **Interactive Chart-First Dashboard & Full Report**:
> - Static Phase-3 report with light/dark vector charts & candid analysis: **[`RESULTS.md`](RESULTS.md)**
> - Self-contained zero-CDN chart-first interactive dashboard (strict GitHub Artifact CSP): **[`report/http_dashboard.html`](report/http_dashboard.html)**
> - Machine-readable live benchmark matrix (`schema 3.0.0`): **[`results/http_matrix.json`](results/http_matrix.json)**

---

## 1. Phase-3 Headline Live Results (Apple M4 Max, 1-Core Server, 3 Alternating Rounds)

Every server answered the exact `cleverNet` contract (`/vary/0..7` rotating 8 distinct `X-Variant` headers + `Hello, World!`, `/users/:id` JSON, `/static/16k.bin` 16 KiB payload), passed a mandatory pre-timing verification gate on all 8 rotating answers, and completed **`126 / 126` timed windows with `0` errors**.

| Server (Single Core) | Binary ↓ | Peak RSS ↓ | `h2c` ↑ | `h2-tls` ↑ | `h1-tls` ↑ | `h1` ↑ | `h1-pipe16` ↑ | `file16k` ↑ | `json` ↑ | `unsafe{}` | Formal Proofs ↑ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **`Taut HW AES-CE (B6)` (`3f085787+ad5ff4c`)** | **241.6 KB** | **3.17 MiB** | — | **`1.15M` (+9% vs SW)** | **`84.9k` (91% CN)** | — | — | — | — | **0** | HW self-test (`20 aese`, `20 pmull`) |
| **Taut `taut_net` (`v0.8.0 + kova v1.4.0`, PQ)** | **333.3 KB** | **2.86 MiB** | **`1.71M` (+28% 领先)** | **1.05M (`1.08M` pk)** | 83.8k | 132.3k | 799.2k | 67.9k | 80.3k | **0** | **6,215 (`14/14 live=0`)** |
| **Taut `taut_net` (LLVM `-O3`, P2 SW)** | **309.1 KB** | **2.95 MiB** | **`1.59M` (+19% 领先)** | 991k* | 42.6k* | **140.1k** | **1.12M** | **76.7k (+13%)** | 80.3k | **0** | **6,215 (`1,039` BCE)** |
| **`cleverNet` (`clever 0.4.2`, HW AES)** | 902.3 KB | 15.72 MiB | 1.33M | **1.72M** | **92.9k** | 140.7k | **1.49M** | 68.1k | **86.9k** | 0 (proto) | 277 laws |
| **C (`Clang 22.1.8 -O3`, plain)** | 34.0 KB | 4.00 MiB | 2.77M† | n/a | n/a | 144.9k | 1.10M | **79.2k** | 74.8k | Manual C | 0 |
| **Rust (`rustc 1.100.1 -O3`, plain)** | 467.5 KB | 2.89 MiB | 2.41M† | n/a | n/a | **149.2k** | 1.27M | 73.6k | 81.0k | 5 | 0 |
| **Go (`1.27.4` stdlib, plain)** | 8.08 MB | 23.14 MiB | 40.2k | n/a | n/a | 101.2k | 112.8k | 47.1k | 51.5k | stdlib | 0 |

*\*Phase-2 SW baseline run. †Minimal C and Rust `h2c` baselines omit RFC 9113/7541 protocol checks and TLS 1.3.*

**Phase-3 Highlights**:
- **Post-Quantum Hybrid TLS 1.3 (`X25519MLKEM768`, NamedGroup `0x11EC`)**: 100% Pure-Taut **FIPS 203 ML-KEM-768** (`q=3329, n=256, k=3`, NTT/INTT, SHAKE-128/256, SHA3-256/512, deterministic roundtrip + 1-byte CT tamper implicit rejection), verified live against **`OpenSSL 4.1.1 s_client -tls1_3 -groups X25519MLKEM768`** (`0` C/OpenSSL, `0 unsafe{}`, `6,215` proofs, `14/14` tests `live=0`).
- **Hardware ARMv8 AES-CE + PMULL (`taut_net_hw_aes/`, `B6`)**: Emits real silicon **`20 aese.16b`**, **`18 aesmc.16b`**, **`20 pmull.1q`**, **`50 rbit`** (zero-`malloc` `V128` loops, `<0.8%` crypto CPU), reaching **`1,147,374` med (`1.15M` peak) `h2-tls` RPS** (`+9.0%` & `-19.2%` p99 vs SW) and **`84,921` med (`90.5k` peak) `h1-tls` RPS** (`91.4%` of `cleverNet`) in a **`241.6 KB`** binary (`3.74×` smaller) using **`3.17 MiB` RAM** (`4.96×` less).
- **Batched QUIC v1 / HTTP/3 UDP Loopback (`--bench-quic`)**: **`62,177` median / `64,153` peak RPS** across 3 × 32,000 requests (16-packet bursts on `127.0.0.1` UDP, `verified_all=true`, `live=0`).
- **100% Pure-Taut Report Generator (`report_gen/`)**: Zero Python — regenerates all 6 Light/Dark SVGs and the strict-CSP chart-first `report/http_dashboard.html` directly from `results/http_matrix.json`.

---

## 2. Architecture (`0 unsafe{}`, `0 .py`, `0 C Libraries`, All Files `<= 1,450 LOC`)

```text
arenas/http-arena/clevernet-race/
├── taut_net/                      # Portable CI-pinned network stack (taut v0.8.0 + kova v1.4.0, 6,215 proofs, 14/14 live=0)
│   ├── protocol_laws.taut         # Nominal types, @ffi.repr enums, path normalizer, hop-by-hop, framing & upstream FSM
│   ├── http1_verified.taut        # Strict RFC 9110/9112 zero-alloc HTTP/1.1 span parser (@verify.checkfree) & encoder
│   ├── hpack_codec.taut           # RFC 7541 prefix-int codec, Appendix B Huffman decoder & zero-alloc path extractor
│   ├── http2_verified.taut        # RFC 9113 HTTP/2 + RFC 7541 §4 verified bounded HPACK dynamic table & 35B fast path
│   ├── tls_quic_laws.taut         # RFC 8446 TLS 1.3 record/key-schedule/HKDF & RFC 9000 QUIC VarInt/flow/ACK laws
│   ├── aes128_gcm.taut            # Pure-Taut FIPS 197 AES-128 (Te0..Te3) + Shoup 8-bit GHASH AEAD (NIST SP 800-38D)
│   ├── mlkem768.taut              # Pure-Taut FIPS 203 ML-KEM-768 + X25519MLKEM768 (0x11EC) hybrid PQ key exchange
│   ├── tls13_x509.taut            # Pure-Taut DER X.509 v3 Ed25519 self-signed cert builder & PEM/PKCS#8 loader
│   ├── tls13_engine.taut          # Pure-Taut Zero-C RFC 8446 TLS 1.3 server & client (X25519 + X25519MLKEM768, ALPN)
│   ├── quic_h3_engine.taut        # Verified RFC 9000 QUIC v1 + HTTP/3 QPACK + 16-pkt batched UDP loopback benchmark
│   ├── server.taut                # Single-core kqueue/epoll server (--tls, --bench-quic, ALPN h2/http/1.1, h2c, h1)
│   ├── taut_net_test.taut         # 6 Phase-1 @test suites (live=0)
│   ├── phase2_test.taut           # 4 Phase-2 @test suites (live=0)
│   └── phase3_test.taut           # 4 Phase-3 @test suites: FIPS 203 roundtrip, 1B tamper rejection, PQ-TLS, batched QUIC/H3
├── taut_net_hw_aes/               # Next-gen HW ARMv8 AES-CE + PMULL (B6) benchmark target (tautc@3f085787 + kova@ad5ff4c)
│   ├── aes128_gcm_hw.taut         # Zero-malloc V128 __mir_aes_enc/_last + __mir_clmul_lo/_hi + NIST TC1-4 self-test
│   ├── crypto_hw_tls.taut         # Pure-Taut X25519 + Ed25519 + HKDF-SHA256 + DER X.509 v3 (0 C)
│   ├── tls13_hw.taut              # Zero-C RFC 8446 TLS 1.3 record/handshake state machine over HW AES-CE
│   ├── http_hw.taut               # Zero-alloc HTTP/1.1 + HTTP/2 bounded dynamic HPACK responder
│   ├── server_hw.taut             # Single-core Darwin kqueue server (--tls, --self-test, --dry-run)
│   └── build_hw_aes.sh            # Standalone build helper for next-gen tautc + kova
├── loadgen/                       # Pure-Taut zero-dep multi-thread kqueue/epoll loadgen + zero-C TLS 1.3 client (3,675 proofs)
├── report_gen/                    # Pure-Taut chart-first SVG + strict-CSP HTML report generator (3,218 proofs, live=0)
├── rivals/                        # Zero-external-dependency offline-buildable C, Rust & Go baselines
├── results/http_matrix.json       # Structured live results (schema 3.0.0)
└── report/                        # Regenerated http_dashboard.html + 6 Light/Dark SVG charts
```

---

## 3. Reproduce Locally

```bash
# 1. Verify, test & regenerate chart-first dashboard on pinned taut v0.8.0 + kova v1.4.0
taut check arenas/http-arena/clevernet-race/taut_net
taut check arenas/http-arena/clevernet-race/loadgen
taut check arenas/http-arena/clevernet-race/report_gen
taut test --backend kova arenas/http-arena/clevernet-race/taut_net
taut test --backend kova arenas/http-arena/clevernet-race/loadgen
taut test --backend kova arenas/http-arena/clevernet-race/report_gen

# 2. Build & run batched QUIC/H3 benchmark + live OpenSSL 4.1.1 PQ X25519MLKEM768 interop
taut build --backend kova --opt O3 arenas/http-arena/clevernet-race/taut_net -o /tmp/taut_net
/tmp/taut_net --bench-quic
/tmp/taut_net --listen 127.0.0.1:18443 --workers 1 --tls &
TPID=$!
printf "GET /vary/0 HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n" \
  | openssl s_client -connect 127.0.0.1:18443 -tls1_3 -groups X25519MLKEM768 -ign_eof
kill $TPID

# 3. Regenerate strict-CSP chart-first HTML + 6 Light/Dark SVGs (0 Python)
taut build --backend kova --opt O2 arenas/http-arena/clevernet-race/report_gen -o /tmp/http_report_gen
/tmp/http_report_gen --dir arenas/http-arena/clevernet-race
```
