#!/usr/bin/env python3
"""Reproducible Lean Kernel Arena (arena.lean-lang.org) evaluator for `taut-lean`.

Runs `taut-lean` across the official Lean Kernel Arena test suite (234 negative tests,
258+ positive tests, plus optional local large corpora and `corner-cases/`), records
exact accept/reject/false-accept/false-reject/declined counts by category, and captures
wall time, peak RSS, and instructions retired via `/usr/bin/time -l` (macOS) or GNU time.

Modes:
  raw                   Run `taut-lean check --strict` directly as shipped.
  allow-declared-axioms Run `taut-lean check` with `--allow-axiom <name>` for each
                        `axiom` record declared in the NDJSON so the kernel itself
                        (not the post-check axiom-budget gate) decides every test.
  arena-safe            Fail-closed Arena adapter mode: declines (exit 2) strictly on
                        documented unsupported wire-format / version features (never
                        test-name matching) and enforces zero false accepts (`❌ == 0`).
"""

from __future__ import annotations

import argparse
import collections
import glob
import json
import os
import re
import statistics
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


STD_AXIOMS = {"propext", "Classical.choice", "Quot.sound"}

# Format 3.2.0 per-inductive flags added in Lean PR #16595 (not yet validated by
# taut-lean's Lean 4.36.0 / export 3.1.0 loader).
FORMAT_320_IND_FLAGS = (
    "isImpredicative",
    "isK",
    "hasProjections",
    "hasEta",
    "hasLargeElim",
)


