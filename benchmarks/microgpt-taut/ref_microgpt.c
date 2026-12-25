/*
 * ref_microgpt.c — Exact-algorithm C11 + ARM64 NEON reference implementation
 * matching vixhal-baraiya/microgpt-blood (commit 4047c58) line-for-line.
 *
 * Model: 1-layer, 4-head, 16-dim char-level GPT (4,192 params for vocab=27),
 * block_size=16, mlp_dim=64 (ReLU^2), RMSNorm, Adam + cosine LR, 20k steps,
 * followed by 5,000,000-token single-core autoregressive sampling benchmark.
 *
 * Supports:
 *   ./ref_microgpt [corpus_path] [--steps N] [--tokens N] [--warmup N]
 *                  [--strict-exp] [--verify-parity] [--quiet]
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define MICROGPT_NEON 1
#else
#define MICROGPT_NEON 0
#endif

#define N_EMBD      16u
#define N_HEAD      4u
#define N_LAYER     1u
#define BLOCK_SIZE  16u
#define HEAD_DIM    (N_EMBD / N_HEAD)
#define MLP_DIM     (4u * N_EMBD)

#define ATTN_SIZE   (N_EMBD * N_EMBD)
#define FC_SIZE     (MLP_DIM * N_EMBD)
#define LAYER_SIZE  (4u * ATTN_SIZE + 2u * FC_SIZE)

#define ATTN_SCALE  0.5f
#define EXP_SCALE   12102203.1615614f
#define EXP_BIAS    1065353216
#define TEMPERATURE 0.5f
#define TAU_F64     6.283185307179586476925286766559
#define PI_F32      3.14159265358979323846f

static const uint64_t INTERLEAVED[16] = {
    0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15
};
static const uint64_t IN_ORDER[16] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
};

static inline uint64_t now_ns(void) {
    struct timespec ts;
#if defined(CLOCK_UPTIME_RAW)
    clock_gettime(CLOCK_UPTIME_RAW, &ts);
#else
    clock_gettime(CLOCK_MONOTONIC, &ts);
#endif
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* ================================ RNG ================================ */

typedef struct {
    uint64_t state;
} Rng;

static inline Rng rng_new(uint64_t seed) {
    Rng r = { seed };
    return r;
}

static inline uint64_t rng_next(Rng *r) {
    r->state ^= r->state << 13;
    r->state ^= r->state >> 7;
    r->state ^= r->state << 17;
    return r->state;
}

static inline double rng_uniform(Rng *r) {
    return (double)(rng_next(r) >> 11) * (1.0 / 9007199254740992.0);
}

static float rng_gauss(Rng *r, float std_dev) {
    double u1 = rng_uniform(r);
    if (u1 < 1e-30) u1 = 1e-30;
    double u2 = rng_uniform(r);
    return std_dev * (float)(sqrt(-2.0 * log(u1)) * cos(TAU_F64 * u2));
}

/* =========================== Corpus & Tokenizer =========================== */

typedef struct {
    size_t from;
    size_t to;
} Span;

typedef struct {
    uint8_t *text;
    size_t text_len;
    Span *docs;
    size_t n_docs;
} Corpus;

static void rng_shuffle_spans(Rng *r, Span *xs, size_t n) {
    size_t i = n;
    while (i > 1) {
        i -= 1;
        size_t j = (size_t)(rng_uniform(r) * (double)(i + 1));
        Span tmp = xs[i];
        xs[i] = xs[j];
        xs[j] = tmp;
    }
}

static Corpus corpus_parse(uint8_t *buf, size_t len) {
    size_t cap = 1024;
    Span *docs = (Span *)malloc(cap * sizeof(Span));
    size_t n_docs = 0;
    size_t from = 0;
    for (size_t i = 0; i <= len; ++i) {
        if (i == len || buf[i] == '\n') {
            size_t to = i;
            while (to > from && buf[to - 1] == '\r') to -= 1;
            if (to > from) {
                if (n_docs == cap) {
                    cap *= 2;
                    docs = (Span *)realloc(docs, cap * sizeof(Span));
                }
                docs[n_docs].from = from;
                docs[n_docs].to = to;
                n_docs += 1;
            }
            from = i + 1;
        }
    }
    Corpus c = { buf, len, docs, n_docs };
    return c;
}

typedef struct {
    uint64_t ids[256];
    uint8_t chars[256];
    uint64_t n_chars;
} Tokenizer;

static Tokenizer tokenizer_from_corpus(const Corpus *c) {
    int seen[256];
    memset(seen, 0, sizeof(seen));
    for (size_t di = 0; di < c->n_docs; ++di) {
        for (size_t i = c->docs[di].from; i < c->docs[di].to; ++i) {
            seen[c->text[i]] = 1;
        }
    }
    Tokenizer tok;
    memset(&tok, 0, sizeof(tok));
    for (uint64_t b = 0; b < 256; ++b) {
        if (seen[b]) {
            tok.ids[b] = tok.n_chars;
            tok.chars[tok.n_chars] = (uint8_t)b;
            tok.n_chars += 1;
        }
    }
    return tok;
}

static inline uint64_t tok_bos(const Tokenizer *t) { return t->n_chars; }
static inline uint64_t tok_vocab(const Tokenizer *t) { return t->n_chars + 1; }

static size_t tok_encode(const Tokenizer *t, const uint8_t *doc, size_t len, uint64_t out[BLOCK_SIZE + 1]) {
    size_t n = 0;
    out[n++] = tok_bos(t);
    for (size_t i = 0; i < len; ++i) {
        if (n > BLOCK_SIZE) return n;
        out[n++] = t->ids[doc[i]];
    }
    if (n <= BLOCK_SIZE) out[n++] = tok_bos(t);
    return n;
}

/* ================================ Layout ================================ */

typedef struct {
    uint64_t vocab;
    uint64_t wpe;
    uint64_t lm_head;
    uint64_t layers;
    uint64_t total;
} Layout;

typedef struct {
    uint64_t wq, wk, wv, wo, fc1, fc2;
} LayerLayout;

static Layout layout_new(uint64_t vocab) {
    uint64_t embed = vocab * N_EMBD;
    uint64_t lm_head = embed + BLOCK_SIZE * N_EMBD;
    uint64_t layers = lm_head + embed;
    Layout l = { vocab, embed, lm_head, layers, layers + N_LAYER * LAYER_SIZE };
    return l;
}

static inline LayerLayout layout_layer(Layout l, uint64_t li) {
    uint64_t wq = l.layers + li * LAYER_SIZE;
    uint64_t fc1 = wq + 4 * ATTN_SIZE;
    LayerLayout p = {
        wq, wq + ATTN_SIZE, wq + 2 * ATTN_SIZE, wq + 3 * ATTN_SIZE,
        fc1, fc1 + FC_SIZE
    };
    return p;
}

