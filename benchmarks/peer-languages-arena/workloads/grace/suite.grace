// benchmarks/peer-languages-arena/workloads/grace/suite.grace
// Peer Languages Arena — Case 5 Full 8-Kernel Suite (Grace v0.5.5, zero-hack fair play)

use std.collections.{HashMap}
use std.math
use std.sort
use std.str
use std.sys
use std.time

fn lshr64(x: i64, k: i64) -> i64 {
    if k <= 0 { return x }
    ((x >> 1) & 9223372036854775807) >> (k - 1)
}

fn u64_mod100(x: i64) -> i64 {
    if x >= 0 {
        x % 100
    } else {
        (((x & 9223372036854775807) % 100) + 8) % 100
    }
}

fn bench_sieve() -> i64 {
    let limit: i64 = 5_000_000
    var checksum: i64 = 0
    for _ in 0..4 {
        var is_prime = Bytes.zeroed(limit)
        for i in 0..limit {
            is_prime[i] = 1
        }
        is_prime[0] = 0
        is_prime[1] = 0
        var p: i64 = 2
        while p * p < limit {
            if is_prime[p] != 0 {
                var m: i64 = p * p
                while m < limit {
                    is_prime[m] = 0
                    m += p
                }
            }
            p += 1
        }
        var count: i64 = 0
        var sum: i64 = 0
        for i in 0..limit {
            if is_prime[i] != 0 {
                count += 1
                sum += i
            }
        }
        checksum += count + sum
    }
    checksum
}

fn bench_sort() -> i64 {
    let n: i64 = 2_000_000
    var arr = Vec[i64].with_capacity(n)
    var st: i64 = 42
    for _ in 0..n {
        st = st * 6364136223846793005 + 1442695040888963407
        arr.push((st >> 17) & 2147483647)
    }
    sort.asc(mut arr)
    var h: i64 = arr[0] + arr[n / 2] * 3 + arr[n - 1] * 7
    var i: i64 = 0
    while i < n {
        h += arr[i]
        i += 1024
    }
    h
}

enum Tree {
    Leaf,
    Node(Tree, Tree),
}

fn build_tree(depth: i64) -> Tree {
    if depth <= 0 {
        return Tree.Leaf
    }
    let l = build_tree(depth - 1)
    let r = build_tree(depth - 1)
    Tree.Node(l, r)
}

fn check_tree(t: Tree) -> i64 {
    match t {
        .Leaf => 1,
        .Node(l, r) => 1 + check_tree(l) + check_tree(r),
    }
}

fn bench_binary_trees() -> i64 {
    let min_depth: i64 = 4
    let max_depth: i64 = 16
    var total: i64 = check_tree(build_tree(max_depth + 1))
    let long_lived = build_tree(max_depth)
    var d: i64 = min_depth
    while d <= max_depth {
        let iters: i64 = 1 << (max_depth - d + min_depth)
        for _ in 0..iters {
            total += check_tree(build_tree(d))
        }
        d += 2
    }
    total += check_tree(long_lived)
    total
}

fn xorshift32(s0: i64) -> i64 {
    var x: i64 = s0 & 4294967295
    x = (x ^ ((x << 13) & 4294967295)) & 4294967295
    x = (x ^ (x >> 17)) & 4294967295
    x = (x ^ ((x << 5) & 4294967295)) & 4294967295
    x
}

fn bench_hashmap() -> i64 {
    let n: i64 = 500_000
    var rng: i64 = 2463534242
    var keys = Vec[i64].with_capacity(n)
    var m = HashMap.with_capacity(n)
    for _ in 0..n {
        rng = xorshift32(rng)
        let hi = rng
        rng = xorshift32(rng)
        let lo = rng
        let k = ((hi << 32) | lo) & 9223372036854775807
        keys.push(k)
        m.insert(k, k >> 40)
    }
    var hits: i64 = 0
    var found: i64 = 0
    for i in 0..n {
        let v = m.get_or(keys[i], -1)
        if v >= 0 {
            hits += 1
            found += v
        }
        rng = xorshift32(rng)
        let hi = rng
        rng = xorshift32(rng)
        let lo = rng
        let rk = ((hi << 32) | lo) & 9223372036854775807
        let rv = m.get_or(rk, -1)
        if rv >= 0 {
            hits += 1
            found += rv
        }
    }
    var di: i64 = 0
    while di < n {
        m.remove(keys[di])
        di += 2
    }
    for i in 0..n {
        let v = m.get_or(keys[i], -1)
        if v >= 0 {
            hits += 1
            found += v
        }
    }
    hits * 1_000_000 + found
}

