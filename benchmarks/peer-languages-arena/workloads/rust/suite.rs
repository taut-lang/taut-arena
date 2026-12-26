// benchmarks/peer-languages-arena/workloads/rust/suite.rs
// Peer Languages Arena — Case 5 (Safe Rust, 0 unsafe, rustc -C opt-level=3)

use std::collections::HashMap;
use std::env;
use std::time::Instant;

fn bench_sieve() -> i64 {
    const LIMIT: usize = 5_000_000;
    let mut checksum: i64 = 0;
    for _ in 0..4 {
        let mut is_prime = vec![true; LIMIT];
        is_prime[0] = false;
        is_prime[1] = false;
        let mut p = 2usize;
        while p * p < LIMIT {
            if is_prime[p] {
                let mut m = p * p;
                while m < LIMIT {
                    is_prime[m] = false;
                    m += p;
                }
            }
            p += 1;
        }
        let mut count: i64 = 0;
        let mut sum: i64 = 0;
        for (i, &prime) in is_prime.iter().enumerate() {
            if prime {
                count += 1;
                sum += i as i64;
            }
        }
        checksum += count + sum;
    }
    checksum
}

fn bench_sort() -> i64 {
    const N: usize = 2_000_000;
    let mut arr = Vec::with_capacity(N);
    let mut st: u64 = 42;
    for _ in 0..N {
        st = st.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        arr.push(((st >> 17) & 0x7fff_ffff) as i64);
    }
    arr.sort_unstable();
    let mut h = arr[0] + arr[N / 2] * 3 + arr[N - 1] * 7;
    let mut i = 0;
    while i < N {
        h += arr[i];
        i += 1024;
    }
    h
}

enum Tree {
    Leaf,
    Node(Box<Tree>, Box<Tree>),
}

impl Tree {
    fn build(depth: u32) -> Tree {
        if depth == 0 {
            Tree::Leaf
        } else {
            Tree::Node(Box::new(Tree::build(depth - 1)), Box::new(Tree::build(depth - 1)))
        }
    }
    fn check(&self) -> i64 {
        match self {
            Tree::Leaf => 1,
            Tree::Node(l, r) => 1 + l.check() + r.check(),
        }
    }
}

fn bench_binary_trees() -> i64 {
    let min_depth = 4u32;
    let max_depth = 16u32;
    let mut total = Tree::build(max_depth + 1).check();
    let long_lived = Tree::build(max_depth);
    let mut d = min_depth;
    while d <= max_depth {
        let iters = 1u32 << (max_depth - d + min_depth);
        for _ in 0..iters {
            total += Tree::build(d).check();
        }
        d += 2;
    }
    total += long_lived.check();
    total
}

struct Xorshift32(u32);
impl Xorshift32 {
    fn next(&mut self) -> u32 {
        let mut x = self.0;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        self.0 = x;
        x
    }
    fn next_key(&mut self) -> i64 {
        let hi = self.next() as u64;
        let lo = self.next() as u64;
        (((hi << 32) | lo) & 0x7fff_ffff_ffff_ffff) as i64
    }
}

fn bench_hashmap() -> i64 {
    const N: usize = 500_000;
    let mut rng = Xorshift32(2463534242);
    let mut keys = Vec::with_capacity(N);
    let mut m: HashMap<i64, i64> = HashMap::with_capacity(N);
    for _ in 0..N {
        let k = rng.next_key();
        keys.push(k);
        m.insert(k, k >> 40);
    }
    let mut hits: i64 = 0;
    let mut found: i64 = 0;
    for &k in &keys {
        if let Some(&v) = m.get(&k) { hits += 1; found += v; }
        let rk = rng.next_key();
        if let Some(&v) = m.get(&rk) { hits += 1; found += v; }
    }
    for i in (0..N).step_by(2) {
        m.remove(&keys[i]);
    }
    for &k in &keys {
        if let Some(&v) = m.get(&k) { hits += 1; found += v; }
    }
    hits * 1_000_000 + found
}