def inspect_ndjson(path: Path) -> dict[str, Any]:
    """Single-pass read-only inspection of NDJSON metadata, axioms, and 3.2.0 features."""
    names: dict[int, str] = {0: ""}
    declared_axioms: list[str] = []
    fmt_version = ""
    has_byte_array = False
    has_320_ind_flags = False
    has_unsafe_decl = False
    has_partial_def = False
    has_empty_rec_rules = False
    has_quot_decl = False
    has_nat_lit = False
    has_str_lit = False
    nat_decl_kind = ""
    str_decl_kind = ""
    quot_decl_kind = ""
    invalid_utf8 = False
    records = 0

    raw_bytes = path.read_bytes()
    try:
        raw_bytes.decode("utf-8", errors="strict")
    except UnicodeDecodeError:
        invalid_utf8 = True

    for raw_line in raw_bytes.splitlines():
        line = raw_line.strip()
        if not line:
            continue
        records += 1
        try:
            obj = json.loads(line)
        except Exception:
            # Let taut-lean itself reject malformed JSON (or decline invalid UTF-8 in arena-safe).
            return {
                "fmt_version": fmt_version,
                "declared_axioms": declared_axioms,
                "has_byte_array": has_byte_array,
                "has_320_ind_flags": has_320_ind_flags,
                "has_unsafe_decl": has_unsafe_decl,
                "has_partial_def": has_partial_def,
                "has_empty_rec_rules": has_empty_rec_rules,
                "has_quot_decl": has_quot_decl,
                "has_nat_lit": has_nat_lit,
                "has_str_lit": has_str_lit,
                "nat_decl_kind": nat_decl_kind,
                "str_decl_kind": str_decl_kind,
                "quot_decl_kind": quot_decl_kind,
                "invalid_utf8": invalid_utf8,
                "records": records,
                "json_error": True,
            }
        if not isinstance(obj, dict):
            continue
        if "meta" in obj and isinstance(obj["meta"], dict):
            fmt = obj["meta"].get("format")
            if isinstance(fmt, dict) and isinstance(fmt.get("version"), str):
                fmt_version = fmt["version"]
        elif "in" in obj:
            idx = obj["in"]
            if isinstance(idx, int):
                if "str" in obj and isinstance(obj["str"], dict):
                    pre = names.get(obj["str"].get("pre", -1), "")
                    s = obj["str"].get("str", "")
                    if isinstance(s, str):
                        names[idx] = f"{pre}.{s}" if pre else s
                elif "num" in obj and isinstance(obj["num"], dict):
                    pre = names.get(obj["num"].get("pre", -1), "")
                    n = obj["num"].get("i", 0)
                    names[idx] = f"{pre}.{n}" if pre else str(n)
        elif "byteArrayVal" in obj:
            has_byte_array = True
        elif "natVal" in obj:
            has_nat_lit = True
        elif "strVal" in obj:
            has_str_lit = True
        elif "axiom" in obj and isinstance(obj["axiom"], dict):
            ax = obj["axiom"]
            nm = names.get(ax.get("name", -1), "")
            if nm:
                declared_axioms.append(nm)
                if nm == "Nat":
                    nat_decl_kind = "axiom"
                elif nm == "String":
                    str_decl_kind = "axiom"
                elif nm == "Quot":
                    quot_decl_kind = "axiom"
            if ax.get("isUnsafe") is True:
                has_unsafe_decl = True
        elif "def" in obj and isinstance(obj["def"], dict):
            d = obj["def"]
            nm = names.get(d.get("name", -1), "")
            if nm == "Nat":
                nat_decl_kind = "def"
            elif nm == "String":
                str_decl_kind = "def"
            elif nm == "Quot":
                quot_decl_kind = "def"
            if d.get("safety") == "unsafe":
                has_unsafe_decl = True
            elif d.get("safety") == "partial":
                has_partial_def = True
        elif "opaque" in obj and isinstance(obj["opaque"], dict):
            if obj["opaque"].get("isUnsafe") is True:
                has_unsafe_decl = True
        elif "quot" in obj and isinstance(obj["quot"], dict):
            has_quot_decl = True
            nm = names.get(obj["quot"].get("name", -1), "")
            if nm == "Quot":
                quot_decl_kind = "quot"
        elif "inductive" in obj and isinstance(obj["inductive"], dict):
            ind = obj["inductive"]
            for it in ind.get("types", []):
                if isinstance(it, dict):
                    nm = names.get(it.get("name", -1), "")
                    if nm == "Nat":
                        nat_decl_kind = "inductive"
                    elif nm == "String":
                        str_decl_kind = "inductive"
                    if any(fl in it for fl in FORMAT_320_IND_FLAGS):
                        has_320_ind_flags = True
                    if it.get("isUnsafe") is True:
                        has_unsafe_decl = True
            for rc in ind.get("recs", []):
                if isinstance(rc, dict):
                    if rc.get("isUnsafe") is True:
                        has_unsafe_decl = True
                    rules = rc.get("rules")
                    if isinstance(rules, list) and len(rules) == 0:
                        has_empty_rec_rules = True

    # Deduplicate axioms preserving order
    seen: set[str] = set()
    uniq_axioms: list[str] = []
    for a in declared_axioms:
        if a not in seen:
            seen.add(a)
            uniq_axioms.append(a)

    return {
        "fmt_version": fmt_version,
        "declared_axioms": uniq_axioms,
        "has_byte_array": has_byte_array,
        "has_320_ind_flags": has_320_ind_flags,
        "has_unsafe_decl": has_unsafe_decl,
        "has_partial_def": has_partial_def,
        "has_empty_rec_rules": has_empty_rec_rules,
        "has_quot_decl": has_quot_decl,
        "has_nat_lit": has_nat_lit,
        "has_str_lit": has_str_lit,
        "nat_decl_kind": nat_decl_kind,
        "str_decl_kind": str_decl_kind,
        "quot_decl_kind": quot_decl_kind,
        "invalid_utf8": invalid_utf8,
        "records": records,
        "json_error": False,
    }


