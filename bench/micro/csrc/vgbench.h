/* The C API the Rust benchmarks call. bindgen reads only this header.
 *
 * Each function wraps Valgrind code under test. Benchmarks are identified by
 * their Rust names, so when an optimization changes an internal signature,
 * update the wrapper here and keep the benchmark unchanged. */

#ifndef VGBENCH_H
#define VGBENCH_H

#include <stddef.h>
#include <stdint.h>

/*------------------------------------------------------------*/
/*--- Debuginfo image reader (coregrind/m_debuginfo/image.c)  */
/*------------------------------------------------------------*/

typedef struct vgb_image vgb_image;

/* ML_(img_from_local_file). NULL if the file cannot be opened. */
vgb_image* vgb_image_open(const char* path);
/* ML_(img_done). */
void vgb_image_close(vgb_image* img);

/* ML_(img_mark_compressed_part) for an SHF_COMPRESSED section whose payload
 * (after the Elf64_Chdr) is at [off, off+size_c). Returns the image offset at
 * which the size_d decompressed bytes are readable. type is ch_type. */
uint64_t vgb_image_mark_compressed(vgb_image* img,
                                   uint64_t   off,
                                   uint64_t   size_c,
                                   uint64_t   size_d,
                                   uint32_t   type);

/* Decodes [off, off+len) as consecutive ULEB128 values with
 * ML_(cur_step_UChar), the way readdwarf3.c reads DIE attributes. Returns a
 * checksum of the values. */
uint64_t vgb_image_read_uleb128(vgb_image* img, uint64_t off, uint64_t len);

/* Reads [off, off+len) as consecutive integers of `width` bytes (1, 2, 4 or
 * 8) with ML_(cur_step_UChar/UShort/UInt/ULong). Returns a checksum. */
uint64_t vgb_image_read_scalars(vgb_image* img,
                                uint64_t   off,
                                uint64_t   len,
                                uint32_t   width);

/* Copies [off, off+len) out in blocks of `block` bytes with
 * ML_(cur_step_get). Returns a checksum. */
uint64_t vgb_image_read_blocks(vgb_image* img,
                               uint64_t   off,
                               uint64_t   len,
                               uint32_t   block);

/* Walks the NUL-terminated strings in [off, off+len) with ML_(img_strlen).
 * Returns the number of strings. */
uint64_t vgb_image_strlen_all(vgb_image* img, uint64_t off, uint64_t len);

/* Same walk with ML_(img_strdup), freeing each copy. Returns the total
 * length. */
uint64_t vgb_image_strdup_all(vgb_image* img, uint64_t off, uint64_t len);

/*------------------------------------------------------------*/
/*--- Callgrind setup (shared by block entry and cache sim)   */
/*------------------------------------------------------------*/

/* Initializes Callgrind's global state once per process, as
 * pre_clo_init/post_clo_init do, with `args` parsed by the real option parser
 * (e.g. "--cache-sim=yes"). Returns 0 on success. */
int vgb_clg_init(const char* const* args, size_t nargs);

/*------------------------------------------------------------*/
/*--- Block entry (callgrind/bbcc.c CLG_(setup_bbcc))         */
/*------------------------------------------------------------*/

/* Control flow shapes of the guest program a block-entry trace follows. */
typedef enum {
   /* One function: a 4-block loop, no calls. */
   VGB_SHAPE_LOOP,
   /* A loop calling a 2-block leaf function on every iteration. */
   VGB_SHAPE_CALL_RET,
   /* Recursive calls 16 deep, then 16 returns. */
   VGB_SHAPE_RECURSION,
   /* A loop calling 256 different leaf functions in turn. */
   VGB_SHAPE_MANY_FUNCTIONS,
} vgb_shape;

typedef struct vgb_program vgb_program;

/* Builds the blocks of `shape` and a trace of `steps` block entries, then
 * replays the trace once so every BBCC exists before measuring. */
vgb_program* vgb_program_new(vgb_shape shape, uint32_t steps);