fn bench_nbody() -> i64 {
    let pi: f64 = 3.141592653589793
    let solar_mass: f64 = 4.0 * pi * pi
    let dpy: f64 = 365.24

    var x = Vec[f64].zeroed(5)
    var y = Vec[f64].zeroed(5)
    var z = Vec[f64].zeroed(5)
    var vx = Vec[f64].zeroed(5)
    var vy = Vec[f64].zeroed(5)
    var vz = Vec[f64].zeroed(5)
    var mass = Vec[f64].zeroed(5)

    x[0] = 0.0; x[1] = 4.84143144246472090e+00; x[2] = 8.34336671824457987e+00; x[3] = 1.28943695621391310e+01; x[4] = 1.53796971148509165e+01
    y[0] = 0.0; y[1] = -1.16032004402742839e+00; y[2] = 4.12479856412430479e+00; y[3] = -1.51111514016986312e+01; y[4] = -2.59193146099879641e+01
    z[0] = 0.0; z[1] = -1.03622044471123109e-01; z[2] = -4.03523417114321381e-01; z[3] = -2.23307578892655734e-01; z[4] = 1.79258772950371181e-01
    vx[0] = 0.0; vx[1] = 1.66007664274403694e-03 * dpy; vx[2] = -2.76742510726862411e-03 * dpy; vx[3] = 2.96460137564761618e-03 * dpy; vx[4] = 2.68067772490389322e-03 * dpy
    vy[0] = 0.0; vy[1] = 7.69901118419740425e-03 * dpy; vy[2] = 4.99852801234917238e-03 * dpy; vy[3] = 2.37847173959480950e-03 * dpy; vy[4] = 1.62824170038242295e-03 * dpy
    vz[0] = 0.0; vz[1] = -6.90460016972063023e-05 * dpy; vz[2] = 2.30417297573763929e-05 * dpy; vz[3] = -2.96589568540237556e-05 * dpy; vz[4] = -9.51592254519715870e-05 * dpy
    mass[0] = solar_mass; mass[1] = 9.54791938424326609e-04 * solar_mass; mass[2] = 2.85885980666130812e-04 * solar_mass; mass[3] = 4.36624404335156298e-05 * solar_mass; mass[4] = 5.15138902046611451e-05 * solar_mass

    var px: f64 = 0.0
    var py: f64 = 0.0
    var pz: f64 = 0.0
    for i in 0..5 {
        px += vx[i] * mass[i]
        py += vy[i] * mass[i]
        pz += vz[i] * mass[i]
    }
    vx[0] = -px / solar_mass
    vy[0] = -py / solar_mass
    vz[0] = -pz / solar_mass

    let dt: f64 = 0.01
    for _ in 0..2_000_000 {
        for i in 0..5 {
            var j: i64 = i + 1
            while j < 5 {
                let dx = x[i] - x[j]
                let dy = y[i] - y[j]
                let dz = z[i] - z[j]
                let dsq = dx * dx + dy * dy + dz * dz
                let mag = dt / (dsq * math.sqrt(dsq))
                let mj = mass[j] * mag
                let mi = mass[i] * mag
                vx[i] -= dx * mj
                vy[i] -= dy * mj
                vz[i] -= dz * mj
                vx[j] += dx * mi
                vy[j] += dy * mi
                vz[j] += dz * mi
                j += 1
            }
        }
        for i in 0..5 {
            x[i] += dt * vx[i]
            y[i] += dt * vy[i]
            z[i] += dt * vz[i]
        }
    }

    var e: f64 = 0.0
    for i in 0..5 {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i])
        var j: i64 = i + 1
        while j < 5 {
            let dx = x[i] - x[j]
            let dy = y[i] - y[j]
            let dz = z[i] - z[j]
            e -= (mass[i] * mass[j]) / math.sqrt(dx * dx + dy * dy + dz * dz)
            j += 1
        }
    }
    math.round(e * 1.0e9) as i64
}

fn eval_a(i: i64, j: i64) -> f64 {
    let ij = i + j
    1.0 / (((ij * (ij + 1)) / 2 + i + 1) as f64)
}

fn mul_av(inp: Vec[f64], mut out: Vec[f64], n: i64) {
    for i in 0..n {
        var s: f64 = 0.0
        for j in 0..n {
            s += eval_a(i, j) * inp[j]
        }
        out[i] = s
    }
}

fn mul_atv(inp: Vec[f64], mut out: Vec[f64], n: i64) {
    for i in 0..n {
        var s: f64 = 0.0
        for j in 0..n {
            s += eval_a(j, i) * inp[j]
        }
        out[i] = s
    }
}

fn bench_spectralnorm() -> i64 {
    let n: i64 = 2000
    var u = Vec[f64].zeroed(n)
    var v = Vec[f64].zeroed(n)
    var t = Vec[f64].zeroed(n)
    for i in 0..n {
        u[i] = 1.0
    }
    for _ in 0..10 {
        mul_av(u, mut t, n)
        mul_atv(t, mut v, n)
        mul_av(v, mut t, n)
        mul_atv(t, mut u, n)
    }
    var vbv: f64 = 0.0
    var vv: f64 = 0.0
    for i in 0..n {
        vbv += u[i] * v[i]
        vv += v[i] * v[i]
    }
    math.round(math.sqrt(vbv / vv) * 1.0e9) as i64
}

