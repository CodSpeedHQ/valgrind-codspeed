
/*--------------------------------------------------------------------*/
/*--- A /proc/cpuinfo that matches the CPU the client sees.        ---*/
/*---                                                  m_cpuinfo.c ---*/
/*--------------------------------------------------------------------*/

/*
   This file is part of Valgrind, a dynamic binary instrumentation
   framework.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 3 of the
   License, or (at your option) any later version.

   This program is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, see <http://www.gnu.org/licenses/>.

   The GNU General Public License is contained in the file COPYING.
*/

/* The client sees a CPU without the features VEX cannot run: CPUID is
   emulated on amd64, and the HWCAPs are masked on arm64.  The host's
   /proc/cpuinfo still lists every feature, so a program that reads it
   (LLVM's host CPU detection on arm64, for example) would pick
   instructions that fail with SIGILL.  The client therefore gets a
   copy whose feature list and CPU identification match what it sees
   through CPUID or the HWCAPs. */

#include "pub_core_basics.h"
#include "pub_core_vki.h"
#include "pub_core_libcbase.h"
#include "pub_core_libcfile.h"
#include "pub_core_libcprint.h"
#include "pub_core_libcproc.h"
#include "pub_core_mallocfree.h"
#include "pub_core_machine.h"
#include "pub_core_clientstate.h"
#include "pub_core_cpuinfo.h"

#if defined(VGP_amd64_linux)
#  include "libvex_guest_amd64.h"
#endif

#if defined(VGP_amd64_linux) || defined(VGP_arm64_linux)

typedef
   struct {
      HChar* buf;
      SizeT  used;
      SizeT  size;
   }
   Text;

static void text_add ( Text* t, const HChar* s, SizeT n )
{
   if (t->used + n > t->size) {
      t->size = 2 * (t->used + n);
      t->buf = VG_(realloc)("cpuinfo.text", t->buf, t->size);
   }
   VG_(memcpy)(t->buf + t->used, s, n);
   t->used += n;
}

static void text_add_str ( Text* t, const HChar* s )
{
   text_add(t, s, VG_(strlen)(s));
}

static Bool read_host_cpuinfo ( Text* t )
{
   SysRes sres = VG_(open)("/proc/cpuinfo", VKI_O_RDONLY, 0);
   if (sr_isError(sres))
      return False;

   Int   fd = sr_Res(sres);
   HChar chunk[4096];
   Int   n;
   while ((n = VG_(read)(fd, chunk, sizeof chunk)) > 0)
      text_add(t, chunk, n);
   VG_(close)(fd);
   return n == 0;
}

/* If LINE (of LEN bytes, without the newline) is "<key><blanks>: <value>",
   returns the offset of the value, else -1. */
static Int value_offset ( const HChar* line, SizeT len, const HChar* key )
{
   SizeT i = VG_(strlen)(key);
   if (len < i || VG_(strncmp)(line, key, i) != 0)
      return -1;
   while (i < len && (line[i] == '\t' || line[i] == ' '))
      i++;
   if (i >= len || line[i] != ':')
      return -1;
   i++;
   if (i < len && line[i] == ' ')
      i++;
   return i;
}

/* Appends LINE with its value replaced by VALUE.  Returns False, appending
   nothing, if LINE is not a "KEY: value" line. */
static Bool replace_value ( Text* out, const HChar* line, SizeT len,
                            const HChar* key, const HChar* value )
{
   Int off = value_offset(line, len, key);
   if (off < 0)
      return False;
   text_add(out, line, off);
   text_add_str(out, value);
   text_add_str(out, "\n");
   return True;
}

#endif /* VGP_amd64_linux || VGP_arm64_linux */


/*------------------------------------------------------------*/
/*--- amd64: features and identity from the guest CPUID    ---*/
/*------------------------------------------------------------*/

#if defined(VGP_amd64_linux)

typedef enum { REG_EAX, REG_EBX, REG_ECX, REG_EDX } CpuidReg;

