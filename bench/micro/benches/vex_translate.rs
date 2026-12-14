//! VEX translation (LibVEX_Translate): the first time guest code runs,
//! Valgrind lifts each superblock to IR, optimizes it, instruments it,
//! selects host instructions, allocates registers and assembles them.

use divan::Bencher;
use valgrind_microbench::{ffi, fixture, text_section};

fn main() {
    assert_eq!(unsafe { ffi::vgb_vex_init() }, 0);
    divan::main();
}

/// Valgrind JIT-translating a program's code the first time it runs: 1024
/// consecutive superblocks of a shared library, through the full pipeline
/// with Callgrind's VEX settings.
#[divan::bench]
fn translate_text_blocks(bencher: Bencher) {
    // Keep guest addresses stable so VEX emits the same constants each run.
    const LOAD_BASE: u64 = 0x485_0000;
    let data = std::fs::read(fixture("libcapstone-x86_64.so")).unwrap();
    let (text, addr) = text_section(&data);
    let guest_addr = LOAD_BASE + addr;
    let mut starts = vec![0u64; 1024];
    let got = unsafe {
        ffi::vgb_vex_find_blocks(
            text.as_ptr(),
            text.len(),
            guest_addr,
            starts.as_mut_ptr(),
            starts.len(),
        )
    };
    assert_eq!(got, starts.len(), "fixture .text is too short");
    // Total host code bytes.
    let translate = || unsafe {
        ffi::vgb_vex_translate_all(text.as_ptr(), guest_addr, starts.as_ptr(), starts.len())
    };
    let host_bytes = translate();
    assert!(host_bytes > 0);
    assert_eq!(translate(), host_bytes, "translation is not deterministic");
    bencher.bench_local(translate);
}
