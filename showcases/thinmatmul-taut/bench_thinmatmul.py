#!/usr/bin/env python3
"""Reproducible head-to-head benchmark & parity harness for Pure-Taut ThinMatmul.

Compares on identical thin rectangular and square matrix shapes (5-run median,
strict A-01/A-02 provenance with CPU/OS, compiler versions, compile times,
binary sizes, peak RSS, PMU instructions/cycles, multiplication reduction, and
IEEE-754 relative error):
  1. Pure-Taut ThinMatmul      (taut build --backend kova --opt O3)
  2. Pure-Taut Baseline GEMM   (taut build --backend kova --opt O3)
  3. Pure-Taut ThinMatmul/GEMM (taut build --backend llvm --opt O3)
  4. C ThinMatmul / GEMM       (clang -O3 -mcpu=native -ffp-contract=off, strict IEEE-754)
  5. C ThinMatmul / GEMM       (clang -O3 -mcpu=native, FMA-enabled)
  6. Optional Apple Accelerate (cblas_dgemm, macOS hardware AMX reference row)
"""

from __future__ import annotations

import argparse
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

SHOWCASE_DIR = Path(__file__).resolve().parent


def run_cmd(cmd: list[str], capture: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(cmd, check=True, text=True, capture_output=capture)


def parse_kv_line(text: str) -> dict[str, str]:
    out: dict[str, str] = {}
    for line in text.splitlines():
        if line.startswith("algo="):
            for tok in line.split():
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
        elif line.startswith("verify:"):
            for tok in line.split()[1:]:
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
    return out


def parse_time_l(stderr_text: str) -> dict[str, int]:
    def get_int(pattern: str) -> int:
        m = re.search(pattern, stderr_text)
        return int(m.group(1)) if m else 0

    return {
        "max_rss_bytes": get_int(r"(\d+)\s+maximum resident set size"),
        "peak_footprint_bytes": get_int(r"(\d+)\s+peak memory footprint"),
        "instructions": get_int(r"(\d+)\s+instructions retired"),
        "cycles": get_int(r"(\d+)\s+cycles elapsed"),
    }


def timed_build(cmd: list[str], out_path: Path) -> tuple[float, int]:
    t0 = time.monotonic()
    run_cmd(cmd)
    dt_ms = (time.monotonic() - t0) * 1000.0
    size_bytes = out_path.stat().st_size
    return dt_ms, size_bytes


def run_bench_case(
    bin_path: Path,
    algo: str,
    m: int,
    k: int,
    n: int,
    blk: int,
    panel: int,
    runs: int,
    warmup: int,
    verify: bool = True,
) -> dict[str, object]:
    cmd = [
        str(bin_path),
        "--algo", algo,
        "--m", str(m),
        "--k", str(k),
        "--n", str(n),
        "--block", str(blk),
        "--panel", str(panel),
        "--runs", str(runs),
        "--warmup", str(warmup),
    ]
    if verify:
        cmd.append("--verify")

    use_time_l = platform.system() == "Darwin" and Path("/usr/bin/time").exists()
    full_cmd = ["/usr/bin/time", "-l", *cmd] if use_time_l else cmd
    proc = run_cmd(full_cmd)
    kv = parse_kv_line(proc.stdout)
    pmu = parse_time_l(proc.stderr) if use_time_l else {}
    return {
        "algo": kv.get("algo", algo),
        "shape": kv.get("shape", f"{m}x{k}x{n}"),
        "median_ms": float(kv.get("median_ms", "0")),
        "gflops": float(kv.get("gflops", "0")),
        "thin_mults": int(kv.get("thin_mults", "0")),
        "naive_mults": int(kv.get("naive_mults", "0")),
        "mul_reduction_pct": float(kv.get("mul_reduction_pct", "0")),
        "frob": float(kv.get("frob", "0")),
        "max_abs": float(kv.get("max_abs", "0")),
        "rel_err": float(kv.get("rel_err", "0")),
        "max_rss_mib": pmu.get("max_rss_bytes", 0) / (1024.0 * 1024.0),
        "instructions": pmu.get("instructions", 0),
        "cycles": pmu.get("cycles", 0),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Pure-Taut ThinMatmul reproducible benchmark")
    parser.add_argument("--taut", default=shutil.which("taut") or "/Users/lijie/.local/bin/taut")
    parser.add_argument("--clang", default="/usr/bin/clang")
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--warmup", type=int, default=1)
    parser.add_argument("--include-accelerate", action="store_true")
    parser.add_argument("--keep-tmp", action="store_true")
    args = parser.parse_args()

    clang_bin = args.clang if Path(args.clang).exists() else (shutil.which("clang") or "clang")

    cpu_brand = platform.processor()
    if platform.system() == "Darwin":
        cpu_brand = run_cmd(["sysctl", "-n", "machdep.cpu.brand_string"]).stdout.strip()
        ncpu = run_cmd(["sysctl", "-n", "hw.ncpu"]).stdout.strip()
        mem_gib = int(run_cmd(["sysctl", "-n", "hw.memsize"]).stdout.strip()) // (1024 ** 3)
    else:
        ncpu = str(os.cpu_count() or 1)
        mem_gib = 0

    taut_ver = run_cmd([args.taut, "--version"]).stdout.strip()
    kova_bin = shutil.which("kova") or "/Users/lijie/.local/bin/kova"
    kova_ver = run_cmd([kova_bin, "--version"]).stdout.strip() if Path(kova_bin).exists() else "bundled"
    clang_ver = run_cmd([clang_bin, "--version"]).stdout.splitlines()[0].strip()

    print("=== Environment & Toolchain Provenance ===")
    print(f"Host:   {cpu_brand} ({ncpu} cores, {mem_gib} GiB RAM)")
    print(f"OS:     {platform.system()} {platform.release()} {platform.machine()}")
    print(f"taut:   {taut_ver}")
    print(f"kova:   {kova_ver}")
    print(f"clang:  {clang_ver}")
    print(f"runs:   {args.runs} (warmup={args.warmup})")
    print()

    print("=== 1. Formal Verification & Trap-Elimination Audit ===")
    chk = run_cmd([
        args.taut, "check", str(SHOWCASE_DIR),
        "--warn-redundant-checks", "--profile-proofs", "--report-traps",
    ])
    for line in chk.stdout.splitlines():
        if any(tok in line for tok in ("PASS", "Residual Runtime-Trap", "bounds:", "[OK]", "SMT Engine")):
            print(" ", line)
    print()

    tmp_dir = Path(tempfile.mkdtemp(prefix="thinmatmul_bench_"))
    try:
        print("=== 2. Cold Builds & Binary Sizes ===")
        bin_kova = tmp_dir / "thinmatmul_kova"
        bin_llvm = tmp_dir / "thinmatmul_llvm"
        bin_c_strict = tmp_dir / "ref_c_strict"
        bin_c_fma = tmp_dir / "ref_c_fma"
        bin_c_accel = tmp_dir / "ref_c_accel"

        builds: list[tuple[str, list[str], Path]] = [
            ("taut-kova (-O3, strict IEEE)", [args.taut, "build", str(SHOWCASE_DIR), "--backend", "kova", "--opt", "O3", "-o", str(bin_kova)], bin_kova),
            ("taut-llvm (-O3, strict IEEE)", [args.taut, "build", str(SHOWCASE_DIR), "--backend", "llvm", "--opt", "O3", "-o", str(bin_llvm)], bin_llvm),
            ("clang-c   (-O3 -ffp-contract=off)", [clang_bin, "-O3", "-mcpu=native", "-ffp-contract=off", "-Wall", "-Wextra", str(SHOWCASE_DIR / "ref_gemm.c"), "-lm", "-o", str(bin_c_strict)], bin_c_strict),
            ("clang-c   (-O3, FMA enabled)", [clang_bin, "-O3", "-mcpu=native", "-Wall", "-Wextra", str(SHOWCASE_DIR / "ref_gemm.c"), "-lm", "-o", str(bin_c_fma)], bin_c_fma),
        ]
        if args.include_accelerate and platform.system() == "Darwin":
            builds.append((
                "clang-c   (Apple Accelerate AMX)",
                [clang_bin, "-O3", "-mcpu=native", "-DUSE_ACCELERATE", "-framework", "Accelerate", str(SHOWCASE_DIR / "ref_gemm.c"), "-lm", "-o", str(bin_c_accel)],
                bin_c_accel,
            ))

        for label, cmd, path in builds:
            ms, sz = timed_build(cmd, path)
            print(f"  {label:<36} | compile={ms:7.1f} ms | size={sz:>8,} B ({sz / 1024:.1f} KiB)")
        print()

        # Benchmark shapes: (label, algo_thin, m, k, n, block, panel)
        shapes = [
            ("Thin 1024x1024x64 (s=16,b=32,c=32)", "thin", 1024, 1024, 64, 32, 32),
            ("Thin 2048x2048x64 (s=32,b=32,c=32)", "thin", 2048, 2048, 64, 32, 32),
            ("Thin 2048x2048x128 (s=32,b=32,c=64)", "thin", 2048, 2048, 128, 32, 64),
            ("Square 1024x1024x1024 (s=16,b=32,c=64)", "thin", 1024, 1024, 1024, 32, 64),
            ("Exact TwoCols 1024x1024x2 (s=512)", "two_cols", 1024, 1024, 2, 32, 1),
            ("Exact Tensor4 1024x1024x4 (16x16)", "tensor4", 1024, 1024, 4, 32, 2),
        ]

        print("=== 3. Head-to-Head Benchmark & Numerical Parity (5-Run Median) ===")
        for title, thin_algo, m, k, n, blk, panel in shapes:
            print(f"\n--- {title} ---")
            hdr = f"  {'Implementation':<34} | {'Med ms':>9} | {'GFLOP/s':>8} | {'Mults -%':>8} | {'Rel Err':>10} | {'RSS MiB':>8}"
            print(hdr)
            print("  " + "-" * (len(hdr) - 2))

            entries: list[tuple[str, Path, str]] = [
                ("Pure-Taut Kova ThinMatmul", bin_kova, thin_algo),
                ("Pure-Taut Kova Tiled GEMM", bin_kova, "tiled"),
                ("Pure-Taut LLVM ThinMatmul", bin_llvm, thin_algo),
                ("Pure-Taut LLVM Tiled GEMM", bin_llvm, "tiled"),
                ("C Clang strict ThinMatmul", bin_c_strict, thin_algo),
                ("C Clang strict Tiled GEMM", bin_c_strict, "tiled"),
                ("C Clang FMA    ThinMatmul", bin_c_fma, thin_algo),
                ("C Clang FMA    Tiled GEMM", bin_c_fma, "tiled"),
            ]
            if args.include_accelerate and bin_c_accel.exists():
                entries.append(("Apple Accelerate cblas_dgemm", bin_c_accel, "accelerate"))

            results: dict[str, dict[str, object]] = {}
            for label, bpath, alg in entries:
                res = run_bench_case(bpath, alg, m, k, n, blk, panel, args.runs, args.warmup, verify=True)
                results[label] = res
                print(
                    f"  {label:<34} | {res['median_ms']:9.3f} | {res['gflops']:8.2f} | "
                    f"{res['mul_reduction_pct']:7.2f}% | {res['rel_err']:10.2e} | {res['max_rss_mib']:8.2f}"
                )
                assert res["rel_err"] < 1e-12, f"Relative error too high for {label} on {title}: {res['rel_err']}"

            # Cross-check Frobenius checksum parity between Taut Kova and C strict
            f_tk = float(results["Pure-Taut Kova ThinMatmul"]["frob"])
            f_cs = float(results["C Clang strict ThinMatmul"]["frob"])
            f_diff = abs(f_tk - f_cs)
            assert f_diff < 1e-9 * max(1.0, f_cs), f"Checksum mismatch Kova vs C: {f_tk} vs {f_cs}"

            tk_ms = float(results["Pure-Taut Kova ThinMatmul"]["median_ms"])
            tg_ms = float(results["Pure-Taut Kova Tiled GEMM"]["median_ms"])
            ck_ms = float(results["C Clang strict ThinMatmul"]["median_ms"])
            cg_ms = float(results["C Clang strict Tiled GEMM"]["median_ms"])
            print(
                f"  => Kova Thin vs Tiled: {tg_ms / tk_ms:.3f}x | "
                f"C-strict Thin vs Tiled: {cg_ms / ck_ms:.3f}x | "
                f"Kova Thin vs C-strict Thin: {ck_ms / tk_ms:.3f}x | "
                f"|frob(Kova)-frob(C)|={f_diff:.2e}"
            )
    finally:
        if not args.keep_tmp:
            shutil.rmtree(tmp_dir, ignore_errors=True)
        else:
            print(f"\nKept temporary build artifacts in: {tmp_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
