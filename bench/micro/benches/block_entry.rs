//! Block entry (callgrind/bbcc.c `CLG_(setup_bbcc)`): the helper Callgrind
//! runs at the start of every executed guest block. Each benchmark replays a
//! trace of block entries of a synthetic program, with the CodSpeed
//! Callgrind options.

use divan::Bencher;
use valgrind_microbench::ffi::{self, vgb_shape};

fn main() {
    valgrind_microbench::clg_init();
    divan::main();
}

/// Block entries per iteration.
const STEPS: u32 = 4096;

fn replay(bencher: Bencher, shape: vgb_shape) {
    let prog = unsafe { ffi::vgb_program_new(shape, STEPS) };
    bencher.bench_local(|| unsafe { ffi::vgb_program_run(prog) });
}

/// A loop inside one function, with a conditional side exit: the steady
/// state of most code.
#[divan::bench]
fn loop_no_calls(bencher: Bencher) {
    replay(bencher, vgb_shape::VGB_SHAPE_LOOP);
}

/// A loop calling a two-block leaf function.
#[divan::bench]
fn call_and_return(bencher: Bencher) {
    replay(bencher, vgb_shape::VGB_SHAPE_CALL_RET);
}

/// Recursion 16 deep, which Callgrind tracks per recursion level.
#[divan::bench]
fn recursion(bencher: Bencher) {
    replay(bencher, vgb_shape::VGB_SHAPE_RECURSION);
}

/// Calls to 256 different functions: many call contexts and BBCCs.
#[divan::bench]
fn many_functions(bencher: Bencher) {
    replay(bencher, vgb_shape::VGB_SHAPE_MANY_FUNCTIONS);
}