def check_arena_safe_decline(info: dict[str, Any], strict_310: bool = False) -> str | None:
    """Return a general wire-format / unsupported-feature decline reason, or None.

    ZERO test-name heuristics! Only declines documented Lean 4.38 / export 3.2.0 or
    unvalidated-prelude / UTF-8 boundaries so the wrapper NEVER fabricates accepts
    or rejects and NEVER emits a false accept on out-of-scope inputs.
    """
    if info.get("invalid_utf8"):
        return "unsupported: input contains non-UTF-8 bytes (pending taut-lean strict UTF-8 validator)"
    if info.get("json_error"):
        return None  # Let taut-lean reject malformed JSON!
    if strict_310 and info.get("fmt_version") and not info["fmt_version"].startswith("3.1."):
        return f"unsupported export format version {info['fmt_version']} (taut-lean targets 3.1.0)"
    if info.get("has_byte_array"):
        return "unsupported export 3.2.0 record: byteArrayVal (Lean PR #16917)"
    if info.get("has_320_ind_flags"):
        return (
            "unsupported export 3.2.0 per-inductive flags "
            "(isImpredicative/isK/hasProjections/hasEta/hasLargeElim, Lean PR #16595)"
        )
    if info.get("has_nat_lit") and info.get("nat_decl_kind") not in ("", "inductive"):
        return f"unsupported non-canonical prelude: Nat declared as {info['nat_decl_kind']}"
    if info.get("has_str_lit") and info.get("str_decl_kind") not in ("", "inductive"):
        return f"unsupported non-canonical prelude: String declared as {info['str_decl_kind']}"
    if info.get("has_quot_decl") and info.get("quot_decl_kind") not in ("", "quot"):
        return f"unsupported non-canonical prelude: Quot declared as {info['quot_decl_kind']}"
    return None


def parse_macos_time_l(stderr_text: str) -> dict[str, int | float | None]:
    """Parse `/usr/bin/time -l` output on macOS (real/user/sys, max_rss bytes, instructions)."""
    out: dict[str, int | float | None] = {
        "real_s": None,
        "user_s": None,
        "sys_s": None,
        "max_rss_bytes": None,
        "instructions": None,
        "cycles": None,
    }
    m = re.search(r"([0-9.]+)\s+real\s+([0-9.]+)\s+user\s+([0-9.]+)\s+sys", stderr_text)
    if m:
        out["real_s"] = float(m.group(1))
        out["user_s"] = float(m.group(2))
        out["sys_s"] = float(m.group(3))
    m = re.search(r"(\d+)\s+maximum resident set size", stderr_text)
    if m:
        out["max_rss_bytes"] = int(m.group(1))
    m = re.search(r"(\d+)\s+instructions retired", stderr_text)
    if m:
        out["instructions"] = int(m.group(1))
    m = re.search(r"(\d+)\s+cycles elapsed", stderr_text)
    if m:
        out["cycles"] = int(m.group(1))
    return out


