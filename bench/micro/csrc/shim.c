/* Host replacements for the parts of Valgrind's core the code under test
 * calls: allocation, printing, assertions, file I/O and thread state.
 *
 * The string and memory functions (VG_(memcpy), VG_(strlen), ...) are not
 * here: build.rs compiles the real coregrind/m_libcbase.c, so the code under
 * test pays their real cost. */

#include "pub_core_basics.h"
#include "pub_core_debuglog.h"
#include "pub_core_libcassert.h"
#include "pub_core_libcbase.h"
#include "pub_core_libcfile.h"
#include "pub_core_libcprint.h"
#include "pub_core_libcproc.h"
#include "pub_core_machine.h"
#include "pub_core_mallocfree.h"
#include "pub_core_options.h"
#include "pub_core_syscall.h"
#include "pub_core_threadstate.h"

#include "host.h"
#include "internal.h"

/*------------------------------------------------------------*/
/*--- Allocation                                            -*/
/*------------------------------------------------------------*/

void* VG_(malloc)(const HChar* cc, SizeT n) { return host_malloc(n); }
void* VG_(calloc)(const HChar* cc, SizeT n, SizeT size)
{
   return host_calloc(n, size);
}
void* VG_(realloc)(const HChar* cc, void* p, SizeT n)
{
   return host_realloc(p, n);
}
void VG_(free)(void* p) { host_free(p); }

HChar* VG_(strdup)(const HChar* cc, const HChar* s)
{
   SizeT  n = VG_(strlen)(s) + 1;
   HChar* d = host_malloc(n);
   VG_(memcpy)(d, s, n);
   return d;
}

void* VG_(arena_malloc)(ArenaId aid, const HChar* cc, SizeT n)
{
   return host_malloc(n);
}
void VG_(arena_free)(ArenaId aid, void* p) { host_free(p); }
void* VG_(arena_realloc)(ArenaId aid, const HChar* cc, void* p, SizeT n)
{
   return host_realloc(p, n);
}
HChar* VG_(arena_strdup)(ArenaId aid, const HChar* cc, const HChar* s)
{
   return VG_(strdup)(cc, s);
}
void VG_(arena_realloc_shrink)(ArenaId aid, void* p, SizeT n) {}

/*------------------------------------------------------------*/
/*--- Printing                                              -*/
/*------------------------------------------------------------*/

/* Valgrind callers size their buffers for the output; mirror that. */
#define VGB_SPRINTF_MAX (1 << 20)

static UInt vprint(const HChar* fmt, va_list ap)
{
   host_vprint(fmt, ap);
   return 0;
}

