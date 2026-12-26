// benchmarks/peer-languages-arena/workloads/zig/wasm_kernel.zig
// Peer Languages Arena — Case 4 Freestanding Wasm32 Kernel (0 imports)

var sieve_buf: [16384]u8 = undefined;

export fn run_kernel(n: i32) i64 {
    const lim: usize = @intCast(if (n < 2) @as(i32, 2) else if (n > 16384) @as(i32, 16384) else n);
    for (0..lim) |i| sieve_buf[i] = 1;
    sieve_buf[0] = 0;
    sieve_buf[1] = 0;
    var p: usize = 2;
    while (p * p < lim) : (p += 1) {
        if (sieve_buf[p] != 0) {
            var m = p * p;
            while (m < lim) : (m += p) sieve_buf[m] = 0;
        }
    }
    var count: i64 = 0;
    var sum: i64 = 0;
    for (0..lim) |i| {
        if (sieve_buf[i] != 0) {
            count += 1;
            sum += @intCast(i);
        }
    }
    var dot: i64 = 0;
    var r: i32 = 0;
    while (r < 64) : (r += 1) {
        var c: i32 = 0;
        while (c < 64) : (c += 1) {
            var acc: i64 = 0;
            var k: i32 = 0;
            while (k < 64) : (k += 1) {
                const a: i64 = @intCast((r * 31 + k * 7) & 63);
                const b: i64 = @intCast((k * 13 + c * 19) & 63);
                acc += a * b;
            }
            dot += acc;
        }
    }
    return count * 100_000_000 + sum + dot;
}