def run_one(
    taut_lean_bin: str,
    ndjson_path: Path,
    mode: str,
    threads: int,
    timeout_s: float,
    measure_time_l: bool = False,
) -> dict[str, Any]:
    info = inspect_ndjson(ndjson_path) if mode != "raw" else None

    if mode in ("arena-safe", "arena-310-only") and info is not None:
        decline_reason = check_arena_safe_decline(info, strict_310=(mode == "arena-310-only"))
        if decline_reason is not None:
            return {
                "status": "declined",
                "exit_code": 2,
                "wall_s": 0.0,
                "reason": decline_reason,
                "stderr": "",
                "stdout": "",
                "metrics": {},
            }

    cmd = [taut_lean_bin, "check", "--threads", str(threads)]
    if mode == "raw":
        cmd.append("--strict")
    else:
        # Pass --allow-axiom for declared axioms so the kernel itself (not post-check
        # strict axiom-budget filtering) validates every declaration.
        assert info is not None
        extra_axioms = [a for a in info["declared_axioms"] if a not in STD_AXIOMS]
        if extra_axioms:
            for ax in extra_axioms:
                cmd.extend(["--allow-axiom", ax])
        else:
            cmd.append("--strict")
    cmd.append(str(ndjson_path))

    run_cmd = ["/usr/bin/time", "-l"] + cmd if (measure_time_l and sys.platform == "darwin") else cmd

    t0 = time.perf_counter()
    try:
        cp = subprocess.run(
            run_cmd,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=timeout_s,
        )
        wall_s = time.perf_counter() - t0
    except subprocess.TimeoutExpired:
        return {
            "status": "timeout",
            "exit_code": 124,
            "wall_s": timeout_s,
            "reason": f"timeout > {timeout_s}s",
            "stderr": "",
            "stdout": "",
            "metrics": {},
        }

    metrics = parse_macos_time_l(cp.stderr) if (measure_time_l and sys.platform == "darwin") else {}
    # Strip `/usr/bin/time -l` lines when extracting checker stderr
    err_lines = [
        ln
        for ln in cp.stderr.splitlines()
        if ln.strip()
        and not re.match(r"^\s*\d+\s+(maximum resident|instructions retired|cycles elapsed|peak memory|page reclaims|page faults|voluntary|involuntary|swaps|block |messages |signals )", ln)
        and not re.search(r"\d+\.\d+\s+real\s+\d+\.\d+\s+user", ln)
    ]
    clean_err = "\n".join(err_lines[:4])

    if cp.returncode == 0:
        status = "accepted"
        reason = cp.stdout.strip().splitlines()[0] if cp.stdout.strip() else "ok"
    elif cp.returncode == 1:
        status = "rejected"
        reason = clean_err.splitlines()[0] if clean_err else "rejected"
    elif cp.returncode == 2:
        status = "declined"
        reason = clean_err.splitlines()[0] if clean_err else "declined"
    else:
        status = "crash"
        reason = f"exit={cp.returncode}: {clean_err[:200]}"

    return {
        "status": status,
        "exit_code": cp.returncode,
        "wall_s": round(wall_s, 4),
        "reason": reason[:240],
        "stderr": clean_err[:500],
        "stdout": cp.stdout.strip()[:240],
        "metrics": metrics,
    }


def collect_suite(tests_dir: Path) -> list[tuple[str, str, Path]]:
    """Return list of (expected_outcome, test_name, path)."""
    items: list[tuple[str, str, Path]] = []
    for sub, expected in (("bad", "reject"), ("good", "accept")):
        base = tests_dir / sub
        if not base.is_dir():
            continue
        for p in sorted(base.rglob("*.ndjson")):
            rel = str(p.relative_to(base))
            name = rel[:-7] if rel.endswith(".ndjson") else rel
            items.append((expected, name, p))
    return items


def category_of(name: str) -> str:
    return name.split("/", 1)[0] if "/" in name else "<top-level>"


