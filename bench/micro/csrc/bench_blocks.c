/* Block entry: callgrind/bbcc.c CLG_(setup_bbcc), which instrumented code
 * calls at the start of every executed block.
 *
 * A program is a set of blocks created through CLG_(get_bb) and filled in
 * the way CLG_(instrument) fills them, plus a trace of block entries. The
 * trace carries what instrumented code provides at each entry: the guest
 * stack pointer and the exit the previous block left through. */

#include "global.h"

#include "pub_tool_debuginfo.h"

#include "internal.h"
#include "vgbench.h"

#define INSTRS_PER_BLOCK 8
#define INSTR_SIZE       4
#define BLOCK_SIZE       (INSTRS_PER_BLOCK * INSTR_SIZE)
#define MAX_BLOCKS       512
#define MAX_EXITS        2
#define STACK_TOP        ((Addr)0x7ff000000)
#define FRAME_SIZE       32
#define RECURSION_DEPTH  16
#define N_LEAVES         256
#define N_SHAPES         (VGB_SHAPE_MANY_FUNCTIONS + 1)

typedef struct {
   BB*  bb;
   UInt cjmps; /* side exits before the final exit */
} block;

typedef struct {
   UInt block;
   UInt exit;   /* exit this block leaves through */
   UInt passed; /* exit the previous block left through */
   Addr sp;
} step;

struct vgb_program {
   block blocks[MAX_BLOCKS];
   UInt  n_blocks;
   step* steps;
   UInt  n_steps;
   UInt  cap_steps;
};

/*------------------------------------------------------------*/
/*--- Building blocks                                       -*/
/*------------------------------------------------------------*/

/* Creates the block at `addr` and fills it in as CLG_(instrument) does for
 * a block of plain instructions: one Ir event per instruction, plus the
 * cycle estimate with --cycle-estimation=yes. kinds[i] is the jump kind of
 * exit i; the last one is the final exit. The block's function must already
 * be registered with add_function: get_bb names the block once, on creation. */
static UInt add_block(vgb_program*      p,
                      Addr              addr,
                      UInt              cjmps,
                      const ClgJumpKind kinds[MAX_EXITS])
{
   tl_assert(p->n_blocks < MAX_BLOCKS && cjmps < MAX_EXITS);

   vgb_block_info info = {INSTRS_PER_BLOCK, cjmps};
   Bool           seen_before;
   BB*            bb = CLG_(get_bb)(addr, (IRSB*)&info, &seen_before);
   tl_assert(!seen_before);

   const HChar* name;
   tl_assert(VG_(get_fnname)(VG_(current_DiEpoch)(), addr, &name));
   tl_assert(VG_(strcmp)(bb->fn->name, name) == 0);
   tl_assert(bb->is_entry ==
             VG_(get_fnname_if_entry)(VG_(current_DiEpoch)(), addr, &name));

   UInt cost_offset = 0, ct = 0, cl = 0;
   for (UInt i = 0; i < INSTRS_PER_BLOCK; i++) {
      InstrInfo* ii    = &bb->instr[i];
      ii->instr_offset = i * INSTR_SIZE;
      ii->instr_size   = INSTR_SIZE;
      ii->eventset     = CLG_(sets).base;
      if (CLG_(clo).cycle_estimation) {
         ii->eventset = CLG_(add_event_group)(ii->eventset, EG_CYCLES);
         ii->ct_cost  = 100;
         ii->cl_cost  = 100;
         ct += ii->ct_cost;
         cl += ii->cl_cost;
         ii->ct_incl = ct;
         ii->cl_incl = cl;
      }
      ii->cost_offset = cost_offset;
      cost_offset += ii->eventset->size;
   }
   for (UInt i = 0; i <= cjmps; i++) {
      /* Side exits leave from the middle of the block. */
      bb->jmp[i].instr =
         i == cjmps ? INSTRS_PER_BLOCK - 1 : INSTRS_PER_BLOCK / 2;
      bb->jmp[i].jmpkind = kinds[i];
   }
   bb->cost_count = cost_offset;
   bb->instr_len  = BLOCK_SIZE;

   p->blocks[p->n_blocks] = (block){bb, cjmps};
   return p->n_blocks++;
}

static UInt add_simple_block(vgb_program* p, Addr addr, ClgJumpKind kind)
{
   const ClgJumpKind kinds[MAX_EXITS] = {kind};
   return add_block(p, addr, 0, kinds);
}