/* =========================== SIMD / Fast Exp =========================== */

static inline float fast_exp_scalar(float x) {
    int32_t bits = (int32_t)(x * EXP_SCALE) + EXP_BIAS;
    float out;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

#if MICROGPT_NEON
typedef float32x4_t f32x4;

static inline f32x4 zero4(void) { return vdupq_n_f32(0.0f); }
static inline f32x4 splat4(float x) { return vdupq_n_f32(x); }
static inline f32x4 load4(const float *p) { return vld1q_f32(p); }
static inline void store4(float *p, f32x4 v) { vst1q_f32(p, v); }
static inline f32x4 add4(f32x4 a, f32x4 b) { return vaddq_f32(a, b); }
static inline f32x4 sub4(f32x4 a, f32x4 b) { return vsubq_f32(a, b); }
static inline f32x4 mul4(f32x4 a, f32x4 b) { return vmulq_f32(a, b); }
static inline f32x4 div4(f32x4 a, f32x4 b) { return vdivq_f32(a, b); }
static inline f32x4 max4(f32x4 a, f32x4 b) { return vmaxq_f32(a, b); }
static inline f32x4 fma4(f32x4 a, f32x4 b, f32x4 c) { return vfmaq_f32(c, a, b); }
static inline f32x4 fma4_lane0(f32x4 acc, f32x4 col, f32x4 x) { return vfmaq_laneq_f32(acc, col, x, 0); }
static inline f32x4 fma4_lane1(f32x4 acc, f32x4 col, f32x4 x) { return vfmaq_laneq_f32(acc, col, x, 1); }
static inline f32x4 fma4_lane2(f32x4 acc, f32x4 col, f32x4 x) { return vfmaq_laneq_f32(acc, col, x, 2); }
static inline f32x4 fma4_lane3(f32x4 acc, f32x4 col, f32x4 x) { return vfmaq_laneq_f32(acc, col, x, 3); }
static inline f32x4 mul4_lane0(f32x4 col, f32x4 x) { return vmulq_laneq_f32(col, x, 0); }

static inline float hsum4(f32x4 v) {
    float a[4];
    vst1q_f32(a, v);
    return (a[0] + a[1]) + (a[2] + a[3]);
}

static inline float reduce_max4(f32x4 v) {
    return vmaxvq_f32(v);
}

static inline f32x4 fast_exp4(f32x4 x) {
    int32x4_t bits = vaddq_s32(vcvtq_s32_f32(vmulq_n_f32(x, EXP_SCALE)), vdupq_n_s32(EXP_BIAS));
    return vreinterpretq_f32_s32(bits);
}

static inline f32x4 strict_exp4(f32x4 x) {
    float a[4];
    vst1q_f32(a, x);
    a[0] = expf(a[0]);
    a[1] = expf(a[1]);
    a[2] = expf(a[2]);
    a[3] = expf(a[3]);
    return vld1q_f32(a);
}
#else
typedef struct { float v[4]; } f32x4;

static inline f32x4 zero4(void) { f32x4 r = {{0,0,0,0}}; return r; }
static inline f32x4 splat4(float x) { f32x4 r = {{x,x,x,x}}; return r; }
static inline f32x4 load4(const float *p) { f32x4 r = {{p[0],p[1],p[2],p[3]}}; return r; }
static inline void store4(float *p, f32x4 x) { for (int i=0;i<4;++i) p[i]=x.v[i]; }
static inline f32x4 add4(f32x4 a, f32x4 b) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=a.v[i]+b.v[i]; return r; }
static inline f32x4 sub4(f32x4 a, f32x4 b) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=a.v[i]-b.v[i]; return r; }
static inline f32x4 mul4(f32x4 a, f32x4 b) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=a.v[i]*b.v[i]; return r; }
static inline f32x4 div4(f32x4 a, f32x4 b) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=a.v[i]/b.v[i]; return r; }
static inline f32x4 max4(f32x4 a, f32x4 b) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=a.v[i]>b.v[i]?a.v[i]:b.v[i]; return r; }
static inline f32x4 fma4(f32x4 a, f32x4 b, f32x4 c) { f32x4 r; for (int i=0;i<4;++i) r.v[i]=fmaf(a.v[i],b.v[i],c.v[i]); return r; }
static inline f32x4 fma4_lane0(f32x4 acc, f32x4 col, f32x4 x) { return fma4(col, splat4(x.v[0]), acc); }
static inline f32x4 fma4_lane1(f32x4 acc, f32x4 col, f32x4 x) { return fma4(col, splat4(x.v[1]), acc); }
static inline f32x4 fma4_lane2(f32x4 acc, f32x4 col, f32x4 x) { return fma4(col, splat4(x.v[2]), acc); }
static inline f32x4 fma4_lane3(f32x4 acc, f32x4 col, f32x4 x) { return fma4(col, splat4(x.v[3]), acc); }
static inline f32x4 mul4_lane0(f32x4 col, f32x4 x) { return mul4(col, splat4(x.v[0])); }
static inline float hsum4(f32x4 v) { return (v.v[0]+v.v[1])+(v.v[2]+v.v[3]); }
static inline float reduce_max4(f32x4 v) {
    float a = v.v[0] > v.v[1] ? v.v[0] : v.v[1];
    float b = v.v[2] > v.v[3] ? v.v[2] : v.v[3];
    return a > b ? a : b;
}
static inline f32x4 fast_exp4(f32x4 x) {
    f32x4 r;
    for (int i = 0; i < 4; ++i) r.v[i] = fast_exp_scalar(x.v[i]);
    return r;
}
static inline f32x4 strict_exp4(f32x4 x) {
    f32x4 r;
    for (int i = 0; i < 4; ++i) r.v[i] = expf(x.v[i]);
    return r;
}
#endif

static inline float dot4(const float *a, const float *b) {
    return hsum4(mul4(load4(a), load4(b)));
}

static inline void matvec(const float *w, const float *x, float *out, size_t nout, size_t nin) {
    for (size_t r = 0; r < nout; ++r) {
        const float *row = w + r * nin;
        f32x4 s0 = zero4();
        f32x4 s1 = zero4();
        for (size_t c = 0; c < nin; c += 8) {
            s0 = fma4(load4(row + c), load4(x + c), s0);
            s1 = fma4(load4(row + c + 4), load4(x + c + 4), s1);
        }
        out[r] = hsum4(add4(s0, s1));
    }
}

static inline void axpy(float *y, float s, const float *x, size_t n) {
    f32x4 vs = splat4(s);
    for (size_t c = 0; c < n; c += 4) {
        store4(y + c, fma4(vs, load4(x + c), load4(y + c)));
    }
}

static inline void matvec_bwd(const float *w, float *dw, size_t at, const float *x,
                              const float *dout, float *dx, size_t nout, size_t nin) {
    for (size_t r = 0; r < nout; ++r) {
        axpy(dx, dout[r], w + at + r * nin, nin);
        axpy(dw + at + r * nin, dout[r], x, nin);
    }
}

