# Peer Native Languages 6-Case Head-to-Head Arena (`benchmarks/peer-languages-arena/`)

A **100% Pure-Taut, 100% data-driven** (`0 .py`, `0 unsafe{}`) competitive benchmarking arena comparing **Taut** (`--backend kova --opt O3` and `--backend llvm --opt O3`) head-to-head against **11 peer systems, formal, and AI native languages** across **6 benchmark cases** covering incremental DX, multi-worktree swarm builds, stripped native footprint, freestanding Wasm32, 8-workload runtime & AI/SIMD performance, and formal verification assurance.

- **Measured Live on Apple M4 Max (11 compiler configs / 10 languages)**: `Taut (Kova -O3)`, `Taut (LLVM -O3)`, `CleverLang v0.4.2`, `KovaLang v0.2.0`, `Blood v0.0.23`, `Zig 0.16.0`, `Rust 1.100.1`, `Go 1.27.4`, `C (Clang 22 -O3)`, `C++23 (Clang++ 22 -O3)`, and `Mojo 1.3.0`.
- **Source + Reproducible Recipe (`source_only`, honest host platform disclosure)**: `Rattle` (Anthropic, x86-64 Linux AnTT+Bazel) and `PRPL v1.0.0-alpha.8.5` (`linux-x86_64` prebuilt only).
- **Zero-Hack Taut Policy (`D-84`)**: All `.taut` kernels use `0 unsafe{}`, zero assembly hacks, and ordinary `requires`/`ensures`/`invariant` contracts (`suite.taut`: **2,861 proofs**, **244/244 = 100.0% runtime traps statically eliminated**).

---

## Visual Overview (Generated Automatically by Pure-Taut `peer_arena report`)

> **Interactive Dashboard**: Open [`report/dashboard.html`](report/dashboard.html) (or download as a GitHub Issue/PR Interactive HTML Artifact) for dynamic **Baseline (`1.00×`) switching**, competitor filter chips & presets (including **"Formal Verified (Taut vs CleverLang vs PRPL)"**), linear/log toggle, 3 interactive **2D Pareto scatter plots**, sortable tables, Light/Dark toggle, and CSV/JSON export. Strictly CSP-verified (`0` external URLs, `0` CDNs, `0` `fetch()`, `0` `eval()`).

### Case 5 — 8-Workload Runtime Geometric Mean (Bit-Exact Verified Across 88/88 Cells)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case5_runtime_geomean_dark.svg">
  <img alt="Case 5: 8-Workload Runtime Geometric Mean" src="report/charts/case5_runtime_geomean_light.svg">
</picture>

### Case 6 — Formal Verification Assurance vs Runtime Speed Pareto

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="report/charts/case6_formal_pareto_dark.svg">
  <img alt="Case 6: Formal Verification vs Runtime Speed Pareto" src="report/charts/case6_formal_pareto_light.svg">
</picture>

See **[`RESULTS.md`](RESULTS.md)** for all 6 case tables, exact compiler versions, golden checksums, the **Taut vs CleverLang** formal deep-dive, and candid compiler gap analysis.

---

## Architecture & Repository Layout

```text
benchmarks/peer-languages-arena/
├── registry.json            # Single declarative source of truth: cases, workloads, languages, presets, formal rubric
├── results/
│   └── matrix.json          # Canonical structured measurements (host metadata, compiler versions, Cases 1–6)
├── report/
│   ├── dashboard.html       # Self-contained GitHub-Artifact CSP-compliant interactive HTML dashboard
│   └── charts/              # 10 static Light + Dark vector SVGs (Case 2, 3, 4, 5, 6)
├── main.taut                # Pure-Taut CLI entry point (`peer_arena`)
├── registry.taut            # JSON schema parsers & bit-exact checksum validator
├── runner.taut              # CLI argument parser, geometric-mean engine & table printer
├── report_svg.taut          # Zero-JS static Light + Dark vector SVG chart emitter
├── report_html.taut         # Self-contained HTML/CSS/JS dashboard generator & strict CSP auditor
├── test_peer_arena.taut     # Unit & negative-control tests (`taut test --backend kova`, `live=0`)
├── workloads/               # Idiomatic workload sources for all 12 languages
│   ├── taut/                # suite.taut, min_cli.taut, wasm_kernel.taut (0 unsafe{}, 100% trap elision)
│   ├── cleverlang/          # suite.clvr (law ... proof by bv), min_cli.clvr, wasm_kernel.clvr
│   ├── kovalang/            # kova.toml + src/main.kova + min_cli/
│   ├── blood/               # package.blood + suite.blood + min_cli/ + wasm_kernel/
│   ├── zig/                 # suite.zig, min_cli.zig, wasm_kernel.zig
│   ├── rust/                # suite.rs, min_cli.rs, wasm_kernel.rs
│   ├── go/                  # suite.go, min_cli.go
│   ├── c/                   # suite.c, min_cli.c, wasm_kernel.c
│   ├── cpp/                 # suite.cpp, min_cli.cpp
│   ├── mojo/                # suite.mojo, min_cli.mojo
│   ├── rattle/              # suite.rt + README.md (x86-64 Linux recipe)
│   └── prpl/                # suite.prpl, min_cli.prpl + README.md (Linux x86-64 / Docker recipe)
├── README.md                # This guide + 2-step extensibility workflow
└── RESULTS.md               # Complete 6-case measurements, checksums & gap analysis
```

