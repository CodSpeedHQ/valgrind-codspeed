//! Targeted guest programs (`guests/`) run under the real Valgrind, with the
//! options of the CodSpeed `full-with-inline-with-cycle-estimation` config.
//! Each benchmark spawns one Callgrind process and waits for it, so it
//! measures a whole run end to end; the guest decides which part of Callgrind
//! dominates the run.
//!
//! The Valgrind binary is `$VALGRIND`, or `valgrind` on `PATH`.
//!
//! Gating: these benchmarks only make sense in CodSpeed walltime mode. Under
//! Simulation the benchmark process already runs under Valgrind, so measuring
//! a child Valgrind would be both meaningless and extremely slow. Each
//! benchmark is therefore marked `ignore` (reported as skipped, never run, no
//! result) unless:
//! - `CODSPEED_RUNNER_MODE` is `walltime`, or
//! - `CODSPEED_RUNNER_MODE` is unset (not under CodSpeed) and
//!   `VGB_GUEST_BENCHES` is set, to run them locally.

use std::ffi::OsString;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

use divan::Bencher;
use valgrind_microbench::{fixture, CALLGRIND_ARGS};

fn main() {
    divan::main();
}

/// Valgrind runs per benchmark; one run takes a fraction of a second.
const SAMPLE_COUNT: u32 = 10;

fn enabled() -> bool {
    match std::env::var("CODSPEED_RUNNER_MODE") {
        Ok(mode) => mode == "walltime",
        Err(_) => std::env::var_os("VGB_GUEST_BENCHES").is_some(),
    }
}

/// Runs guest `name` with `args` under Callgrind, once per iteration.
fn run(bencher: Bencher, name: &str, args: &[PathBuf]) {
    // Options of the CodSpeed config that `CALLGRIND_ARGS` leaves out: the
    // core options, and `--collect-systime`, which only affects the output.
    // The profile goes to /dev/null: Callgrind still formats and writes it,
    // without leaving files behind or measuring the filesystem.
    let extra_args = [
        "--trace-children=yes",
        "--read-inline-info=yes",
        "--collect-systime=nsec",
        "--callgrind-out-file=/dev/null",
    ];
    let valgrind = std::env::var_os("VALGRIND").unwrap_or_else(|| OsString::from("valgrind"));
    let mut command = Command::new(valgrind);
    command
        .arg("--tool=callgrind")
        .args(extra_args)
        .args(CALLGRIND_ARGS)
        .arg(Path::new(env!("VGB_GUEST_DIR")).join(name))
        .args(args)
        .stdout(Stdio::null());

    bencher.bench_local(|| {
        let output = command.output().expect("cannot spawn valgrind");
        assert!(
            output.status.success(),
            "{command:?} failed with {}:\n{}",
            output.status,
            String::from_utf8_lossy(&output.stderr)
        );
    });
}

/// A hot loop of a few blocks with an unpredictable branch: the steady state
/// of compute-bound code, dominated by the per-block entry helper
/// (`setup_bbcc`) and the cache simulation helpers.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn tight_loop(bencher: Bencher) {
    run(bencher, "tight_loop", &[]);
}

/// Naive recursive Fibonacci: call-heavy code such as interpreters and tree
/// walkers, dominated by Callgrind's call/return tracking.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn call_heavy(bencher: Bencher) {
    run(bencher, "call_heavy", &[]);
}

/// Repeated memset/memcpy of buffers larger than L1: bulk copies (REP
/// string instructions, vector loops) and data cache simulation.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn memcpy_heavy(bencher: Bencher) {
    run(bencher, "memcpy_heavy", &[]);
}

/// Loading shared libraries with large DWARF, as every real benchmark does
/// for its own binary and dependencies. The three fixtures store the same
/// debug info uncompressed, zlib- and zstd-compressed.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn load_debuginfo(bencher: Bencher) {
    let libraries = [
        "libcapstone-x86_64.so",
        "libcapstone-x86_64-zlib.so",
        "libcapstone-x86_64-zstd.so",
    ]
    .map(fixture);
    run(bencher, "load_debuginfo", &libraries);
}
