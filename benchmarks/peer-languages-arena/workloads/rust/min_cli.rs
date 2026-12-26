// benchmarks/peer-languages-arena/workloads/rust/min_cli.rs
use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|s| s.parse().ok()).unwrap_or(1000);
    let mut acc: i64 = 0;
    for i in 1..=n {
        acc += i;
    }
    println!("{}", acc);
}
