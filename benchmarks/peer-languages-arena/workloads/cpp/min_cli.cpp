// benchmarks/peer-languages-arena/workloads/cpp/min_cli.cpp
#include <cstdint>
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv) {
    int64_t n = (argc > 1) ? std::strtoll(argv[1], nullptr, 10) : 1000LL;
    int64_t acc = 0;
    for (int64_t i = 1; i <= n; i++) acc += i;
    std::printf("%lld\n", static_cast<long long>(acc));
    return 0;
}
