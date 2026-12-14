//! VEX translation (LibVEX_Translate): the first time guest code runs,
//! Valgrind lifts each superblock to IR, optimizes it, instruments it,
//! selects host instructions, allocates registers and assembles them.

use divan::Bencher;
use valgrind_microbench::{ffi, fixture, text_section};

fn main() {
    assert_eq!(unsafe { ffi::vgb_vex_init() }, 0);
    divan::main();
}

/// Superblocks of real compiled code, at the guest address Valgrind would map
/// them.
struct Corpus<'a> {
    text: &'a [u8],
    guest_addr: u64,
    starts: Vec<u64>,
}

impl<'a> Corpus<'a> {
    fn new(data: &'a [u8], n: usize) -> Self {
        // Keep guest addresses stable so VEX emits the same constants each run.
        const LOAD_BASE: u64 = 0x485_0000;
        let (text, addr) = text_section(data);
        let guest_addr = LOAD_BASE + addr;

        let mut starts = vec![0u64; n];
        let got = unsafe {
            ffi::vgb_vex_find_blocks(
                text.as_ptr(),
                text.len(),
                guest_addr,
                starts.as_mut_ptr(),
                n,
            )
        };
        assert_eq!(got, n, "fixture .text is too short");
        Corpus {
            text,
            guest_addr,
            starts,
        }
    }

    /// Total host code bytes.
    fn translate(&self) -> u64 {
        unsafe {
            ffi::vgb_vex_translate_all(
                self.text.as_ptr(),
                self.guest_addr,
                self.starts.as_ptr(),
                self.starts.len(),
            )
        }
    }
}

/// Valgrind JIT-translating a program's code the first time it runs: 1024
/// consecutive superblocks of a shared library, through the full pipeline
/// with Callgrind's VEX settings.
#[divan::bench]
fn translate_text_blocks(bencher: Bencher) {
    let data = std::fs::read(fixture("libcapstone-x86_64.so")).unwrap();
    let corpus = Corpus::new(&data, 1024);
    let host_bytes = corpus.translate();
    assert!(host_bytes > 0);
    assert_eq!(
        corpus.translate(),
        host_bytes,
        "translation is not deterministic"
    );
    bencher.bench_local(|| corpus.translate());
}
