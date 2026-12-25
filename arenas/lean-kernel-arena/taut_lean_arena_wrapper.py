#!/usr/bin/env python3
"""Fail-closed Lean Kernel Arena (`lka.py`) protocol wrapper for `taut-lean`.

Implements the official Lean Kernel Arena exit-code contract:
  0 = Proof accepted (valid)
  1 = Proof rejected (invalid)
  2 = Declined (unsupported export format / feature — never a false accept!)

Usage (matches `checkers/<name>.yaml` `run:` contract):
  TAUT_LEAN_BIN=/path/to/taut-lean TAUT_LEAN_THREADS=4 \
    python3 taut_lean_arena_wrapper.py "$IN"
"""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

from run_arena_eval import STD_AXIOMS, check_arena_safe_decline, inspect_ndjson


def main() -> int:
    if len(sys.argv) < 2:
        sys.stderr.write("usage: taut_lean_arena_wrapper.py [--strict-310] <input.ndjson>\n")
        return 2

    strict_310 = False
    args = sys.argv[1:]
    if args[0] == "--strict-310":
        strict_310 = True
        args = args[1:]
    if not args:
        sys.stderr.write("error: missing <input.ndjson>\n")
        return 2

    ndjson_path = Path(args[0])
    if not ndjson_path.is_file():
        sys.stderr.write(f"error: input file not found: {ndjson_path}\n")
        return 2

    taut_lean_bin = os.environ.get("TAUT_LEAN_BIN", "taut-lean")
    threads = os.environ.get("TAUT_LEAN_THREADS", "1")

    info = inspect_ndjson(ndjson_path)
    decline_reason = check_arena_safe_decline(info, strict_310=strict_310)
    if decline_reason is not None:
        sys.stderr.write(f"DECLINED: {decline_reason}\n")
        return 2

    cmd = [taut_lean_bin, "check", "--threads", str(threads)]
    extra_axioms = [a for a in info["declared_axioms"] if a not in STD_AXIOMS]
    if extra_axioms:
        for ax in extra_axioms:
            cmd.extend(["--allow-axiom", ax])
    else:
        cmd.append("--strict")
    cmd.append(str(ndjson_path))

    cp = subprocess.run(cmd)
    if cp.returncode in (0, 1, 2):
        return cp.returncode
    return 3


if __name__ == "__main__":
    sys.exit(main())
