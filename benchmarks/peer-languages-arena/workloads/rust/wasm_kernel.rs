// benchmarks/peer-languages-arena/workloads/rust/wasm_kernel.rs
// Peer Languages Arena — Case 4 Freestanding Wasm32 Kernel (0 imports, no_std)
#![no_std]

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {}
}

#[unsafe(no_mangle)]
pub extern "C" fn run_kernel(n: i32) -> i64 {
    let mut sieve = [1u8; 16384];
    let lim = if n < 2 { 2 } else if n > 16384 { 16384 } else { n } as usize;
    sieve[0] = 0;
    sieve[1] = 0;
    let mut p = 2usize;
    while p * p < lim {
        if sieve[p] != 0 {
            let mut m = p * p;
            while m < lim {
                sieve[m] = 0;
                m += p;
            }
        }
        p += 1;
    }
    let mut count: i64 = 0;
    let mut sum: i64 = 0;
    for i in 0..lim {
        if sieve[i] != 0 {
            count += 1;
            sum += i as i64;
        }
    }
    let mut dot: i64 = 0;
    let mut r = 0i32;
    while r < 64 {
        let mut c = 0i32;
        while c < 64 {
            let mut acc: i64 = 0;
            let mut k = 0i32;
            while k < 64 {
                let a = ((r * 31 + k * 7) & 63) as i64;
                let b = ((k * 13 + c * 19) & 63) as i64;
                acc += a * b;
                k += 1;
            }
            dot += acc;
            c += 1;
        }
        r += 1;
    }
    count * 100_000_000 + sum + dot
}
