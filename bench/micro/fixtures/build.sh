#!/usr/bin/env bash
# Regenerates the checked-in (Git LFS) fixtures: the vendored Capstone built
# as a shared library with DWARF, plus copies with zlib- and zstd-compressed
# debug sections. Inputs for the debuginfo, cycle-estimation and VEX
# benchmarks.
#
# Builds in an Ubuntu 24.04 container to pin the toolchain (its binutils also
# supports zstd, unlike some distributions'). Needs Docker.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../../.." && pwd)"

docker run --rm -e OWNER="$(id -u):$(id -g)" -v "$repo":/src -w /src/third_party/capstone \
  ubuntu:24.04 bash -c '
set -euo pipefail
apt-get update -qq >/dev/null
apt-get install -y -qq gcc binutils >/dev/null
out=/src/bench/micro/fixtures/libcapstone-x86_64
gcc -O2 -g -shared -fPIC -Iinclude \
  -DCAPSTONE_HAS_X86 -DCAPSTONE_HAS_ARM64 -DCAPSTONE_USE_SYS_DYN_MEM \
  -o "$out.so" \
  cs.c MCInst.c MCInstrDesc.c MCRegisterInfo.c Mapping.c SStream.c utils.c \
  arch/X86/X86ATTInstPrinter.c arch/X86/X86Disassembler.c \
  arch/X86/X86DisassemblerDecoder.c arch/X86/X86InstPrinterCommon.c \
  arch/X86/X86IntelInstPrinter.c arch/X86/X86Mapping.c arch/X86/X86Module.c \
  arch/AArch64/AArch64BaseInfo.c arch/AArch64/AArch64Disassembler.c \
  arch/AArch64/AArch64InstPrinter.c arch/AArch64/AArch64Mapping.c \
  arch/AArch64/AArch64Module.c
objcopy --compress-debug-sections=zlib "$out.so" "$out-zlib.so"
objcopy --compress-debug-sections=zstd "$out.so" "$out-zstd.so"
chown "$OWNER" "$out.so" "$out-zlib.so" "$out-zstd.so"
'
