//! Builds the C side of the micro-benchmarks.
//!
//! 1. Copies the tracked Valgrind tree into `OUT_DIR`, configures it there and
//!    builds libvex and the vendored Capstone with Valgrind's own Makefiles.
//! 2. Compiles the Valgrind sources under test (from the repository, so edits
//!    are picked up) and the `csrc/` glue into one static library, with the
//!    flags Valgrind builds its tools with.
//! 3. Generates the Rust bindings of `csrc/vgbench.h` with bindgen.
//! 4. Compiles the guest programs in `guests/` for the walltime benchmarks.

use std::ffi::OsStr;
use std::fs;
use std::io::Write;
use std::os::unix::ffi::OsStrExt;
use std::path::{Path, PathBuf};
use std::process::Command;

/// Writes a `cargo:` directive to stdout, where Cargo reads them.
macro_rules! cargo {
    ($($arg:tt)*) => {
        writeln!(std::io::stdout().lock(), "cargo:{}", format_args!($($arg)*)).unwrap()
    };
}

fn main() {
    let manifest = PathBuf::from(env("CARGO_MANIFEST_DIR"));
    let root = manifest.join("../..").canonicalize().unwrap();
    let out = PathBuf::from(env("OUT_DIR"));
    let tree = out.join("valgrind");

    let arch = match env("CARGO_CFG_TARGET_ARCH").as_str() {
        "x86_64" => "amd64",
        "aarch64" => "arm64",
        other => panic!("unsupported target arch {other}"),
    };
    assert_eq!(
        env("CARGO_CFG_TARGET_OS"),
        "linux",
        "only Linux is supported"
    );

    sync_tree(&root, &tree);
    configure_and_build(&tree);
    compile_c(&manifest, &root, &tree, arch);
    generate_bindings(&manifest, &out);
    compile_guests(&manifest, &out);

    for path in [
        "coregrind",
        "callgrind",
        "cachegrind",
        "VEX",
        "include",
        "third_party",
        "configure.ac",
        "Makefile.all.am",
    ] {
        cargo!("rerun-if-changed={}", root.join(path).display());
    }
    for path in ["csrc", "guests"] {
        cargo!("rerun-if-changed={}", manifest.join(path).display());
    }
}

fn env(name: &str) -> String {
    std::env::var(name).unwrap_or_else(|_| panic!("{name} is not set"))
}

fn run(cmd: &mut Command) {
    let status = cmd
        .status()
        .unwrap_or_else(|e| panic!("failed to spawn {cmd:?}: {e}"));
    assert!(status.success(), "{cmd:?} failed with {status}");
}

/// Mirrors the tracked files (submodules included) into `tree`, rewriting
/// only the ones whose content changed so that make rebuilds just those.
/// Skips `bench/`, whose fixtures are large and not part of the build.
fn sync_tree(root: &Path, tree: &Path) {
    let listing = Command::new("git")
        .arg("-C")
        .arg(root)
        .args(["ls-files", "-z", "--recurse-submodules"])
        .output()
        .expect("git ls-files");
    assert!(listing.status.success(), "git ls-files failed");

    for rel in listing.stdout.split(|b| *b == 0).filter(|p| !p.is_empty()) {
        let rel = Path::new(OsStr::from_bytes(rel));
        if rel.starts_with("bench") {
            continue;
        }
        let src = root.join(rel);
        // Deleted in the working tree but still in the index.
        let Ok(content) = fs::read(&src) else {
            continue;
        };
        let dst = tree.join(rel);
        if fs::read(&dst).is_ok_and(|old| old == content) {
            continue;
        }
        fs::create_dir_all(dst.parent().unwrap()).unwrap();
        fs::copy(&src, &dst).unwrap();
    }
}

fn configure_and_build(tree: &Path) {
    if !tree.join("config.status").exists() {
        run(Command::new("./autogen.sh").current_dir(tree));
        // 64-bit only, as in CI. CAPSTONE_DIR would select a prebuilt
        // Capstone; the benchmarks link the vendored one.
        run(Command::new("./configure")
            .arg("--enable-only64bit")
            .env_remove("CAPSTONE_DIR")
            .current_dir(tree));
    }

    let jobs = format!(
        "-j{}",
        std::env::var("NUM_JOBS").unwrap_or_else(|_| "1".into())
    );
    run(Command::new("make")
        .arg("include/vgversion.h")
        .current_dir(tree));
    for dir in ["VEX", "third_party"] {
        run(Command::new("make")
            .arg(&jobs)
            .arg("-C")
            .arg(dir)
            .current_dir(tree));
    }
}