static UInt
add_cond_block(vgb_program* p, Addr addr, ClgJumpKind side, ClgJumpKind final)
{
   const ClgJumpKind kinds[MAX_EXITS] = {side, final};
   return add_block(p, addr, 1, kinds);
}

static void add_function(Addr start, UInt n_blocks, const HChar* name)
{
   vgb_glue_add_symbol(start, n_blocks * BLOCK_SIZE, name);
}

/* Appends a block entry. Returns False once the trace is full. */
static Bool add_step(vgb_program* p, UInt block, UInt exit, Addr sp)
{
   if (p->n_steps == p->cap_steps)
      return False;
   p->steps[p->n_steps++] = (step){block, exit, 0, sp};
   return True;
}

/*------------------------------------------------------------*/
/*--- Shapes                                                -*/
/*------------------------------------------------------------*/

/* Each shape gets its own address range, as all programs share Callgrind's
 * tables. Every trace iteration starts at the same block with the same SP,
 * so a replay can wrap around. Returns False once the trace is full. */

static Addr shape_base(vgb_shape shape)
{
   return (Addr)0x1000000 * (shape + 1);
}

typedef struct {
   UInt b0, b1, b2, b3;
} loop_blocks;

/* B0 -> B1 -> B2 -> B3 -> B0; every 4th iteration B1 takes its side exit
 * straight to B3. */
static Bool loop_iteration(vgb_program* p, const loop_blocks* b, UInt i)
{
   Bool skip = i % 4 == 3;
   return add_step(p, b->b0, 0, STACK_TOP) &&
          add_step(p, b->b1, skip ? 0 : 1, STACK_TOP) &&
          (skip || add_step(p, b->b2, 0, STACK_TOP)) &&
          add_step(p, b->b3, 0, STACK_TOP);
}

static void build_loop(vgb_program* p)
{
   Addr base = shape_base(VGB_SHAPE_LOOP);
   add_function(base, 4, "loop");
   loop_blocks b = {
      add_simple_block(p, base, jk_None),
      add_cond_block(p, base + BLOCK_SIZE, jk_Jump, jk_None),
      add_simple_block(p, base + 2 * BLOCK_SIZE, jk_None),
      add_simple_block(p, base + 3 * BLOCK_SIZE, jk_Jump),
   };
   for (UInt i = 0; loop_iteration(p, &b, i); i++)
      ;
}

/* main: M0 calls leaf (L0 -> L1 returns) and continues at M1, which jumps
 * back to M0. */
static void build_call_ret(vgb_program* p)
{
   Addr base = shape_base(VGB_SHAPE_CALL_RET);
   Addr leaf = base + 0x1000;
   add_function(base, 2, "main");
   add_function(leaf, 2, "leaf");
   UInt m0 = add_simple_block(p, base, jk_Call);
   UInt m1 = add_simple_block(p, base + BLOCK_SIZE, jk_Jump);
   UInt l0 = add_simple_block(p, leaf, jk_None);
   UInt l1 = add_simple_block(p, leaf + BLOCK_SIZE, jk_Return);

   Addr callee_sp = STACK_TOP - sizeof(Addr);
   while (add_step(p, m0, 0, STACK_TOP) && add_step(p, l0, 0, callee_sp) &&
          add_step(p, l1, 0, callee_sp) && add_step(p, m1, 0, STACK_TOP))
      ;
}

/* main calls rec, which recurses RECURSION_DEPTH deep. R0 is the entry: its
 * side exit jumps to the base case R2, its final exit is the recursive call.
 * R1, right after the call, returns. */
static Bool
recursion_iteration(vgb_program* p, UInt m0, UInt m1, UInt r0, UInt r1, UInt r2)
{
   if (!add_step(p, m0, 0, STACK_TOP))
      return False;
   for (UInt d = 1; d <= RECURSION_DEPTH; d++) {
      if (!add_step(p, r0, d == RECURSION_DEPTH ? 0 : 1,
                    STACK_TOP - d * FRAME_SIZE))
         return False;
   }
   if (!add_step(p, r2, 0, STACK_TOP - RECURSION_DEPTH * FRAME_SIZE))
      return False;
   for (UInt d = RECURSION_DEPTH - 1; d >= 1; d--) {
      if (!add_step(p, r1, 0, STACK_TOP - d * FRAME_SIZE))
         return False;
   }
   return add_step(p, m1, 0, STACK_TOP);
}

