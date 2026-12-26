# `clevernet-race` — Verified Pure-Taut Network Stack (`taut_net`) vs `cleverNet`, C, Rust & Go

A **100% Pure-Taut**, **zero-`unsafe{}`**, **zero-Python** head-to-head HTTP Arena benchmark challenging [`cleverNet`](https://github.com/cleverlang/clevernet) on its exact **"Every answer different" 8-rotating-response contract** — alongside zero-dependency single-core baselines in **C (Clang 22 `-O3`)**, **Rust (`rustc 1.100 -O3`)**, and **Go (`1.27.4` stdlib `net/http`)**.

> **Interactive Dashboard & Full Report**:
> - Static report with light/dark vector charts & candid analysis: **[`RESULTS.md`](RESULTS.md)**
> - Self-contained zero-CDN interactive dashboard (GitHub CSP-compliant): **[`report/http_dashboard.html`](report/http_dashboard.html)**
> - Machine-readable live benchmark matrix: **[`results/http_matrix.json`](results/http_matrix.json)**

---

## 1. Headline Live Results (Apple M4 Max, 1-Core Server, 3 Alternating Rounds)

Every server answered the exact `cleverNet` contract (`/vary/0..7` rotating 8 distinct `X-Variant` headers + `Hello, World!`, `/users/:id` JSON, `/static/16k.bin` 16 KiB payload), passed a mandatory pre-timing verification gate on all 8 rotating answers, and completed **90 / 90 timed windows with `0` errors**.

| Server (Single Core) | Binary | Peak RSS | Cold Start | `h1` (32c vary) | `h1-pipe16` (32c×16) | `h2c` (16c×32s) | `file16k` (32c) | `json` (`/users/:id`) | `unsafe{}` | Formal Proofs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **Taut `taut_net` (Kova `-O3`)** | **151.1 KB** | **2.23 MiB** | 5.42 ms | 103.4k RPS | 820.2k RPS | **1.45M RPS** | **88.1k RPS** | 134.0k RPS | **0** | **4,069 (`L0+Z3`)** |
| **Taut `taut_net` (LLVM `-O3`)** | **158.7 KB** | **2.19 MiB** | **5.18 ms** | **110.3k RPS** | **1.21M RPS** | 1.31M RPS | 87.7k RPS | **148.9k RPS** | **0** | **4,069 (`872` BCE)** |
| **`cleverNet` (`clever 0.4.2`, LLVM 23)** | 902.3 KB | 11.25 MiB | 5.20 ms | 118.6k RPS | **1.61M RPS** | 1.50M RPS | 87.5k RPS | 134.9k RPS | 0 (proto) | 277 laws |
| **C (`Clang 22.1.8 -O3`, kqueue)** | 34.0 KB | 8.55 MiB | 6.27 ms | **121.6k RPS** | 1.16M RPS | **3.08M RPS** | 84.2k RPS | 148.6k RPS | Manual C | 0 |
| **Rust (`rustc 1.100.1 -O3`, kqueue)** | 467.5 KB | 3.30 MiB | 5.19 ms | 105.4k RPS | 1.30M RPS | 2.66M RPS | **103.6k RPS** | 128.3k RPS | 5 (kqueue) | 0 |
| **Go (`1.27.4` stdlib `net/http`)** | 8.08 MB | 24.70 MiB | 9.31 ms | 76.3k RPS | 128.3k RPS | 54.6k RPS | 57.1k RPS | 103.4k RPS | stdlib | 0 |

---

## 2. Architecture (`0 unsafe{}`, `0 .py`, All Files `<= 1,450 LOC`)

```text
arenas/http-arena/clevernet-race/
├── taut_net/                      # Verified Pure-Taut network stack & server (0 unsafe{}, 4,069 proofs)
│   ├── protocol_laws.taut         # Nominal types, @ffi.repr enums, path normalizer, hop-by-hop, framing & upstream FSM
│   ├── http1_verified.taut        # Strict RFC 9110/9112 zero-alloc HTTP/1.1 span parser (@verify.checkfree) & encoder
│   ├── http2_verified.taut        # RFC 9113 HTTP/2 (h2c) 9B header bijection, odd SIDs, flow control, HPACK Huffman
│   ├── tls_quic_laws.taut         # RFC 8446 TLS 1.3 record/key-schedule/HKDF & RFC 9000 QUIC VarInt/flow/ACK laws
│   ├── server.taut                # Single-core kqueue/epoll server auto-detecting HTTP/1.1 and HTTP/2 (h2c)
│   └── taut_net_test.taut         # 6 @test suites: negative controls + live loopback HTTP/1.1 + h2c round-trip (live=0)
├── loadgen/                       # Pure-Taut zero-dep multi-thread kqueue/epoll load generator & verifier (2,857 proofs)
│   ├── codec.taut                 # HTTP/1.1 & HTTP/2 codecs, 8-variant verifier, O(1) 4,096-bucket µs histogram
│   ├── main.taut                  # CLI: --mode h1|h1-pipe16|h2c|file16k|json, --verify-only, --json, --dry-run, --help
│   └── loadgen_test.taut          # 3 @test suites: CLI negative controls, response scanner, histogram (live=0)
├── rivals/                        # Zero-external-dependency offline-buildable competitors (same contract)
│   ├── go/main.go                 # Go 1.27.4 stdlib net/http (HTTP/1.1 + UnencryptedHTTP2)
│   ├── c/server.c                 # Clang 22.1.8 -O3 kqueue/epoll HTTP/1.1 + h2c baseline
│   └── rust/main.rs               # rustc 1.100.1 -O3 zero-crate libc kqueue/epoll HTTP/1.1 + h2c baseline
├── results/http_matrix.json       # Structured live results + published Zen 5 reference + bottleneck catalog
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
taut check arenas/http-arena/clevernet-race/loadgen

# Unit, smuggling negative controls & live loopback tests (live=0 Perceus leaks)
taut test --backend kova arenas/http-arena/clevernet-race/taut_net
taut test --backend kova arenas/http-arena/clevernet-race/loadgen
```

### 3.2 Build & Run the Live Head-to-Head Race

```bash
mkdir -p /tmp/clevernet-race-deps

# 1. Build Pure-Taut server (Kova -O3 and LLVM -O3) and load generator (Kova -O3)
taut build --backend kova --opt O3 arenas/http-arena/clevernet-race/taut_net -o /tmp/clevernet-race-deps/taut_net_kova
taut build --backend llvm --opt O3 arenas/http-arena/clevernet-race/taut_net -o /tmp/clevernet-race-deps/taut_net_llvm
taut build --backend kova --opt O3 arenas/http-arena/clevernet-race/loadgen  -o /tmp/clevernet-race-deps/loadgen

# 2. Build offline Go, C, and Rust rivals
go build -o /tmp/clevernet-race-deps/rival_go arenas/http-arena/clevernet-race/rivals/go/main.go
clang -O3 -o /tmp/clevernet-race-deps/rival_c arenas/http-arena/clevernet-race/rivals/c/server.c
rustc -C opt-level=3 -o /tmp/clevernet-race-deps/rival_rust arenas/http-arena/clevernet-race/rivals/rust/main.rs

# 3. Verify CLI gates & run against taut_net_kova
/tmp/clevernet-race-deps/taut_net_kova --help
/tmp/clevernet-race-deps/taut_net_kova --dry-run
/tmp/clevernet-race-deps/loadgen --help
/tmp/clevernet-race-deps/loadgen --dry-run

/tmp/clevernet-race-deps/taut_net_kova --listen 127.0.0.1:18080 --workers 1 &
SPID=$!
/tmp/clevernet-race-deps/loadgen --mode h1 --host 127.0.0.1 --port 18080 --verify-only
/tmp/clevernet-race-deps/loadgen --mode h2c --host 127.0.0.1 --port 18080 --conns 16 --threads 4 --streams 32 --duration-ms 1500 --json
kill $SPID
```

To also race `cleverNet` locally, clone `cleverlang/clevernet` + `cleverlang/clever-libs` into `/tmp/clevernet-race-deps/`, install CleverLang `0.4.2` into `/tmp/clevernet-race-deps/clever-home`, build with `tools/build-llvm.sh bench/clever/bench.clvr clevernet-bench`, and pass `--static site` with `16k.bin` present.