static inline float rmsnorm16(const float x[16], float out[16]) {
    f32x4 ss = zero4();
    for (size_t i = 0; i < 4; ++i) {
        f32x4 v = load4(x + 4 * i);
        ss = fma4(v, v, ss);
    }
    float scale = 1.0f / sqrtf(hsum4(ss) / 16.0f + 1e-5f);
    for (size_t i = 0; i < 16; ++i) out[i] = x[i] * scale;
    return scale;
}

static inline void rmsnorm16_bwd(const float x[16], float scale, const float dout[16], float dx[16]) {
    float dot = 0.0f;
    for (size_t i = 0; i < 4; ++i) dot += dot4(dout + 4 * i, x + 4 * i);
    float coeff = scale * scale * scale / 16.0f * dot;
    for (size_t i = 0; i < 16; ++i) dx[i] += scale * dout[i] - coeff * x[i];
}

static void softmax_exact(const float *logits, float *probs, size_t n) {
    float mx = logits[0];
    for (size_t i = 1; i < n; ++i) {
        if (logits[i] > mx) mx = logits[i];
    }
    float sum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        probs[i] = expf(logits[i] - mx);
        sum += probs[i];
    }
    float inv = 1.0f / sum;
    for (size_t i = 0; i < n; ++i) probs[i] *= inv;
}

/* =============================== Trainer =============================== */

typedef struct {
    float x_in[16];
    float xn_attn[16];
    float scale_attn;
    float q[16];
    float aw[64];
    float attn_out[16];
    float x_mid[16];
    float xn_mlp[16];
    float scale_mlp;
    float mlp_pre[64];
    float mlp_post[64];
} LayerActs;

typedef struct {
    float x_embed[16];
    float scale_init;
    float x_out[16];
} PosActs;

typedef struct {
    Layout layout;
    float *weights;
    float *grads;
    float *adam_m;
    float *adam_v;
    float *keys;
    float *vals;
    float *d_keys;
    float *d_vals;
    PosActs pos_acts[BLOCK_SIZE];
    LayerActs layer_acts[BLOCK_SIZE * N_LAYER];
    float *logits;
    float *probs;
    float *d_logits;
} Trainer;

static float *init_params(Layout l, Rng *rng) {
    float *w = (float *)malloc(l.total * sizeof(float));
    size_t idx = 0;
    for (uint64_t i = 0; i < l.layers; ++i) w[idx++] = rng_gauss(rng, 0.02f);
    for (uint64_t li = 0; li < N_LAYER; ++li) {
        for (uint64_t i = 0; i < 3 * ATTN_SIZE; ++i) w[idx++] = rng_gauss(rng, 0.02f);
        for (uint64_t i = 0; i < ATTN_SIZE; ++i) w[idx++] = rng_gauss(rng, 0.0f);
        for (uint64_t i = 0; i < FC_SIZE; ++i) w[idx++] = rng_gauss(rng, 0.02f);
        for (uint64_t i = 0; i < FC_SIZE; ++i) w[idx++] = rng_gauss(rng, 0.0f);
    }
    return w;
}

static Trainer trainer_new(uint64_t vocab, Rng *rng) {
    Trainer t;
    memset(&t, 0, sizeof(t));
    t.layout = layout_new(vocab);
    size_t kv = N_LAYER * BLOCK_SIZE * N_EMBD;
    t.weights = init_params(t.layout, rng);
    t.grads = (float *)calloc(t.layout.total, sizeof(float));
    t.adam_m = (float *)calloc(t.layout.total, sizeof(float));
    t.adam_v = (float *)calloc(t.layout.total, sizeof(float));
    t.keys = (float *)calloc(kv, sizeof(float));
    t.vals = (float *)calloc(kv, sizeof(float));
    t.d_keys = (float *)calloc(kv, sizeof(float));
    t.d_vals = (float *)calloc(kv, sizeof(float));
    t.logits = (float *)calloc(BLOCK_SIZE * vocab, sizeof(float));
    t.probs = (float *)calloc(BLOCK_SIZE * vocab, sizeof(float));
    t.d_logits = (float *)calloc(vocab, sizeof(float));
    return t;
}

static void trainer_free(Trainer *t) {
    free(t->weights); free(t->grads); free(t->adam_m); free(t->adam_v);
    free(t->keys); free(t->vals); free(t->d_keys); free(t->d_vals);
    free(t->logits); free(t->probs); free(t->d_logits);
}

static void trainer_forward(Trainer *t, uint64_t token, uint64_t pos) {
    Layout l = t->layout;
    const float *w = t->weights;
    float x[16], xn[16];
    for (size_t i = 0; i < N_EMBD; ++i) {
        x[i] = w[token * N_EMBD + i] + w[l.wpe + pos * N_EMBD + i];
    }
    memcpy(t->pos_acts[pos].x_embed, x, sizeof(x));
    t->pos_acts[pos].scale_init = rmsnorm16(x, xn);
    memcpy(x, xn, sizeof(x));

    for (uint64_t li = 0; li < N_LAYER; ++li) {
        LayerLayout p = layout_layer(l, li);
        LayerActs *a = &t->layer_acts[pos * N_LAYER + li];
        memset(a, 0, sizeof(*a));
        memcpy(a->x_in, x, sizeof(x));
        a->scale_attn = rmsnorm16(x, a->xn_attn);

        float k[16], v[16];
        matvec(w + p.wq, a->xn_attn, a->q, N_EMBD, N_EMBD);
        matvec(w + p.wk, a->xn_attn, k, N_EMBD, N_EMBD);
        matvec(w + p.wv, a->xn_attn, v, N_EMBD, N_EMBD);
        size_t base = li * BLOCK_SIZE * N_EMBD;
        memcpy(t->keys + base + pos * N_EMBD, k, sizeof(k));
        memcpy(t->vals + base + pos * N_EMBD, v, sizeof(v));

        for (size_t h = 0; h < N_HEAD; ++h) {
            size_t hs = h * HEAD_DIM;
            size_t row = h * BLOCK_SIZE;
            float mx = -INFINITY;
            for (size_t i = 0; i <= pos; ++i) {
                float s = dot4(a->q + hs, t->keys + base + i * N_EMBD + hs) * ATTN_SCALE;
                a->aw[row + i] = s;
                if (s > mx) mx = s;
            }
            float sum = 0.0f;
            for (size_t i = 0; i <= pos; ++i) {
                float e = fast_exp_scalar(a->aw[row + i] - mx);
                a->aw[row + i] = e;
                sum += e;
            }
            float inv = 1.0f / sum;
            for (size_t i = 0; i <= pos; ++i) {
                a->aw[row + i] *= inv;
                axpy(a->attn_out + hs, a->aw[row + i], t->vals + base + i * N_EMBD + hs, HEAD_DIM);
            }
        }

        matvec(w + p.wo, a->attn_out, x, N_EMBD, N_EMBD);
        for (size_t i = 0; i < N_EMBD; ++i) x[i] += a->x_in[i];
        memcpy(a->x_mid, x, sizeof(x));

        a->scale_mlp = rmsnorm16(x, a->xn_mlp);
        matvec(w + p.fc1, a->xn_mlp, a->mlp_pre, MLP_DIM, N_EMBD);
        for (size_t i = 0; i < MLP_DIM; ++i) {
            float h = a->mlp_pre[i];
            a->mlp_post[i] = h > 0.0f ? h * h : 0.0f;
        }
        matvec(w + p.fc2, a->mlp_post, x, N_EMBD, MLP_DIM);
        for (size_t i = 0; i < N_EMBD; ++i) x[i] += a->x_mid[i];
    }

    memcpy(t->pos_acts[pos].x_out, x, sizeof(x));
    matvec(w + l.lm_head, x, t->logits + pos * l.vocab, l.vocab, N_EMBD);
}

