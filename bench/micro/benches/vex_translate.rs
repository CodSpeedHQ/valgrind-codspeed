//! VEX translation (LibVEX_Translate): the first time guest code runs,
//! Valgrind lifts each superblock to IR, optimizes it, instruments it,
//! selects host instructions, allocates registers and assembles them.

use divan::Bencher;
use object::{Object, ObjectSection};
use valgrind_microbench::{elf, ffi, fixture};

fn main() {
    assert_eq!(unsafe { ffi::vgb_vex_init() }, 0);
    divan::main();
}

/// Superblocks of real compiled code, at the guest address Valgrind would map
/// them.
struct Corpus {
    text: Vec<u8>,
    guest_addr: u64,
    starts: Vec<u64>,
}

impl Corpus {
    /// The first `n` superblocks of the fixture's `.text`.
    fn text(n: usize) -> Self {
        // A typical load address of the first shared library under Valgrind;
        // fixed so constants in the generated code are the same every run.
        let load_base: u64 = 0x485_0000;

        let data = std::fs::read(fixture("libcapstone-x86_64.so")).unwrap();
        let text = elf::text(&data).to_vec();
        let file = object::File::parse(&*data).unwrap();
        let guest_addr = load_base + file.section_by_name(".text").unwrap().address();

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
    let corpus = Corpus::text(1024);
    let host_bytes = corpus.translate();
    assert!(host_bytes > 0);
    assert_eq!(
        corpus.translate(),
        host_bytes,
        "translation is not deterministic"
    );
    bencher.bench_local(|| corpus.translate());
}
