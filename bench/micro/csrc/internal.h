/* Declarations shared between the csrc/ files, not exposed to Rust. */

#ifndef VGB_INTERNAL_H
#define VGB_INTERNAL_H

#include <stddef.h>

/* shim.c: allocates VG_(threads) and makes thread 1 the running thread. */
void vgb_shim_init_threads(void);
/* shim.c: writes the guest stack pointer of thread `tid`. */
void vgb_shim_set_SP(unsigned int tid, unsigned long sp);

/* A function of the synthetic guest program, for the debuginfo queries
 * Callgrind makes (VG_(get_fnname) and friends in clg_glue.c). */
typedef struct {
   unsigned long start;
   unsigned long size;
   const char*   name;
} vgb_symbol;

/* clg_glue.c: adds a function to the symbol table. `name` must stay alive. */
void vgb_glue_add_symbol(unsigned long start,
                         unsigned long size,
                         const char*   name);

/* What CLG_(collectBlockInfo) reports for a block. bench_blocks.c passes one
 * where Callgrind expects the block's IRSB. */
typedef struct {
   unsigned int instrs;
   unsigned int cjmps;
} vgb_block_info;

#endif