typedef
   struct {
      const HChar* name;   /* as in the "flags" line */
      UInt         leaf;
      UInt         subleaf;
      CpuidReg     reg;
      UInt         bit;
   }
   CpuidFlag;

/* The "flags" names that Linux derives from a CPUID bit, for the bits that
   some VEX CPUID model sets.  A host flag that is not listed, or whose bit
   the guest CPUID clears, is dropped. */
static const CpuidFlag cpuid_flags[] = {
   { "fpu",          0x1, 0, REG_EDX,  0 },
   { "vme",          0x1, 0, REG_EDX,  1 },
   { "de",           0x1, 0, REG_EDX,  2 },
   { "pse",          0x1, 0, REG_EDX,  3 },
   { "tsc",          0x1, 0, REG_EDX,  4 },
   { "msr",          0x1, 0, REG_EDX,  5 },
   { "pae",          0x1, 0, REG_EDX,  6 },
   { "mce",          0x1, 0, REG_EDX,  7 },
   { "cx8",          0x1, 0, REG_EDX,  8 },
   { "apic",         0x1, 0, REG_EDX,  9 },
   { "sep",          0x1, 0, REG_EDX, 11 },
   { "mtrr",         0x1, 0, REG_EDX, 12 },
   { "pge",          0x1, 0, REG_EDX, 13 },
   { "mca",          0x1, 0, REG_EDX, 14 },
   { "cmov",         0x1, 0, REG_EDX, 15 },
   { "pat",          0x1, 0, REG_EDX, 16 },
   { "pse36",        0x1, 0, REG_EDX, 17 },
   { "clflush",      0x1, 0, REG_EDX, 19 },
   { "dts",          0x1, 0, REG_EDX, 21 },
   { "acpi",         0x1, 0, REG_EDX, 22 },
   { "mmx",          0x1, 0, REG_EDX, 23 },
   { "fxsr",         0x1, 0, REG_EDX, 24 },
   { "sse",          0x1, 0, REG_EDX, 25 },
   { "sse2",         0x1, 0, REG_EDX, 26 },
   { "ss",           0x1, 0, REG_EDX, 27 },
   { "ht",           0x1, 0, REG_EDX, 28 },
   { "tm",           0x1, 0, REG_EDX, 29 },
   { "pbe",          0x1, 0, REG_EDX, 31 },
   { "pni",          0x1, 0, REG_ECX,  0 },
   { "pclmulqdq",    0x1, 0, REG_ECX,  1 },
   { "dtes64",       0x1, 0, REG_ECX,  2 },
   { "monitor",      0x1, 0, REG_ECX,  3 },
   { "ds_cpl",       0x1, 0, REG_ECX,  4 },
   { "vmx",          0x1, 0, REG_ECX,  5 },
   { "smx",          0x1, 0, REG_ECX,  6 },
   { "est",          0x1, 0, REG_ECX,  7 },
   { "tm2",          0x1, 0, REG_ECX,  8 },
   { "ssse3",        0x1, 0, REG_ECX,  9 },
   { "sdbg",         0x1, 0, REG_ECX, 11 },
   { "fma",          0x1, 0, REG_ECX, 12 },
   { "cx16",         0x1, 0, REG_ECX, 13 },
   { "xtpr",         0x1, 0, REG_ECX, 14 },
   { "pdcm",         0x1, 0, REG_ECX, 15 },
   { "pcid",         0x1, 0, REG_ECX, 17 },
   { "sse4_1",       0x1, 0, REG_ECX, 19 },
   { "sse4_2",       0x1, 0, REG_ECX, 20 },
   { "x2apic",       0x1, 0, REG_ECX, 21 },
   { "movbe",        0x1, 0, REG_ECX, 22 },
   { "popcnt",       0x1, 0, REG_ECX, 23 },
   { "tsc_deadline_timer", 0x1, 0, REG_ECX, 24 },
   { "aes",          0x1, 0, REG_ECX, 25 },
   { "xsave",        0x1, 0, REG_ECX, 26 },
   { "avx",          0x1, 0, REG_ECX, 28 },
   { "f16c",         0x1, 0, REG_ECX, 29 },
   { "rdrand",       0x1, 0, REG_ECX, 30 },
   { "tsc_adjust",   0x7, 0, REG_EBX,  1 },
   { "bmi1",         0x7, 0, REG_EBX,  3 },
   { "avx2",         0x7, 0, REG_EBX,  5 },
   { "smep",         0x7, 0, REG_EBX,  7 },
   { "bmi2",         0x7, 0, REG_EBX,  8 },
   { "erms",         0x7, 0, REG_EBX,  9 },
   { "invpcid",      0x7, 0, REG_EBX, 10 },
   { "rtm",          0x7, 0, REG_EBX, 11 },
   { "rdseed",       0x7, 0, REG_EBX, 18 },
   { "xsavec",       0xd, 1, REG_EAX,  1 },
   { "xgetbv1",      0xd, 1, REG_EAX,  2 },
   { "syscall",      0x80000001, 0, REG_EDX, 11 },
   { "nx",           0x80000001, 0, REG_EDX, 20 },
   { "mmxext",       0x80000001, 0, REG_EDX, 22 },
   { "pdpe1gb",      0x80000001, 0, REG_EDX, 26 },
   { "rdtscp",       0x80000001, 0, REG_EDX, 27 },
   { "lm",           0x80000001, 0, REG_EDX, 29 },
   { "lahf_lm",      0x80000001, 0, REG_ECX,  0 },
   { "abm",          0x80000001, 0, REG_ECX,  5 },
};

