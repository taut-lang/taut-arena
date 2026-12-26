// benchmarks/peer-languages-arena/workloads/c/suite.c
// Peer Languages Arena — Case 5 (8-Workload Compute, Data Structures, Verified Ledger & AI Kernel)
// Reference C23 implementation compiled with Clang -O3 (strict IEEE-754, no -ffast-math).

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec * 1e-6;
}

/* 1. Sieve of Eratosthenes (LIMIT=5_000_000, ROUNDS=4) */
static int64_t bench_sieve(void) {
    const size_t limit = 5000000;
    const int rounds = 4;
    int64_t checksum = 0;
    for (int r = 0; r < rounds; r++) {
        uint8_t *is_prime = (uint8_t *)malloc(limit);
        memset(is_prime, 1, limit);
        is_prime[0] = 0;
        is_prime[1] = 0;
        for (size_t p = 2; p * p < limit; p++) {
            if (is_prime[p]) {
                for (size_t m = p * p; m < limit; m += p) {
                    is_prime[m] = 0;
                }
            }
        }
        int64_t count = 0;
        int64_t sum = 0;
        for (size_t i = 0; i < limit; i++) {
            if (is_prime[i]) {
                count += 1;
                sum += (int64_t)i;
            }
        }
        checksum += count + sum;
        free(is_prime);
    }
    return checksum;
}

/* 2. Deterministic LCG Sort (N=2_000_000 i64) */
static void quicksort_i64(int64_t *a, size_t n) {
    if (n < 2) return;
    while (n > 24) {
        size_t mid = n / 2;
        if (a[mid] < a[0]) { int64_t t = a[0]; a[0] = a[mid]; a[mid] = t; }
        if (a[n - 1] < a[0]) { int64_t t = a[0]; a[0] = a[n - 1]; a[n - 1] = t; }
        if (a[n - 1] < a[mid]) { int64_t t = a[mid]; a[mid] = a[n - 1]; a[n - 1] = t; }
        int64_t pivot = a[mid];
        size_t i = 0;
        size_t j = n - 1;
        for (;;) {
            while (a[i] < pivot) i++;
            while (a[j] > pivot) j--;
            if (i >= j) break;
            int64_t t = a[i]; a[i] = a[j]; a[j] = t;
            i++;
            j--;
        }
        size_t left_n = j + 1;
        size_t right_n = n - left_n;
        if (left_n < right_n) {
            quicksort_i64(a, left_n);
            a += left_n;
            n = right_n;
        } else {
            quicksort_i64(a + left_n, right_n);
            n = left_n;
        }
    }
    for (size_t i = 1; i < n; i++) {
        int64_t key = a[i];
        size_t j = i;
        while (j > 0 && a[j - 1] > key) {
            a[j] = a[j - 1];
            j--;
        }
        a[j] = key;
    }
}

static int64_t bench_sort(void) {
    const size_t n = 2000000;
    int64_t *arr = (int64_t *)malloc(n * sizeof(int64_t));
    uint64_t st = 42ULL;
    for (size_t i = 0; i < n; i++) {
        st = st * 6364136223846793005ULL + 1442695040888963407ULL;
        arr[i] = (int64_t)((st >> 17) & 0x7fffffffULL);
    }
    quicksort_i64(arr, n);
    int64_t h = arr[0] + arr[n / 2] * 3 + arr[n - 1] * 7;
    for (size_t i = 0; i < n; i += 1024) {
        h += arr[i];
    }
    free(arr);
    return h;
}

/* 3. Binary Trees (min_depth=4, max_depth=16) */
typedef struct TreeNode {
    struct TreeNode *left;
    struct TreeNode *right;
} TreeNode;

static TreeNode *tree_build(int depth) {
    TreeNode *node = (TreeNode *)malloc(sizeof(TreeNode));
    if (depth == 0) {
        node->left = NULL;
        node->right = NULL;
    } else {
        node->left = tree_build(depth - 1);
        node->right = tree_build(depth - 1);
    }
    return node;
}

static int64_t tree_check(const TreeNode *node) {
    if (node->left == NULL) return 1;
    return 1 + tree_check(node->left) + tree_check(node->right);
}

static void tree_free(TreeNode *node) {
    if (node == NULL) return;
    tree_free(node->left);
    tree_free(node->right);
    free(node);
}