static float trainer_loss(Trainer *t, const uint64_t *tokens, size_t n_tok) {
    size_t n = n_tok - 1;
    uint64_t vocab = t->layout.vocab;
    float total = 0.0f;
    for (size_t pos = 0; pos < n; ++pos) {
        trainer_forward(t, tokens[pos], pos);
        size_t from = pos * vocab;
        softmax_exact(t->logits + from, t->probs + from, vocab);
        total -= logf(t->probs[from + tokens[pos + 1]] + 1e-30f);
    }
    return total / (float)n;
}

static void trainer_backward(Trainer *t, const uint64_t *tokens, size_t n_tok) {
    Layout l = t->layout;
    size_t n = n_tok - 1;
    float inv_n = 1.0f / (float)n;
    const float *w = t->weights;
    memset(t->d_keys, 0, N_LAYER * BLOCK_SIZE * N_EMBD * sizeof(float));
    memset(t->d_vals, 0, N_LAYER * BLOCK_SIZE * N_EMBD * sizeof(float));

    for (size_t back = 0; back < n; ++back) {
        size_t pos = n - 1 - back;
        for (uint64_t i = 0; i < l.vocab; ++i) {
            float hit = (i == tokens[pos + 1]) ? 1.0f : 0.0f;
            t->d_logits[i] = (t->probs[pos * l.vocab + i] - hit) * inv_n;
        }
        const PosActs *at = &t->pos_acts[pos];
        float dx[16] = {0};
        matvec_bwd(w, t->grads, l.lm_head, at->x_out, t->d_logits, dx, l.vocab, N_EMBD);

        for (size_t up = 0; up < N_LAYER; ++up) {
            size_t li = N_LAYER - 1 - up;
            LayerLayout p = layout_layer(l, li);
            const LayerActs *a = &t->layer_acts[pos * N_LAYER + li];

            float d_h[64] = {0};
            matvec_bwd(w, t->grads, p.fc2, a->mlp_post, dx, d_h, N_EMBD, MLP_DIM);
            for (size_t i = 0; i < MLP_DIM; ++i) {
                float h = a->mlp_pre[i];
                d_h[i] = h > 0.0f ? 2.0f * h * d_h[i] : 0.0f;
            }
            float d_xn[16] = {0};
            matvec_bwd(w, t->grads, p.fc1, a->xn_mlp, d_h, d_xn, MLP_DIM, N_EMBD);
            rmsnorm16_bwd(a->x_mid, a->scale_mlp, d_xn, dx);

            float d_ao[16] = {0};
            matvec_bwd(w, t->grads, p.wo, a->attn_out, dx, d_ao, N_EMBD, N_EMBD);

            float d_q[16] = {0};
            size_t base = li * BLOCK_SIZE * N_EMBD;
            for (size_t h = 0; h < N_HEAD; ++h) {
                size_t hs = h * HEAD_DIM;
                size_t row = h * BLOCK_SIZE;
                float d_aw[16] = {0};
                float dot = 0.0f;
                for (size_t i = 0; i <= pos; ++i) {
                    size_t kv = base + i * N_EMBD + hs;
                    d_aw[i] = dot4(d_ao + hs, t->vals + kv);
                    dot += d_aw[i] * a->aw[row + i];
                    axpy(t->d_vals + kv, a->aw[row + i], d_ao + hs, HEAD_DIM);
                }
                for (size_t i = 0; i <= pos; ++i) {
                    size_t kv = base + i * N_EMBD + hs;
                    float d_score = a->aw[row + i] * (d_aw[i] - dot) * ATTN_SCALE;
                    axpy(d_q + hs, d_score, t->keys + kv, HEAD_DIM);
                    axpy(t->d_keys + kv, d_score, a->q + hs, HEAD_DIM);
                }
            }

            size_t here = base + pos * N_EMBD;
            float d_xa[16] = {0};
            matvec_bwd(w, t->grads, p.wq, a->xn_attn, d_q, d_xa, N_EMBD, N_EMBD);
            matvec_bwd(w, t->grads, p.wk, a->xn_attn, t->d_keys + here, d_xa, N_EMBD, N_EMBD);
            matvec_bwd(w, t->grads, p.wv, a->xn_attn, t->d_vals + here, d_xa, N_EMBD, N_EMBD);
            rmsnorm16_bwd(a->x_in, a->scale_attn, d_xa, dx);
        }

        float d_embed[16] = {0};
        rmsnorm16_bwd(at->x_embed, at->scale_init, dx, d_embed);
        axpy(t->grads + tokens[pos] * N_EMBD, 1.0f, d_embed, N_EMBD);
        axpy(t->grads + l.wpe + pos * N_EMBD, 1.0f, d_embed, N_EMBD);
    }
}

static void trainer_clip_grads(Trainer *t) {
    f32x4 ss = zero4();
    for (uint64_t i = 0; i < t->layout.total; i += 4) {
        f32x4 g = load4(t->grads + i);
        ss = fma4(g, g, ss);
    }
    float norm = sqrtf(hsum4(ss));
    if (norm > 1.0f) {
        float scale = 1.0f / norm;
        for (uint64_t i = 0; i < t->layout.total; ++i) t->grads[i] *= scale;
    }
}