#define N_CPUID_FLAGS (sizeof cpuid_flags / sizeof cpuid_flags[0])

#define CPUID_EXT_BASE 0x80000000

static UInt  guest_hwcaps;
static UInt  guest_max_leaf;
static UInt  guest_max_ext_leaf;
static Bool  guest_flag_set[N_CPUID_FLAGS];
static HChar guest_vendor[13];
static HChar guest_brand[49];   /* empty if the guest CPUID has none */
static UInt  guest_family;
static UInt  guest_model;
static UInt  guest_stepping;

static void guest_cpuid ( UInt leaf, UInt subleaf, /*OUT*/UInt regs[4] )
{
   LibVEX_GuestAMD64_cpuid(guest_hwcaps, leaf, subleaf,
                           &regs[REG_EAX], &regs[REG_EBX],
                           &regs[REG_ECX], &regs[REG_EDX]);
}

static Bool guest_has_leaf ( UInt leaf )
{
   if (leaf >= CPUID_EXT_BASE)
      return leaf <= guest_max_ext_leaf;
   return leaf <= guest_max_leaf;
}

static void init_guest_cpu ( void )
{
   VexArch     arch;
   VexArchInfo vai;
   VG_(machine_get_VexArchInfo)(&arch, &vai);
   guest_hwcaps = vai.hwcaps;

   UInt regs[4];
   guest_cpuid(0, 0, regs);
   guest_max_leaf = regs[REG_EAX];
   guest_cpuid(CPUID_EXT_BASE, 0, regs);
   guest_max_ext_leaf = regs[REG_EAX];

   for (UInt i = 0; i < N_CPUID_FLAGS; i++) {
      const CpuidFlag* f = &cpuid_flags[i];
      guest_flag_set[i] = False;
      if (!guest_has_leaf(f->leaf))
         continue;
      guest_cpuid(f->leaf, f->subleaf, regs);
      guest_flag_set[i] = (regs[f->reg] >> f->bit) & 1;
   }

   guest_cpuid(0, 0, regs);
   VG_(memcpy)(guest_vendor + 0, &regs[REG_EBX], 4);
   VG_(memcpy)(guest_vendor + 4, &regs[REG_EDX], 4);
   VG_(memcpy)(guest_vendor + 8, &regs[REG_ECX], 4);
   guest_vendor[12] = 0;

   /* Decoded the way Linux computes x86_family and x86_model. */
   guest_cpuid(1, 0, regs);
   UInt sig = regs[REG_EAX];
   guest_family   = (sig >> 8) & 0xf;
   guest_model    = (sig >> 4) & 0xf;
   guest_stepping = sig & 0xf;
   if (guest_family == 0xf)
      guest_family += (sig >> 20) & 0xff;
   if (guest_family >= 6)
      guest_model |= ((sig >> 16) & 0xf) << 4;

   guest_brand[0] = 0;
   if (guest_has_leaf(CPUID_EXT_BASE + 4)) {
      for (UInt i = 0; i < 3; i++) {
         guest_cpuid(CPUID_EXT_BASE + 2 + i, 0, regs);
         VG_(memcpy)(guest_brand + 16 * i, regs, 16);
      }
      guest_brand[48] = 0;
   }
}

