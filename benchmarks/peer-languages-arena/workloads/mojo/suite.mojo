# benchmarks/peer-languages-arena/workloads/mojo/suite.mojo
# Peer Languages Arena — Case 5 (Mojo 1.3.0, native Apple Silicon build)

from std.collections import Dict, List
from std.math import exp, round, sqrt
from std.sys import argv
from std.time import perf_counter_ns


def bench_sieve() -> Int64:
    comptime LIMIT = 5_000_000
    var checksum: Int64 = 0
    for _ in range(4):
        var is_prime = List[UInt8](length=LIMIT, fill=1)
        is_prime[0] = 0
        is_prime[1] = 0
        var p = 2
        while p * p < LIMIT:
            if is_prime[p] != 0:
                var m = p * p
                while m < LIMIT:
                    is_prime[m] = 0
                    m += p
            p += 1
        var count: Int64 = 0
        var s: Int64 = 0
        for i in range(LIMIT):
            if is_prime[i] != 0:
                count += 1
                s += Int64(i)
        checksum += count + s
    return checksum


def bench_sort() -> Int64:
    comptime N = 2_000_000
    var arr = List[Int64](capacity=N)
    var st: UInt64 = 42
    for _ in range(N):
        st = st * 6364136223846793005 + 1442695040888963407
        arr.append(Int64((st >> 17) & 0x7FFFFFFF))
    sort(arr)
    var h: Int64 = arr[0] + arr[N // 2] * 3 + arr[N - 1] * 7
    var i = 0
    while i < N:
        h += arr[i]
        i += 1024
    return h


struct TreeNode:
    var left: Int
    var right: Int

    def __init__(out self, left: Int, right: Int):
        self.left = left
        self.right = right


def build_tree_arena(mut nodes: List[TreeNode], depth: Int) -> Int:
    var idx = len(nodes)
    nodes.append(TreeNode(-1, -1))
    if depth > 0:
        var l = build_tree_arena(nodes, depth - 1)
        var r = build_tree_arena(nodes, depth - 1)
        nodes[idx].left = l
        nodes[idx].right = r
    return idx


def check_tree_arena(nodes: List[TreeNode], idx: Int) -> Int64:
    if nodes[idx].left < 0:
        return 1
    return 1 + check_tree_arena(nodes, nodes[idx].left) + check_tree_arena(nodes, nodes[idx].right)


def bench_binary_trees() -> Int64:
    comptime MIN_DEPTH = 4
    comptime MAX_DEPTH = 16
    var stretch_nodes = List[TreeNode]()
    var s_root = build_tree_arena(stretch_nodes, MAX_DEPTH + 1)
    var total: Int64 = check_tree_arena(stretch_nodes, s_root)

    var long_nodes = List[TreeNode]()
    var l_root = build_tree_arena(long_nodes, MAX_DEPTH)

    var d = MIN_DEPTH
    while d <= MAX_DEPTH:
        var iters = 1 << (MAX_DEPTH - d + MIN_DEPTH)
        for _ in range(iters):
            var tmp = List[TreeNode]()
            var r = build_tree_arena(tmp, d)
            total += check_tree_arena(tmp, r)
        d += 2
    total += check_tree_arena(long_nodes, l_root)
    return total


def xs32_next(mut s: UInt32) -> UInt32:
    var x = s
    x ^= x << 13
    x ^= x >> 17
    x ^= x << 5
    s = x
    return x


def xs_key(mut s: UInt32) -> Int64:
    var hi = UInt64(xs32_next(s))
    var lo = UInt64(xs32_next(s))
    return Int64(((hi << 32) | lo) & 0x7FFFFFFFFFFFFFFF)


def bench_hashmap() -> Int64:
    comptime N = 500_000
    var rng: UInt32 = 2463534242
    var keys = List[Int64](capacity=N)
    var m = Dict[Int64, Int64]()
    for _ in range(N):
        var k = xs_key(rng)
        keys.append(k)
        m[k] = k >> 40
    var hits: Int64 = 0
    var found: Int64 = 0
    for i in range(N):
        var k = keys[i]
        var opt = m.get(k)
        if opt:
            hits += 1
            found += opt.value()
        var opt2 = m.get(xs_key(rng))
        if opt2:
            hits += 1
            found += opt2.value()
    var idx = 0
    while idx < N:
        _ = m.pop(keys[idx], 0)
        idx += 2
    for i in range(N):
        var opt = m.get(keys[i])
        if opt:
            hits += 1
            found += opt.value()
    return hits * 1_000_000 + found


def bench_nbody() -> Int64:
    var pi: Float64 = 3.141592653589793
    var solar_mass: Float64 = 4.0 * pi * pi
    var dpy: Float64 = 365.24
    var x: List[Float64] = [0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01]
    var y: List[Float64] = [0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01]
    var z: List[Float64] = [0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01]
    var vx: List[Float64] = [0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy]
    var vy: List[Float64] = [0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy]
    var vz: List[Float64] = [0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy]
    var mass: List[Float64] = [solar_mass, 9.54791938424326609e-04 * solar_mass, 2.85885980666130812e-04 * solar_mass, 4.36624404335156298e-05 * solar_mass, 5.15138902046611451e-05 * solar_mass]
    var px: Float64 = 0.0
    var py: Float64 = 0.0
    var pz: Float64 = 0.0
    for i in range(5):
        px += vx[i] * mass[i]
        py += vy[i] * mass[i]
        pz += vz[i] * mass[i]
    vx[0] = -px / solar_mass
    vy[0] = -py / solar_mass
    vz[0] = -pz / solar_mass
    var dt: Float64 = 0.01
    for _ in range(2_000_000):
        for i in range(5):
            for j in range(i + 1, 5):
                var dx = x[i] - x[j]
                var dy = y[i] - y[j]
                var dz = z[i] - z[j]
                var dsq = dx * dx + dy * dy + dz * dz
                var mag = dt / (dsq * sqrt(dsq))
                vx[i] -= dx * mass[j] * mag
                vy[i] -= dy * mass[j] * mag
                vz[i] -= dz * mass[j] * mag
                vx[j] += dx * mass[i] * mag
                vy[j] += dy * mass[i] * mag
                vz[j] += dz * mass[i] * mag
        for i in range(5):
            x[i] += dt * vx[i]
            y[i] += dt * vy[i]
            z[i] += dt * vz[i]
    var e: Float64 = 0.0
    for i in range(5):
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i])
        for j in range(i + 1, 5):
            var dx = x[i] - x[j]
            var dy = y[i] - y[j]
            var dz = z[i] - z[j]
            e -= (mass[i] * mass[j]) / sqrt(dx * dx + dy * dy + dz * dz)
    return Int64(round(e * 1e9))


