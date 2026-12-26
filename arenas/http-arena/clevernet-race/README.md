# `clevernet-race` — Verified Pure-Taut Network Stack (`taut_net`) vs `cleverNet`, C, Rust & Go

A **100% Pure-Taut**, **zero-`unsafe{}`**, **zero-C-library**, **zero-Python** head-to-head network stack arena challenging [`cleverNet`](https://github.com/cleverlang/clevernet) on its exact **"Every answer different" 8-rotating-response contract** across **HTTP/1.1**, **HTTP/2 (`h2c` with verified HPACK dynamic table)**, **live Pure-Taut zero-C TLS 1.3 (`h1-tls` & `h2-tls`, AES-128-GCM + X25519 + Ed25519)**, and **verified QUIC v1 / HTTP/3** — alongside zero-dependency single-core baselines in **C (Clang 22 `-O3`)**, **Rust (`rustc 1.100 -O3`)**, and **Go (`1.27.4` stdlib `net/http`)**.

> **Interactive Dashboard & Full Report**:
> - Static Phase-2 report with light/dark vector charts & candid analysis: **[`RESULTS.md`](RESULTS.md)**
> - Self-contained zero-CDN interactive dashboard (strict GitHub Artifact CSP): **[`report/http_dashboard.html`](report/http_dashboard.html)**
> - Machine-readable live benchmark matrix (all 7 modes): **[`results/http_matrix.json`](results/http_matrix.json)**

---

## 1. Phase-2 Headline Live Results (Apple M4 Max, 1-Core Server, 3 Alternating Rounds)

Every server answered the exact `cleverNet` contract (`/vary/0..7` rotating 8 distinct `X-Variant` headers + `Hello, World!`, `/users/:id` JSON, `/static/16k.bin` 16 KiB payload), passed a mandatory pre-timing verification gate on all 8 rotating answers, and completed **`108 / 108` timed windows with `0` errors**.

| Server (Single Core) | Binary | Peak RSS (TLS RSS) | `h2c` (HPACK) | `h2-tls` (TLS 1.3) | `h1-tls` (TLS 1.3) | `h1` (32c) | `h1-pipe16` | `file16k` | `json` | `unsafe{}` | Formal Proofs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **Taut `taut_net` (Kova `-O3`)** | **259.8 KB** | **2.97 MiB (`2.83`)** | **`1.71M` (+28%)** | **943k (`1.01M` pk)** | 42.7k | 132.3k | 799.2k | 67.9k | 80.3k | **0** | **5,448 (`L0+Z3`)** |
| **Taut `taut_net` (LLVM `-O3`)** | **309.1 KB** | **2.95 MiB (`2.83`)** | **`1.59M` (+19%)** | **991k (`1.01M` pk)** | 42.6k | **140.1k** | **1.12M** | **76.7k** | 80.3k | **0** | **5,448 (`1,039` BCE)** |
| **`cleverNet` (`clever 0.4.2`, HW AES)** | 902.3 KB | 15.73 MiB (`15.73`) | 1.33M | **1.15M** | **55.9k** | 140.7k | **1.49M** | 68.1k | **86.9k** | 0 (proto) | 277 laws |
| **C (`Clang 22.1.8 -O3`, plain)** | 34.0 KB | 4.00 MiB | 2.77M* | n/a | n/a | 144.9k | 1.10M | **79.2k** | 74.8k | Manual C | 0 |
| **Rust (`rustc 1.100.1 -O3`, plain)** | 467.5 KB | 2.89 MiB | 2.41M* | n/a | n/a | **149.2k** | 1.27M | 73.6k | 81.0k | 5 | 0 |
| **Go (`1.27.4` stdlib, plain)** | 8.08 MB | 23.14 MiB | 40.2k | n/a | n/a | 101.2k | 112.8k | 47.1k | 51.5k | stdlib | 0 |

*\*Minimal C and Rust `h2c` baselines omit RFC 9113 stream-ID/flow-control/SETTINGS validation, RFC 7541 HPACK dynamic indexing/Huffman decoding, and TLS 1.3. Both `taut_net` and `cleverNet` enforce full protocol checks.*

**Phase-2 Highlights**:
- **BEATS `cleverNet` outright on `h2c` on BOTH backends**: Taut Kova `-O3` (`1.71M RPS`, **`+28.3%`**) and Taut LLVM `-O3` (`1.59M RPS`, **`+18.9%`**) surpass `cleverNet` (`1.33M RPS`) with `18–20%` lower `p99` (`869–886 µs` vs `1,064 µs`) and **`42.5×`** higher throughput than Go stdlib `h2c`.
- **100% Pure-Taut Zero-C TLS 1.3 breaks `1.0M` peak RPS (`h2-tls`)**: Using pure-software scalar Taut AES-128-GCM (`0` OpenSSL, `0` C, `0 unsafe{}`), `taut_net` hits **`991k` median / `1.01M` peak RPS** with **`17%` lower `p99`** (`1,365 µs` vs `1,650 µs`) and **`5.56×` less RAM** (`2.83 MiB` vs `15.73 MiB`) than `cleverNet`, and passes live **OpenSSL 4.1.1 `s_client`** interop with clean RFC 8446 §6.1 `close_notify`.
- **Verified QUIC v1 / HTTP/3 UDP Loopback**: Full RFC 9000 Long/Short headers, CRYPTO/STREAM/ACK frames, RFC 9114/9204 HTTP/3 `HEADERS`/`DATA` + QPACK static-table codec verified over real `127.0.0.1` UDP sockets (`live=0`).

---

## 2. Architecture (`0 unsafe{}`, `0 .py`, `0 C Libraries`, All Files `<= 1,450 LOC`)

```text
arenas/http-arena/clevernet-race/
├── taut_net/                      # Verified Pure-Taut network stack & server (0 unsafe{}, 5,448 proofs)
│   ├── protocol_laws.taut         # Nominal types, @ffi.repr enums, path normalizer, hop-by-hop, framing & upstream FSM
│   ├── http1_verified.taut        # Strict RFC 9110/9112 zero-alloc HTTP/1.1 span parser (@verify.checkfree) & encoder
│   ├── hpack_codec.taut           # RFC 7541 prefix-int codec, Appendix B Huffman decoder & zero-alloc path extractor
│   ├── http2_verified.taut        # RFC 9113 HTTP/2 + RFC 7541 §4 verified bounded HPACK dynamic table & 35B fast path
│   ├── tls_quic_laws.taut         # RFC 8446 TLS 1.3 record/key-schedule/HKDF & RFC 9000 QUIC VarInt/flow/ACK laws
│   ├── aes128_gcm.taut            # Pure-Taut FIPS 197 AES-128 (Te0..Te3) + Shoup 8-bit GHASH AEAD (NIST SP 800-38D)
│   ├── tls13_x509.taut            # Pure-Taut DER X.509 v3 Ed25519 self-signed cert builder & PEM/PKCS#8 loader
│   ├── tls13_engine.taut          # Pure-Taut Zero-C RFC 8446 TLS 1.3 server & client (X25519, Ed25519, ALPN, close_notify)
│   ├── quic_h3_engine.taut        # Verified RFC 9000 QUIC v1 Long/Short + CRYPTO/STREAM/ACK + HTTP/3 QPACK + UDP loopback
│   ├── server.taut                # Single-core kqueue/epoll server (--tls, --tls-cert/--tls-key, ALPN h2/http/1.1, h2c, h1)
│   ├── taut_net_test.taut         # 6 Phase-1 @test suites: smuggling/path/HTTP2/TLS-QUIC laws + live h1/h2c loopback
│   └── phase2_test.taut           # 4 Phase-2 @test suites: HPACK dyn-table, NIST AES-GCM, live TLS 1.3 h1/h2, QUIC/H3 UDP
├── loadgen/                       # Pure-Taut zero-dep multi-thread kqueue/epoll loadgen + zero-C TLS 1.3 client (3,675 proofs)
│   ├── codec.taut                 # HTTP/1.1 & HTTP/2 codecs, 8-variant verifier, O(1) 4,096-bucket µs histogram
│   ├── tls13_client.taut          # Pure-Taut zero-C RFC 8446 TLS 1.3 + AES-128-GCM client engine
│   ├── tls_workers.taut           # Live h1-tls & h2-tls contract verifiers & multi-thread kqueue reactor workers
│   ├── main.taut                  # CLI: --mode h1|h1-pipe16|h2c|file16k|json|h1-tls|h2-tls, --verify-only, --json, --dry-run
│   └── loadgen_test.taut          # 3 @test suites: CLI negative controls, response scanner, histogram (live=0)
├── rivals/                        # Zero-external-dependency offline-buildable competitors (same contract)
│   ├── go/main.go                 # Go 1.27.4 stdlib net/http (HTTP/1.1 + UnencryptedHTTP2)
│   ├── c/server.c                 # Clang 22.1.8 -O3 kqueue/epoll HTTP/1.1 + h2c baseline
│   └── rust/main.rs               # rustc 1.100.1 -O3 zero-crate libc kqueue/epoll HTTP/1.1 + h2c baseline
├── results/http_matrix.json       # Structured live results (all 7 modes) + Zen 5 reference + B1-B6 bottleneck catalog
├── report/
│   ├── http_dashboard.html        # Single-file interactive HTML dashboard (strict GitHub CSP, 0 external URLs)
│   └── charts/*.svg               # Light & dark vector charts embedded in RESULTS.md
├── README.md
└── RESULTS.md
```

---

## 3. Reproduce Locally

### 3.1 Formal Verification, Lint & Leak-Free Tests (`live=0`)

```bash
# Format & strict style lint (0 violations, max 1,450 LOC)
taut fmt --check arenas/http-arena/clevernet-race
lint_style --strict --deny-warnings --max-file-loc 1450 arenas/http-arena/clevernet-race

# Formal verification (L0-fast + Z3 L1, fail-closed)
taut check arenas/http-arena/clevernet-race/taut_net --profile-proofs --report-traps
taut check arenas/http-arena/clevernet-race/loadgen --profile-proofs

# Unit, smuggling, NIST AES-GCM, TLS 1.3 & QUIC/H3 UDP loopback tests (live=0 Perceus leaks)
taut test --backend kova arenas/http-arena/clevernet-race/taut_net
taut test --backend kova arenas/http-arena/clevernet-race/loadgen
```

### 3.2 Build & Run Plain + Live Zero-C TLS 1.3 Head-to-Head

```bash
mkdir -p /tmp/clevernet-race-deps

# 1. Build Pure-Taut server (Kova -O3 and LLVM -O3) and load generator (Kova -O3)
taut build --backend kova --opt O3 arenas/http-arena/clevernet-race/taut_net -o /tmp/clevernet-race-deps/taut_net_kova
taut build --backend llvm --opt O3 arenas/http-arena/clevernet-race/taut_net -o /tmp/clevernet-race-deps/taut_net_llvm
taut build --backend kova --opt O3 arenas/http-arena/clevernet-race/loadgen  -o /tmp/clevernet-race-deps/loadgen

# 2. Verify CLI gates & run HTTP/2 h2c with HPACK dynamic table
/tmp/clevernet-race-deps/taut_net_kova --help
/tmp/clevernet-race-deps/taut_net_kova --tls --dry-run
/tmp/clevernet-race-deps/taut_net_kova --listen 127.0.0.1:18080 --workers 1 &
SPID=$!
/tmp/clevernet-race-deps/loadgen --mode h2c --host 127.0.0.1 --port 18080 --conns 16 --threads 4 --streams 32 --duration-ms 1500 --json
kill $SPID

# 3. Run live Zero-C Pure-Taut TLS 1.3 (auto-generated self-signed Ed25519 cert or --tls-cert/--tls-key PEM)
/tmp/clevernet-race-deps/taut_net_kova --listen 127.0.0.1:18443 --workers 1 --tls &
TPID=$!
/tmp/clevernet-race-deps/loadgen --mode h1-tls --host 127.0.0.1 --port 18443 --verify-only
/tmp/clevernet-race-deps/loadgen --mode h2-tls --host 127.0.0.1 --port 18443 --conns 16 --threads 4 --streams 32 --duration-ms 1500 --json
kill $TPID
```

To also race `cleverNet` locally (including live `h1-tls` and `h2-tls` with identical Ed25519 certs), clone `cleverlang/clevernet` + `cleverlang/clever-libs` into `/tmp/clevernet-race-deps/`, install CleverLang `0.4.2` into `/tmp/clevernet-race-deps/clever-home`, build `clevernet-bench`, and run from `/tmp/clevernet-race-deps/` with `--static site` and `--tls-cert clevernet/tests/certs/cert.pem --tls-key clevernet/tests/certs/key.pem`.