static Bool guest_has_flag ( const HChar* name, SizeT len )
{
   for (UInt i = 0; i < N_CPUID_FLAGS; i++) {
      const HChar* known = cpuid_flags[i].name;
      if (VG_(strlen)(known) == len && VG_(strncmp)(known, name, len) == 0)
         return guest_flag_set[i];
   }
   return False;
}

/* Appends the "flags" line keeping only the flags the guest CPUID reports. */
static void add_flags_line ( Text* out, const HChar* line, SizeT len,
                             Int off )
{
   text_add(out, line, off);
   Bool first = True;
   SizeT i = off;
   while (i < len) {
      while (i < len && line[i] == ' ')
         i++;
      SizeT start = i;
      while (i < len && line[i] != ' ')
         i++;
      if (i == start || !guest_has_flag(line + start, i - start))
         continue;
      if (!first)
         text_add_str(out, " ");
      text_add(out, line + start, i - start);
      first = False;
   }
   text_add_str(out, "\n");
}

static Bool replace_number ( Text* out, const HChar* line, SizeT len,
                             const HChar* key, UInt value )
{
   HChar buf[16];
   VG_(sprintf)(buf, "%u", value);
   return replace_value(out, line, len, key, buf);
}

static void rewrite_line ( Text* out, const HChar* line, SizeT len )
{
   Int off = value_offset(line, len, "flags");
   if (off >= 0) {
      add_flags_line(out, line, len, off);
      return;
   }

   const HChar* brand = guest_brand;
   while (*brand == ' ')
      brand++;

   if (replace_value(out, line, len, "vendor_id", guest_vendor)
       || replace_number(out, line, len, "cpuid level", guest_max_leaf)
       || replace_number(out, line, len, "cpu family", guest_family)
       || replace_number(out, line, len, "model", guest_model)
       || replace_number(out, line, len, "stepping", guest_stepping)
       || (*brand && replace_value(out, line, len, "model name", brand)))
      return;

   text_add(out, line, len);
   text_add_str(out, "\n");
}

#endif /* VGP_amd64_linux */


/*------------------------------------------------------------*/
/*--- arm64: features from the client's HWCAPs             ---*/
/*------------------------------------------------------------*/

#if defined(VGP_arm64_linux)

/* The "Features" names, indexed by AT_HWCAP bit, as Linux prints them. */
static const HChar* const hwcap_names[] = {
   "fp", "asimd", "evtstrm", "aes", "pmull", "sha1", "sha2", "crc32",
   "atomics", "fphp", "asimdhp", "cpuid", "asimdrdm", "jscvt", "fcma",
   "lrcpc", "dcpop", "sha3", "sm3", "sm4", "asimddp", "sha512", "sve",
   "asimdfhm", "dit", "uscat", "ilrcpc", "flagm", "ssbs", "sb", "paca",
   "pacg",
};

/* Same, indexed by AT_HWCAP2 bit. */
static const HChar* const hwcap2_names[] = {
   "dcpodp", "sve2", "sveaes", "svepmull", "svebitperm", "svesha3",
   "svesm4", "flagm2", "frint", "svei8mm", "svef32mm", "svef64mm",
   "svebf16", "i8mm", "bf16", "dgh", "rng", "bti", "mte",
};

