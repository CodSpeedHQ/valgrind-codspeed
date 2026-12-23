//! Each sample runs one guest under `$VALGRIND` (default: `valgrind` on PATH).
//! Run in walltime mode, or set `VGB_GUEST_BENCHES=1` for a native local run.
//! Simulation already runs under Valgrind and cannot measure the child this way.

use std::ffi::{OsStr, OsString};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::LazyLock;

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

/// Runs `program` with `args` under Callgrind, once per iteration.
fn run<A: AsRef<OsStr>>(bencher: Bencher, program: impl AsRef<OsStr>, args: &[A]) {
    // Options of the CodSpeed config that `CALLGRIND_ARGS` leaves out: the
    // core options, and `--collect-systime`, which only affects the output.
    // The profile is written to a real file, as in CodSpeed: a run must not
    // behave differently when its profile is discarded.
    let out_file = std::env::temp_dir().join("guest_workloads.callgrind.out");
    let valgrind = std::env::var_os("VALGRIND").unwrap_or_else(|| OsString::from("valgrind"));
    let mut command = Command::new(valgrind);
    command
        .arg("--tool=callgrind")
        .args([
            "--trace-children=yes",
            "--read-inline-info=yes",
            "--collect-systime=nsec",
        ])
        .arg(format!("--callgrind-out-file={}", out_file.display()))
        .args(CALLGRIND_ARGS)
        .arg(program)
        .args(args)
        .env("PYTHONHASHSEED", "0")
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

/// Runs guest `name` with `args`.
fn run_guest(bencher: Bencher, name: &str, args: &[PathBuf]) {
    run(bencher, Path::new(env!("VGB_GUEST_DIR")).join(name), args);
}

/// A text file of 2 million numbered lines, written once per process.
static LINES_FILE: LazyLock<String> = LazyLock::new(|| {
    let path = std::env::temp_dir().join("guest_workloads.lines.txt");
    let text: String = (1..=2_000_000).map(|i| format!("{i}\n")).collect();
    std::fs::write(&path, text).expect("cannot write the lines file");
    path.into_os_string()
        .into_string()
        .expect("non-UTF-8 temp dir")
});

/// A hot loop of a few blocks with an unpredictable branch: the steady state
/// of compute-bound code, dominated by the per-block entry helper
/// (`setup_bbcc`) and the cache simulation helpers.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn tight_loop(bencher: Bencher) {
    run_guest(bencher, "tight_loop", &[]);
}

/// Naive recursive Fibonacci: call-heavy code such as interpreters and tree
/// walkers, dominated by Callgrind's call/return tracking.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn call_heavy(bencher: Bencher) {
    run_guest(bencher, "call_heavy", &[]);
}

/// Repeated memset/memcpy of buffers larger than L1: bulk copies (REP
/// string instructions, vector loops) and data cache simulation.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn memcpy_heavy(bencher: Bencher) {
    run_guest(bencher, "memcpy_heavy", &[]);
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
    run_guest(bencher, "load_debuginfo", &libraries);
}

// System programs: startup, many blocks executed a few times, shared
// libraries and their debug information, as in most real benchmarks.

/// A long directory listing: libc startup, directory reads, sorting and
/// formatting.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn ls(bencher: Bencher) {
    run(bencher, "ls", &["-la", "/usr/bin"]);
}

/// A recursive listing of a few thousand headers: more system calls and
/// more code executed per file.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn ls_recursive(bencher: Bencher) {
    run(bencher, "ls", &["-laR", "/usr/include"]);
}

/// Copying a 15 MB file: almost only startup, the copy happens in the kernel.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn cat(bencher: Bencher) {
    run(bencher, "cat", &[LINES_FILE.as_str()]);
}

/// Numbering 2 million lines: a loop over libc's buffered I/O.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn cat_numbered(bencher: Bencher) {
    run(bencher, "cat", &["-n", LINES_FILE.as_str()]);
}

/// CPython startup: an interpreter loading its modules, mostly code executed
/// only a few times.
#[divan::bench(ignore = !enabled(), sample_count = SAMPLE_COUNT, sample_size = 1)]
fn python_startup(bencher: Bencher) {
    run(bencher, "python3", &["-c", "print('Hello, World!')"]);
}