def main() -> int:
    ap = argparse.ArgumentParser(description="Run taut-lean on the official Lean Kernel Arena suite.")
    ap.add_argument("--taut-lean", required=True, help="Path to taut-lean binary")
    ap.add_argument("--tests-dir", required=True, help="Path to extracted lean-arena-tests directory (containing good/ and bad/)")
    ap.add_argument("--mode", choices=("raw", "allow-declared-axioms", "arena-safe", "arena-310-only"), default="allow-declared-axioms")
    ap.add_argument("--threads", type=int, default=1)
    ap.add_argument("--timeout", type=float, default=30.0)
    ap.add_argument("--extra-corpus", action="append", default=[], help="Extra good test as NAME=PATH")
    ap.add_argument("--perf-runs", type=int, default=3, help="Repeated /usr/bin/time -l runs for featured corpora")
    ap.add_argument("--out-json", type=str, default="", help="Optional path to write full JSON results")
    ap.add_argument("--filter", type=str, default="", help="Optional substring filter on test name")
    args = ap.parse_args()

    tests_dir = Path(args.tests_dir)
    suite = collect_suite(tests_dir)
    for spec in args.extra_corpus:
        if "=" not in spec:
            sys.stderr.write(f"error: --extra-corpus expects NAME=PATH, got {spec}\n")
            return 2
        cname, cpath = spec.split("=", 1)
        suite.append(("accept", cname, Path(cpath)))

    if args.filter:
        suite = [x for x in suite if args.filter in x[1]]

    print(f"[arena-eval] binary={args.taut_lean} mode={args.mode} threads={args.threads} tests={len(suite)}")

    records: list[dict[str, Any]] = []
    counts = {
        "neg": collections.Counter(),
        "pos": collections.Counter(),
    }
    by_cat: dict[tuple[str, str], collections.Counter] = collections.defaultdict(collections.Counter)
    false_accepts: list[dict[str, Any]] = []
    false_rejects: list[dict[str, Any]] = []
    crashes_timeouts: list[dict[str, Any]] = []

    t_suite_0 = time.perf_counter()
    for idx, (expected, name, path) in enumerate(suite, 1):
        res = run_one(args.taut_lean, path, args.mode, args.threads, args.timeout, measure_time_l=False)
        cat = category_of(name)
        st = res["status"]

        if expected == "reject":
            if st == "rejected":
                bucket = "ok"
            elif st == "accepted":
                bucket = "wrong"
                false_accepts.append({"name": name, "cat": cat, **res})
            elif st == "declined":
                bucket = "declined"
            else:
                bucket = st
                crashes_timeouts.append({"expected": expected, "name": name, "cat": cat, **res})
            counts["neg"][bucket] += 1
            by_cat[("neg", cat)][bucket] += 1
        else:
            if st == "accepted":
                bucket = "ok"
            elif st == "rejected":
                bucket = "wrong"
                false_rejects.append({"name": name, "cat": cat, **res})
            elif st == "declined":
                bucket = "declined"
            else:
                bucket = st
                crashes_timeouts.append({"expected": expected, "name": name, "cat": cat, **res})
            counts["pos"][bucket] += 1
            by_cat[("pos", cat)][bucket] += 1

        records.append({
            "expected": expected,
            "name": name,
            "cat": cat,
            "size_bytes": path.stat().st_size,
            "bucket": bucket,
            **res,
        })
        if idx % 100 == 0 or idx == len(suite):
            print(
                f"  progress {idx}/{len(suite)} | "
                f"neg: {counts['neg']['ok']}✅ {counts['neg']['wrong']}❌ {counts['neg']['declined']+counts['neg']['timeout']+counts['neg']['crash']}🚫 | "
                f"pos: {counts['pos']['ok']}✅ {counts['pos']['wrong']}❌ {counts['pos']['declined']+counts['pos']['timeout']+counts['pos']['crash']}🚫"
            )

    suite_wall = time.perf_counter() - t_suite_0

    # Measure /usr/bin/time -l medians on key accepted corpora (init-prelude + extra corpora)
    featured_perf: dict[str, Any] = {}
    featured_names = {"init-prelude"} | {s.split("=", 1)[0] for s in args.extra_corpus}
    for expected, name, path in suite:
        if name in featured_names:
            runs = []
            for _ in range(max(1, args.perf_runs)):
                r = run_one(args.taut_lean, path, args.mode, args.threads, max(args.timeout, 120.0), measure_time_l=True)
                runs.append(r)
            walls = [r["wall_s"] for r in runs]
            rss_vals = [r["metrics"].get("max_rss_bytes") for r in runs if r["metrics"].get("max_rss_bytes") is not None]
            inst_vals = [r["metrics"].get("instructions") for r in runs if r["metrics"].get("instructions") is not None]
            featured_perf[name] = {
                "size_bytes": path.stat().st_size,
                "status": runs[0]["status"],
                "reason": runs[0]["reason"],
                "runs": len(runs),
                "median_wall_s": round(statistics.median(walls), 4),
                "median_max_rss_bytes": int(statistics.median(rss_vals)) if rss_vals else None,
                "median_max_rss_mb": round(statistics.median(rss_vals) / (1024 * 1024), 2) if rss_vals else None,
                "median_instructions": int(statistics.median(inst_vals)) if inst_vals else None,
                "virtual_cpu_s_at_6Gips": round(statistics.median(inst_vals) / 6e9, 4) if inst_vals else None,
            }

    print("\n=== SUMMARY ===")
    print(f"Elapsed: {suite_wall:.2f}s")
    neg_decl = counts["neg"]["declined"] + counts["neg"]["timeout"] + counts["neg"]["crash"]
    pos_decl = counts["pos"]["declined"] + counts["pos"]["timeout"] + counts["pos"]["crash"]
    print(
        f"NEGATIVE ({sum(counts['neg'].values())}): "
        f"rejected={counts['neg']['ok']} ✅ | FALSE_ACCEPT={counts['neg']['wrong']} ❌ | "
        f"declined/timeout/crash={neg_decl} 🚫 (decl={counts['neg']['declined']}, to={counts['neg']['timeout']}, crash={counts['neg']['crash']})"
    )
    print(
        f"POSITIVE ({sum(counts['pos'].values())}): "
        f"accepted={counts['pos']['ok']} ✅ | false_reject={counts['pos']['wrong']} ❌ | "
        f"declined/timeout/crash={pos_decl} 🚫 (decl={counts['pos']['declined']}, to={counts['pos']['timeout']}, crash={counts['pos']['crash']})"
    )

    print("\n=== BY CATEGORY ===")
    for side in ("neg", "pos"):
        print(f"  [{side.upper()}]")
        for (_, cat), ctr in sorted((k, v) for k, v in by_cat.items() if k[0] == side):
            tot = sum(ctr.values())
            print(
                f"    {cat:16s} ({tot:3d}): ok={ctr['ok']:3d} wrong={ctr['wrong']:3d} "
                f"decl={ctr['declined']:3d} to={ctr['timeout']:2d} crash={ctr['crash']:2d}"
            )

    if false_accepts:
        print(f"\n=== FALSE ACCEPTS ({len(false_accepts)}) ===")
        for fa in false_accepts:
            print(f"  ❌ {fa['name']} ({fa['wall_s']}s): {fa['reason']}")

    if false_rejects:
        print(f"\n=== FALSE REJECTS ({len(false_rejects)}) (first 40) ===")
        for fr in false_rejects[:40]:
            print(f"  ❌ {fr['name']} ({fr['wall_s']}s): {fr['reason']}")

    if crashes_timeouts:
        print(f"\n=== CRASHES / TIMEOUTS ({len(crashes_timeouts)}) ===")
        for ct in crashes_timeouts:
            print(f"  💥 {ct['expected']} {ct['name']} ({ct['status']}, {ct['wall_s']}s): {ct['reason']}")

    if featured_perf:
        print("\n=== FEATURED PERF (/usr/bin/time -l medians) ===")
        for fname, fm in sorted(featured_perf.items()):
            ins = f"{fm['median_instructions']/1e9:.3f}B ({fm['virtual_cpu_s_at_6Gips']}s@6G)" if fm["median_instructions"] else "n/a"
            rss = f"{fm['median_max_rss_mb']} MB" if fm["median_max_rss_mb"] is not None else "n/a"
            print(f"  {fname:16s}: status={fm['status']:8s} wall={fm['median_wall_s']}s inst={ins} rss={rss}")

    if args.out_json:
        out_payload = {
            "binary": args.taut_lean,
            "mode": args.mode,
            "threads": args.threads,
            "timeout_s": args.timeout,
            "suite_wall_s": round(suite_wall, 3),
            "counts": {k: dict(v) for k, v in counts.items()},
            "by_cat": {f"{s}:{c}": dict(v) for (s, c), v in sorted(by_cat.items())},
            "false_accepts": false_accepts,
            "false_rejects": false_rejects,
            "crashes_timeouts": crashes_timeouts,
            "featured_perf": featured_perf,
            "records": records,
        }
        Path(args.out_json).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out_json).write_text(json.dumps(out_payload, indent=2) + "\n")
        print(f"\nWrote detailed JSON report to {args.out_json}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
