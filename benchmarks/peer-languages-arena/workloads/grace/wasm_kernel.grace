// benchmarks/peer-languages-arena/workloads/grace/wasm_kernel.grace
// Peer Languages Arena — Case 4 Freestanding Wasm32 Kernel (Grace, 0 imports)

pub fn run_kernel(n: i64) -> i64 {
    var lim: i64 = n
    if lim < 2 { lim = 2 }
    if lim > 16384 { lim = 16384 }

    let words: i64 = (lim + 63) / 64
    var wi: i64 = 0
    while wi < words {
        let _ = mem.store(wi, -1)
        wi += 1
    }
    // Clear bit 0 and bit 1 (0 and 1 are not prime)
    let _ = mem.store(0, mem.load(0) & (-4))

    var p: i64 = 2
    while p * p < lim {
        if ((mem.load(p >> 6) >> (p & 63)) & 1) != 0 {
            var m: i64 = p * p
            while m < lim {
                let idx = m >> 6
                let bit = 1 << (m & 63)
                let _ = mem.store(idx, mem.load(idx) & ((-1) ^ bit))
                m += p
            }
        }
        p += 1
    }

    var count: i64 = 0
    var sum: i64 = 0
    var i: i64 = 0
    while i < lim {
        if ((mem.load(i >> 6) >> (i & 63)) & 1) != 0 {
            count += 1
            sum += i
        }
        i += 1
    }

    var dot: i64 = 0
    var r: i64 = 0
    while r < 64 {
        var c: i64 = 0
        while c < 64 {
            var acc: i64 = 0
            var k: i64 = 0
            while k < 64 {
                let a = (r * 31 + k * 7) & 63
                let b = (k * 13 + c * 19) & 63
                acc += a * b
                k += 1
            }
            dot += acc
            c += 1
        }
        r += 1
    }

    count * 100_000_000 + sum + dot
}
