// benchmarks/peer-languages-arena/workloads/cpp/suite.cpp
// Peer Languages Arena — Case 5 (C++23, Clang++ -O3, strict IEEE-754)

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

static double now_ms() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

static int64_t bench_sieve() {
    constexpr size_t limit = 5000000;
    int64_t checksum = 0;
    for (int r = 0; r < 4; r++) {
        std::vector<uint8_t> is_prime(limit, 1);
        is_prime[0] = 0;
        is_prime[1] = 0;
        for (size_t p = 2; p * p < limit; p++) {
            if (is_prime[p]) {
                for (size_t m = p * p; m < limit; m += p) is_prime[m] = 0;
            }
        }
        int64_t count = 0, sum = 0;
        for (size_t i = 0; i < limit; i++) {
            if (is_prime[i]) { count++; sum += static_cast<int64_t>(i); }
        }
        checksum += count + sum;
    }
    return checksum;
}

static int64_t bench_sort() {
    constexpr size_t n = 2000000;
    std::vector<int64_t> arr(n);
    uint64_t st = 42ULL;
    for (size_t i = 0; i < n; i++) {
        st = st * 6364136223846793005ULL + 1442695040888963407ULL;
        arr[i] = static_cast<int64_t>((st >> 17) & 0x7fffffffULL);
    }
    std::sort(arr.begin(), arr.end());
    int64_t h = arr[0] + arr[n / 2] * 3 + arr[n - 1] * 7;
    for (size_t i = 0; i < n; i += 1024) h += arr[i];
    return h;
}

struct TreeNode {
    std::unique_ptr<TreeNode> left;
    std::unique_ptr<TreeNode> right;
    static std::unique_ptr<TreeNode> build(int depth) {
        auto n = std::make_unique<TreeNode>();
        if (depth > 0) {
            n->left = build(depth - 1);
            n->right = build(depth - 1);
        }
        return n;
    }
    int64_t check() const {
        if (!left) return 1;
        return 1 + left->check() + right->check();
    }
};

static int64_t bench_binary_trees() {
    constexpr int min_depth = 4;
    constexpr int max_depth = 16;
    int64_t total = TreeNode::build(max_depth + 1)->check();
    auto long_lived = TreeNode::build(max_depth);
    for (int d = min_depth; d <= max_depth; d += 2) {
        int iters = 1 << (max_depth - d + min_depth);
        for (int i = 0; i < iters; i++) total += TreeNode::build(d)->check();
    }
    total += long_lived->check();
    return total;
}

struct Xorshift32 {
    uint32_t s = 2463534242U;
    uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    int64_t next_key() {
        uint64_t hi = next();
        uint64_t lo = next();
        return static_cast<int64_t>(((hi << 32) | lo) & 0x7fffffffffffffffULL);
    }
};

static int64_t bench_hashmap() {
    constexpr size_t n = 500000;
    Xorshift32 rng;
    std::vector<int64_t> keys;
    keys.reserve(n);
    std::unordered_map<int64_t, int64_t> m;
    m.reserve(n);
    for (size_t i = 0; i < n; i++) {
        int64_t k = rng.next_key();
        keys.push_back(k);
        m[k] = k >> 40;
    }
    int64_t hits = 0, found = 0;
    for (int64_t k : keys) {
        if (auto it = m.find(k); it != m.end()) { hits++; found += it->second; }
        if (auto it = m.find(rng.next_key()); it != m.end()) { hits++; found += it->second; }
    }
    for (size_t i = 0; i < n; i += 2) m.erase(keys[i]);
    for (int64_t k : keys) {
        if (auto it = m.find(k); it != m.end()) { hits++; found += it->second; }
    }
    return hits * 1000000LL + found;
}

static int64_t bench_nbody() {
    constexpr double pi = 3.141592653589793;
    constexpr double solar_mass = 4.0 * pi * pi;
    constexpr double dpy = 365.24;
    std::array<double, 5> x{0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01};
    std::array<double, 5> y{0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01};
    std::array<double, 5> z{0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01};
    std::array<double, 5> vx{0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy};
    std::array<double, 5> vy{0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy};
    std::array<double, 5> vz{0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy};
    std::array<double, 5> mass{solar_mass, 9.54791938424326609e-04 * solar_mass, 2.85885980666130812e-04 * solar_mass, 4.36624404335156298e-05 * solar_mass, 5.15138902046611451e-05 * solar_mass};
    double px = 0.0, py = 0.0, pz = 0.0;
    for (int i = 0; i < 5; i++) { px += vx[i] * mass[i]; py += vy[i] * mass[i]; pz += vz[i] * mass[i]; }
    vx[0] = -px / solar_mass; vy[0] = -py / solar_mass; vz[0] = -pz / solar_mass;
    constexpr double dt = 0.01;
    for (int step = 0; step < 2000000; step++) {
        for (int i = 0; i < 5; i++) {
            for (int j = i + 1; j < 5; j++) {
                double dx = x[i] - x[j], dy = y[i] - y[j], dz = z[i] - z[j];
                double dsq = dx * dx + dy * dy + dz * dz;
                double mag = dt / (dsq * std::sqrt(dsq));
                vx[i] -= dx * mass[j] * mag; vy[i] -= dy * mass[j] * mag; vz[i] -= dz * mass[j] * mag;
                vx[j] += dx * mass[i] * mag; vy[j] += dy * mass[i] * mag; vz[j] += dz * mass[i] * mag;
            }
        }
        for (int i = 0; i < 5; i++) { x[i] += dt * vx[i]; y[i] += dt * vy[i]; z[i] += dt * vz[i]; }
    }
    double e = 0.0;
    for (int i = 0; i < 5; i++) {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for (int j = i + 1; j < 5; j++) {
            double dx = x[i] - x[j], dy = y[i] - y[j], dz = z[i] - z[j];
            e -= (mass[i] * mass[j]) / std::sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    return static_cast<int64_t>(std::llround(e * 1e9));
}

static inline double eval_a(int i, int j) {
    int ij = i + j;
    return 1.0 / static_cast<double>(ij * (ij + 1) / 2 + i + 1);
}

static int64_t bench_spectralnorm() {
    constexpr int n = 2000;
    std::vector<double> u(n, 1.0), v(n, 0.0), t(n, 0.0);
    auto mul_av = [&](const std::vector<double> &in, std::vector<double> &out) {
        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int j = 0; j < n; j++) s += eval_a(i, j) * in[j];
            out[i] = s;
        }
    };
    auto mul_atv = [&](const std::vector<double> &in, std::vector<double> &out) {
        for (int i = 0; i < n; i++) {
            double s = 0.0;
            for (int j = 0; j < n; j++) s += eval_a(j, i) * in[j];
            out[i] = s;
        }
    };
    for (int it = 0; it < 10; it++) {
        mul_av(u, t); mul_atv(t, v);
        mul_av(v, t); mul_atv(t, u);
    }
    double vbv = 0.0, vv = 0.0;
    for (int i = 0; i < n; i++) { vbv += u[i] * v[i]; vv += v[i] * v[i]; }
    return static_cast<int64_t>(std::llround(std::sqrt(vbv / vv) * 1e9));
}