static int64_t bench_binary_trees(void) {
    const int min_depth = 4;
    const int max_depth = 16;
    TreeNode *stretch = tree_build(max_depth + 1);
    int64_t total = tree_check(stretch);
    tree_free(stretch);

    TreeNode *long_lived = tree_build(max_depth);
    for (int d = min_depth; d <= max_depth; d += 2) {
        int iters = 1 << (max_depth - d + min_depth);
        for (int i = 0; i < iters; i++) {
            TreeNode *t = tree_build(d);
            total += tree_check(t);
            tree_free(t);
        }
    }
    total += tree_check(long_lived);
    tree_free(long_lived);
    return total;
}

/* 4. Hashmap Insert / Lookup / Delete (N=500_000) */
typedef struct {
    int64_t key;
    int64_t val;
    uint8_t state; /* 0 = empty, 1 = occupied, 2 = tombstone */
} MapEntry;

typedef struct {
    MapEntry *entries;
    size_t cap;
    size_t len;
    size_t used;
} HashMap;

static inline uint64_t hash_i64(int64_t k) {
    uint64_t x = (uint64_t)k;
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

static void hm_init(HashMap *m, size_t cap) {
    m->cap = cap;
    m->len = 0;
    m->used = 0;
    m->entries = (MapEntry *)calloc(cap, sizeof(MapEntry));
}

static void hm_put(HashMap *m, int64_t k, int64_t v);

static void hm_grow(HashMap *m) {
    size_t old_cap = m->cap;
    MapEntry *old = m->entries;
    hm_init(m, old_cap * 2);
    for (size_t i = 0; i < old_cap; i++) {
        if (old[i].state == 1) {
            hm_put(m, old[i].key, old[i].val);
        }
    }
    free(old);
}

static void hm_put(HashMap *m, int64_t k, int64_t v) {
    if ((m->used + 1) * 10 >= m->cap * 7) hm_grow(m);
    size_t mask = m->cap - 1;
    size_t idx = (size_t)hash_i64(k) & mask;
    size_t first_tomb = m->cap;
    for (;;) {
        uint8_t st = m->entries[idx].state;
        if (st == 0) {
            size_t dst = (first_tomb != m->cap) ? first_tomb : idx;
            if (first_tomb == m->cap) m->used++;
            m->entries[dst].key = k;
            m->entries[dst].val = v;
            m->entries[dst].state = 1;
            m->len++;
            return;
        }
        if (st == 1 && m->entries[idx].key == k) {
            m->entries[idx].val = v;
            return;
        }
        if (st == 2 && first_tomb == m->cap) first_tomb = idx;
        idx = (idx + 1) & mask;
    }
}

static int hm_get(const HashMap *m, int64_t k, int64_t *out) {
    size_t mask = m->cap - 1;
    size_t idx = (size_t)hash_i64(k) & mask;
    for (;;) {
        uint8_t st = m->entries[idx].state;
        if (st == 0) return 0;
        if (st == 1 && m->entries[idx].key == k) {
            *out = m->entries[idx].val;
            return 1;
        }
        idx = (idx + 1) & mask;
    }
}

static void hm_remove(HashMap *m, int64_t k) {
    size_t mask = m->cap - 1;
    size_t idx = (size_t)hash_i64(k) & mask;
    for (;;) {
        uint8_t st = m->entries[idx].state;
        if (st == 0) return;
        if (st == 1 && m->entries[idx].key == k) {
            m->entries[idx].state = 2;
            m->len--;
            return;
        }
        idx = (idx + 1) & mask;
    }
}

static inline uint32_t xs32_next(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline int64_t xs_key(uint32_t *s) {
    uint64_t hi = (uint64_t)xs32_next(s);
    uint64_t lo = (uint64_t)xs32_next(s);
    return (int64_t)(((hi << 32) | lo) & 0x7fffffffffffffffULL);
}

static int64_t bench_hashmap(void) {
    const size_t n = 500000;
    uint32_t rng = 2463534242U;
    int64_t *keys = (int64_t *)malloc(n * sizeof(int64_t));
    HashMap m;
    hm_init(&m, 1024);
    for (size_t i = 0; i < n; i++) {
        int64_t k = xs_key(&rng);
        keys[i] = k;
        hm_put(&m, k, k >> 40);
    }
    int64_t hits = 0;
    int64_t found = 0;
    int64_t v = 0;
    for (size_t i = 0; i < n; i++) {
        if (hm_get(&m, keys[i], &v)) { hits++; found += v; }
        if (hm_get(&m, xs_key(&rng), &v)) { hits++; found += v; }
    }
    for (size_t i = 0; i < n; i += 2) {
        hm_remove(&m, keys[i]);
    }
    for (size_t i = 0; i < n; i++) {
        if (hm_get(&m, keys[i], &v)) { hits++; found += v; }
    }
    free(m.entries);
    free(keys);
    return hits * 1000000LL + found;
}

/* 5. N-Body (5-body solar system, 2_000_000 steps) */
static int64_t bench_nbody(void) {
    const double pi = 3.141592653589793;
    const double solar_mass = 4.0 * pi * pi;
    const double dpy = 365.24;
    double x[5] = {0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01};
    double y[5] = {0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01};
    double z[5] = {0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01};
    double vx[5] = {0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy};
    double vy[5] = {0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy};
    double vz[5] = {0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy};
    double mass[5] = {
        solar_mass,
        9.54791938424326609e-04 * solar_mass,
        2.85885980666130812e-04 * solar_mass,
        4.36624404335156298e-05 * solar_mass,
        5.15138902046611451e-05 * solar_mass
    };
    double px = 0.0, py = 0.0, pz = 0.0;
    for (int i = 0; i < 5; i++) {
        px += vx[i] * mass[i];
        py += vy[i] * mass[i];
        pz += vz[i] * mass[i];
    }
    vx[0] = -px / solar_mass;
    vy[0] = -py / solar_mass;
    vz[0] = -pz / solar_mass;

    const double dt = 0.01;
    for (int step = 0; step < 2000000; step++) {
        for (int i = 0; i < 5; i++) {
            for (int j = i + 1; j < 5; j++) {
                double dx = x[i] - x[j];
                double dy = y[i] - y[j];
                double dz = z[i] - z[j];
                double dsq = dx * dx + dy * dy + dz * dz;
                double dist = sqrt(dsq);
                double mag = dt / (dsq * dist);
                vx[i] -= dx * mass[j] * mag;
                vy[i] -= dy * mass[j] * mag;
                vz[i] -= dz * mass[j] * mag;
                vx[j] += dx * mass[i] * mag;
                vy[j] += dy * mass[i] * mag;
                vz[j] += dz * mass[i] * mag;
            }
        }
        for (int i = 0; i < 5; i++) {
            x[i] += dt * vx[i];
            y[i] += dt * vy[i];
            z[i] += dt * vz[i];
        }
    }
    double e = 0.0;
    for (int i = 0; i < 5; i++) {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for (int j = i + 1; j < 5; j++) {
            double dx = x[i] - x[j];
            double dy = y[i] - y[j];
            double dz = z[i] - z[j];
            e -= (mass[i] * mass[j]) / sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    return (int64_t)llround(e * 1e9);
}

/* 6. Spectral Norm (N=2000, 10 power iterations) */
static inline double eval_a(int i, int j) {
    int ij = i + j;
    return 1.0 / (double)(ij * (ij + 1) / 2 + i + 1);
}

static void mul_av(int n, const double *v, double *av) {
    for (int i = 0; i < n; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++) sum += eval_a(i, j) * v[j];
        av[i] = sum;
    }
}

static void mul_atv(int n, const double *v, double *atv) {
    for (int i = 0; i < n; i++) {
        double sum = 0.0;
        for (int j = 0; j < n; j++) sum += eval_a(j, i) * v[j];
        atv[i] = sum;
    }
}

static int64_t bench_spectralnorm(void) {
    const int n = 2000;
    double *u = (double *)malloc((size_t)n * sizeof(double));
    double *v = (double *)malloc((size_t)n * sizeof(double));
    double *t = (double *)malloc((size_t)n * sizeof(double));
    for (int i = 0; i < n; i++) { u[i] = 1.0; v[i] = 0.0; t[i] = 0.0; }
    for (int iter = 0; iter < 10; iter++) {
        mul_av(n, u, t); mul_atv(n, t, v);
        mul_av(n, v, t); mul_atv(n, t, u);
    }
    double vbv = 0.0, vv = 0.0;
    for (int i = 0; i < n; i++) {
        vbv += u[i] * v[i];
        vv += v[i] * v[i];
    }
    free(u); free(v); free(t);
    return (int64_t)llround(sqrt(vbv / vv) * 1e9);
}

/* 7. Verified Double-Entry Transfer Ledger (PRPL W3 style, 4096 accounts, 2_000_000 txs) */
static inline uint64_t mix64(uint64_t x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

static int64_t bench_ledger_verified(void) {
    const int accounts = 4096;
    const int64_t max_bal = 1000000000000LL;
    const int64_t init_bal = 10000000LL;
    const int txs = 4000000;
    int64_t bal[4096];
    uint8_t frozen[4096];
    for (int i = 0; i < accounts; i++) {
        bal[i] = init_bal;
        frozen[i] = 0;
    }
    uint64_t rng = 0x9e3779b97f4a7c15ULL;
    uint64_t chain = 0x123456789abcdef0ULL;
    int64_t accepted = 0;
    for (int i = 0; i < txs; i++) {
        rng ^= rng << 13;
        rng ^= rng >> 7;
        rng ^= rng << 17;
        uint64_t op = rng % 100ULL;
        int from = (int)((rng >> 8) & 4095ULL);
        int to = (int)((rng >> 20) & 4095ULL);
        int64_t amt = (int64_t)(((rng >> 32) % 50000ULL) + 1ULL);
        if (op < 92ULL) {
            if (from != to && frozen[from] == 0 && frozen[to] == 0 &&
                bal[from] >= amt && bal[to] <= max_bal - amt) {
                bal[from] -= amt;
                bal[to] += amt;
                accepted++;
                uint64_t payload = (uint64_t)i ^ ((uint64_t)from << 12) ^ ((uint64_t)to << 24) ^ (uint64_t)amt;
                chain = mix64(chain ^ payload);
            }
        } else if (op < 96ULL) {
            frozen[from] = 1;
        } else {
            frozen[from] = 0;
        }
    }
    int64_t supply = 0;
    for (int i = 0; i < accounts; i++) supply += bal[i];
    if (supply != init_bal * (int64_t)accounts) return -1;
    return (int64_t)(chain & 0x7fffffffULL) + accepted * 1000LL + supply;
}

/* 8. Dense f32 GEMM + Row Softmax/Dot AI Kernel (N=384) */
static int64_t bench_matmul_f32(void) {
    const int n = 512;
    const size_t nn = (size_t)n * (size_t)n;
    float *a = (float *)malloc(nn * sizeof(float));
    float *b = (float *)malloc(nn * sizeof(float));
    float *c = (float *)calloc(nn, sizeof(float));
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            a[i * n + k] = (float)(((i * 131 + k * 17) % 251) - 125) * 0.004f;
            b[i * n + k] = (float)(((i * 73 + k * 29) % 251) - 125) * 0.004f;
        }
    }
    for (int i = 0; i < n; i++) {
        float *ci = c + (size_t)i * (size_t)n;
        const float *ai = a + (size_t)i * (size_t)n;
        for (int k = 0; k < n; k++) {
            float aik = ai[k];
            const float *bk = b + (size_t)k * (size_t)n;
            for (int j = 0; j < n; j++) {
                ci[j] += aik * bk[j];
            }
        }
    }
    double score = 0.0;
    for (int i = 0; i < n; i++) {
        const float *ci = c + (size_t)i * (size_t)n;
        float mx = ci[0];
        for (int j = 1; j < n; j++) {
            if (ci[j] > mx) mx = ci[j];
        }
        double denom = 0.0;
        for (int j = 0; j < n; j++) {
            denom += exp((double)(ci[j] - mx));
        }
        score += ((double)(ci[i] - mx) + 10.0) / denom;
    }
    free(a); free(b); free(c);
    return (int64_t)llround(score * 1000.0);
}

static void run_one(const char *name, int64_t (*fn)(void)) {
    double t0 = now_ms();
    int64_t chk = fn();
    double t1 = now_ms();
    printf("WORKLOAD %s CHECKSUM=%lld MS=%.3f\n", name, (long long)chk, t1 - t0);
}

int main(int argc, char **argv) {
    const char *w = (argc > 1) ? argv[1] : "all";
    if (strcmp(w, "all") == 0 || strcmp(w, "sieve") == 0) run_one("sieve", bench_sieve);
    if (strcmp(w, "all") == 0 || strcmp(w, "sort") == 0) run_one("sort", bench_sort);
    if (strcmp(w, "all") == 0 || strcmp(w, "binary_trees") == 0) run_one("binary_trees", bench_binary_trees);
    if (strcmp(w, "all") == 0 || strcmp(w, "hashmap") == 0) run_one("hashmap", bench_hashmap);
    if (strcmp(w, "all") == 0 || strcmp(w, "nbody") == 0) run_one("nbody", bench_nbody);
    if (strcmp(w, "all") == 0 || strcmp(w, "spectralnorm") == 0) run_one("spectralnorm", bench_spectralnorm);
    if (strcmp(w, "all") == 0 || strcmp(w, "ledger_verified") == 0) run_one("ledger_verified", bench_ledger_verified);
    if (strcmp(w, "all") == 0 || strcmp(w, "matmul_f32") == 0) run_one("matmul_f32", bench_matmul_f32);
    return 0;
}
