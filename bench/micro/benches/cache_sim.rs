//! Cache simulation (callgrind/sim.c): the `log_*` helpers Callgrind runs
//! for every guest instruction with `--cache-sim=yes`, with the CodSpeed
//! cache geometry. Each benchmark replays an instruction trace of a loop
//! body whose data accesses follow one pattern.

use divan::Bencher;
use valgrind_microbench::ffi::{self, vgb_access, vgb_access_kind};
use valgrind_microbench::Rng;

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

fn replay(bencher: Bencher, accesses: Vec<vgb_access>) {
    let t = unsafe { ffi::vgb_trace_new(accesses.as_ptr(), accesses.len()) };
    bencher.bench_local(|| unsafe { ffi::vgb_trace_run(t) });
}

/// 8-byte steps through a 16 KiB buffer: data hits D1.
#[divan::bench]
fn sequential_l1_hits(bencher: Bencher) {
    replay(bencher, trace(|n| (n * 8) % (16 << 10)));
}

/// One access per cache line through 1 MiB: D1 misses, LL hits.
#[divan::bench]
fn strided_ll_hits(bencher: Bencher) {
    replay(bencher, trace(|n| (n * 64) % (1 << 20)));
}

/// Random lines in 256 MiB: LL misses.
#[divan::bench]
fn random_ll_misses(bencher: Bencher) {
    let mut rng = Rng::new(0x9e37_79b9_7f4a_7c15);
    replay(bencher, trace(move |_| (rng.next_u64() % (256 << 20)) & !7));
}