static void build_recursion(vgb_program* p)
{
   Addr base = shape_base(VGB_SHAPE_RECURSION);
   Addr rec  = base + 0x1000;
   add_function(base, 2, "main");
   add_function(rec, 3, "rec");
   UInt m0 = add_simple_block(p, base, jk_Call);
   UInt m1 = add_simple_block(p, base + BLOCK_SIZE, jk_Jump);
   UInt r0 = add_cond_block(p, rec, jk_Jump, jk_Call);
   UInt r1 = add_simple_block(p, rec + BLOCK_SIZE, jk_Return);
   UInt r2 = add_simple_block(p, rec + 2 * BLOCK_SIZE, jk_Return);

   while (recursion_iteration(p, m0, m1, r0, r1, r2))
      ;
}

/* main: M0 calls leaf_<k>, k = 0..N_LEAVES-1 in turn, and continues at M1.
 * Each leaf is one returning block. */
static void build_many_functions(vgb_program* p)
{
   Addr base = shape_base(VGB_SHAPE_MANY_FUNCTIONS);
   add_function(base, 2, "main");
   UInt m0 = add_simple_block(p, base, jk_Call);
   UInt m1 = add_simple_block(p, base + BLOCK_SIZE, jk_Jump);

   UInt leaves[N_LEAVES];
   for (UInt k = 0; k < N_LEAVES; k++) {
      Addr   leaf = base + 0x10000 + k * 0x100;
      HChar* name = VG_(malloc)("vgb.blocks.leaf", 16);
      VG_(sprintf)(name, "leaf_%u", k);
      add_function(leaf, 1, name);
      leaves[k] = add_simple_block(p, leaf, jk_Return);
   }

   Addr callee_sp = STACK_TOP - sizeof(Addr);
   for (UInt k = 0;
        add_step(p, m0, 0, STACK_TOP) && add_step(p, leaves[k], 0, callee_sp) &&
        add_step(p, m1, 0, STACK_TOP);
        k = (k + 1) % N_LEAVES)
      ;
}

/*------------------------------------------------------------*/
/*--- API                                                   -*/
/*------------------------------------------------------------*/

/* The setup_bbcc call instrumented code makes at a block entry. */
static void enter_block(const vgb_program* p, const step* s)
{
   vgb_shim_set_SP(CLG_(current_tid), s->sp);
   CLG_(current_state).jmps_passed = s->passed;
   CLG_(setup_bbcc)(p->blocks[s->block].bb, s->sp);
}

vgb_program* vgb_program_new(vgb_shape shape, uint32_t steps)
{
   /* Blocks exist once per process, so a shape is built only once. */
   static vgb_program* built[N_SHAPES];
   tl_assert(shape < N_SHAPES);

   vgb_program* p = built[shape];
   if (p) {
      tl_assert(p->cap_steps == steps);
      return p;
   }

   p            = VG_(calloc)("vgb.blocks.program", 1, sizeof *p);
   p->steps     = VG_(malloc)("vgb.blocks.steps", steps * sizeof(step));
   p->cap_steps = steps;
   switch (shape) {
   case VGB_SHAPE_LOOP:
      build_loop(p);
      break;
   case VGB_SHAPE_CALL_RET:
      build_call_ret(p);
      break;
   case VGB_SHAPE_RECURSION:
      build_recursion(p);
      break;
   case VGB_SHAPE_MANY_FUNCTIONS:
      build_many_functions(p);
      break;
   }

   /* The add_step loops stop mid-iteration when the trace is full: drop
    * the partial iteration so the trace wraps around. */
   UInt first = p->steps[0].block;
   while (p->n_steps > 1 && p->steps[p->n_steps - 1].block != first)
      p->n_steps--;
   p->n_steps--;
   tl_assert(p->n_steps > 0);

   for (UInt i = 0; i < p->n_steps; i++)
      p->steps[i].passed = p->steps[(i + p->n_steps - 1) % p->n_steps].exit;

   /* Creates every BBCC, context and call-stack slot. */
   vgb_program_run(p);
   built[shape] = p;
   return p;
}

uint64_t vgb_program_run(vgb_program* p)
{
   ULong before = CLG_(stat).bb_executions;
   for (UInt i = 0; i < p->n_steps; i++)
      enter_block(p, &p->steps[i]);
   return CLG_(stat).bb_executions - before;
}
