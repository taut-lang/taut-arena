// benchmarks/peer-languages-arena/workloads/c/min_cli.c
// Peer Languages Arena — Case 3 Minimal Stripped CLI & Cold-Start Latency
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    int64_t n = (argc > 1) ? strtoll(argv[1], NULL, 10) : 1000LL;
    int64_t acc = 0;
    for (int64_t i = 1; i <= n; i++) acc += i;
    printf("%lld\n", (long long)acc);
    return 0;
}