---

## Pure-Taut CLI Usage (`peer_arena`)

```bash
# 1. Verify formal proofs (3,373 proofs, 0 warnings) and run unit/CSP negative-control tests (`live=0`)
taut check benchmarks/peer-languages-arena
taut test --backend kova benchmarks/peer-languages-arena

# 2. Build the Pure-Taut CLI binary
taut build --backend kova --opt O2 benchmarks/peer-languages-arena -o /tmp/peer_arena

# 3. Verify all 88 Case-5 checksums against registry.json (fails closed on mismatch)
/tmp/peer_arena verify-checksums

# 4. Regenerate report/dashboard.html + 10 light/dark SVGs from registry.json + results/matrix.json
/tmp/peer_arena report

# 5. Audit strict GitHub Artifact CSP compliance (zero external refs, valid embedded JSON)
/tmp/peer_arena report --verify-csp

# 6. Inspect filtered summaries or emit raw canonical JSON
/tmp/peer_arena summary --case 5
/tmp/peer_arena summary --case 6 --lang taut-kova
/tmp/peer_arena summary --json
```

---

## Extensibility Guide (Zero Hardcoded Renderer Edits)

Every chart, table, preset filter, Pareto scatter plot, and checksum assertion in `peer_arena` is driven dynamically from `registry.json` and `results/matrix.json`.

### How to Add a New Competitor Language (2 Steps)

1. **Add workload sources under `workloads/<lang>/`**:
   - Implement the 8 Case-5 kernels printing `WORKLOAD <name> CHECKSUM=<val> MS=<ms>` matching the golden checksums in `registry.json`, plus optional `min_cli` (Case 3, `sum(1..1000)=500500`) and `wasm_kernel` (Case 4, `run_kernel(10000)=123165848780`, 0 imports).
2. **Register 1 declarative entry in `registry.json` + measurements in `results/matrix.json`**:
   - Append one language object to `registry.json -> languages[]` (`id`, `display_name`, `family`, `backend_kind`, `status`, `source_dir`, `color_hex`, `presets`, `formal_profile`).
   - Append its measured rows to `results/matrix.json` (`compilers`, `case1`–`case5`).
   - Run `/tmp/peer_arena verify-checksums && /tmp/peer_arena report && /tmp/peer_arena report --verify-csp` — all SVG charts, dashboard filters, Pareto plots, and tables update automatically without editing a single `.taut` file.

### How to Add a New Benchmark Case or Workload (2 Steps)

1. **Declare it in `registry.json`**:
   - Append one entry to `registry.json -> workloads[]` (with its deterministic `expected_checksum`) or `cases[]`.
2. **Record measured rows & regenerate**:
   - Add the workload implementation to `workloads/<lang>/`, record `med_ms`/`min_ms`/`max_ms`/`checksum` in `results/matrix.json -> case5[]`, and run `/tmp/peer_arena verify-checksums && /tmp/peer_arena report`.

---

## Reproducing Live Measurements Locally

Install external peer compilers outside the repository (e.g., `TOOLCHAIN_DIR=/tmp/peer-arena-toolchains`):

```bash
# Taut v0.8.0 + Kova v1.4.0 (macOS ARM64 / Linux x86_64)
taut build --backend kova --opt O3 benchmarks/peer-languages-arena/workloads/taut/suite.taut -o /tmp/suite_taut_kova
taut build --backend llvm --opt O3 benchmarks/peer-languages-arena/workloads/taut/suite.taut -o /tmp/suite_taut_llvm

# CleverLang v0.4.2 (official darwin-arm64 release + Homebrew LLVM opt/llc)
clever prove benchmarks/peer-languages-arena/workloads/cleverlang/suite.clvr
clever c benchmarks/peer-languages-arena/workloads/cleverlang/suite.clvr --exe --release -o /tmp/suite_clever

# KovaLang v0.2.0 (official macos-arm64 release)
kova build --release benchmarks/peer-languages-arena/workloads/kovalang

# Blood v0.0.23 (official macos-arm64 release; BLOOD_CC=/usr/bin/clang on macOS)
BLOOD_CC=/usr/bin/clang blood build --release benchmarks/peer-languages-arena/workloads/blood/suite.blood -o /tmp/suite_blood

# Zig 0.16.0 / Rust 1.100.1 / Go 1.27.4 / Clang 22.1.8 / Mojo 1.3.0
zig build-exe -OReleaseFast benchmarks/peer-languages-arena/workloads/zig/suite.zig -femit-bin=/tmp/suite_zig
rustc -C opt-level=3 benchmarks/peer-languages-arena/workloads/rust/suite.rs -o /tmp/suite_rust
go build -o /tmp/suite_go benchmarks/peer-languages-arena/workloads/go/suite.go
clang -O3 -lm benchmarks/peer-languages-arena/workloads/c/suite.c -o /tmp/suite_c
clang++ -O3 -std=c++23 benchmarks/peer-languages-arena/workloads/cpp/suite.cpp -o /tmp/suite_cpp
mojo build benchmarks/peer-languages-arena/workloads/mojo/suite.mojo -o /tmp/suite_mojo
```

For Linux x86-64 reproduction of `source_only` entries (`Rattle` and `PRPL`), see [`workloads/rattle/README.md`](workloads/rattle/README.md) and [`workloads/prpl/README.md`](workloads/prpl/README.md).
