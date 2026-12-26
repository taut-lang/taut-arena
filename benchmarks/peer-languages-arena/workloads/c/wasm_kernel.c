// benchmarks/peer-languages-arena/workloads/c/wasm_kernel.c
// Peer Languages Arena — Case 4 Freestanding Wasm32 Kernel (0 imports)
#include <stdint.h>

static uint8_t sieve_buf[16384];

__attribute__((export_name("run_kernel")))
int64_t run_kernel(int32_t n) {
    int32_t lim = n;
    if (lim < 2) lim = 2;
    if (lim > 16384) lim = 16384;
    for (int32_t i = 0; i < lim; i++) sieve_buf[i] = 1;
    sieve_buf[0] = 0;
    sieve_buf[1] = 0;
    for (int32_t p = 2; p * p < lim; p++) {
        if (sieve_buf[p]) {
            for (int32_t m = p * p; m < lim; m += p) {
                sieve_buf[m] = 0;
            }
        }
    }
    int64_t count = 0;
    int64_t sum = 0;
    for (int32_t i = 0; i < lim; i++) {
        if (sieve_buf[i]) {
            count += 1;
            sum += (int64_t)i;
        }
    }
    int64_t dot = 0;
    for (int32_t i = 0; i < 64; i++) {
        for (int32_t j = 0; j < 64; j++) {
            int64_t acc = 0;
            for (int32_t k = 0; k < 64; k++) {
                int64_t a = (int64_t)((i * 31 + k * 7) & 63);
                int64_t b = (int64_t)((k * 13 + j * 19) & 63);
                acc += a * b;
            }
            dot += acc;
        }
    }
    return count * 100000000LL + sum + dot;
}
