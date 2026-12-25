#!/usr/bin/env python3
"""Head-to-head RFC 8259 JSON benchmark runner (interleaved, D-84 / A-02 compliant).

Compares on identical corpora (twitter.json, canada.json, citm_catalog.json, logs.ndjson):
  - Taut `cap_bench` (verified zero-copy tape, tautc + Kova -O3, 0 unsafe)
  - Taut `std/encoding/json` DOM (`JsonValue.parse`, Kova -O3 and/or LLVM -O3)
  - C `yyjson 0.13.0` (`yyjson` and `yyjson-insitu`, clang -O3 -mcpu=native)
  - C++ `simdjson 5.5.0` (`simdjson-dom` and `simdjson-ondemand`, clang++ -O3 -mcpu=native)
  - Rust `serde_json` (if built in external ref dir)
  - Node.js V8 `JSON.parse`
  - Python `json.loads` (C `_json`)

Measures both median/best throughput (MB/s & GB/s) and Peak RSS (`/usr/bin/time -l`).
"""
import argparse
import json
import os
import re
import statistics
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_NODE = "/Users/lijie/.nvm/versions/node/v24.10.0/bin/node"


def parse_maxrss_bytes(stderr_text: str) -> int:
    # macOS `/usr/bin/time -l` reports "maximum resident set size" in bytes
    m = re.search(r"(\d+)\s+maximum resident set size", stderr_text)
    if m:
        return int(m.group(1))
    return 0


def run_with_rss(cmd: list[str], cwd: str | None = None) -> tuple[str, int]:
    full = ["/usr/bin/time", "-l"] + cmd
    r = subprocess.run(full, capture_output=True, text=True, check=True, cwd=cwd)
    rss = parse_maxrss_bytes(r.stderr)
    return r.stdout.strip(), rss


def bench_python_json(path: str, ndjson: bool, iters: int) -> dict:
    code = f"""
import json, time, statistics
path = {path!r}
ndjson = {ndjson!r}
iters = {iters!r}
raw = open(path, 'rb').read()
nbytes = len(raw)
text = raw.decode('utf-8')
lines = [l for l in text.splitlines() if l] if ndjson else [text]
times = []
chk = 0
for it in range(iters + 2):
    t0 = time.perf_counter_ns()
    for ln in lines:
        v = json.loads(ln)
        chk += 1 if isinstance(v, (dict, list)) else 0
    dt = time.perf_counter_ns() - t0
    if it >= 2:
        times.append(dt)
times.sort()
med = times[len(times)//2]
best = times[0]
print(json.dumps({{
    'parser': 'python-json',
    'file': path,
    'bytes': nbytes,
    'iters': iters,
    'median_ns': med,
    'best_ns': best,
    'median_mbs': nbytes * 1000.0 / med,
    'best_mbs': nbytes * 1000.0 / best,
    'checksum': chk,
}}))
"""
    out, rss = run_with_rss([sys.executable, "-c", code])
    d = json.loads(out.splitlines()[-1])
    d["peak_rss_mb"] = round(rss / (1024 * 1024), 2)
    return d


def bench_node_json(node_bin: str, path: str, ndjson: bool, iters: int) -> dict:
    code = f"""
const fs = require('node:fs');
const path = {json.dumps(path)};
const ndjson = {json.dumps(ndjson)};
const iters = {iters};
const buf = fs.readFileSync(path);
const nbytes = buf.length;
const text = buf.toString('utf8');
const lines = ndjson ? text.split('\\n').filter(Boolean) : [text];
const times = [];
let chk = 0;
for (let it = 0; it < iters + 2; it++) {{
  const t0 = process.hrtime.bigint();
  for (const ln of lines) {{
    const v = JSON.parse(ln);
    chk += v ? 1 : 0;
  }}
  const dt = Number(process.hrtime.bigint() - t0);
  if (it >= 2) times.push(dt);
}}
times.sort((a, b) => a - b);
const med = times[Math.floor(times.length / 2)];
const best = times[0];
console.log(JSON.stringify({{
  parser: 'node-v8-JSON.parse',
  file: path,
  bytes: nbytes,
  iters,
  median_ns: med,
  best_ns: best,
  median_mbs: nbytes * 1000.0 / med,
  best_mbs: nbytes * 1000.0 / best,
  checksum: chk,
}}));
"""
    out, rss = run_with_rss([node_bin, "-e", code])
    d = json.loads(out.splitlines()[-1])
    d["peak_rss_mb"] = round(rss / (1024 * 1024), 2)
    return d