fn compile_c(manifest: &Path, root: &Path, tree: &Path, arch: &str) {
    // The code under test, compiled from the repository. Everything else
    // Valgrind provides is replaced by csrc/shim.c and csrc/clg_glue.c.
    let valgrind_sources = [
        "coregrind/m_libcbase.c",
        "coregrind/m_xarray.c",
        "coregrind/m_debuginfo/image.c",
        "coregrind/m_debuginfo/misc.c",
        "coregrind/m_debuginfo/tinfl.c",
        "coregrind/m_debuginfo/zstddeclib.c",
        "callgrind/bb.c",
        "callgrind/bbcc.c",
        "callgrind/callstack.c",
        "callgrind/clo.c",
        "callgrind/context.c",
        "callgrind/costs.c",
        "callgrind/debug.c",
        "callgrind/cycledecode.c",
        "callgrind/events.c",
        "callgrind/fn.c",
        "callgrind/jumps.c",
        "callgrind/rep_bulk.c",
        "callgrind/sim.c",
        "callgrind/threads.c",
    ];

    let mut glue: Vec<PathBuf> = fs::read_dir(manifest.join("csrc"))
        .unwrap()
        .map(|e| e.unwrap().path())
        .filter(|p| p.extension() == Some(OsStr::new("c")))
        .collect();
    glue.sort();

    let platform = format!("{arch}_linux");
    let mut build = cc::Build::new();
    build
        // AM_CFLAGS_BASE from Makefile.all.am, minus the warnings. Tools are
        // static non-PIE executables, so no -fPIC either.
        .pic(false)
        .opt_level(2)
        .debug(true)
        .warnings(false)
        .flag("-fno-strict-aliasing")
        .flag("-fno-builtin")
        .flag("-fno-stack-protector")
        .flag("-finline-functions")
        .flag("-U_FORTIFY_SOURCE")
        .define("_FORTIFY_SOURCE", "0")
        // AM_CPPFLAGS_<PLATFORM>.
        .define(&format!("VGA_{arch}"), "1")
        .define("VGO_linux", "1")
        .define(&format!("VGP_{platform}"), "1")
        .define(&format!("VGPV_{platform}_vanilla"), "1")
        // CAPSTONE_CFLAGS, for cycledecode.c.
        .define("CLG_WITH_CAPSTONE", None)
        // config.h, then the sources, then the generated headers
        // (vgversion.h, libvex_guest_offsets.h) from the configured copy.
        .include(tree)
        .include(root)
        .include(root.join("include"))
        .include(root.join("VEX/pub"))
        .include(tree.join("include"))
        .include(tree.join("VEX/pub"))
        .include(root.join("coregrind"))
        .include(root.join("coregrind/m_debuginfo"))
        .include(root.join("callgrind"))
        .include(root.join("cachegrind"))
        .include(root.join("third_party/capstone/include"))
        .include(manifest.join("csrc"))
        .files(valgrind_sources.iter().map(|s| root.join(s)))
        .files(&glue)
        .compile("valgrind_under_test");

    // libvex and Capstone are built non-PIC by Valgrind's Makefiles.
    cargo!("rustc-link-arg=-no-pie");
    println!(
        "cargo:rustc-link-search=native={}",
        tree.join("VEX").display()
    );
    cargo!("rustc-link-lib=static=vex-{arch}-linux");
    println!(
        "cargo:rustc-link-search=native={}",
        tree.join("third_party").display()
    );
    cargo!("rustc-link-lib=static=capstone");
}

fn generate_bindings(manifest: &Path, out: &Path) {
    bindgen::Builder::default()
        .header(manifest.join("csrc/vgbench.h").to_str().unwrap())
        .allowlist_function("vgb_.*")
        .allowlist_type("vgb_.*")
        .allowlist_var("VGB_.*")
        .prepend_enum_name(false)
        .rustified_enum("vgb_.*")
        .generate()
        .expect("bindgen")
        .write_to_file(out.join("bindings.rs"))
        .unwrap();
}

/// Each `guests/<name>.c` becomes the executable `$OUT_DIR/guests/<name>`.
fn compile_guests(manifest: &Path, out: &Path) {
    let dir = out.join("guests");
    fs::create_dir_all(&dir).unwrap();
    let compiler = cc::Build::new().get_compiler();
    for entry in fs::read_dir(manifest.join("guests")).unwrap() {
        let src = entry.unwrap().path();
        if src.extension() != Some(OsStr::new("c")) {
            continue;
        }
        let exe = dir.join(src.file_stem().unwrap());
        run(compiler
            .to_command()
            .args(["-O2", "-g", "-o"])
            .arg(&exe)
            .arg(&src));
    }
    cargo!("rustc-env=VGB_GUEST_DIR={}", dir.display());
}
