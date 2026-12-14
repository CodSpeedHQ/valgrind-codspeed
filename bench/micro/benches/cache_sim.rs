//! Cache simulation (callgrind/sim.c): the `log_*` helpers Callgrind runs
//! for every guest instruction with `--cache-sim=yes`, with the CodSpeed
//! cache geometry. Each benchmark replays an instruction trace of a loop
//! body whose data accesses follow one pattern.

use divan::Bencher;
use valgrind_microbench::ffi::{self, vgb_access, vgb_access_kind};

fn main() {
    valgrind_microbench::clg_init();
    divan::main();
}

/// Instructions per iteration.
const N: usize = 4096;
/// Instructions in the loop body, so instruction fetches hit I1.
const BODY: u64 = 64;
const CODE_BASE: u64 = 0x40_0000;
const DATA_BASE: u64 = 0x1000_0000;

/// A loop body where half the instructions only fetch, 30% also read and
/// 20% also write; `data` gives the address of the n-th data access.
fn trace(mut data: impl FnMut(u64) -> u64) -> Vec<vgb_access> {
    let mut n_data = 0;
    (0..N as u64)
        .map(|i| {
            let kind = match i % 10 {
                0..=4 => vgb_access_kind::VGB_ACCESS_NONE,
                5..=7 => vgb_access_kind::VGB_ACCESS_READ,
                _ => vgb_access_kind::VGB_ACCESS_WRITE,
            };
            let daddr = if kind == vgb_access_kind::VGB_ACCESS_NONE {
                0
            } else {
                n_data += 1;
                DATA_BASE + data(n_data)
            };
            vgb_access {
                iaddr: CODE_BASE + (i % BODY) * 4,
                daddr,
                instr_size: 4,
                data_size: 8,
                kind,
            }
        })
        .collect()
}

fn prepare(
    accesses: &[vgb_access],
    start: CacheState,
    check: impl Fn(ffi::vgb_data_misses) -> bool,
) -> *mut ffi::vgb_trace {
    unsafe {
        let t = ffi::vgb_trace_new(accesses.as_ptr(), accesses.len());
        ffi::vgb_cache_clear();
        if start == CacheState::Warm {
            ffi::vgb_trace_run(t);
        }
        let m = ffi::vgb_trace_data_misses(t);
        assert!(m.accesses > 0 && check(m), "unexpected data misses: {m:?}");
        t
    }
}

#[derive(PartialEq)]
enum CacheState {
    Warm,
    Cold,
}

/// 8-byte steps through a 16 KiB buffer: data hits D1.
#[divan::bench]
fn sequential_l1_hits(bencher: Bencher) {
    let accesses = trace(|n| (n * 8) % (16 << 10));
    let t = prepare(&accesses, CacheState::Warm, |m| m.d1 == 0);
    bencher.bench_local(|| unsafe { ffi::vgb_trace_run(t) });
}

/// One access per cache line through ~100 KiB, more than D1 holds: data
/// misses D1 and hits LL.
#[divan::bench]
fn strided_ll_hits(bencher: Bencher) {
    let accesses = trace(|n| n * 64);
    let t = prepare(&accesses, CacheState::Warm, |m| {
        m.d1 == m.accesses && m.ll == 0
    });
    bencher.bench_local(|| unsafe { ffi::vgb_trace_run(t) });
}

/// One replay per sample so its untimed cache reset can't be batched.
#[divan::bench(sample_size = 1)]
fn random_ll_misses(bencher: Bencher) {
    // Deterministic xorshift, so every run measures the same input.
    let mut x: u64 = 0x9e37_79b9_7f4a_7c15;
    let accesses = trace(|_| {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        (x % (256 << 20)) & !7
    });
    // Two addresses can land on the same line.
    let t = prepare(&accesses, CacheState::Cold, |m| {
        m.ll * 100 >= m.accesses * 99
    });
    bencher
        .with_inputs(|| unsafe { ffi::vgb_cache_clear() })
        .bench_local_values(|()| unsafe { ffi::vgb_trace_run(t) });
}