fn bench_nbody() -> i64 {
    let pi: f64 = 3.141592653589793;
    let solar_mass = 4.0 * pi * pi;
    let dpy = 365.24;
    let mut x: [f64; 5] = [0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01];
    let mut y: [f64; 5] = [0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01];
    let mut z: [f64; 5] = [0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01];
    let mut vx = [0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy];
    let mut vy = [0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy];
    let mut vz = [0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy];
    let mass = [solar_mass, 9.54791938424326609e-04 * solar_mass, 2.85885980666130812e-04 * solar_mass, 4.36624404335156298e-05 * solar_mass, 5.15138902046611451e-05 * solar_mass];
    let (mut px, mut py, mut pz) = (0.0, 0.0, 0.0);
    for i in 0..5 { px += vx[i] * mass[i]; py += vy[i] * mass[i]; pz += vz[i] * mass[i]; }
    vx[0] = -px / solar_mass; vy[0] = -py / solar_mass; vz[0] = -pz / solar_mass;
    let dt = 0.01;
    for _ in 0..2_000_000 {
        for i in 0..5 {
            for j in (i + 1)..5 {
                let dx = x[i] - x[j]; let dy = y[i] - y[j]; let dz = z[i] - z[j];
                let dsq = dx * dx + dy * dy + dz * dz;
                let mag = dt / (dsq * dsq.sqrt());
                vx[i] -= dx * mass[j] * mag; vy[i] -= dy * mass[j] * mag; vz[i] -= dz * mass[j] * mag;
                vx[j] += dx * mass[i] * mag; vy[j] += dy * mass[i] * mag; vz[j] += dz * mass[i] * mag;
            }
        }
        for i in 0..5 { x[i] += dt * vx[i]; y[i] += dt * vy[i]; z[i] += dt * vz[i]; }
    }
    let mut e = 0.0;
    for i in 0..5 {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for j in (i + 1)..5 {
            let dx = x[i] - x[j]; let dy = y[i] - y[j]; let dz = z[i] - z[j];
            e -= (mass[i] * mass[j]) / (dx * dx + dy * dy + dz * dz).sqrt();
        }
    }
    (e * 1e9).round() as i64
}

#[inline]
fn eval_a(i: usize, j: usize) -> f64 {
    let ij = i + j;
    1.0 / ((ij * (ij + 1) / 2 + i + 1) as f64)
}

fn bench_spectralnorm() -> i64 {
    const N: usize = 2000;
    let mut u = vec![1.0f64; N];
    let mut v = vec![0.0f64; N];
    let mut t = vec![0.0f64; N];
    let mul_av = |inp: &[f64], out: &mut [f64]| {
        for i in 0..N {
            let mut s = 0.0;
            for j in 0..N { s += eval_a(i, j) * inp[j]; }
            out[i] = s;
        }
    };
    let mul_atv = |inp: &[f64], out: &mut [f64]| {
        for i in 0..N {
            let mut s = 0.0;
            for j in 0..N { s += eval_a(j, i) * inp[j]; }
            out[i] = s;
        }
    };
    for _ in 0..10 {
        mul_av(&u, &mut t); mul_atv(&t, &mut v);
        mul_av(&v, &mut t); mul_atv(&t, &mut u);
    }
    let mut vbv = 0.0;
    let mut vv = 0.0;
    for i in 0..N { vbv += u[i] * v[i]; vv += v[i] * v[i]; }
    ((vbv / vv).sqrt() * 1e9).round() as i64
}

#[inline]
fn mix64(mut x: u64) -> u64 {
    x ^= x >> 30; x = x.wrapping_mul(0xbf58476d1ce4e5b9);
    x ^= x >> 27; x = x.wrapping_mul(0x94d049bb133111eb);
    x ^= x >> 31; x
}