static void trainer_adam_step(Trainer *t, uint64_t step, float lr) {
    const float b1 = 0.9f, b2 = 0.999f;
    float done = (float)(step + 1);
    f32x4 v_b1 = splat4(b1), v_b2 = splat4(b2);
    f32x4 v_a1 = splat4(1.0f - b1), v_a2 = splat4(1.0f - b2);
    f32x4 fix1 = splat4(1.0f - powf(b1, done));
    f32x4 fix2 = splat4(1.0f - powf(b2, done));
    f32x4 eps = splat4(1e-8f);
    f32x4 v_lr = splat4(lr);
    f32x4 z = zero4();
    for (uint64_t i = 0; i < t->layout.total; i += 4) {
        f32x4 g = load4(t->grads + i);
        f32x4 m = add4(mul4(v_b1, load4(t->adam_m + i)), mul4(v_a1, g));
        f32x4 v = add4(mul4(v_b2, load4(t->adam_v + i)), mul4(mul4(v_a2, g), g));
#if MICROGPT_NEON
        f32x4 denom = add4(vsqrtq_f32(div4(v, fix2)), eps);
#else
        f32x4 vf = div4(v, fix2);
        f32x4 sq = {{ sqrtf(vf.v[0]), sqrtf(vf.v[1]), sqrtf(vf.v[2]), sqrtf(vf.v[3]) }};
        f32x4 denom = add4(sq, eps);
#endif
        f32x4 w = sub4(load4(t->weights + i), div4(mul4(v_lr, div4(m, fix1)), denom));
        store4(t->adam_m + i, m);
        store4(t->adam_v + i, v);
        store4(t->weights + i, w);
        store4(t->grads + i, z);
    }
}

static float trainer_step(Trainer *t, const uint64_t *tokens, size_t n_tok, uint64_t step, uint64_t num_steps) {
    float loss = trainer_loss(t, tokens, n_tok);
    trainer_backward(t, tokens, n_tok);
    trainer_clip_grads(t);
    float progress = (float)step / (float)num_steps;
    trainer_adam_step(t, step, 3e-3f * 0.5f * (1.0f + cosf(PI_F32 * progress)));
    return loss;
}

/* =============================== Fast Decoder =============================== */

typedef struct {
    f32x4 a, b, c, d;
} V16;

static inline V16 v16_zero(void) {
    V16 r = { zero4(), zero4(), zero4(), zero4() };
    return r;
}

static inline V16 v16_of(const float x[16]) {
    V16 r = { load4(x), load4(x + 4), load4(x + 8), load4(x + 12) };
    return r;
}

static inline V16 v16_add(V16 x, V16 y) {
    V16 r = { add4(x.a, y.a), add4(x.b, y.b), add4(x.c, y.c), add4(x.d, y.d) };
    return r;
}

static inline V16 v16_scale(V16 x, f32x4 s) {
    V16 r = { mul4(x.a, s), mul4(x.b, s), mul4(x.c, s), mul4(x.d, s) };
    return r;
}

static inline V16 v16_fma(V16 x, V16 y, f32x4 s) {
    V16 r = {
        fma4(y.a, s, x.a), fma4(y.b, s, x.b), fma4(y.c, s, x.c), fma4(y.d, s, x.d)
    };
    return r;
}

static inline V16 v16_scale_lane0(V16 col, f32x4 x) {
    V16 r = { mul4_lane0(col.a, x), mul4_lane0(col.b, x), mul4_lane0(col.c, x), mul4_lane0(col.d, x) };
    return r;
}

static inline V16 v16_fma_lane0(V16 acc, V16 col, f32x4 x) {
    V16 r = { fma4_lane0(acc.a, col.a, x), fma4_lane0(acc.b, col.b, x), fma4_lane0(acc.c, col.c, x), fma4_lane0(acc.d, col.d, x) };
    return r;
}
static inline V16 v16_fma_lane1(V16 acc, V16 col, f32x4 x) {
    V16 r = { fma4_lane1(acc.a, col.a, x), fma4_lane1(acc.b, col.b, x), fma4_lane1(acc.c, col.c, x), fma4_lane1(acc.d, col.d, x) };
    return r;
}
static inline V16 v16_fma_lane2(V16 acc, V16 col, f32x4 x) {
    V16 r = { fma4_lane2(acc.a, col.a, x), fma4_lane2(acc.b, col.b, x), fma4_lane2(acc.c, col.c, x), fma4_lane2(acc.d, col.d, x) };
    return r;
}
static inline V16 v16_fma_lane3(V16 acc, V16 col, f32x4 x) {
    V16 r = { fma4_lane3(acc.a, col.a, x), fma4_lane3(acc.b, col.b, x), fma4_lane3(acc.c, col.c, x), fma4_lane3(acc.d, col.d, x) };
    return r;
}

static inline float v16_rms_scale(V16 x) {
    f32x4 ss = fma4(x.b, x.b, mul4(x.a, x.a));
    ss = fma4(x.d, x.d, fma4(x.c, x.c, ss));
    return 1.0f / sqrtf(hsum4(ss) * (1.0f / 16.0f) + 1e-5f);
}

static inline V16 v16_rmsnorm(V16 x) {
    return v16_scale(x, splat4(v16_rms_scale(x)));
}

typedef struct {
    V16 cols[16];
} Tile;

static Tile tile_pack(const float *w, uint64_t nin, const uint64_t rows[16], const uint64_t cols[16]) {
    Tile t;
    for (size_t c = 0; c < 16; ++c) {
        float col[16];
        for (size_t r = 0; r < 16; ++r) col[r] = w[rows[r] * nin + cols[c]];
        t.cols[c] = v16_of(col);
    }
    return t;
}

static inline V16 tile_mul4(const Tile *t, size_t at, f32x4 x, V16 acc) {
    acc = v16_fma_lane0(acc, t->cols[at], x);
    acc = v16_fma_lane1(acc, t->cols[at + 1], x);
    acc = v16_fma_lane2(acc, t->cols[at + 2], x);
    acc = v16_fma_lane3(acc, t->cols[at + 3], x);
    return acc;
}

static inline V16 tile_start4(const Tile *t, size_t at, f32x4 x) {
    V16 acc = v16_scale_lane0(t->cols[at], x);
    acc = v16_fma_lane1(acc, t->cols[at + 1], x);
    acc = v16_fma_lane2(acc, t->cols[at + 2], x);
    acc = v16_fma_lane3(acc, t->cols[at + 3], x);
    return acc;
}

static inline V16 tile_mul(const Tile *t, V16 x) {
    return v16_add(
        v16_add(tile_start4(t, 0, x.a), tile_start4(t, 4, x.b)),
        v16_add(tile_start4(t, 8, x.c), tile_start4(t, 12, x.d))
    );
}

static inline V16 tile_mul_long(const Tile *t, V16 x) {
    return v16_add(
        tile_mul4(t, 8, x.c, tile_start4(t, 0, x.a)),
        tile_mul4(t, 12, x.d, tile_start4(t, 4, x.b))
    );
}

typedef struct {
    f32x4 cols[16];
} Strip;

