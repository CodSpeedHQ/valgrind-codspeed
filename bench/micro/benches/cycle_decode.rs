//! Cycle estimation (callgrind/cycledecode.c): with `--cycle-estimation=yes`
//! Callgrind decodes every instruction it translates with Capstone and looks
//! its cost up in a table.

use divan::Bencher;
use valgrind_microbench::{ffi, fixture, text_section};

fn main() {
    assert_eq!(unsafe { ffi::vgb_cycle_init() }, 0);
    divan::main();
}

/// Instructions per iteration.
const N: usize = 8192;

/// Instructions laid out back to back, with their lengths.
struct Corpus {
    code: Vec<u8>,
    lens: Vec<u8>,
}

impl Corpus {
    /// The first `n` instructions of the fixture's `.text`.
    fn text(n: usize) -> Self {
        let data = std::fs::read(fixture("libcapstone-x86_64.so")).unwrap();
        let (text, _) = text_section(&data);
        let mut lens = vec![0u8; n];
        let got = unsafe { ffi::vgb_cycle_split(text.as_ptr(), text.len(), lens.as_mut_ptr(), n) };
        assert_eq!(got, n, "fixture .text is too short");
        let size: usize = lens.iter().map(|&l| l as usize).sum();
        Corpus {
            code: text[..size].to_vec(),
            lens,
        }
    }

    fn estimate(&self) -> u64 {
        unsafe { ffi::vgb_cycle_cost_all(self.code.as_ptr(), self.lens.as_ptr(), self.lens.len()) }
    }
}

/// Real compiled code in address order, as Callgrind meets it while
/// translating a program.
#[divan::bench]
fn text_in_order(bencher: Bencher) {
    let corpus = Corpus::text(N);
    bencher.bench_local(|| corpus.estimate());
}

/// The first 16 instructions of the same code repeated: a hot loop
/// retranslated, where almost every call repeats an encoding.
#[divan::bench]
fn hot_loop_repeated(bencher: Bencher) {
    let hot = Corpus::text(16);
    let corpus = Corpus {
        code: hot.code.repeat(N / 16),
        lens: hot.lens.repeat(N / 16),
    };
    bencher.bench_local(|| corpus.estimate());
}
