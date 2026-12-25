#!/usr/bin/env python3
"""Strict IEEE-754 8-Workload Benchmark Suite: Pivot (-O3, Kova JIT) vs CPython 3.14t (Free-Threaded).

Zero benchmark-specific hacks (`A-01` / `A-01b`): identical unmodified Python 3.14 source runs on
both runtimes, with bit-exact IEEE-754 hex / SHA-256 output verification, 5-run median wall-clock
timing, per-workload macOS peak RSS (`/usr/bin/time -l`), and Pivot `--jit-stats` diagnostics.
"""

import os
import re
import statistics
import subprocess
import sys
import tempfile

WORKLOADS = [
    (
        "matmul_64",
        """
import struct, time

def matmul(a, b, c, n):
    for i in range(n):
        row = i * n
        for k in range(n):
            aik = a[row + k]
            brow = k * n
            for j in range(n):
                c[row + j] = c[row + j] + aik * b[brow + j]
    return c

N = 64
A = [((i * 7 + 3) % 13 - 6) * 0.1 for i in range(N * N)]
B = [((i * 11 + 5) % 17 - 8) * 0.1 for i in range(N * N)]

_ = matmul(A, B, [0.0] * (N * N), N)

REPS = 5
t0 = time.perf_counter()
last_c = None
for _ in range(REPS):
    c = [0.0] * (N * N)
    last_c = matmul(A, B, c, N)
t1 = time.perf_counter()

s = 0.0
for x in last_c:
    s = s + x
sig = (
    struct.pack(">d", s).hex()
    + ":"
    + struct.pack(">d", last_c[0]).hex()
    + ":"
    + struct.pack(">d", last_c[N * N // 2]).hex()
    + ":"
    + struct.pack(">d", last_c[-1]).hex()
)
print(f"BENCH RESULT={sig} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "saxpy_f32",
        """
import array, hashlib, struct, time

def saxpy_f32(a, x, y, n):
    for i in range(n):
        y[i] = a * x[i] + y[i]
    return y

N = 200000
X = array.array("f", [((i * 13 + 7) % 97 - 48) * 0.03125 for i in range(N)])
Y0 = array.array("f", [((i * 17 + 5) % 89 - 44) * 0.0625 for i in range(N)])
A = 1.375

yw = array.array("f", Y0)
saxpy_f32(A, X, yw, N)

REPS = 10
y = array.array("f", Y0)
t0 = time.perf_counter()
for _ in range(REPS):
    saxpy_f32(A, X, y, N)
t1 = time.perf_counter()

digest = hashlib.sha256(y.tobytes()).hexdigest()[:24]
sig = f"{digest}:{struct.pack('>f', y[0]).hex()}:{struct.pack('>f', y[-1]).hex()}"
print(f"BENCH RESULT={sig} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "nbody_128",
        """
import math, struct, time

def init_bodies(n):
    xs, ys, zs = [], [], []
    vxs, vys, vzs, ms = [], [], [], []
    for i in range(n):
        angle = i * 0.6180339887498949
        r = 1.0 + (i % 16) * 0.5
        xs.append(r * math.cos(angle))
        ys.append(r * math.sin(angle))
        zs.append(((i % 7) - 3) * 0.25)
        vxs.append(-0.01 * math.sin(angle))
        vys.append(0.01 * math.cos(angle))
        vzs.append(0.001 * ((i % 5) - 2))
        ms.append(0.01 + (i % 11) * 0.003)
    return xs, ys, zs, vxs, vys, vzs, ms

def nbody_steps(xs, ys, zs, vxs, vys, vzs, ms, n, steps, dt):
    eps = 0.01
    for _ in range(steps):
        for i in range(n):
            xi = xs[i]
            yi = ys[i]
            zi = zs[i]
            mi = ms[i]
            for j in range(i + 1, n):
                dx = xi - xs[j]
                dy = yi - ys[j]
                dz = zi - zs[j]
                d2 = dx * dx + dy * dy + dz * dz + eps
                mag = dt / (d2 * math.sqrt(d2))
                mj = ms[j]
                vxs[i] = vxs[i] - dx * mj * mag
                vys[i] = vys[i] - dy * mj * mag
                vzs[i] = vzs[i] - dz * mj * mag
                vxs[j] = vxs[j] + dx * mi * mag
                vys[j] = vys[j] + dy * mi * mag
                vzs[j] = vzs[j] + dz * mi * mag
        for i in range(n):
            xs[i] = xs[i] + dt * vxs[i]
            ys[i] = ys[i] + dt * vys[i]
            zs[i] = zs[i] + dt * vzs[i]
    s = 0.0
    for i in range(n):
        s = s + xs[i] + ys[i] + zs[i] + vxs[i] + vys[i] + vzs[i]
    return s

N = 128
w = init_bodies(N)
_ = nbody_steps(w[0], w[1], w[2], w[3], w[4], w[5], w[6], N, 2, 0.01)

b = init_bodies(N)
t0 = time.perf_counter()
res = nbody_steps(b[0], b[1], b[2], b[3], b[4], b[5], b[6], N, 40, 0.01)
t1 = time.perf_counter()

sig = (
    struct.pack(">d", res).hex()
    + ":"
    + struct.pack(">d", b[0][0]).hex()
    + ":"
    + struct.pack(">d", b[1][-1]).hex()
)
print(f"BENCH RESULT={sig} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "dot_array_d",
        """
import array, struct, time

def dot_array(a, b, n):
    acc = 0.0
    for i in range(n):
        acc = acc + a[i] * b[i]
    return acc

N = 200000
A = array.array("d", [((i * 11 + 3) % 101 - 50) * 0.1 for i in range(N)])
B = array.array("d", [((i * 19 + 7) % 97 - 48) * 0.1 for i in range(N)])

_ = dot_array(A, B, N)

REPS = 10
t0 = time.perf_counter()
tot = 0.0
for _ in range(REPS):
    tot = tot + dot_array(A, B, N)
t1 = time.perf_counter()

sig = struct.pack(">d", tot).hex()
print(f"BENCH RESULT={sig} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "sieve_bytearray_200k",
        """
import hashlib, time

def sieve(n):
    flags = bytearray(b"\\x01") * n
    flags[0] = 0
    flags[1] = 0
    p = 2
    while p * p < n:
        if flags[p]:
            m = p * p
            while m < n:
                flags[m] = 0
                m += p
        p += 1
    return flags

N = 200000
_ = sieve(2000)

REPS = 10
t0 = time.perf_counter()
res = None
for _ in range(REPS):
    res = sieve(N)
t1 = time.perf_counter()

cnt = sum(res)
digest = hashlib.sha256(bytes(res)).hexdigest()[:24]
print(f"BENCH RESULT={cnt}:{digest} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "list.sort",
        """
import time

def make_data(n):
    x = 123456789
    out = [0] * n
    for i in range(n):
        x = (x * 1103515245 + 12345) & 0x7FFFFFFF
        out[i] = x
    return out

N = 100000
BASE = make_data(N)

w = BASE.copy()
w.sort()

REPS = 5
t0 = time.perf_counter()
last = None
for _ in range(REPS):
    xs = BASE.copy()
    xs.sort()
    last = xs
t1 = time.perf_counter()

chk = 0
for i in range(0, N, 997):
    chk = (chk * 131 + last[i]) & 0xFFFFFFFFFFFF
sig = f"{last[0]}:{last[N // 2]}:{last[-1]}:{chk}"
print(f"BENCH RESULT={sig} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "str.split",
        """
import time

WORDS = [
    "alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta",
    "iota", "kappa", "lambda", "mu", "nu", "xi", "omicron", "pi",
]
TOKENS = [WORDS[(i * 7 + 3) % len(WORDS)] + str(i % 97) for i in range(200000)]
DOC = " ".join(TOKENS)

def run_split(doc):
    parts = doc.split()
    return len(parts), len(parts[0]), len(parts[-1])

_ = run_split(DOC)

REPS = 5
t0 = time.perf_counter()
total_n = 0
first_l = 0
last_l = 0
for _ in range(REPS):
    n, fl, ll = run_split(DOC)
    total_n += n
    first_l = fl
    last_l = ll
t1 = time.perf_counter()

print(f"BENCH RESULT={total_n}:{first_l}:{last_l} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
    (
        "json.dumps",
        """
import hashlib, json, time

DATA = {
    "meta": {"version": 314, "strict_ieee": True, "note": None, "tag": 'a"b\\\\c'},
    "items": [
        {
            "id": i,
            "name": f"item_{i}",
            "active": (i % 2 == 0),
            "score": ((i * 13 + 7) % 97) * 0.25,
            "tags": ["k" + str(i % 5), "v" + str(i % 7)],
        }
        for i in range(2000)
    ],
}

_ = json.dumps(DATA)

REPS = 5
t0 = time.perf_counter()
last_s = ""
for _ in range(REPS):
    last_s = json.dumps(DATA)
t1 = time.perf_counter()

digest = hashlib.sha256(last_s.encode("utf-8")).hexdigest()[:24]
print(f"BENCH RESULT={len(last_s)}:{digest} MS={(t1 - t0) * 1000.0:.4f}")
""",
    ),
]


def run_timed(cmd, script_path):
    p = subprocess.run(
        ["/usr/bin/time", "-l", *cmd, script_path],
        capture_output=True,
        text=True,
        check=True,
    )
    m_res = re.search(r"BENCH RESULT=(\S+) MS=([0-9.]+)", p.stdout)
    if not m_res:
        raise RuntimeError(f"Missing BENCH line for {cmd}: stdout={p.stdout!r} stderr={p.stderr!r}")
    m_rss = re.search(r"(\d+)\s+maximum resident set size", p.stderr)
    rss_bytes = int(m_rss.group(1)) if m_rss else 0
    return m_res.group(1), float(m_res.group(2)), rss_bytes / (1024.0 * 1024.0)


def main():
    pivot_bin = sys.argv[1] if len(sys.argv) > 1 else "./pivot"
    cpython_bin = sys.argv[2] if len(sys.argv) > 2 else "/Users/lijie/.local/bin/python3.14t"
    runs = int(sys.argv[3]) if len(sys.argv) > 3 else 5
    v_piv = subprocess.check_output([pivot_bin, "--version"], text=True).strip()
    v_cpy = subprocess.check_output([cpython_bin, "--version"], text=True).strip()
    piv_bytes = os.path.getsize(pivot_bin)
    print(f"Pivot   : {v_piv} ({piv_bytes:,} bytes = {piv_bytes / (1024*1024):.2f} MiB)")
    print(f"CPython : {v_cpy} ({cpython_bin})")
    print(f"Trials  : {runs} runs per runtime (median wall-clock ms, peak RSS via `/usr/bin/time -l`)\n")
    print("| Workload | CPython 3.14t (ms) | Pivot JIT (ms) | Pivot `--no-jit` (ms) | Speedup (`CPy/Pivot`) | CPython RSS (MiB) | Pivot RSS (MiB) | Strict-IEEE Parity | Pivot JIT Stats |")
    print("| :--- | ---: | ---: | ---: | ---: | ---: | ---: | :--- | :--- |")
    all_exact = True
    with tempfile.TemporaryDirectory(prefix="pivot_ieee8_") as td:
        for name, code in WORKLOADS:
            sp = os.path.join(td, f"{name}.py")
            with open(sp, "w", encoding="utf-8") as f:
                f.write(code.lstrip())
            cpy_ms, cpy_rss, cpy_res = [], [], ""
            piv_ms, piv_rss, piv_res = [], [], ""
            for _ in range(runs):
                r, ms, rss = run_timed([cpython_bin], sp)
                cpy_res, cpy_ms, cpy_rss = r, cpy_ms + [ms], cpy_rss + [rss]
            for _ in range(runs):
                r, ms, rss = run_timed([pivot_bin], sp)
                piv_res, piv_ms, piv_rss = r, piv_ms + [ms], piv_rss + [rss]
            nojit_res, nojit_ms, _ = run_timed([pivot_bin, "--no-jit"], sp)
            jp = subprocess.run([pivot_bin, "--jit-stats", sp], capture_output=True, text=True, check=True)
            jit_line = next((ln.strip() for ln in jp.stderr.splitlines() if "[pivot-jit]" in ln), "")
            m_st = re.search(r"compiled_fns=(\d+).*compile_fails=(\d+).*jit_calls=(\d+).*jit_deopts=(\d+)", jit_line)
            jit_disp = f"fns={m_st.group(1)} fail={m_st.group(2)} calls={m_st.group(3)} deopt={m_st.group(4)}" if m_st else jit_line[:60]
            med_cpy, med_piv = statistics.median(cpy_ms), statistics.median(piv_ms)
            ratio = med_cpy / med_piv if med_piv > 0 else 0.0
            exact = (cpy_res == piv_res) and (piv_res == nojit_res)
            if not exact:
                all_exact = False
            print(f"| `{name}` | {med_cpy:.2f} | {med_piv:.2f} | {nojit_ms:.2f} | **{ratio:.2f}x** | {statistics.median(cpy_rss):.1f} | {statistics.median(piv_rss):.1f} | {'EXACT' if exact else 'MISMATCH'} | `{jit_disp}` |")
    if not all_exact:
        sys.exit(1)


if __name__ == "__main__":
    main()