fn mix64(x0: i64) -> i64 {
    var x: i64 = x0 ^ lshr64(x0, 30)
    x = x * (-4658895280553007687)
    x = x ^ lshr64(x, 27)
    x = x * (-7723592293110705685)
    x ^ lshr64(x, 31)
}

fn bench_ledger_verified() -> i64 {
    let accounts: i64 = 4096
    let max_bal: i64 = 1_000_000_000_000
    let init_bal: i64 = 10_000_000
    let txs: i64 = 4_000_000
    var bal = Vec[i64].zeroed(accounts)
    var frozen = Bytes.zeroed(accounts)
    for i in 0..accounts {
        bal[i] = init_bal
    }
    var rng: i64 = -7046029254386353131
    var chain: i64 = 1311768467463790320
    var accepted: i64 = 0
    for i in 0..txs {
        rng = rng ^ (rng << 13)
        rng = rng ^ lshr64(rng, 7)
        rng = rng ^ (rng << 17)
        let op = u64_mod100(rng)
        let frm = lshr64(rng, 8) & 4095
        let to = lshr64(rng, 20) & 4095
        let amt = (lshr64(rng, 32) % 50000) + 1
        if op < 92 {
            if frm != to && frozen[frm] == 0 && frozen[to] == 0 && bal[frm] >= amt && bal[to] <= max_bal - amt {
                bal[frm] -= amt
                bal[to] += amt
                accepted += 1
                let payload = i ^ (frm << 12) ^ (to << 24) ^ amt
                chain = mix64(chain ^ payload)
            }
        } else if op < 96 {
            frozen[frm] = 1
        } else {
            frozen[frm] = 0
        }
    }
    var supply: i64 = 0
    for i in 0..accounts {
        supply += bal[i]
    }
    if supply != init_bal * accounts {
        return -1
    }
    (chain & 2147483647) + accepted * 1000 + supply
}

fn bench_matmul_f32() -> i64 {
    let n: i64 = 512
    let nn: i64 = n * n
    var a = Vec[f32].zeroed(nn)
    var b = Vec[f32].zeroed(nn)
    var c = Vec[f32].zeroed(nn)
    for i in 0..n {
        let row = i * n
        for k in 0..n {
            a[row + k] = ((((i * 131 + k * 17) % 251) - 125) as f32) * (0.004 as f32)
            b[row + k] = ((((i * 73 + k * 29) % 251) - 125) as f32) * (0.004 as f32)
        }
    }
    for i in 0..n {
        let i_row = i * n
        for k in 0..n {
            let aik = a[i_row + k]
            let k_row = k * n
            for j in 0..n {
                c[i_row + j] = c[i_row + j] + aik * b[k_row + j]
            }
        }
    }
    var score: f64 = 0.0
    for i in 0..n {
        let i_row = i * n
        var mx: f64 = c[i_row] as f64
        for j in 1..n {
            let v = c[i_row + j] as f64
            if v > mx { mx = v }
        }
        var denom: f64 = 0.0
        for j in 0..n {
            denom += math.exp((c[i_row + j] as f64) - mx)
        }
        score += ((c[i_row + i] as f64) - mx + 10.0) / denom
    }
    math.round(score * 1000.0) as i64
}

fn print_result(name: str, chk: i64, ns: i64) {
    let us_tot = ns / 1000
    let ms_int = us_tot / 1000
    let ms_frac = us_tot % 1000
    var frac_s = str.from_i64(ms_frac)
    if ms_frac < 10 {
        frac_s = "00" + frac_s
    } else if ms_frac < 100 {
        frac_s = "0" + frac_s
    }
    println("WORKLOAD " + name + " CHECKSUM=" + str.from_i64(chk) + " MS=" + str.from_i64(ms_int) + "." + frac_s)
}

pub fn main() -> i64 {
    var w: str = "all"
    if sys.argc() > 1 {
        w = sys.arg(1)
    }
    if str.eq(w, "all") || str.eq(w, "sieve") {
        let t0 = time.now_ns(); let chk = bench_sieve(); print_result("sieve", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "sort") {
        let t0 = time.now_ns(); let chk = bench_sort(); print_result("sort", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "binary_trees") {
        let t0 = time.now_ns(); let chk = bench_binary_trees(); print_result("binary_trees", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "hashmap") {
        let t0 = time.now_ns(); let chk = bench_hashmap(); print_result("hashmap", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "nbody") {
        let t0 = time.now_ns(); let chk = bench_nbody(); print_result("nbody", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "spectralnorm") {
        let t0 = time.now_ns(); let chk = bench_spectralnorm(); print_result("spectralnorm", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "ledger_verified") {
        let t0 = time.now_ns(); let chk = bench_ledger_verified(); print_result("ledger_verified", chk, time.now_ns() - t0)
    }
    if str.eq(w, "all") || str.eq(w, "matmul_f32") {
        let t0 = time.now_ns(); let chk = bench_matmul_f32(); print_result("matmul_f32", chk, time.now_ns() - t0)
    }
    0
}
