// benchmarks/peer-languages-arena/workloads/grace/min_cli.grace
// Peer Languages Arena — Case 3 Minimal Stripped CLI & Cold-Start Latency (Grace)

use std.str
use std.sys

pub fn sum_1_to_n(n: i64) -> i64 {
    var acc: i64 = 0
    var i: i64 = 1
    while i <= n {
        acc += i
        i += 1
    }
    acc
}

pub fn main() -> i64 {
    var n: i64 = 1000
    if sys.argc() > 1 {
        n = str.parse_i64_or(sys.arg(1), 1000)
    }
    if n < 0 { n = 0 }
    if n > 1_000_000_000 { n = 1_000_000_000 }
    println(sum_1_to_n(n))
    0
}