UInt VG_(printf)(const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

UInt VG_(umsg)(const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

UInt VG_(message)(VgMsgKind kind, const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

UInt VG_(dmsg)(const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

UInt VG_(fmsg)(const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

void VG_(fmsg_bad_option)(const HChar* opt, const HChar* fmt, ...)
{
   VG_(printf)("vgbench: bad option '%s': ", opt);
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   host_exit(1);
}

UInt VG_(fprintf)(VgFile* fp, const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vprint(fmt, ap);
   va_end(ap);
   return 0;
}

UInt VG_(vsprintf)(HChar* buf, const HChar* fmt, va_list ap)
{
   return host_vsnprintf(buf, VGB_SPRINTF_MAX, fmt, ap);
}

UInt VG_(sprintf)(HChar* buf, const HChar* fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   UInt n = VG_(vsprintf)(buf, fmt, ap);
   va_end(ap);
   return n;
}

void VG_(debugLog)(Int level, const HChar* modulename, const HChar* format, ...)
{
}

/*------------------------------------------------------------*/
/*--- Assertions and exit                                   -*/
/*------------------------------------------------------------*/

void VG_(assert_fail)(Bool         isCore,
                      const HChar* expr,
                      const HChar* file,
                      Int          line,
                      const HChar* fn,
                      const HChar* format,
                      ...)
{
   VG_(printf)("vgbench: assertion '%s' failed at %s:%d (%s)\n", expr, file,
               line, fn);
   host_abort();
}

void ML_(libcbase_assert_fail)(const HChar* expr,
                               const HChar* file,
                               Int          line,
                               const HChar* fn)
{
   VG_(assert_fail)(True, expr, file, line, fn, "");
}

void VG_(tool_panic)(const HChar* str)
{
   VG_(printf)("vgbench: panic: %s\n", str);
   host_abort();
}

void VG_(exit)(Int status) { host_exit(status); }
void VG_(exit_now)(Int status) { host_exit(status); }

/*------------------------------------------------------------*/
/*--- Files                                                 -*/
/*------------------------------------------------------------*/

SysRes VG_(mk_SysRes_Error)(UWord err)
{
   SysRes r   = {0};
   r._isError = True;
   r._val     = err;
   return r;
}

SysRes VG_(mk_SysRes_Success)(UWord res)
{
   SysRes r = {0};
   r._val   = res;
   return r;
}

static SysRes to_sysres(long res)
{
   return res < 0 ? VG_(mk_SysRes_Error)(-res) : VG_(mk_SysRes_Success)(res);
}

SysRes VG_(open)(const HChar* path, Int flags, Int mode)
{
   return to_sysres(host_open(path, flags, mode));
}

void VG_(close)(Int fd) { host_close(fd); }

Int VG_(read)(Int fd, void* buf, Int count)
{
   return host_read(fd, buf, count);
}

SysRes VG_(pread)(Int fd, void* buf, Int count, OffT offset)
{
   return to_sysres(host_pread(fd, buf, count, offset));
}

Int VG_(fstat)(Int fd, struct vg_stat* vgbuf)
{
   unsigned long long size;
   unsigned int       mode;
   long               res = host_fstat(fd, &size, &mode);
   if (res < 0)
      return res;
   VG_(memset)(vgbuf, 0, sizeof *vgbuf);
   vgbuf->size = size;
   vgbuf->mode = mode;
   return 0;
}

Int VG_(fcntl)(Int fd, Int cmd, Addr arg) { return 0; }

UInt VG_(read_millisecond_timer)(void) { return host_millisecond_timer(); }

/* Debuginfo server access: image.c only uses these for --debuginfo-server. */
Int VG_(connect_via_socket)(const HChar* str)
{
   VG_(tool_panic)("connect_via_socket");
   return -1;
}
Int VG_(write_socket)(Int sd, const void* msg, Int count)
{
   VG_(tool_panic)("write_socket");
   return -1;
}
Int VG_(setsockopt)(Int sd, Int level, Int optname, void* optval, Int optlen)
{
   VG_(tool_panic)("setsockopt");
   return -1;
}

/*------------------------------------------------------------*/
/*--- Options and machine                                   -*/
/*------------------------------------------------------------*/

/* Options are parsed once, at startup, where every mode is allowed. */
Bool VG_(check_clom)(Clo_Mode     modes,
                     const HChar* arg,
                     const HChar* option,
                     Bool         recognised)
{
   return recognised;
}

/* No host cache info: the benchmarks pass --I1/--D1/--LL. */
void VG_(machine_get_VexArchInfo)(VexArch* pVa, VexArchInfo* pVai)
{
   if (pVa)
      *pVa = VexArch_INVALID;
   if (pVai)
      LibVEX_default_VexArchInfo(pVai);
}

/*------------------------------------------------------------*/
/*--- Thread state                                          -*/
/*------------------------------------------------------------*/

/* As in m_threadstate.c and m_machine.c. VG_(get_SP) is an out-of-line call
 * in a separate translation unit, as it is for a real tool. */
#define STACK_PTR(regs) ((regs).vex.VG_STACK_PTR)

ThreadId VG_(running_tid) = VG_INVALID_THREADID;
ThreadState* VG_(threads);
UInt VG_N_THREADS;

void vgb_shim_init_threads(void)
{
   /* The default --max-threads. */
   VG_N_THREADS     = 500;
   VG_(threads)     = host_calloc(VG_N_THREADS, sizeof(ThreadState));
   VG_(running_tid) = 1;
}

ThreadId VG_(get_running_tid)(void) { return VG_(running_tid); }

Addr VG_(get_SP)(ThreadId tid) { return STACK_PTR(VG_(threads)[tid].arch); }

void vgb_shim_set_SP(ThreadId tid, Addr sp)
{
   STACK_PTR(VG_(threads)[tid].arch) = sp;
}