#define N_ELEMS(a) (sizeof (a) / sizeof (a)[0])

static ULong client_hwcap;
static ULong client_hwcap2;

static void init_guest_cpu ( void )
{
   client_hwcap = client_hwcap2 = 0;
   for (const UWord* a = VG_(client_auxv); a[0] != VKI_AT_NULL; a += 2) {
      if (a[0] == VKI_AT_HWCAP)
         client_hwcap = a[1];
      else if (a[0] == VKI_AT_HWCAP2)
         client_hwcap2 = a[1];
   }
}

static void add_feature_names ( Text* out, Bool* first, ULong bits,
                                const HChar* const* names, UInt n_names )
{
   for (UInt bit = 0; bit < n_names; bit++) {
      if (!((bits >> bit) & 1))
         continue;
      if (!*first)
         text_add_str(out, " ");
      text_add_str(out, names[bit]);
      *first = False;
   }
}

static void rewrite_line ( Text* out, const HChar* line, SizeT len )
{
   Int off = value_offset(line, len, "Features");
   if (off >= 0) {
      Bool first = True;
      text_add(out, line, off);
      add_feature_names(out, &first, client_hwcap,
                        hwcap_names, N_ELEMS(hwcap_names));
      add_feature_names(out, &first, client_hwcap2,
                        hwcap2_names, N_ELEMS(hwcap2_names));
      text_add_str(out, "\n");
      return;
   }

   /* Hide the core type too: LLVM, for one, derives default features from
      it.  Implementer 0 is reserved for software use. */
   if (replace_value(out, line, len, "CPU implementer", "0x00")
       || replace_value(out, line, len, "CPU variant", "0x0")
       || replace_value(out, line, len, "CPU part", "0x000")
       || replace_value(out, line, len, "CPU revision", "0"))
      return;

   text_add(out, line, len);
   text_add_str(out, "\n");
}

#endif /* VGP_arm64_linux */


/*------------------------------------------------------------*/
/*--- Top level                                            ---*/
/*------------------------------------------------------------*/

#if defined(VGP_amd64_linux) || defined(VGP_arm64_linux)

/* Writes T to a new file, unlinks it and returns its fd, or -1. */
static Int write_unlinked_file ( const Text* t )
{
   HChar buf[50];
   HChar path[VG_(mkstemp_fullname_bufsz)(sizeof buf - 1)];

   VG_(sprintf)(buf, "proc_%d_cpuinfo", VG_(getpid)());
   Int fd = VG_(mkstemp)(buf, path);
   if (fd == -1)
      return -1;

   SizeT done = 0;
   while (done < t->used) {
      Int n = VG_(write)(fd, t->buf + done, t->used - done);
      if (n <= 0)
         break;
      done += n;
   }
   VG_(unlink)(path);
   if (done < t->used) {
      VG_(close)(fd);
      return -1;
   }
   return fd;
}

#endif /* VGP_amd64_linux || VGP_arm64_linux */

Int VG_(make_fake_cpuinfo_fd) ( void )
{
#if defined(VGP_amd64_linux) || defined(VGP_arm64_linux)
   Text host = { NULL, 0, 0 };
   Text out  = { NULL, 0, 0 };
   Int  fd   = -1;

   if (read_host_cpuinfo(&host)) {
      init_guest_cpu();
      SizeT pos = 0;
      while (pos < host.used) {
         const HChar* line = host.buf + pos;
         SizeT len = 0;
         while (pos + len < host.used && line[len] != '\n')
            len++;
         rewrite_line(&out, line, len);
         pos += len + 1;
      }
      fd = write_unlinked_file(&out);
   }

   if (host.buf)
      VG_(free)(host.buf);
   if (out.buf)
      VG_(free)(out.buf);
   return fd;
#else
   return -1;
#endif
}

/*--------------------------------------------------------------------*/
/*--- end                                              m_cpuinfo.c ---*/
/*--------------------------------------------------------------------*/