def run_cli_parser(label: str, cmd: list[str]) -> dict:
    out, rss = run_with_rss(cmd)
    d = json.loads(out.splitlines()[-1])
    d["label"] = label
    if "median_mbs" not in d and "gbps" in d:
        d["median_mbs"] = float(d["gbps"]) * 1000.0
    if "best_mbs" not in d and "best_gbps" in d:
        d["best_mbs"] = float(d["best_gbps"]) * 1000.0
    d["peak_rss_mb"] = round(rss / (1024 * 1024), 2)
    return d


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data-dir", default="/tmp/arena_track_c_refs/cap/bench/data")
    ap.add_argument("--cbaseline", default="/tmp/arena_track_c_refs/cbaseline_arm64/cbaseline")
    ap.add_argument("--rust-bench", default="/tmp/arena_track_c_refs/rust_json_bench/target/release/rust_json_bench")
    ap.add_argument("--ndjson", default="/tmp/arena_track_c_refs/logs_20mb.ndjson")
    ap.add_argument("--node", default=DEFAULT_NODE)
    ap.add_argument("--rounds", type=int, default=3)
    ap.add_argument("--out-json", default=os.path.join(HERE, "build/bench_results.json"))
    args = ap.parse_args()

    cap_bin = os.path.join(HERE, "build/cap_bench")
    std_kova = os.path.join(HERE, "build/std_json_bench_kova")
    std_llvm = os.path.join(HERE, "build/std_json_bench_llvm")

    datasets = [
        ("twitter.json", os.path.join(args.data_dir, "twitter.json"), False, 40),
        ("canada.json", os.path.join(args.data_dir, "canada.json"), False, 15),
        ("citm_catalog.json", os.path.join(args.data_dir, "citm_catalog.json"), False, 20),
    ]
    if args.ndjson and os.path.exists(args.ndjson):
        datasets.append((os.path.basename(args.ndjson), args.ndjson, True, 3))

    summary = []
    for ds_name, ds_path, is_nd, iters in datasets:
        if not os.path.exists(ds_path):
            print(f"SKIP missing dataset: {ds_path}", file=sys.stderr)
            continue
        nd_flag = ["--ndjson"] if is_nd else []
        runners: list[tuple[str, callable]] = []
        if os.path.exists(cap_bin):
            runners.append(("Taut cap-tape (Kova -O3)", lambda p=ds_path, nf=nd_flag, it=iters: run_cli_parser("Taut cap-tape (Kova -O3)", [cap_bin, "bench-tape", p, "--iters", str(it)] + nf)))
        if os.path.exists(std_kova):
            std_it = max(3, iters // 4)
            runners.append(("Taut std/json DOM (Kova -O3)", lambda p=ds_path, nf=nd_flag, it=std_it: run_cli_parser("Taut std/json DOM (Kova -O3)", [std_kova, p, "--iters", str(it)] + nf)))
        if os.path.exists(std_llvm):
            std_it = max(3, iters // 4)
            runners.append(("Taut std/json DOM (LLVM -O3)", lambda p=ds_path, nf=nd_flag, it=std_it: run_cli_parser("Taut std/json DOM (LLVM -O3)", [std_llvm, p, "--iters", str(it)] + nf)))
        if os.path.exists(args.cbaseline):
            runners.append(("C yyjson 0.13.0 (Clang -O3)", lambda p=ds_path, nf=nd_flag, it=iters: run_cli_parser("C yyjson 0.13.0 (Clang -O3)", [args.cbaseline, "yyjson", p, "--iters", str(it)] + nf)))
            if not is_nd:
                runners.append(("C yyjson in-situ (Clang -O3)", lambda p=ds_path, nf=nd_flag, it=iters: run_cli_parser("C yyjson in-situ (Clang -O3)", [args.cbaseline, "yyjson-insitu", p, "--iters", str(it)])))
            runners.append(("C++ simdjson 5.5 DOM (Clang -O3)", lambda p=ds_path, nf=nd_flag, it=iters: run_cli_parser("C++ simdjson 5.5 DOM (Clang -O3)", [args.cbaseline, "simdjson-dom", p, "--iters", str(it)] + nf)))
        if os.path.exists(args.rust_bench):
            runners.append(("Rust serde_json (rustc -O3)", lambda p=ds_path, nf=nd_flag, it=iters: run_cli_parser("Rust serde_json (rustc -O3)", [args.rust_bench, p, "--iters", str(it)] + nf)))
        if os.path.exists(args.node):
            runners.append(("Node v24 V8 JSON.parse", lambda p=ds_path, nd=is_nd, it=iters: bench_node_json(args.node, p, nd, it)))
        runners.append(("Python 3.14 json.loads", lambda p=ds_path, nd=is_nd, it=iters: bench_python_json(p, nd, it)))

        per_parser: dict[str, list[dict]] = {name: [] for name, _ in runners}
        for _ in range(args.rounds):
            for name, fn in runners:
                per_parser[name].append(fn())

        size_bytes = os.path.getsize(ds_path)
        print(f"\n=== {ds_name} ({size_bytes / (1024*1024):.2f} MiB, {iters} iters x {args.rounds} interleaved rounds) ===")
        print(f"{'Parser':<36} {'Median MB/s':>12} {'Best MB/s':>11} {'Peak RSS (MiB)':>15}")
        print("-" * 78)
        for name, runs in per_parser.items():
            med_mbs = statistics.median(r["median_mbs"] for r in runs)
            best_mbs = max(r["best_mbs"] for r in runs)
            peak_rss = statistics.median(r["peak_rss_mb"] for r in runs)
            print(f"{name:<36} {med_mbs:12.1f} {best_mbs:11.1f} {peak_rss:15.2f}")
            summary.append({
                "dataset": ds_name,
                "bytes": size_bytes,
                "parser": name,
                "median_mbs": round(med_mbs, 2),
                "best_mbs": round(best_mbs, 2),
                "peak_rss_mb": round(peak_rss, 2),
            })

    os.makedirs(os.path.dirname(args.out_json), exist_ok=True)
    with open(args.out_json, "w") as f:
        json.dump(summary, f, indent=2)
    print(f"\nSaved full JSON results to {args.out_json}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