static inline uint64_t mix64(uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    x ^= x >> 31; return x;
}

static int64_t bench_ledger_verified() {
    constexpr int accounts = 4096;
    constexpr int64_t max_bal = 1000000000000LL;
    constexpr int64_t init_bal = 10000000LL;
    constexpr int txs = 4000000;
    std::array<int64_t, accounts> bal;
    std::array<uint8_t, accounts> frozen;
    bal.fill(init_bal);
    frozen.fill(0);
    uint64_t rng = 0x9e3779b97f4a7c15ULL;
    uint64_t chain = 0x123456789abcdef0ULL;
    int64_t accepted = 0;
    for (int i = 0; i < txs; i++) {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        uint64_t op = rng % 100ULL;
        int from = static_cast<int>((rng >> 8) & 4095ULL);
        int to = static_cast<int>((rng >> 20) & 4095ULL);
        int64_t amt = static_cast<int64_t>(((rng >> 32) % 50000ULL) + 1ULL);
        if (op < 92ULL) {
            if (from != to && frozen[from] == 0 && frozen[to] == 0 &&
                bal[from] >= amt && bal[to] <= max_bal - amt) {
                bal[from] -= amt;
                bal[to] += amt;
                accepted++;
                uint64_t payload = static_cast<uint64_t>(i) ^ (static_cast<uint64_t>(from) << 12) ^ (static_cast<uint64_t>(to) << 24) ^ static_cast<uint64_t>(amt);
                chain = mix64(chain ^ payload);
            }
        } else if (op < 96ULL) {
            frozen[from] = 1;
        } else {
            frozen[from] = 0;
        }
    }
    int64_t supply = 0;
    for (int64_t b : bal) supply += b;
    if (supply != init_bal * static_cast<int64_t>(accounts)) return -1;
    return static_cast<int64_t>(chain & 0x7fffffffULL) + accepted * 1000LL + supply;
}

static int64_t bench_matmul_f32() {
    constexpr int n = 512;
    std::vector<float> a(n * n), b(n * n), c(n * n, 0.0f);
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            a[i * n + k] = static_cast<float>(((i * 131 + k * 17) % 251) - 125) * 0.004f;
            b[i * n + k] = static_cast<float>(((i * 73 + k * 29) % 251) - 125) * 0.004f;
        }
    }
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            float aik = a[i * n + k];
            for (int j = 0; j < n; j++) c[i * n + j] += aik * b[k * n + j];
        }
    }
    double score = 0.0;
    for (int i = 0; i < n; i++) {
        float mx = c[i * n];
        for (int j = 1; j < n; j++) if (c[i * n + j] > mx) mx = c[i * n + j];
        double denom = 0.0;
        for (int j = 0; j < n; j++) denom += std::exp(static_cast<double>(c[i * n + j] - mx));
        score += (static_cast<double>(c[i * n + i] - mx) + 10.0) / denom;
    }
    return static_cast<int64_t>(std::llround(score * 1000.0));
}

template <typename F>
static void run_one(const char *name, F fn) {
    double t0 = now_ms();
    int64_t chk = fn();
    double t1 = now_ms();
    std::printf("WORKLOAD %s CHECKSUM=%lld MS=%.3f\n", name, static_cast<long long>(chk), t1 - t0);
}

int main(int argc, char **argv) {
    std::string_view w = (argc > 1) ? argv[1] : "all";
    if (w == "all" || w == "sieve") run_one("sieve", bench_sieve);
    if (w == "all" || w == "sort") run_one("sort", bench_sort);
    if (w == "all" || w == "binary_trees") run_one("binary_trees", bench_binary_trees);
    if (w == "all" || w == "hashmap") run_one("hashmap", bench_hashmap);
    if (w == "all" || w == "nbody") run_one("nbody", bench_nbody);
    if (w == "all" || w == "spectralnorm") run_one("spectralnorm", bench_spectralnorm);
    if (w == "all" || w == "ledger_verified") run_one("ledger_verified", bench_ledger_verified);
    if (w == "all" || w == "matmul_f32") run_one("matmul_f32", bench_matmul_f32);
    return 0;
}
