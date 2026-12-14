//! The debuginfo image reader (coregrind/m_debuginfo/image.c): every byte
//! of DWARF Valgrind reads goes through it. Inputs are the DWARF sections of
//! a real shared library, plain and with zlib/zstd-compressed sections.

use divan::Bencher;
use valgrind_microbench::{ffi, fixture, Image};

fn main() {
    divan::main();
}

const VARIANTS: &[&str] = &["plain", "zlib", "zstd"];

fn fixture_file(variant: &str) -> std::path::PathBuf {
    match variant {
        "plain" => fixture("libcapstone-x86_64.so"),
        other => fixture(&format!("libcapstone-x86_64-{other}.so")),
    }
}

/// An open image and the image range of one of its sections.
struct Section {
    image: Image,
    offset: u64,
    size: u64,
}

fn open_section(variant: &str, name: &str) -> Section {
    let path = fixture_file(variant);
    let file = std::fs::read(&path).unwrap();
    let image = Image::open(&path);
    let (offset, size) = image.section(&file, name);
    Section {
        image,
        offset,
        size,
    }
}

/// ULEB128 decoding of `.debug_info` one byte at a time, as the DWARF
/// reader parses attributes.
#[divan::bench(args = VARIANTS)]
fn uleb128_debug_info(bencher: Bencher, variant: &str) {
    let s = open_section(variant, ".debug_info");
    bencher.bench_local(|| unsafe { ffi::vgb_image_read_uleb128(s.image.raw(), s.offset, s.size) });
}

/// Fixed-width reads of `.debug_info` (`ML_(img_get_UShort/UInt/...)`).
#[divan::bench(args = [1, 2, 4, 8])]
fn scalars_debug_info(bencher: Bencher, width: u32) {
    let s = open_section("plain", ".debug_info");
    bencher.bench_local(|| unsafe {
        ffi::vgb_image_read_scalars(s.image.raw(), s.offset, s.size, width)
    });
}

/// Block copies out of `.debug_info` (`ML_(img_get)` of larger sizes).
#[divan::bench(args = [64, 4096])]
fn blocks_debug_info(bencher: Bencher, block: u32) {
    let s = open_section("plain", ".debug_info");
    bencher.bench_local(|| unsafe {
        ffi::vgb_image_read_blocks(s.image.raw(), s.offset, s.size, block)
    });
}

/// `ML_(img_strlen)` over every string of `.debug_str`.
#[divan::bench(args = VARIANTS)]
fn strlen_debug_str(bencher: Bencher, variant: &str) {
    let s = open_section(variant, ".debug_str");
    bencher.bench_local(|| unsafe { ffi::vgb_image_strlen_all(s.image.raw(), s.offset, s.size) });
}

/// `ML_(img_strdup)` of every string of `.debug_str`.
#[divan::bench]
fn strdup_debug_str(bencher: Bencher) {
    let s = open_section("plain", ".debug_str");
    bencher.bench_local(|| unsafe { ffi::vgb_image_strdup_all(s.image.raw(), s.offset, s.size) });
}

/// Opening a compressed `.debug_info` and reading its first byte, which
/// decompresses the whole section into the cache.
#[divan::bench(args = ["zlib", "zstd"])]
fn decompress_debug_info(bencher: Bencher, variant: &str) {
    let path = fixture_file(variant);
    let file = std::fs::read(&path).unwrap();
    bencher
        .with_inputs(|| {
            let image = Image::open(&path);
            let (offset, _) = image.section(&file, ".debug_info");
            (image, offset)
        })
        .bench_local_values(|(image, offset)| {
            unsafe { ffi::vgb_image_read_scalars(image.raw(), offset, 1, 1) };
            // Closed outside the measurement.
            image
        });
}
