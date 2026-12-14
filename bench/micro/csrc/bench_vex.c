/* VEX translation pipeline: LibVEX_Translate, set up the way
 * coregrind/m_translate.c VG_(translate) does for Callgrind on amd64-linux,
 * with the identity instrumentation of --tool=none. */

#include <stdio.h>
#include <stdlib.h>

#include "libvex.h"
#include "vgbench.h"

/* What VG_(machine_get_hwcaps) reports on a modern x86-64 (AVX2 era, no
 * FMA4), fixed so translations are identical on every machine. */
#define FIXED_HWCAPS                                                           \
   (VEX_HWCAPS_AMD64_SSE3 | VEX_HWCAPS_AMD64_SSSE3 | VEX_HWCAPS_AMD64_CX16 |   \
    VEX_HWCAPS_AMD64_LZCNT | VEX_HWCAPS_AMD64_AVX | VEX_HWCAPS_AMD64_BMI |     \
    VEX_HWCAPS_AMD64_AVX2 | VEX_HWCAPS_AMD64_RDTSCP | VEX_HWCAPS_AMD64_F16C |  \
    VEX_HWCAPS_AMD64_RDRAND | VEX_HWCAPS_AMD64_RDSEED | VEX_HWCAPS_AMD64_FMA3)

/* VG_STACK_REDZONE_SZB on amd64. */
#define AMD64_STACK_REDZONE_SZB 128

/* N_TMPBUF in m_translate.c. */
#define HOST_BUF_SIZE 60000

/* Longest amd64 instruction. */
#define MAX_INSN_BYTES 15

/* Valgrind's default --vex-guest-max-insns. */
#define GUEST_MAX_INSNS 60

/* The longest guest extent one block can have: VEX may read this far past a
 * block start while decoding. */
#define MAX_BLOCK_BYTES (GUEST_MAX_INSNS * MAX_INSN_BYTES)

static UChar host_buf[HOST_BUF_SIZE];

__attribute__((noreturn)) static void failure_exit(void)
{
   fprintf(stderr, "LibVEX called failure_exit()\n");
   abort();
}

static void log_bytes(const HChar* bytes, SizeT nbytes)
{
   fwrite(bytes, 1, nbytes, stderr);
}

/* Callgrind's chase_into_ok is never consulted: it sets guest_chase False. */
static Bool no_chase(void* opaque, Addr addr) { return False; }

/* --smc-check=all-non-file on code in a file mapping: no self-check, and
 * the register-update default (VG_(clo_px_file_backed)) stays. */
static UInt
no_self_check(void* opaque, VexRegisterUpdates* px, const VexGuestExtents* vge)
{
   return 0;
}

/* nl_instrument (--tool=none). */
static IRSB* identity_instrument(void*                  opaque,
                                 IRSB*                  bb,
                                 const VexGuestLayout*  layout,
                                 const VexGuestExtents* vge,
                                 const VexArchInfo*     archinfo,
                                 IRType                 gWordTy,
                                 IRType                 hWordTy)
{
   return bb;
}

/* Stand-ins for VG_(disp_cp_*). Translations are never run; non-NULL
 * chain-me points make VEX emit chainable exits as for normal code. */
static void disp_cp_chain_me_to_slowEP(void) {}
static void disp_cp_chain_me_to_fastEP(void) {}
static void disp_cp_xindir(void) {}
static void disp_cp_xassisted(void) {}

int vgb_vex_init(void)
{
   static int done;
   if (done)
      return 0;

   /* LibVEX_default_VexControl as m_main.c starts from, then what
    * Callgrind's pre_clo_init forces. */
   VexControl vcon;
   LibVEX_default_VexControl(&vcon);
   vcon.guest_max_insns                = GUEST_MAX_INSNS;
   vcon.iropt_register_updates_default = VexRegUpdSpAtMemAccess;
   vcon.iropt_unroll_thresh            = 0;
   vcon.guest_chase                    = False;

   LibVEX_Init(&failure_exit, &log_bytes, 1 /* debug paranoia */, &vcon);
   done = 1;
   return 0;
}

/* Translates the block at code[off..] (guest address guest_addr + off) into
 * host_buf. Returns the host bytes used; *guest_len gets the block's guest
 * extent. */
static int translate(const uint8_t* code,
                     uint64_t       guest_addr,
                     size_t         off,
                     size_t*        guest_len)
{
   VexArchInfo archinfo;
   LibVEX_default_VexArchInfo(&archinfo);
   archinfo.endness = VexEndnessLE;
   archinfo.hwcaps  = FIXED_HWCAPS;

   VexAbiInfo abiinfo;
   LibVEX_default_VexAbiInfo(&abiinfo);
   abiinfo.guest_stack_redzone_size       = AMD64_STACK_REDZONE_SZB;
   abiinfo.guest_amd64_assume_fs_is_const = True;
   abiinfo.guest_amd64_assume_gs_is_const = True;

   VexGuestExtents  vge;
   Int              host_used = 0;
   VexTranslateArgs vta       = {
            .arch_guest                 = VexArchAMD64,
            .archinfo_guest             = archinfo,
            .arch_host                  = VexArchAMD64,
            .archinfo_host              = archinfo,
            .abiinfo_both               = abiinfo,
            .guest_bytes                = code + off,
            .guest_bytes_addr           = guest_addr + off,
            .chase_into_ok              = no_chase,
            .guest_extents              = &vge,
            .host_bytes                 = host_buf,
            .host_bytes_size            = HOST_BUF_SIZE,
            .host_bytes_used            = &host_used,
            .instrument1                = identity_instrument,
            .needs_self_check           = no_self_check,
            .sigill_diag                = True,
            .disp_cp_chain_me_to_slowEP = (const void*)disp_cp_chain_me_to_slowEP,
            .disp_cp_chain_me_to_fastEP = (const void*)disp_cp_chain_me_to_fastEP,
            .disp_cp_xindir             = (const void*)disp_cp_xindir,
            .disp_cp_xassisted          = (const void*)disp_cp_xassisted,
   };

   VexTranslateResult res = LibVEX_Translate(&vta);
   if (res.status != VexTransOK)
      return 0;
   /* Without chasing a block is one extent. */
   *guest_len = vge.len[0];
   return host_used;
}

size_t vgb_vex_find_blocks(const uint8_t* code,
                           size_t         len,
                           uint64_t       guest_addr,
                           uint64_t*      starts,
                           size_t         max)
{
   size_t n   = 0;
   size_t off = 0;
   while (n < max && len - off >= MAX_BLOCK_BYTES) {
      size_t guest_len = 0;
      if (!translate(code, guest_addr, off, &guest_len) || guest_len == 0) {
         /* The previous block ended at this undecodable instruction, which
          * VEX translated into a SIGILL exit: drop it too. */
         if (n > 0)
            n--;
         break;
      }
      starts[n++] = guest_addr + off;
      off += guest_len;
   }
   return n;
}

uint64_t vgb_vex_translate_all(const uint8_t*  code,
                               uint64_t        guest_addr,
                               const uint64_t* starts,
                               size_t          n)
{
   uint64_t total = 0;
   for (size_t i = 0; i < n; i++) {
      size_t guest_len;
      total += translate(code, guest_addr, starts[i] - guest_addr, &guest_len);
   }
   return total;
}