static inline f32x4 strip_half(const Strip *t, size_t at, f32x4 x, f32x4 y) {
    f32x4 s = mul4_lane0(t->cols[at], x);
    s = fma4_lane1(s, t->cols[at + 1], x);
    s = fma4_lane2(s, t->cols[at + 2], x);
    s = fma4_lane3(s, t->cols[at + 3], x);
    s = fma4_lane0(s, t->cols[at + 8], y);
    s = fma4_lane1(s, t->cols[at + 9], y);
    s = fma4_lane2(s, t->cols[at + 10], y);
    s = fma4_lane3(s, t->cols[at + 11], y);
    return s;
}

static inline f32x4 strip_mul(const Strip *t, V16 x) {
    return add4(strip_half(t, 0, x.a, x.c), strip_half(t, 4, x.b, x.d));
}

typedef struct {
    V16 x_in, q, k, v;
} Prefix;

typedef struct {
    Tile wo;
    Tile fc1[4];
    Tile fc2[4];
    Tile wq, wk, wv;
} PackedLayer;

static inline Prefix packed_layer_prefix(const PackedLayer *p, V16 x) {
    V16 xn = v16_rmsnorm(x);
    Prefix pr = { x, tile_mul(&p->wq, xn), tile_mul(&p->wk, xn), tile_mul(&p->wv, xn) };
    return pr;
}

typedef struct {
    uint64_t vocab;
    size_t n_strips;
    PackedLayer layers[N_LAYER];
    Strip *lm_head;
    Prefix *prefixes;
    V16 keys[N_LAYER * BLOCK_SIZE];
    V16 vals[N_LAYER * BLOCK_SIZE];
} Decoder;

static Decoder decoder_new(Layout l, const float *w) {
    Decoder d;
    memset(&d, 0, sizeof(d));
    d.vocab = l.vocab;
    for (uint64_t li = 0; li < N_LAYER; ++li) {
        LayerLayout p = layout_layer(l, li);
        const float *fc1 = w + p.fc1;
        const float *fc2 = w + p.fc2;
        d.layers[li].wq = tile_pack(w + p.wq, N_EMBD, INTERLEAVED, IN_ORDER);
        d.layers[li].wk = tile_pack(w + p.wk, N_EMBD, INTERLEAVED, IN_ORDER);
        d.layers[li].wv = tile_pack(w + p.wv, N_EMBD, INTERLEAVED, IN_ORDER);
        d.layers[li].wo = tile_pack(w + p.wo, N_EMBD, IN_ORDER, INTERLEAVED);
        for (size_t b = 0; b < 4; ++b) {
            d.layers[li].fc1[b] = tile_pack(fc1 + b * 16 * N_EMBD, N_EMBD, IN_ORDER, IN_ORDER);
            d.layers[li].fc2[b] = tile_pack(fc2 + b * 16, MLP_DIM, IN_ORDER, IN_ORDER);
        }
    }

    d.n_strips = (size_t)((l.vocab + 3) / 4);
    d.lm_head = (Strip *)malloc(d.n_strips * sizeof(Strip));
    for (size_t s = 0; s < d.n_strips; ++s) {
        for (size_t c = 0; c < N_EMBD; ++c) {
            float col[4];
            for (size_t i = 0; i < 4; ++i) {
                uint64_t r = (4 * s + i < l.vocab) ? (4 * s + i) : 0;
                col[i] = w[l.lm_head + r * N_EMBD + c];
            }
            d.lm_head[s].cols[c] = load4(col);
        }
    }

    d.prefixes = (Prefix *)malloc((size_t)(l.vocab * BLOCK_SIZE) * sizeof(Prefix));
    for (uint64_t tok = 0; tok < l.vocab; ++tok) {
        for (uint64_t pos = 0; pos < BLOCK_SIZE; ++pos) {
            float x[16];
            for (size_t i = 0; i < N_EMBD; ++i) {
                x[i] = w[tok * N_EMBD + i] + w[l.wpe + pos * N_EMBD + i];
            }
            d.prefixes[tok * BLOCK_SIZE + pos] = packed_layer_prefix(&d.layers[0], v16_rmsnorm(v16_of(x)));
        }
    }
    return d;
}

static void decoder_free(Decoder *d) {
    free(d->lm_head);
    free(d->prefixes);
}

static inline f32x4 relu_squared(f32x4 x) {
    f32x4 r = max4(x, zero4());
    return mul4(r, r);
}

static inline f32x4 score4(V16 q, V16 k) {
    f32x4 s = fma4(q.b, k.b, mul4(q.a, k.a));
    s = fma4(q.d, k.d, fma4(q.c, k.c, s));
    return mul4(s, splat4(ATTN_SCALE));
}

typedef struct {
    float vals[260];
    f32x4 top;
} Logits;

static inline __attribute__((always_inline)) void decoder_forward_impl(
    Decoder * __restrict m, uint64_t token, uint64_t pos, Logits * __restrict out, int strict_exp
) {
    V16 x = v16_zero();
    for (uint64_t li = 0; li < N_LAYER; ++li) {
        Prefix p = (li == 0) ? m->prefixes[token * BLOCK_SIZE + pos] : packed_layer_prefix(&m->layers[li], x);
        size_t base = li * BLOCK_SIZE;
        m->keys[base + pos] = p.k;
        m->vals[base + pos] = p.v;
        const V16 *keys = m->keys + base;
        const V16 *vals = m->vals + base;

        f32x4 own = score4(p.q, p.k);
        f32x4 scores[16];
        f32x4 mx0 = own;
        f32x4 mx1 = own;
        size_t i = 0;
        while (i + 1 < pos) {
            scores[i] = score4(p.q, keys[i]);
            scores[i + 1] = score4(p.q, keys[i + 1]);
            mx0 = max4(mx0, scores[i]);
            mx1 = max4(mx1, scores[i + 1]);
            i += 2;
        }
        if (i < pos) {
            scores[i] = score4(p.q, keys[i]);
            mx0 = max4(mx0, scores[i]);
        }
        f32x4 mx = max4(mx0, mx1);

        f32x4 sum0 = strict_exp ? strict_exp4(sub4(own, mx)) : fast_exp4(sub4(own, mx));
        f32x4 sum1 = zero4();
        V16 ao0 = v16_scale(p.v, sum0);
        V16 ao1 = v16_zero();
        i = 0;
        while (i + 1 < pos) {
            f32x4 e0 = strict_exp ? strict_exp4(sub4(scores[i], mx)) : fast_exp4(sub4(scores[i], mx));
            f32x4 e1 = strict_exp ? strict_exp4(sub4(scores[i + 1], mx)) : fast_exp4(sub4(scores[i + 1], mx));
            sum0 = add4(sum0, e0);
            sum1 = add4(sum1, e1);
            ao0 = v16_fma(ao0, vals[i], e0);
            ao1 = v16_fma(ao1, vals[i + 1], e1);
            i += 2;
        }
        if (i < pos) {
            f32x4 e = strict_exp ? strict_exp4(sub4(scores[i], mx)) : fast_exp4(sub4(scores[i], mx));
            sum1 = add4(sum1, e);
            ao1 = v16_fma(ao1, vals[i], e);
        }
        V16 ao = v16_scale(v16_add(ao0, ao1), div4(splat4(1.0f), add4(sum0, sum1)));

        const PackedLayer *layer = &m->layers[li];
        x = v16_add(tile_mul(&layer->wo, ao), p.x_in);

        float s = v16_rms_scale(x);
        V16 h[4];
        for (size_t b = 0; b < 4; ++b) {
            V16 y = tile_mul_long(&layer->fc1[b], x);
            h[b].a = relu_squared(y.a);
            h[b].b = relu_squared(y.b);
            h[b].c = relu_squared(y.c);
            h[b].d = relu_squared(y.d);
        }
        V16 y0 = v16_zero(), y1 = v16_zero(), y2 = v16_zero(), y3 = v16_zero();
        for (size_t b = 0; b < 4; ++b) {
            y0 = tile_mul4(&layer->fc2[b], 0, h[b].a, y0);
            y1 = tile_mul4(&layer->fc2[b], 4, h[b].b, y1);
            y2 = tile_mul4(&layer->fc2[b], 8, h[b].c, y2);
            y3 = tile_mul4(&layer->fc2[b], 12, h[b].d, y3);
        }
        x = v16_fma(x, v16_add(v16_add(y0, y1), v16_add(y2, y3)), splat4(s * s));
    }

    f32x4 top0 = splat4(-3.0e38f);
    f32x4 top1 = top0;
    size_t n = m->n_strips;
    for (size_t i = 0; i < n; i += 2) {
        f32x4 y0 = strip_mul(&m->lm_head[i], x);
        store4(out->vals + 4 * i, y0);
        top0 = max4(top0, y0);
        if (i + 1 < n) {
            f32x4 y1 = strip_mul(&m->lm_head[i + 1], x);
            store4(out->vals + 4 * i + 4, y1);
            top1 = max4(top1, y1);
        }
    }
    out->top = max4(top0, top1);
}

