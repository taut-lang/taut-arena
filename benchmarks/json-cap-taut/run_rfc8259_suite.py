#!/usr/bin/env python3
"""Strict RFC 8259 JSONTestSuite (318 files) + bit-exact canonical value verification.

Mirrors `zerosize-dev/cap/tests/run_suite.py`:
  - `y_*` files MUST be accepted (exit 0) AND match Python `json` values bit-for-bit
    (exact UTF-8 hex strings, exact i64/u64 ints, exact IEEE-754 double hex bits)
  - `n_*` files MUST be rejected (exit 1)
  - `i_*` files (implementation-defined) may accept or reject (never crash!)
  - Extra corpora (`twitter.json`, `canada.json`, `citm_catalog.json`) MUST accept
    and match Python `json` bit-for-bit!
"""
import argparse
import json
import os
import struct
import subprocess
import sys


class Pairs(list):
    pass


class Num(str):
    pass


def _num_int(s: str) -> Num:
    v = int(s)
    if -(1 << 63) <= v < (1 << 64):
        return Num(f"i{v}")
    return Num("d%016x" % struct.unpack("<Q", struct.pack("<d", float(s)))[0])


def _num_float(s: str) -> Num:
    return Num("d%016x" % struct.unpack("<Q", struct.pack("<d", float(s)))[0])


def _dump_val(v, out: list[str]) -> None:
    if isinstance(v, Pairs):
        out.append("{")
        for k, (key, val) in enumerate(v):
            if k:
                out.append(",")
            _dump_val(key, out)
            out.append(":")
            _dump_val(val, out)
        out.append("}")
    elif isinstance(v, list):
        out.append("[")
        for k, x in enumerate(v):
            if k:
                out.append(",")
            _dump_val(x, out)
        out.append("]")
    elif isinstance(v, Num):
        out.append(v)
    elif isinstance(v, str):
        out.append('"' + v.encode("utf-8").hex() + '"')
    elif v is True:
        out.append("t")
    elif v is False:
        out.append("f")
    elif v is None:
        out.append("n")
    else:
        out.append(str(v))


def canonical_dump(path: str) -> bytes | None:
    try:
        data = open(path, "rb").read().decode("utf-8")
        v = json.loads(
            data,
            object_pairs_hook=Pairs,
            parse_int=_num_int,
            parse_float=_num_float,
            parse_constant=lambda c: (_ for _ in ()).throw(ValueError(c)),
        )
        out: list[str] = []
        _dump_val(v, out)
        return ("".join(out) + "\n").encode("utf-8")
    except Exception:
        return None


def run_parser(parser: str, path: str, dump: bool) -> tuple[int, bytes]:
    cmd = [parser, "check", path] + (["--dump"] if dump else [])
    r = subprocess.run(cmd, capture_output=True, timeout=60)
    return r.returncode, r.stdout


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("parser", help="Path to cap_bench binary")
    ap.add_argument("--suite-dir", default="/tmp/arena_track_c_refs/JSONTestSuite/test_parsing")
    ap.add_argument(
        "--extra",
        nargs="*",
        default=[
            "/tmp/arena_track_c_refs/cap/bench/data/twitter.json",
            "/tmp/arena_track_c_refs/cap/bench/data/canada.json",
            "/tmp/arena_track_c_refs/cap/bench/data/citm_catalog.json",
        ],
    )
    args = ap.parse_args()

    counts = {"y": [0, 0], "n": [0, 0], "i": [0, 0]}
    impl = {"accepted": 0, "rejected": 0}
    fails: list[str] = []
    vchecked = 0

    for name in sorted(os.listdir(args.suite_dir)):
        kind = name[0]
        if kind not in counts:
            continue
        path = os.path.join(args.suite_dir, name)
        code, out = run_parser(args.parser, path, dump=(kind == "y"))
        counts[kind][1] += 1
        if code not in (0, 1):
            fails.append(f"{name}: crashed/bad exit ({code})")
            continue
        if kind == "y":
            if code != 0:
                fails.append(f"{name}: rejected valid JSON")
                continue
            ref = canonical_dump(path)
            if ref is not None:
                vchecked += 1
                if out != ref:
                    fails.append(f"{name}: value mismatch\n  got ={out[:120]!r}\n  want={ref[:120]!r}")
                    continue
        elif kind == "n" and code != 1:
            fails.append(f"{name}: accepted invalid JSON")
            continue
        elif kind == "i":
            impl["accepted" if code == 0 else "rejected"] += 1
        counts[kind][0] += 1

    extra_ok = 0
    for path in args.extra:
        if not os.path.exists(path):
            continue
        code, out = run_parser(args.parser, path, dump=True)
        ref = canonical_dump(path)
        ok = code == 0 and ref is not None and out == ref
        if ok:
            extra_ok += 1
            print(f"extra {os.path.basename(path)}: OK (bit-exact match to Python json, {len(out)} bytes)")
        else:
            msg = f"extra {os.path.basename(path)}: FAIL (code={code}, got={len(out)}, want={len(ref) if ref else -1})"
            if ref and out:
                for k in range(min(len(out), len(ref))):
                    if out[k] != ref[k]:
                        msg += f"\n  first diff at byte {k}: got={out[max(0,k-24):k+40]!r} want={ref[max(0,k-24):k+40]!r}"
                        break
            print(msg)
            fails.append(msg)

    passed = sum(c[0] for c in counts.values())
    total = sum(c[1] for c in counts.values())
    print(f"y_ (must accept): {counts['y'][0]}/{counts['y'][1]}")
    print(f"n_ (must reject): {counts['n'][0]}/{counts['n'][1]}")
    print(f"i_ (either):      {counts['i'][0]}/{counts['i'][1]} (accepted {impl['accepted']}, rejected {impl['rejected']})")
    print(f"values compared bit-for-bit against Python json: {vchecked} y_ files + {extra_ok} extra corpora")
    print(f"TOTAL {passed}/{total} pass")
    for f in fails[:25]:
        print("FAIL:", f)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
