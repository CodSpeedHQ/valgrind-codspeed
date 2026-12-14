/* Cache simulation: the callgrind/sim.c log_* helpers instrumented code
 * calls for every guest instruction and data access. */

#include "global.h"

#include "vgbench.h"

struct vgb_trace {
   const vgb_access* accesses;
   InstrInfo*        infos;
   size_t            n;
   Addr              base;
   ULong*            cost;
};

vgb_trace* vgb_trace_new(const vgb_access* accesses, size_t n)
{
   tl_assert(CLG_(clo).simulate_cache && n > 0);

   Addr base = accesses[0].iaddr;
   for (size_t i = 1; i < n; i++)
      base = accesses[i].iaddr < base ? accesses[i].iaddr : base;

   vgb_trace* t = VG_(malloc)("vgb.cachesim.trace", sizeof *t);
   t->accesses  = accesses;
   t->n         = n;
   t->base      = base;
   t->infos     = VG_(calloc)("vgb.cachesim.infos", n, sizeof(InstrInfo));
   t->cost      = CLG_(get_eventset_cost)(CLG_(sets).full);
   CLG_(zero_cost)(CLG_(sets).full, t->cost);

   /* All instructions share one cost slot: what matters is the helper's
    * work, not where the counters land. */
   for (size_t i = 0; i < n; i++) {
      tl_assert(accesses[i].iaddr - base <= 0xffffffffu);
      t->infos[i].instr_offset = accesses[i].iaddr - base;
      t->infos[i].instr_size   = accesses[i].instr_size;
      t->infos[i].eventset     = CLG_(sets).full;
   }
   return t;
}

uint64_t vgb_trace_run(vgb_trace* t)
{
   /* What setup_bbcc leaves for the block's helpers. */
   CLG_(bb_base)   = t->base;
   CLG_(cost_base) = t->cost;

   for (size_t i = 0; i < t->n; i++) {
      const vgb_access* a  = &t->accesses[i];
      InstrInfo*        ii = &t->infos[i];
      switch (a->kind) {
      case VGB_ACCESS_NONE:
         CLG_(cachesim).log_1I0D(ii);
         break;
      case VGB_ACCESS_READ:
         CLG_(cachesim).log_1I1Dr(ii, a->daddr, a->data_size);
         break;
      case VGB_ACCESS_WRITE:
         CLG_(cachesim).log_1I1Dw(ii, a->daddr, a->data_size);
         break;
      }
   }
   return t->cost[CLG_(sets).full->offset[EG_IR]];
}

void vgb_cache_clear(void) { CLG_(cachesim).clear(); }

vgb_data_misses vgb_trace_data_misses(vgb_trace* t)
{
   CLG_(zero_cost)(CLG_(sets).full, t->cost);
   vgb_trace_run(t);

   /* Each group is (refs, D1 misses, LL misses). */
   const ULong* r = t->cost + CLG_(sets).full->offset[EG_DR];
   const ULong* w = t->cost + CLG_(sets).full->offset[EG_DW];
   return (vgb_data_misses){
      .accesses = r[0] + w[0],
      .d1       = r[1] + w[1],
      .ll       = r[2] + w[2],
   };
}
