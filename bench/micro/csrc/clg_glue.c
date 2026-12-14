/* What callgrind/main.c and the debuginfo reader provide to the Callgrind
 * modules under test, plus their initialization.
 *
 * main.c itself is not compiled: it registers the tool with the core and
 * instruments IR, neither of which exists in a host process. */

#include "global.h"

#include "pub_tool_debuginfo.h"
#include "pub_tool_machine.h"
#include "pub_tool_stacktrace.h"
#include "pub_tool_threadstate.h"

#include "cycledecode.h"
#include "internal.h"
#include "vgbench.h"

/*------------------------------------------------------------*/
/*--- Globals defined by main.c and dump.c                  -*/
/*------------------------------------------------------------*/

CommandLineOptions CLG_(clo);
Statistics CLG_(stat);
Bool CLG_(instrument_state) = True;
exec_state CLG_(current_state);
Int CLG_(min_line_size)     = 0;
FullCost CLG_(total_cost)   = 0;
EventMapping* CLG_(dumpmap) = 0;

/* Reached only with --dump-before/--dump-after/--zero-before. */
void CLG_(dump_profile)(const HChar* trigger, Bool only_current_thread)
{
   VG_(tool_panic)("dump_profile");
}

void CLG_(zero_all_cost)(Bool only_current_thread)
{
   VG_(tool_panic)("zero_all_cost");
}

/* The IRSB Callgrind hands to get_bb is a vgb_block_info here. */
VG_REGPARM(1)
void CLG_(collectBlockInfo)(IRSB* sbIn,
                            UInt* instrs,
                            UInt* cjmps,
                            Bool* cjmp_inverted)
{
   const vgb_block_info* info = (const vgb_block_info*)sbIn;
   *instrs += info->instrs;
   *cjmps += info->cjmps;
   *cjmp_inverted = False;
}

/*------------------------------------------------------------*/
/*--- Debuginfo queries                                     -*/
/*------------------------------------------------------------*/

/* No object has debuginfo: every block belongs to the "???" object and is
 * named from the synthetic symbol table. */

typedef struct {
   Addr         start;
   SizeT        size;
   const HChar* name;
} vgb_symbol;

static vgb_symbol symbols[1024];
static size_t     n_symbols;

void vgb_glue_add_symbol(unsigned long start,
                         unsigned long size,
                         const char*   name)
{
   tl_assert(n_symbols < sizeof symbols / sizeof symbols[0]);
   symbols[n_symbols++] = (vgb_symbol){start, size, name};
}

static const vgb_symbol* symbol_at(Addr a)
{
   for (size_t i = 0; i < n_symbols; i++) {
      if (a >= symbols[i].start && a < symbols[i].start + symbols[i].size)
         return &symbols[i];
   }
   return NULL;
}

DiEpoch VG_(current_DiEpoch)(void) { return (DiEpoch){0}; }

DebugInfo* VG_(find_DebugInfo)(DiEpoch ep, Addr a) { return NULL; }

Bool VG_(get_fnname)(DiEpoch ep, Addr a, const HChar** fnname)
{
   const vgb_symbol* sym = symbol_at(a);
   if (!sym)
      return False;
   *fnname = sym->name;
   return True;
}

Bool VG_(get_fnname_if_entry)(DiEpoch ep, Addr a, const HChar** fnname)
{
   const vgb_symbol* sym = symbol_at(a);
   if (!sym || sym->start != a)
      return False;
   *fnname = sym->name;
   return True;
}

/* As the real one does when there is no line info. */
Bool VG_(get_filename_linenum)(DiEpoch       ep,
                               Addr          a,
                               const HChar** filename,
                               const HChar** dirname,
                               UInt*         linenum)
{
   if (dirname)
      *dirname = "";
   *filename = "";
   return False;
}

VgSectKind VG_(DebugInfo_sect_kind)(const HChar** objname, Addr a)
{
   if (objname)
      *objname = "???";
   return Vg_SectText;
}

/* Only called with a non-NULL DebugInfo, which find_DebugInfo never
 * returns. */
const HChar* VG_(DebugInfo_get_filename)(const DebugInfo* di)
{
   VG_(tool_panic)("DebugInfo_get_filename");
   return NULL;
}
Addr VG_(DebugInfo_get_text_avma)(const DebugInfo* di)
{
   VG_(tool_panic)("DebugInfo_get_text_avma");
   return 0;
}
SizeT VG_(DebugInfo_get_text_size)(const DebugInfo* di)
{
   VG_(tool_panic)("DebugInfo_get_text_size");
   return 0;
}
PtrdiffT VG_(DebugInfo_get_text_bias)(const DebugInfo* di)
{
   VG_(tool_panic)("DebugInfo_get_text_bias");
   return 0;
}

/*------------------------------------------------------------*/
/*--- Other core services                                   -*/
/*------------------------------------------------------------*/

Int VG_(clo_verbosity) = 0;

const HChar* VG_(get_thread_name)(ThreadId tid) { return NULL; }
Int VG_(get_thread_lwpid)(ThreadId tid) { return tid; }

/* The native stack seeding on an instrumentation OFF->ON switch; the
 * benchmarks keep instrumentation on. */
UInt VG_(get_StackTrace)(ThreadId   tid,
                         StackTrace ips,
                         UInt       n_ips,
                         StackTrace sps,
                         StackTrace fps,
                         Word       first_ip_delta)
{
   return 0;
}

void VG_(get_shadow_regs_area)(
   ThreadId tid, UChar* dst, Int shadowNo, PtrdiffT offset, SizeT size)
{
   VG_(memset)(dst, 0, size);
}

Int VG_(machine_get_size_of_largest_guest_register)(void) { return 32; }

/*------------------------------------------------------------*/
/*--- Initialization                                        -*/
/*------------------------------------------------------------*/

int vgb_clg_init(const char* const* args, size_t nargs)
{
   static Bool done = False;
   if (done)
      return 0;
   done = True;

   vgb_shim_init_threads();

   /* pre_clo_init, then the command line. */
   CLG_(set_clo_defaults)();
   for (size_t i = 0; i < nargs; i++) {
      if (!CLG_(process_cmd_line_option)(args[i]))
         return -1;
   }

   /* post_clo_init, minus output files, syscall wrappers and messages. */
   if (!CLG_(clo).dump_line && !CLG_(clo).dump_instr && !CLG_(clo).dump_bb)
      CLG_(clo).dump_line = True;

   if (CLG_(clo).cycle_estimation && clg_cycledecode_init() != CLG_CD_OK)
      return -1;

   (*CLG_(cachesim).post_clo_init)();

   CLG_(init_eventsets)();
   VG_(memset)(&CLG_(stat), 0, sizeof CLG_(stat));
   CLG_(init_cost_lz)(CLG_(sets).full, &CLG_(total_cost));

   CLG_(init_obj_table)();
   CLG_(init_cxt_table)();
   CLG_(init_bb_hash)();

   CLG_(init_threads)();
   CLG_(run_thread)(1);

   CLG_(instrument_state) = True;
   return 0;
}