static inline __attribute__((always_inline)) uint64_t decoder_sample_impl(
    const Decoder * __restrict m, Logits * __restrict logits, float inv_t, Rng * __restrict rng, int strict_exp
) {
    size_t n = 4 * m->n_strips;
    f32x4 v_t = splat4(inv_t);
    f32x4 v_mx = splat4(reduce_max4(logits->top) * inv_t);
    f32x4 sum0 = zero4();
    f32x4 sum1 = zero4();
    for (size_t i = 0; i < n; i += 8) {
        f32x4 e0 = strict_exp
            ? strict_exp4(sub4(mul4(load4(logits->vals + i), v_t), v_mx))
            : fast_exp4(sub4(mul4(load4(logits->vals + i), v_t), v_mx));
        store4(logits->vals + i, e0);
        sum0 = add4(sum0, e0);
        if (i + 4 < n) {
            f32x4 e1 = strict_exp
                ? strict_exp4(sub4(mul4(load4(logits->vals + i + 4), v_t), v_mx))
                : fast_exp4(sub4(mul4(load4(logits->vals + i + 4), v_t), v_mx));
            store4(logits->vals + i + 4, e1);
            sum1 = add4(sum1, e1);
        }
    }
    float total = hsum4(add4(sum0, sum1)) - (float)(n - m->vocab) * logits->vals[0];
    float r = (float)rng_uniform(rng) * total;
    float cum = 0.0f;
    for (uint64_t id = 0; id < m->vocab; ++id) {
        cum += logits->vals[id];
        if (r < cum) return id;
    }
    return m->vocab - 1;
}

static inline __attribute__((always_inline)) void decoder_forward_fast(Decoder *m, uint64_t tok, uint64_t pos, Logits *out) {
    decoder_forward_impl(m, tok, pos, out, 0);
}
static inline __attribute__((always_inline)) uint64_t decoder_sample_fast(const Decoder *m, Logits *logits, float inv_t, Rng *rng) {
    return decoder_sample_impl(m, logits, inv_t, rng, 0);
}
static inline __attribute__((always_inline)) void decoder_forward_strict(Decoder *m, uint64_t tok, uint64_t pos, Logits *out) {
    decoder_forward_impl(m, tok, pos, out, 1);
}
static inline __attribute__((always_inline)) uint64_t decoder_sample_strict(const Decoder *m, Logits *logits, float inv_t, Rng *rng) {
    return decoder_sample_impl(m, logits, inv_t, rng, 1);
}

static size_t decoder_generate(Decoder *m, const Tokenizer *tok, float inv_t, Rng *rng, int strict_exp, char out[BLOCK_SIZE + 1]) {
    Logits logits;
    memset(&logits, 0, sizeof(logits));
    uint64_t id = tok_bos(tok);
    size_t len = 0;
    for (uint64_t pos = 0; pos < BLOCK_SIZE; ++pos) {
        if (strict_exp) {
            decoder_forward_strict(m, id, pos, &logits);
            id = decoder_sample_strict(m, &logits, inv_t, rng);
        } else {
            decoder_forward_fast(m, id, pos, &logits);
            id = decoder_sample_fast(m, &logits, inv_t, rng);
        }
        if (id == tok_bos(tok)) break;
        out[len++] = (char)tok->chars[id];
    }
    out[len] = '\0';
    return len;
}

typedef struct {
    double tok_per_sec;
    double elapsed_ms;
    uint64_t final_id;
    uint64_t final_pos;
    float final_prob_sum;
} BenchResult;

static BenchResult decoder_throughput(Decoder *m, uint64_t warmup, uint64_t n, float inv_t, Rng *rng, int strict_exp) {
    uint64_t bos = m->vocab - 1;
    Logits logits;
    memset(&logits, 0, sizeof(logits));
    uint64_t id = bos;
    uint64_t pos = 0;

    for (uint64_t k = 0; k < warmup; ++k) {
        if (pos >= BLOCK_SIZE) pos = 0;
        if (strict_exp) {
            decoder_forward_strict(m, id, pos, &logits);
            id = decoder_sample_strict(m, &logits, inv_t, rng);
        } else {
            decoder_forward_fast(m, id, pos, &logits);
            id = decoder_sample_fast(m, &logits, inv_t, rng);
        }
        pos = (id == bos) ? 0 : pos + 1;
    }

    uint64_t t0 = now_ns();
    if (strict_exp) {
        for (uint64_t k = 0; k < n; ++k) {
            if (pos >= BLOCK_SIZE) pos = 0;
            decoder_forward_strict(m, id, pos, &logits);
            id = decoder_sample_strict(m, &logits, inv_t, rng);
            pos = (id == bos) ? 0 : pos + 1;
        }
    } else {
        for (uint64_t k = 0; k < n; ++k) {
            if (pos >= BLOCK_SIZE) pos = 0;
            decoder_forward_fast(m, id, pos, &logits);
            id = decoder_sample_fast(m, &logits, inv_t, rng);
            pos = (id == bos) ? 0 : pos + 1;
        }
    }
    uint64_t t1 = now_ns();

    float psum = 0.0f;
    for (uint64_t i = 0; i < m->vocab; ++i) psum += logits.vals[i];
    double dt_s = (double)(t1 - t0) * 1e-9;
    BenchResult res = {
        (double)n / dt_s,
        dt_s * 1e3,
        id,
        pos,
        psum
    };
    return res;
}

