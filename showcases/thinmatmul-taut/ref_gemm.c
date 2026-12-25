/*
 * showcases/thinmatmul-taut/ref_gemm.c
 * Exact C11 reference implementation matching Pure-Taut `thinmatmul.taut`:
 *   - Identical SplitMix64 deterministic matrix generator (bit-exact inputs)
 *   - Identical algorithms:
 *       1. thin_blocked  (Block-Lifted ThinMatmul over R^(b x b) x R^(b x c))
 *       2. tiled_gemm    (Cache-tiled ikj GEMM baseline)
 *       3. thin_two_cols (Exact izulin/thinmatmul Sec. 2 Ex. 2.1 TwoColumns)
 *       4. thin_tensor4  (Depth-2 tensor power TwoColumns^(x2) for <N, N, 4>)
 *       5. accelerate    (Optional Apple Accelerate cblas_dgemm ceiling, -DUSE_ACCELERATE)
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef USE_ACCELERATE
#include <Accelerate/Accelerate.h>
#endif

static inline int min_int(int a, int b) { return a < b ? a : b; }

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void fill_deterministic(double *data, int rows, int cols, uint64_t seed) {
    int total = rows * cols;
    uint64_t st = seed;
    for (int i = 0; i < total; i++) {
        st += 0x9E3779B97F4A7C15ULL;
        uint64_t z = st;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        z = z ^ (z >> 31);
        uint64_t mant = (z >> 11) & 0x1FFFFFFFFFFFFFULL;
        data[i] = (double)mant / 9007199254740992.0 - 0.5;
    }
}

static double frobenius_norm(const double *data, int total) {
    double acc = 0.0;
    for (int i = 0; i < total; i++) {
        double v = data[i];
        acc += v * v;
    }
    return acc > 0.0 ? sqrt(acc) : 0.0;
}

static double max_abs_diff(const double *a, const double *b, int total) {
    double mx = 0.0;
    for (int i = 0; i < total; i++) {
        double d = fabs(a[i] - b[i]);
        if (d > mx) mx = d;
    }
    return mx;
}

static void gemm_block_f64(
    const double *restrict m,
    const double *restrict ab,
    double *restrict p,
    int b,
    int c
) {
    int bc = b * c;
    memset(p, 0, (size_t)bc * sizeof(double));
    for (int r = 0; r < b; r++) {
        const double *m_row = m + r * b;
        double *p_row = p + r * c;
        for (int k = 0; k < b; k++) {
            double mk = m_row[k];
            const double *ab_row = ab + k * c;
            for (int col = 0; col < c; col++) {
                p_row[col] += mk * ab_row[col];
            }
        }
    }
}

static void gemm_block_sub_f64(
    const double *restrict m,
    const double *restrict y,
    double *restrict acc,
    int b,
    int c
) {
    for (int r = 0; r < b; r++) {
        const double *m_row = m + r * b;
        double *a_row = acc + r * c;
        for (int k = 0; k < b; k++) {
            double mk = m_row[k];
            const double *y_row = y + k * c;
            for (int col = 0; col < c; col++) {
                a_row[col] -= mk * y_row[col];
            }
        }
    }
}

static void tiled_gemm_region_f64(
    const double *restrict a,
    const double *restrict b,
    double *restrict out,
    int m_dim,
    int k_dim,
    int n_dim,
    int r_start,
    int r_end,
    int k_start,
    int k_end,
    int c_start,
    int c_end,
    int tile
) {
    (void)m_dim;
    for (int i0 = r_start; i0 < r_end; i0 += tile) {
        int i_max = min_int(i0 + tile, r_end);
        for (int k0 = k_start; k0 < k_end; k0 += tile) {
            int k_max = min_int(k0 + tile, k_end);
            for (int j0 = c_start; j0 < c_end; j0 += tile) {
                int j_max = min_int(j0 + tile, c_end);
                for (int i = i0; i < i_max; i++) {
                    const double *a_row = a + i * k_dim;
                    double *o_row = out + i * n_dim;
                    for (int kk = k0; kk < k_max; kk++) {
                        double aik = a_row[kk];
                        const double *b_row = b + kk * n_dim;
                        for (int j = j0; j < j_max; j++) {
                            o_row[j] += aik * b_row[j];
                        }
                    }
                }
            }
        }
    }
}

static void tiled_gemm_f64(
    const double *a,
    const double *b,
    double *out,
    int m_dim,
    int k_dim,
    int n_dim,
    int tile
) {
    memset(out, 0, (size_t)m_dim * (size_t)n_dim * sizeof(double));
    tiled_gemm_region_f64(a, b, out, m_dim, k_dim, n_dim, 0, m_dim, 0, k_dim, 0, n_dim, tile);
}

static void load_block_f64(
    const double *restrict src,
    int cols,
    int r0,
    int c0,
    double *restrict dst,
    int b
) {
    for (int r = 0; r < b; r++) {
        memcpy(dst + r * b, src + (r0 + r) * cols + c0, (size_t)b * sizeof(double));
    }
}

static void pack_panel_f64(
    const double *restrict y,
    int n_dim,
    int r0,
    int col0,
    double *restrict dst,
    int s,
    int b,
    int c
) {
    int rows = s * b;
    for (int r = 0; r < rows; r++) {
        memcpy(dst + r * c, y + (r0 + r) * n_dim + col0, (size_t)c * sizeof(double));
    }
}

static void thin_blocked_f64(
    const double *a,
    const double *b,
    double *out,
    int m_dim,
    int k_dim,
    int n_dim,
    int blk,
    int panel_half
) {
    memset(out, 0, (size_t)m_dim * (size_t)n_dim * sizeof(double));
    int min_mk = min_int(m_dim, k_dim);
    int two_b = 2 * blk;
    int s = min_mk / two_b;
    if (s < 1 || n_dim < 2) {
        tiled_gemm_region_f64(a, b, out, m_dim, k_dim, n_dim, 0, m_dim, 0, k_dim, 0, n_dim, blk);
        return;
    }

    int d = s * two_b;
    int half_d = s * blk;
    int c = (n_dim >= 2 * panel_half) ? panel_half : (n_dim / 2);
    int strip_w = 2 * c;
    int blk2 = blk * blk;
    int p_elem = blk * c;
    int panel_len = s * p_elem;
    int rsum_len = s * blk2;

    double *px = (double *)malloc((size_t)panel_len * sizeof(double));
    double *py = (double *)malloc((size_t)panel_len * sizeof(double));
    double *pu = (double *)malloc((size_t)panel_len * sizeof(double));
    double *pv = (double *)malloc((size_t)panel_len * sizeof(double));
    double *a_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *bt_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *comb_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *comb_sum = (double *)malloc((size_t)blk2 * sizeof(double));
    double *ab_buf = (double *)malloc((size_t)p_elem * sizeof(double));
    double *p_buf = (double *)malloc((size_t)p_elem * sizeof(double));
    double *fwd_d = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_d = (double *)malloc((size_t)panel_len * sizeof(double));
    double *fwd_t = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_t = (double *)malloc((size_t)panel_len * sizeof(double));
    double *fwd_c = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_c = (double *)malloc((size_t)panel_len * sizeof(double));
    double *rsum_a = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *csum_a = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *rsum_bt = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *csum_bt = (double *)malloc((size_t)rsum_len * sizeof(double));

    int col0 = 0;
    while (col0 + strip_w <= n_dim) {
        pack_panel_f64(b, n_dim, 0, col0, px, s, blk, c);
        pack_panel_f64(b, n_dim, 0, col0 + c, py, s, blk, c);
        pack_panel_f64(b, n_dim, half_d, col0, pu, s, blk, c);
        pack_panel_f64(b, n_dim, half_d, col0 + c, pv, s, blk, c);

        for (int row_half = 0; row_half < 2; row_half++) {
            memset(fwd_d, 0, (size_t)panel_len * sizeof(double));
            memset(bwd_d, 0, (size_t)panel_len * sizeof(double));
            memset(fwd_t, 0, (size_t)panel_len * sizeof(double));
            memset(bwd_t, 0, (size_t)panel_len * sizeof(double));
            memset(fwd_c, 0, (size_t)panel_len * sizeof(double));
            memset(bwd_c, 0, (size_t)panel_len * sizeof(double));
            memset(rsum_a, 0, (size_t)rsum_len * sizeof(double));
            memset(csum_a, 0, (size_t)rsum_len * sizeof(double));
            memset(rsum_bt, 0, (size_t)rsum_len * sizeof(double));
            memset(csum_bt, 0, (size_t)rsum_len * sizeof(double));

            int r_base = row_half * half_d;
            for (int bi = 0; bi < s; bi++) {
                int i_off = bi * p_elem;
                int i_moff = bi * blk2;
                for (int bj = 0; bj < s; bj++) {
                    int j_off = bj * p_elem;
                    int j_moff = bj * blk2;
                    load_block_f64(a, k_dim, r_base + bi * blk, bj * blk, a_blk, blk);
                    load_block_f64(a, k_dim, r_base + bj * blk, half_d + bi * blk, bt_blk, blk);
                    for (int t = 0; t < blk2; t++) {
                        double av = a_blk[t];
                        double bv = bt_blk[t];
                        comb_blk[t] = av + bv;
                        rsum_a[i_moff + t] += av;
                        csum_a[j_moff + t] += av;
                        rsum_bt[i_moff + t] += bv;
                        csum_bt[j_moff + t] += bv;
                    }

                    // Call 1 (Direct)
                    for (int t = 0; t < p_elem; t++) ab_buf[t] = px[j_off + t] + pv[i_off + t];
                    gemm_block_f64(a_blk, ab_buf, p_buf, blk, c);
                    for (int t = 0; t < p_elem; t++) {
                        fwd_d[i_off + t] += p_buf[t];
                        bwd_d[j_off + t] += p_buf[t];
                    }

                    // Call 2 (Transpose)
                    for (int t = 0; t < p_elem; t++) ab_buf[t] = py[j_off + t] + pu[i_off + t];
                    gemm_block_f64(bt_blk, ab_buf, p_buf, blk, c);
                    for (int t = 0; t < p_elem; t++) {
                        fwd_t[i_off + t] += p_buf[t];
                        bwd_t[j_off + t] += p_buf[t];
                    }

                    // Call 3 (Combined)
                    for (int t = 0; t < p_elem; t++) ab_buf[t] = py[j_off + t] + pv[i_off + t];
                    gemm_block_f64(comb_blk, ab_buf, p_buf, blk, c);
                    for (int t = 0; t < p_elem; t++) {
                        fwd_c[i_off + t] += p_buf[t];
                        bwd_c[j_off + t] += p_buf[t];
                    }
                }
            }

            for (int m = 0; m < s; m++) {
                int m_off = m * p_elem;
                int m_moff = m * blk2;
                gemm_block_sub_f64(rsum_a + m_moff, pv + m_off, fwd_d + m_off, blk, c);
                gemm_block_sub_f64(rsum_bt + m_moff, pu + m_off, fwd_t + m_off, blk, c);
                for (int t = 0; t < blk2; t++) comb_sum[t] = rsum_a[m_moff + t] + rsum_bt[m_moff + t];
                gemm_block_sub_f64(comb_sum, pv + m_off, fwd_c + m_off, blk, c);

                gemm_block_sub_f64(csum_a + m_moff, px + m_off, bwd_d + m_off, blk, c);
                gemm_block_sub_f64(csum_bt + m_moff, py + m_off, bwd_t + m_off, blk, c);
                for (int t = 0; t < blk2; t++) comb_sum[t] = csum_a[m_moff + t] + csum_bt[m_moff + t];
                gemm_block_sub_f64(comb_sum, py + m_off, bwd_c + m_off, blk, c);
            }

            for (int r = 0; r < half_d; r++) {
                int p_row = r * c;
                double *out0 = out + (r_base + r) * n_dim + col0;
                double *out1 = out0 + c;
                for (int col = 0; col < c; col++) {
                    int idx = p_row + col;
                    out0[col] = fwd_d[idx] + bwd_t[idx];
                    out1[col] = (fwd_c[idx] - fwd_t[idx]) + (bwd_c[idx] - bwd_d[idx]);
                }
            }
        }
        col0 += strip_w;
    }

    if (col0 < n_dim) {
        tiled_gemm_region_f64(a, b, out, m_dim, k_dim, n_dim, 0, d, 0, d, col0, n_dim, blk);
    }
    if (d < k_dim) {
        tiled_gemm_region_f64(a, b, out, m_dim, k_dim, n_dim, 0, d, d, k_dim, 0, n_dim, blk);
    }
    if (d < m_dim) {
        tiled_gemm_region_f64(a, b, out, m_dim, k_dim, n_dim, d, m_dim, 0, k_dim, 0, n_dim, blk);
    }

    free(px); free(py); free(pu); free(pv);
    free(a_blk); free(bt_blk); free(comb_blk); free(comb_sum);
    free(ab_buf); free(p_buf);
    free(fwd_d); free(bwd_d); free(fwd_t); free(bwd_t); free(fwd_c); free(bwd_c);
    free(rsum_a); free(csum_a); free(rsum_bt); free(csum_bt);
}

static void thin_two_columns_core(
    const double *x,
    const double *y,
    double *out,
    int n,
    double *scratch
) {
    int s = (n + 1) / 2;
    double *vx = scratch;
    double *vy = vx + s;
    double *vu = vy + s;
    double *vv = vu + s;
    double *fwd_d = vv + s;
    double *bwd_d = fwd_d + s;
    double *fwd_t = bwd_d + s;
    double *bwd_t = fwd_t + s;
    double *fwd_c = bwd_t + s;
    double *bwd_c = fwd_c + s;
    double *rsum_a = bwd_c + s;
    double *csum_a = rsum_a + s;
    double *rsum_bt = csum_a + s;
    double *csum_bt = rsum_bt + s;

    for (int j = 0; j < s; j++) {
        vx[j] = y[j * 2];
        vy[j] = y[j * 2 + 1];
        int bot = s + j;
        if (bot < n) {
            vu[j] = y[bot * 2];
            vv[j] = y[bot * 2 + 1];
        } else {
            vu[j] = 0.0;
            vv[j] = 0.0;
        }
    }

    for (int row_half = 0; row_half < 2; row_half++) {
        int r_base = row_half * s;
        memset(fwd_d, 0, (size_t)(10 * s) * sizeof(double));
        for (int i = 0; i < s; i++) {
            int gr_i = r_base + i;
            int gc_b = s + i;
            double vi = vv[i];
            double ui = vu[i];
            double fd_acc = 0.0, ft_acc = 0.0, fc_acc = 0.0, ra_acc = 0.0, rbt_acc = 0.0;
            for (int k = 0; k < s; k++) {
                double a_val = (gr_i < n) ? x[gr_i * n + k] : 0.0;
                int gr_k = r_base + k;
                double bt_val = (gr_k < n && gc_b < n) ? x[gr_k * n + gc_b] : 0.0;
                double comb_val = a_val + bt_val;
                double pd = a_val * (vx[k] + vi);
                double pt = bt_val * (vy[k] + ui);
                double pc = comb_val * (vy[k] + vi);
                fd_acc += pd; ft_acc += pt; fc_acc += pc;
                bwd_d[k] += pd; bwd_t[k] += pt; bwd_c[k] += pc;
                ra_acc += a_val; rbt_acc += bt_val;
                csum_a[k] += a_val; csum_bt[k] += bt_val;
            }
            fwd_d[i] = fd_acc; fwd_t[i] = ft_acc; fwd_c[i] = fc_acc;
            rsum_a[i] = ra_acc; rsum_bt[i] = rbt_acc;
        }
        for (int m = 0; m < s; m++) {
            double fd = fwd_d[m] - rsum_a[m] * vv[m];
            double ft = fwd_t[m] - rsum_bt[m] * vu[m];
            double fc = fwd_c[m] - (rsum_a[m] + rsum_bt[m]) * vv[m];
            double bd = bwd_d[m] - csum_a[m] * vx[m];
            double bt = bwd_t[m] - csum_bt[m] * vy[m];
            double bc = bwd_c[m] - (csum_a[m] + csum_bt[m]) * vy[m];
            int gr = r_base + m;
            if (gr < n) {
                out[gr * 2] = fd + bt;
                out[gr * 2 + 1] = (fc - ft) + (bc - bd);
            }
        }
    }
}

static int choose_tensor4_s2(int n) {
    if (n < 4) return 1;
    int q = n / 4;
    int root = 1;
    while ((root + 1) * (root + 1) <= q && root < 64) root++;
    if (n % 4 == 0) {
        int best = root;
        while (best > 1 && q % best != 0) best--;
        if (q % best == 0 && best * 2 >= root) return best;
    }
    return root;
}

static void load_padded_block_f64(const double *src, int n, int r0, int c0, double *dst, int b) {
    for (int r = 0; r < b; r++) {
        int gr = r0 + r;
        for (int k = 0; k < b; k++) {
            int gc = c0 + k;
            dst[r * b + k] = (gr < n && gc < n) ? src[gr * n + gc] : 0.0;
        }
    }
}

static void thin_tensor4_f64(const double *x, const double *y, double *out, int n) {
    int s2 = choose_tensor4_s2(n);
    int blk = 2 * s2;
    int s1 = (n + 2 * blk - 1) / (2 * blk);
    int half_n = s1 * blk;
    int blk2 = blk * blk;
    int p_elem = blk * 2;
    int panel_len = s1 * p_elem;
    int rsum_len = s1 * blk2;

    double *px = (double *)calloc((size_t)panel_len, sizeof(double));
    double *py = (double *)calloc((size_t)panel_len, sizeof(double));
    double *pu = (double *)calloc((size_t)panel_len, sizeof(double));
    double *pv = (double *)calloc((size_t)panel_len, sizeof(double));
    for (int r = 0; r < half_n; r++) {
        if (r < n) {
            px[r * 2] = y[r * 4]; px[r * 2 + 1] = y[r * 4 + 1];
            py[r * 2] = y[r * 4 + 2]; py[r * 2 + 1] = y[r * 4 + 3];
        }
        int br = half_n + r;
        if (br < n) {
            pu[r * 2] = y[br * 4]; pu[r * 2 + 1] = y[br * 4 + 1];
            pv[r * 2] = y[br * 4 + 2]; pv[r * 2 + 1] = y[br * 4 + 3];
        }
    }

    double *a_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *bt_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *comb_blk = (double *)malloc((size_t)blk2 * sizeof(double));
    double *comb_sum = (double *)malloc((size_t)blk2 * sizeof(double));
    double *ab_buf = (double *)malloc((size_t)p_elem * sizeof(double));
    double *p_buf = (double *)malloc((size_t)p_elem * sizeof(double));
    double *fwd_d = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_d = (double *)malloc((size_t)panel_len * sizeof(double));
    double *fwd_t = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_t = (double *)malloc((size_t)panel_len * sizeof(double));
    double *fwd_c = (double *)malloc((size_t)panel_len * sizeof(double));
    double *bwd_c = (double *)malloc((size_t)panel_len * sizeof(double));
    double *rsum_a = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *csum_a = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *rsum_bt = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *csum_bt = (double *)malloc((size_t)rsum_len * sizeof(double));
    double *inner_scratch = (double *)malloc((size_t)(14 * s2) * sizeof(double));

    for (int row_half = 0; row_half < 2; row_half++) {
        memset(fwd_d, 0, (size_t)panel_len * sizeof(double));
        memset(bwd_d, 0, (size_t)panel_len * sizeof(double));
        memset(fwd_t, 0, (size_t)panel_len * sizeof(double));
        memset(bwd_t, 0, (size_t)panel_len * sizeof(double));
        memset(fwd_c, 0, (size_t)panel_len * sizeof(double));
        memset(bwd_c, 0, (size_t)panel_len * sizeof(double));
        memset(rsum_a, 0, (size_t)rsum_len * sizeof(double));
        memset(csum_a, 0, (size_t)rsum_len * sizeof(double));
        memset(rsum_bt, 0, (size_t)rsum_len * sizeof(double));
        memset(csum_bt, 0, (size_t)rsum_len * sizeof(double));

        int r_base = row_half * half_n;
        for (int bi = 0; bi < s1; bi++) {
            int i_off = bi * p_elem;
            int i_moff = bi * blk2;
            for (int bj = 0; bj < s1; bj++) {
                int j_off = bj * p_elem;
                int j_moff = bj * blk2;
                load_padded_block_f64(x, n, r_base + bi * blk, bj * blk, a_blk, blk);
                load_padded_block_f64(x, n, r_base + bj * blk, half_n + bi * blk, bt_blk, blk);
                for (int t = 0; t < blk2; t++) {
                    double av = a_blk[t], bv = bt_blk[t];
                    comb_blk[t] = av + bv;
                    rsum_a[i_moff + t] += av; csum_a[j_moff + t] += av;
                    rsum_bt[i_moff + t] += bv; csum_bt[j_moff + t] += bv;
                }
                for (int t = 0; t < p_elem; t++) ab_buf[t] = px[j_off + t] + pv[i_off + t];
                thin_two_columns_core(a_blk, ab_buf, p_buf, blk, inner_scratch);
                for (int t = 0; t < p_elem; t++) { fwd_d[i_off + t] += p_buf[t]; bwd_d[j_off + t] += p_buf[t]; }

                for (int t = 0; t < p_elem; t++) ab_buf[t] = py[j_off + t] + pu[i_off + t];
                thin_two_columns_core(bt_blk, ab_buf, p_buf, blk, inner_scratch);
                for (int t = 0; t < p_elem; t++) { fwd_t[i_off + t] += p_buf[t]; bwd_t[j_off + t] += p_buf[t]; }

                for (int t = 0; t < p_elem; t++) ab_buf[t] = py[j_off + t] + pv[i_off + t];
                thin_two_columns_core(comb_blk, ab_buf, p_buf, blk, inner_scratch);
                for (int t = 0; t < p_elem; t++) { fwd_c[i_off + t] += p_buf[t]; bwd_c[j_off + t] += p_buf[t]; }
            }
        }
        for (int m = 0; m < s1; m++) {
            int m_off = m * p_elem;
            int m_moff = m * blk2;
            thin_two_columns_core(rsum_a + m_moff, pv + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) fwd_d[m_off + t] -= p_buf[t];
            thin_two_columns_core(rsum_bt + m_moff, pu + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) fwd_t[m_off + t] -= p_buf[t];
            for (int t = 0; t < blk2; t++) comb_sum[t] = rsum_a[m_moff + t] + rsum_bt[m_moff + t];
            thin_two_columns_core(comb_sum, pv + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) fwd_c[m_off + t] -= p_buf[t];

            thin_two_columns_core(csum_a + m_moff, px + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) bwd_d[m_off + t] -= p_buf[t];
            thin_two_columns_core(csum_bt + m_moff, py + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) bwd_t[m_off + t] -= p_buf[t];
            for (int t = 0; t < blk2; t++) comb_sum[t] = csum_a[m_moff + t] + csum_bt[m_moff + t];
            thin_two_columns_core(comb_sum, py + m_off, p_buf, blk, inner_scratch);
            for (int t = 0; t < p_elem; t++) bwd_c[m_off + t] -= p_buf[t];
        }
        for (int lr = 0; lr < half_n; lr++) {
            int gr = r_base + lr;
            if (gr < n) {
                int p0 = lr * 2, p1 = p0 + 1;
                out[gr * 4] = fwd_d[p0] + bwd_t[p0];
                out[gr * 4 + 1] = fwd_d[p1] + bwd_t[p1];
                out[gr * 4 + 2] = (fwd_c[p0] - fwd_t[p0]) + (bwd_c[p0] - bwd_d[p0]);
                out[gr * 4 + 3] = (fwd_c[p1] - fwd_t[p1]) + (bwd_c[p1] - bwd_d[p1]);
            }
        }
    }

    free(px); free(py); free(pu); free(pv);
    free(a_blk); free(bt_blk); free(comb_blk); free(comb_sum);
    free(ab_buf); free(p_buf);
    free(fwd_d); free(bwd_d); free(fwd_t); free(bwd_t); free(fwd_c); free(bwd_c);
    free(rsum_a); free(csum_a); free(rsum_bt); free(csum_bt);
    free(inner_scratch);
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv) {
    const char *algo = "thin";
    int m_dim = 1024, k_dim = -1, n_dim = 64;
    int blk = 32, panel = 32, runs = 5, warmup = 1;
    int do_verify = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--algo") == 0 && i + 1 < argc) algo = argv[++i];
        else if (strcmp(argv[i], "--m") == 0 && i + 1 < argc) m_dim = atoi(argv[++i]);
        else if (strcmp(argv[i], "--k") == 0 && i + 1 < argc) k_dim = atoi(argv[++i]);
        else if (strcmp(argv[i], "--n") == 0 && i + 1 < argc) n_dim = atoi(argv[++i]);
        else if (strcmp(argv[i], "--block") == 0 && i + 1 < argc) blk = atoi(argv[++i]);
        else if (strcmp(argv[i], "--panel") == 0 && i + 1 < argc) panel = atoi(argv[++i]);
        else if (strcmp(argv[i], "--runs") == 0 && i + 1 < argc) runs = atoi(argv[++i]);
        else if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc) warmup = atoi(argv[++i]);
        else if (strcmp(argv[i], "--verify") == 0) do_verify = 1;
    }
    if (k_dim < 0) k_dim = m_dim;

    double *a = (double *)malloc((size_t)m_dim * (size_t)k_dim * sizeof(double));
    double *b = (double *)malloc((size_t)k_dim * (size_t)n_dim * sizeof(double));
    double *out = (double *)malloc((size_t)m_dim * (size_t)n_dim * sizeof(double));
    fill_deterministic(a, m_dim, k_dim, 0x123456789ABCDEF0ULL);
    fill_deterministic(b, k_dim, n_dim, 0x0FEDCBA987654321ULL);

    double *tc_scratch = NULL;
    if (strcmp(algo, "two_cols") == 0) {
        int s = (m_dim + 1) / 2;
        tc_scratch = (double *)malloc((size_t)(14 * s) * sizeof(double));
    }

    uint64_t *times = (uint64_t *)malloc((size_t)runs * sizeof(uint64_t));
    for (int it = -warmup; it < runs; it++) {
        uint64_t t0 = now_ns();
        if (strcmp(algo, "tiled") == 0) {
            tiled_gemm_f64(a, b, out, m_dim, k_dim, n_dim, blk);
        } else if (strcmp(algo, "two_cols") == 0) {
            thin_two_columns_core(a, b, out, m_dim, tc_scratch);
        } else if (strcmp(algo, "tensor4") == 0) {
            thin_tensor4_f64(a, b, out, m_dim);
#ifdef USE_ACCELERATE
        } else if (strcmp(algo, "accelerate") == 0) {
            cblas_dgemm(
                CblasRowMajor, CblasNoTrans, CblasNoTrans,
                m_dim, n_dim, k_dim, 1.0, a, k_dim, b, n_dim, 0.0, out, n_dim
            );
#endif
        } else {
            thin_blocked_f64(a, b, out, m_dim, k_dim, n_dim, blk, panel);
        }
        uint64_t t1 = now_ns();
        if (it >= 0) times[it] = (t1 > t0) ? (t1 - t0) : 1ULL;
    }

    qsort(times, (size_t)runs, sizeof(uint64_t), cmp_u64);
    uint64_t med_ns = times[runs / 2];
    double med_ms = (double)med_ns / 1e6;
    double flops = 2.0 * (double)m_dim * (double)k_dim * (double)n_dim;
    double gflops = flops / (double)med_ns;
    double frob = frobenius_norm(out, m_dim * n_dim);

    int64_t naive_mults = (int64_t)m_dim * (int64_t)k_dim * (int64_t)n_dim;
    int64_t thin_mults = naive_mults;
    const char *label = "thin_blocked";
    if (strcmp(algo, "tiled") == 0) {
        label = "tiled_gemm";
    } else if (strcmp(algo, "accelerate") == 0) {
        label = "accelerate_dgemm";
    } else if (strcmp(algo, "two_cols") == 0) {
        label = "thin_two_cols";
        int64_t s = (m_dim + 1) / 2;
        thin_mults = 6 * (s * s + 2 * s);
    } else if (strcmp(algo, "tensor4") == 0) {
        label = "thin_tensor4";
        int64_t s2 = choose_tensor4_s2(m_dim);
        int64_t b2 = 2 * s2;
        int64_t s1 = (m_dim + 2 * b2 - 1) / (2 * b2);
        thin_mults = 36 * (s1 * s1 + 2 * s1) * (s2 * s2 + 2 * s2);
    } else {
        int min_mk = min_int(m_dim, k_dim);
        int s = min_mk / (2 * blk);
        if (s >= 1 && n_dim >= 2) {
            int d = s * 2 * blk;
            int c_eff = (n_dim >= 2 * panel) ? panel : (n_dim / 2);
            int n_strips = n_dim / (2 * c_eff);
            int covered_n = n_strips * 2 * c_eff;
            int64_t core = (int64_t)n_strips * 6LL * ((int64_t)s * s + 2LL * s)
                * (int64_t)blk * blk * c_eff;
            thin_mults = core + (naive_mults - (int64_t)d * d * covered_n);
        }
    }
    double red_pct = (1.0 - (double)thin_mults / (double)naive_mults) * 100.0;

    printf(
        "algo=%s shape=%dx%dx%d block=%d panel=%d runs=%d median_ms=%.4f gflops=%.3f thin_mults=%lld naive_mults=%lld mul_reduction_pct=%.2f frob=%.10f\n",
        label, m_dim, k_dim, n_dim, blk, panel, runs, med_ms, gflops,
        (long long)thin_mults, (long long)naive_mults, red_pct, frob
    );

    if (do_verify) {
        double *ref = (double *)malloc((size_t)m_dim * (size_t)n_dim * sizeof(double));
        tiled_gemm_f64(a, b, ref, m_dim, k_dim, n_dim, blk);
        double mx = max_abs_diff(out, ref, m_dim * n_dim);
        double denom = frobenius_norm(a, m_dim * k_dim) * frobenius_norm(b, k_dim * n_dim);
        double rel = denom > 0.0 ? mx / denom : mx;
        printf("verify: max_abs=%.6e rel_err=%.6e\n", mx, rel);
        free(ref);
    }

    free(a); free(b); free(out); free(times); free(tc_scratch);
    return 0;
}