fn bench_ledger_verified() -> i64 {
    const ACCOUNTS: usize = 4096;
    const MAX_BAL: i64 = 1_000_000_000_000;
    const INIT_BAL: i64 = 10_000_000;
    const TXS: usize = 4_000_000;
    let mut bal = [INIT_BAL; ACCOUNTS];
    let mut frozen = [0u8; ACCOUNTS];
    let mut rng: u64 = 0x9e3779b97f4a7c15;
    let mut chain: u64 = 0x123456789abcdef0;
    let mut accepted: i64 = 0;
    for i in 0..TXS {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        let op = rng % 100;
        let from = ((rng >> 8) & 4095) as usize;
        let to = ((rng >> 20) & 4095) as usize;
        let amt = (((rng >> 32) % 50000) + 1) as i64;
        if op < 92 {
            if from != to && frozen[from] == 0 && frozen[to] == 0 &&
               bal[from] >= amt && bal[to] <= MAX_BAL - amt {
                bal[from] -= amt;
                bal[to] += amt;
                accepted += 1;
                let payload = (i as u64) ^ ((from as u64) << 12) ^ ((to as u64) << 24) ^ (amt as u64);
                chain = mix64(chain ^ payload);
            }
        } else if op < 96 {
            frozen[from] = 1;
        } else {
            frozen[from] = 0;
        }
    }
    let supply: i64 = bal.iter().sum();
    if supply != INIT_BAL * (ACCOUNTS as i64) { return -1; }
    ((chain & 0x7fff_ffff) as i64) + accepted * 1000 + supply
}

fn bench_matmul_f32() -> i64 {
    const N: usize = 512;
    let mut a = vec![0.0f32; N * N];
    let mut b = vec![0.0f32; N * N];
    let mut c = vec![0.0f32; N * N];
    for i in 0..N {
        for k in 0..N {
            a[i * N + k] = ((((i * 131 + k * 17) % 251) as i32) - 125) as f32 * 0.004;
            b[i * N + k] = ((((i * 73 + k * 29) % 251) as i32) - 125) as f32 * 0.004;
        }
    }
    for i in 0..N {
        let ci = &mut c[i * N..(i + 1) * N];
        let ai = &a[i * N..(i + 1) * N];
        for k in 0..N {
            let aik = ai[k];
            let bk = &b[k * N..(k + 1) * N];
            for j in 0..N {
                ci[j] += aik * bk[j];
            }
        }
    }
    let mut score = 0.0f64;
    for i in 0..N {
        let ci = &c[i * N..(i + 1) * N];
        let mut mx = ci[0];
        for &val in &ci[1..] { if val > mx { mx = val; } }
        let mut denom = 0.0f64;
        for &val in ci { denom += ((val - mx) as f64).exp(); }
        score += (((ci[i] - mx) as f64) + 10.0) / denom;
    }
    (score * 1_000.0).round() as i64
}

fn run_one(name: &str, f: fn() -> i64) {
    let t0 = Instant::now();
    let chk = f();
    let ms = t0.elapsed().as_secs_f64() * 1000.0;
    println!("WORKLOAD {} CHECKSUM={} MS={:.3}", name, chk, ms);
}

fn main() {
    let w = env::args().nth(1).unwrap_or_else(|| "all".to_string());
    if w == "all" || w == "sieve" { run_one("sieve", bench_sieve); }
    if w == "all" || w == "sort" { run_one("sort", bench_sort); }
    if w == "all" || w == "binary_trees" { run_one("binary_trees", bench_binary_trees); }
    if w == "all" || w == "hashmap" { run_one("hashmap", bench_hashmap); }
    if w == "all" || w == "nbody" { run_one("nbody", bench_nbody); }
    if w == "all" || w == "spectralnorm" { run_one("spectralnorm", bench_spectralnorm); }
    if w == "all" || w == "ledger_verified" { run_one("ledger_verified", bench_ledger_verified); }
    if w == "all" || w == "matmul_f32" { run_one("matmul_f32", bench_matmul_f32); }
}