/* Replays the trace: for every step, sets the guest SP and jmps_passed the
 * way instrumented code does and calls CLG_(setup_bbcc). Returns the number
 * of block executions Callgrind counted. */
uint64_t vgb_program_run(vgb_program* prog);

/*------------------------------------------------------------*/
/*--- Cache simulation (callgrind/sim.c log_* helpers)        */
/*------------------------------------------------------------*/

typedef enum {
   VGB_ACCESS_NONE,  /* instruction fetch only: log_1I0D  */
   VGB_ACCESS_READ,  /* fetch + data read:      log_1I1Dr */
   VGB_ACCESS_WRITE, /* fetch + data write:     log_1I1Dw */
} vgb_access_kind;

typedef struct {
   uint64_t        iaddr;
   uint64_t        daddr;
   uint8_t         instr_size;
   uint8_t         data_size;
   vgb_access_kind kind;
} vgb_access;

typedef struct vgb_trace vgb_trace;

/* Prepares the per-instruction InstrInfo Callgrind's helpers take. Needs
 * vgb_clg_init with --cache-sim=yes. */
vgb_trace* vgb_trace_new(const vgb_access* accesses, size_t n);

/* Calls the cache simulator's log_* helper for every access, through the
 * same function pointers instrumented code calls. Returns the summed Ir
 * cost. */
uint64_t vgb_trace_run(vgb_trace* trace);

/* Empties I1, D1 and LL. */
void vgb_cache_clear(void);

typedef struct {
   uint64_t accesses;
   uint64_t d1;
   uint64_t ll;
} vgb_data_misses;

/* Replays the trace once and returns its data references and misses. */
vgb_data_misses vgb_trace_data_misses(vgb_trace* trace);

/*------------------------------------------------------------*/
/*--- Cycle estimation (callgrind/cycledecode.c)              */
/*------------------------------------------------------------*/

/* clg_cycledecode_init. Returns 0 on success. */
int vgb_cycle_init(void);

/* Splits `code` into instructions with Capstone and stores their lengths in
 * `lens`. Returns the number of instructions (at most `max`); stops at the
 * first undecodable byte. */
size_t
vgb_cycle_split(const uint8_t* code, size_t len, uint8_t* lens, size_t max);

/* Calls clg_cycle_cost for each of the `n` instructions laid out back to back
 * in `code` with lengths `lens`. Returns the summed cost. */
uint64_t vgb_cycle_cost_all(const uint8_t* code, const uint8_t* lens, size_t n);

/*------------------------------------------------------------*/
/*--- VEX translation (VEX/priv/main_main.c LibVEX_Translate) */
/*------------------------------------------------------------*/

/* The guest code is `code`, mapped at guest address `guest_addr`. Blocks are
 * translated with the VexControl, VexAbiInfo and callbacks
 * coregrind/m_translate.c VG_(translate) uses for Callgrind on amd64-linux
 * (no chasing, no unrolling, sp-at-mem-access, file-backed code without
 * self-checks), fixed AVX2-era hwcaps, and the identity instrumentation of
 * --tool=none: CLG_(instrument) lives in callgrind/main.c, which the crate
 * does not build, so its IR is not part of the measurement. */

/* LibVEX_Init, once per process. Returns 0 on success. */
int vgb_vex_init(void);

/* Translates superblocks back to back from the start of `code`, each
 * starting where the previous one's guest extent ends, and stores their
 * guest addresses in `starts`. Returns the number of blocks (at most `max`);
 * stops before a block reaching an undecodable instruction or within one
 * maximal block of the end of `code`. */
size_t vgb_vex_find_blocks(const uint8_t* code,
                           size_t         len,
                           uint64_t       guest_addr,
                           uint64_t*      starts,
                           size_t         max);

/* LibVEX_Translate for each of the `n` blocks at guest addresses `starts`.
 * Returns the total host code bytes emitted. */
uint64_t vgb_vex_translate_all(const uint8_t*  code,
                               uint64_t        guest_addr,
                               const uint64_t* starts,
                               size_t          n);

#endif