def eval_a(i: Int, j: Int) -> Float64:
    var ij = i + j
    return 1.0 / Float64(ij * (ij + 1) // 2 + i + 1)


def mul_av(n: Int, inp: List[Float64], mut out: List[Float64]):
    for i in range(n):
        var s: Float64 = 0.0
        for j in range(n):
            s += eval_a(i, j) * inp[j]
        out[i] = s


def mul_atv(n: Int, inp: List[Float64], mut out: List[Float64]):
    for i in range(n):
        var s: Float64 = 0.0
        for j in range(n):
            s += eval_a(j, i) * inp[j]
        out[i] = s


def bench_spectralnorm() -> Int64:
    comptime N = 2000
    var u = List[Float64](length=N, fill=1.0)
    var v = List[Float64](length=N, fill=0.0)
    var t = List[Float64](length=N, fill=0.0)
    for _ in range(10):
        mul_av(N, u, t)
        mul_atv(N, t, v)
        mul_av(N, v, t)
        mul_atv(N, t, u)
    var vbv: Float64 = 0.0
    var vv: Float64 = 0.0
    for i in range(N):
        vbv += u[i] * v[i]
        vv += v[i] * v[i]
    return Int64(round(sqrt(vbv / vv) * 1e9))


def mix64(x0: UInt64) -> UInt64:
    var x = x0
    x ^= x >> 30
    x *= 0xBF58476D1CE4E5B9
    x ^= x >> 27
    x *= 0x94D049BB133111EB
    x ^= x >> 31
    return x


def bench_ledger_verified() -> Int64:
    comptime ACCOUNTS = 4096
    comptime MAX_BAL: Int64 = 1_000_000_000_000
    comptime INIT_BAL: Int64 = 10_000_000
    comptime TXS = 4_000_000
    var bal = List[Int64](length=ACCOUNTS, fill=INIT_BAL)
    var frozen = List[UInt8](length=ACCOUNTS, fill=0)
    var rng: UInt64 = 0x9E3779B97F4A7C15
    var chain: UInt64 = 0x123456789ABCDEF0
    var accepted: Int64 = 0
    for i in range(TXS):
        rng ^= rng << 13
        rng ^= rng >> 7
        rng ^= rng << 17
        var op = rng % 100
        var from_id = Int((rng >> 8) & 4095)
        var to_id = Int((rng >> 20) & 4095)
        var amt = Int64(((rng >> 32) % 50000) + 1)
        if op < 92:
            if (
                from_id != to_id
                and frozen[from_id] == 0
                and frozen[to_id] == 0
                and bal[from_id] >= amt
                and bal[to_id] <= MAX_BAL - amt
            ):
                bal[from_id] -= amt
                bal[to_id] += amt
                accepted += 1
                var payload = UInt64(i) ^ (UInt64(from_id) << 12) ^ (UInt64(to_id) << 24) ^ UInt64(amt)
                chain = mix64(chain ^ payload)
        elif op < 96:
            frozen[from_id] = 1
        else:
            frozen[from_id] = 0
    var supply: Int64 = 0
    for i in range(ACCOUNTS):
        supply += bal[i]
    if supply != INIT_BAL * Int64(ACCOUNTS):
        return -1
    return Int64(chain & 0x7FFFFFFF) + accepted * 1000 + supply


def bench_matmul_f32() -> Int64:
    comptime N = 512
    comptime NN = N * N
    var a = List[Float32](length=NN, fill=Float32(0.0))
    var b = List[Float32](length=NN, fill=Float32(0.0))
    var c = List[Float32](length=NN, fill=Float32(0.0))
    for i in range(N):
        for k in range(N):
            a[i * N + k] = Float32(((i * 131 + k * 17) % 251) - 125) * Float32(0.004)
            b[i * N + k] = Float32(((i * 73 + k * 29) % 251) - 125) * Float32(0.004)
    for i in range(N):
        var row_off = i * N
        for k in range(N):
            var aik = a[row_off + k]
            var b_off = k * N
            for j in range(N):
                c[row_off + j] += aik * b[b_off + j]
    var score: Float64 = 0.0
    for i in range(N):
        var row_off = i * N
        var mx = c[row_off]
        for j in range(1, N):
            if c[row_off + j] > mx:
                mx = c[row_off + j]
        var denom: Float64 = 0.0
        for j in range(N):
            denom += exp(Float64(c[row_off + j] - mx))
        score += (Float64(c[row_off + i] - mx) + 10.0) / denom
    return Int64(round(score * 1000.0))


def print_result(name: String, chk: Int64, t0: Int, t1: Int):
    var ms = Float64(t1 - t0) * 1e-6
    print("WORKLOAD", name, "CHECKSUM=" + String(chk), "MS=" + String(ms))


def main():
    var args = argv()
    var w = String("all")
    if len(args) > 1:
        w = String(args[1])
    if w == "all" or w == "sieve":
        var t0 = perf_counter_ns(); var chk = bench_sieve(); print_result("sieve", chk, t0, perf_counter_ns())
    if w == "all" or w == "sort":
        var t0 = perf_counter_ns(); var chk = bench_sort(); print_result("sort", chk, t0, perf_counter_ns())
    if w == "all" or w == "binary_trees":
        var t0 = perf_counter_ns(); var chk = bench_binary_trees(); print_result("binary_trees", chk, t0, perf_counter_ns())
    if w == "all" or w == "hashmap":
        var t0 = perf_counter_ns(); var chk = bench_hashmap(); print_result("hashmap", chk, t0, perf_counter_ns())
    if w == "all" or w == "nbody":
        var t0 = perf_counter_ns(); var chk = bench_nbody(); print_result("nbody", chk, t0, perf_counter_ns())
    if w == "all" or w == "spectralnorm":
        var t0 = perf_counter_ns(); var chk = bench_spectralnorm(); print_result("spectralnorm", chk, t0, perf_counter_ns())
    if w == "all" or w == "ledger_verified":
        var t0 = perf_counter_ns(); var chk = bench_ledger_verified(); print_result("ledger_verified", chk, t0, perf_counter_ns())
    if w == "all" or w == "matmul_f32":
        var t0 = perf_counter_ns(); var chk = bench_matmul_f32(); print_result("matmul_f32", chk, t0, perf_counter_ns())