static uint8_t *read_entire_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;
    *out_len = got;
    return buf;
}

int main(int argc, char **argv) {
    const char *path = "data/names.txt";
    uint64_t num_steps = 20000;
    uint64_t bench_tokens = 5000000;
    uint64_t warmup = 0;
    int strict_exp = 0;
    int verify_parity = 0;
    int quiet = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--steps") == 0 && i + 1 < argc) {
            num_steps = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--tokens") == 0 && i + 1 < argc) {
            bench_tokens = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc) {
            warmup = strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--strict-exp") == 0) {
            strict_exp = 1;
        } else if (strcmp(argv[i], "--verify-parity") == 0) {
            verify_parity = 1;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            quiet = 1;
        } else if (argv[i][0] != '-') {
            path = argv[i];
        }
    }

    size_t file_len = 0;
    uint8_t *buf = read_entire_file(path, &file_len);
    if (!buf) {
        fprintf(stderr, "Cannot open %s\n", path);
        return 1;
    }
    Corpus corpus = corpus_parse(buf, file_len);
    if (corpus.n_docs == 0) {
        fprintf(stderr, "No text in %s\n", path);
        free(buf);
        free(corpus.docs);
        return 1;
    }

    Rng rng = rng_new(42);
    rng_shuffle_spans(&rng, corpus.docs, corpus.n_docs);
    printf("num docs: %zu\n", corpus.n_docs);
    Tokenizer tok = tokenizer_from_corpus(&corpus);
    printf("vocab size: %llu\n", (unsigned long long)tok_vocab(&tok));
    Trainer t = trainer_new(tok_vocab(&tok), &rng);
    printf("num params: %llu\n", (unsigned long long)t.layout.total);

    uint64_t tokens[BLOCK_SIZE + 1];
    float average = 3.3f;
    float last_loss = 0.0f;
    uint64_t train_t0 = now_ns();
    for (uint64_t step = 0; step < num_steps; ++step) {
        Span d = corpus.docs[step % corpus.n_docs];
        size_t n_tok = tok_encode(&tok, corpus.text + d.from, d.to - d.from, tokens);
        float loss = trainer_step(&t, tokens, n_tok, step, num_steps);
        last_loss = loss;
        average = average * 0.99f + loss * 0.01f;
        uint64_t done = step + 1;
        if (!quiet && (done % 1000 == 0 || step == 0 || done == num_steps)) {
            printf("step %5llu / %llu | loss %.4f  (avg %.4f)\n",
                   (unsigned long long)done, (unsigned long long)num_steps, loss, average);
        }
    }
    double train_ms = (double)(now_ns() - train_t0) * 1e-6;
    printf("train_ms: %.2f | final_loss: %.6f | final_avg: %.6f\n", train_ms, last_loss, average);

    Decoder m = decoder_new(t.layout, t.weights);

    if (verify_parity) {
        Logits lf, ls;
        memset(&lf, 0, sizeof(lf));
        memset(&ls, 0, sizeof(ls));
        float max_dec_vs_train = 0.0f;
        float max_fast_vs_strict_logit = 0.0f;
        float max_fast_vs_strict_prob = 0.0f;
        uint64_t vocab = tok_vocab(&tok);
        float pf[260], ps[260];
        for (uint64_t pos = 0; pos < BLOCK_SIZE; ++pos) {
            uint64_t tk = (pos * 7) % vocab;
            trainer_forward(&t, tk, pos);
            decoder_forward_fast(&m, tk, pos, &lf);
            decoder_forward_strict(&m, tk, pos, &ls);
            for (uint64_t i = 0; i < vocab; ++i) {
                float d_tr = fabsf(lf.vals[i] - t.logits[pos * vocab + i]);
                if (d_tr > max_dec_vs_train) max_dec_vs_train = d_tr;
                float d_fs = fabsf(lf.vals[i] - ls.vals[i]);
                if (d_fs > max_fast_vs_strict_logit) max_fast_vs_strict_logit = d_fs;
            }
            /* Compare fast_exp vs exact softmax probabilities at temperature=0.5 */
            float mxf = lf.vals[0], mxs = ls.vals[0];
            for (uint64_t i = 1; i < vocab; ++i) {
                if (lf.vals[i] > mxf) mxf = lf.vals[i];
                if (ls.vals[i] > mxs) mxs = ls.vals[i];
            }
            float sf = 0.0f, ss = 0.0f;
            for (uint64_t i = 0; i < vocab; ++i) {
                pf[i] = fast_exp_scalar((lf.vals[i] - mxf) * (1.0f / TEMPERATURE));
                ps[i] = expf((ls.vals[i] - mxs) * (1.0f / TEMPERATURE));
                sf += pf[i];
                ss += ps[i];
            }
            for (uint64_t i = 0; i < vocab; ++i) {
                float dp = fabsf(pf[i] / sf - ps[i] / ss);
                if (dp > max_fast_vs_strict_prob) max_fast_vs_strict_prob = dp;
            }
        }
        printf("parity: decoder_vs_trainer_max_abs=%.7e fast_vs_strict_logit_max_abs=%.7e fast_vs_strict_prob_max_abs=%.7e\n",
               max_dec_vs_train, max_fast_vs_strict_logit, max_fast_vs_strict_prob);
    }

    printf("\ninference (%s)\n", strict_exp ? "strict-exp" : "fast-exp");
    for (int i = 1; i <= 10; ++i) {
        char name[BLOCK_SIZE + 1];
        decoder_generate(&m, &tok, 1.0f / TEMPERATURE, &rng, strict_exp, name);
        printf("sample %2d: %s\n", i, name);
    }

    BenchResult br = decoder_throughput(&m, warmup, bench_tokens, 1.0f / TEMPERATURE, &rng, strict_exp);
    printf("  clang-c fp32+%s (%s) %14.0f tok/sec  (%.2f ms, final_id=%llu, final_pos=%llu, psum=%.5f)\n",
           MICROGPT_NEON ? "NEON" : "scalar",
           strict_exp ? "strict-exp" : "fast-exp",
           br.tok_per_sec, br.elapsed_ms,
           (unsigned long long)br.final_id,
           (unsigned long long)br.final_pos,
           br.final_prob_sum);

    decoder_free(&m);
    trainer_free(&t);
    free(corpus.docs);
    free(buf);
    return 0;
}
