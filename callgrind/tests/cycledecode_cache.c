/* Unit test for the decode cache in callgrind/cycledecode.c.
 *
 * Built as a normal host program: cycledecode.c is included directly so the
 * test can reach its static cache and counters, and the Capstone bridge is
 * replaced by one that uses libc and counts real decodes.
 *
 * Every result is checked against a reference computed with an empty cache,
 * which is what clg_cycle_cost returned before the cache existed. */

#include "../cycledecode.c"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*------------------------------------------------------------*/
/*--- Counting Capstone bridge                              -*/
/*------------------------------------------------------------*/

static csh           handle;
static cs_insn*      insn;
static unsigned long n_decodes;

ClgCdInit clg_cs_bridge_init(void)
{
   if (cs_open(CLG_CS_ARCH, CLG_CS_MODE, &handle) != CS_ERR_OK)
      return CLG_CD_ERR_OPEN;
   if (cs_option(handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK)
      return CLG_CD_ERR_DETAIL;
   insn = cs_malloc(handle);
   if (!insn)
      return CLG_CD_ERR_INSN_ALLOC;
   return CLG_CD_OK;
}

const cs_insn* clg_cs_bridge_decode(const unsigned char* bytes, unsigned len)
{
   const uint8_t* code = bytes;
   size_t         size = len;
   uint64_t       addr = 0;

   n_decodes++;
   if (!cs_disasm_iter(handle, &code, &size, &addr, insn))
      return 0;
   return insn;
}

/*------------------------------------------------------------*/
/*--- Helpers                                               -*/
/*------------------------------------------------------------*/

static int failures;

#define CHECK(cond, ...)                                                       \
   do {                                                                        \
      if (!(cond)) {                                                           \
         failures++;                                                           \
         printf("FAIL %s:%d: ", __FILE__, __LINE__);                           \
         printf(__VA_ARGS__);                                                  \
         printf("\n");                                                         \
      }                                                                        \
   } while (0)

typedef struct {
   unsigned   ct, cl;
   ClgCdStats tiers; /* counter deltas of one call */
} Result;

static ClgCdStats stats_delta(ClgCdStats a, ClgCdStats b)
{
   ClgCdStats d;
   d.decoded     = b.decoded - a.decoded;
   d.hit_exact   = b.hit_exact - a.hit_exact;
   d.hit_width   = b.hit_width - a.hit_width;
   d.hit_default = b.hit_default - a.hit_default;
   d.decode_fail = b.decode_fail - a.decode_fail;
   d.miss        = b.miss - a.miss;
   return d;
}

static int same_tiers(ClgCdStats a, ClgCdStats b)
{
   return a.decoded == b.decoded && a.hit_exact == b.hit_exact &&
          a.hit_width == b.hit_width && a.hit_default == b.hit_default &&
          a.decode_fail == b.decode_fail && a.miss == b.miss;
}

/* One clg_cycle_cost call; also reports whether it ran the decoder. */
static Result cost(const unsigned char* bytes, unsigned len, int* decoded)
{
   Result        r;
   ClgCdStats    before, after;
   unsigned long d0 = n_decodes;

   clg_cycledecode_stats(&before);
   clg_cycle_cost(bytes, len, &r.ct, &r.cl);
   clg_cycledecode_stats(&after);
   r.tiers = stats_delta(before, after);
   if (decoded)
      *decoded = n_decodes != d0;
   return r;
}

/* The uncached result: computed on an empty cache, leaving the cache and the
 * counters as they were. */
static ClgCdCacheEntry saved_cache[CLG_CD_CACHE_SIZE];

static Result reference(const unsigned char* bytes, unsigned len)
{
   ClgCdStats saved_stats = stats;
   memcpy(saved_cache, decode_cache, sizeof decode_cache);
   memset(decode_cache, 0, sizeof decode_cache);
   Result r = cost(bytes, len, NULL);
   memcpy(decode_cache, saved_cache, sizeof decode_cache);
   stats = saved_stats;
   return r;
}

static void check_matches(const char*          what,
                          const unsigned char* bytes,
                          unsigned             len,
                          Result               got,
                          Result               ref)
{
   CHECK(got.ct == ref.ct && got.cl == ref.cl,
         "%s: len %u (first byte %02x): cost %u/%u, want %u/%u", what, len,
         bytes[0], got.ct, got.cl, ref.ct, ref.cl);
   CHECK(same_tiers(got.tiers, ref.tiers),
         "%s: len %u (first byte %02x): lookup-tier counters differ", what, len,
         bytes[0]);
}

static void put_le32(unsigned char* p, uint32_t v)
{
   p[0] = (unsigned char)v;
   p[1] = (unsigned char)(v >> 8);
   p[2] = (unsigned char)(v >> 16);
   p[3] = (unsigned char)(v >> 24);
}

/*------------------------------------------------------------*/
/*--- Test instructions                                     -*/
/*------------------------------------------------------------*/

typedef struct {
   unsigned char bytes[16];
   unsigned      len;
} Insn;

#if CLG_CS_ARCH_SEL == 1
static const Insn insns[] = {
   {{0x48, 0x89, 0xc3}, 3},                    /* mov rbx, rax */
   {{0x48, 0x01, 0xd8}, 3},                    /* add rax, rbx */
   {{0x48, 0x0f, 0xaf, 0xc3}, 4},              /* imul rax, rbx */
   {{0x48, 0xf7, 0xf3}, 3},                    /* div rbx */
   {{0x48, 0x8b, 0x07}, 3},                    /* mov rax, [rdi] */
   {{0xf2, 0x0f, 0x59, 0xc1}, 4},              /* mulsd xmm0, xmm1 */
   {{0xc5, 0xfc, 0x58, 0xc1}, 4},              /* vaddps ymm0, ymm0, ymm1 */
   {{0xf0, 0x48, 0x0f, 0xb1, 0x0f}, 5},        /* lock cmpxchg [rdi], rcx */
   {{0xb8, 0x01, 0x00, 0x00, 0x00}, 5},        /* mov eax, 1 */
   {{0x48, 0x8d, 0x44, 0x24, 0x08}, 5},        /* lea rax, [rsp + 8] */
   {{0xc3}, 1},                                /* ret */
   {{0x06}, 1},                                /* invalid in 64-bit mode */
   {{0x48, 0xb8, 1, 2, 3, 4, 5, 6, 7, 8}, 10}, /* movabs rax, imm64 */
};

/* Two families of distinct cached instructions, to find a slot collision. */
static unsigned family_a(unsigned i, unsigned char* b) /* mov eax, imm32 */
{
   b[0] = 0xb8;
   put_le32(b + 1, i);
   return 5;
}
static unsigned family_b(unsigned       i,
                         unsigned char* b) /* imul eax, eax, imm32 */
{
   b[0] = 0x69;
   b[1] = 0xc0;
   put_le32(b + 2, i);
   return 6;
}
#elif CLG_CS_ARCH_SEL == 2
#define A64(w)                                                                 \
   {{(w) & 0xff, ((w) >> 8) & 0xff, ((w) >> 16) & 0xff, (w) >> 24}, 4}
static const Insn insns[] = {
   A64(0xaa0103e0u), /* mov x0, x1 */
   A64(0x8b020020u), /* add x0, x1, x2 */
   A64(0x9b027c20u), /* mul x0, x1, x2 */
   A64(0x9ac20c20u), /* sdiv x0, x1, x2 */
   A64(0xf9400020u), /* ldr x0, [x1] */
   A64(0x1e620820u), /* fmul d0, d1, d2 */
   A64(0x4e22d420u), /* fadd v0.4s, v1.4s, v2.4s */
   A64(0xd65f03c0u), /* ret */
   A64(0x00000000u), /* udf #0 */
};

static unsigned family_a(unsigned i, unsigned char* b) /* movz w0, #imm16 */
{
   put_le32(b, 0x52800000u | ((i & 0xffffu) << 5));
   return 4;
}
static unsigned family_b(unsigned i, unsigned char* b) /* udiv wd, wn, wm */
{
   put_le32(b, 0x1ac00800u | ((i & 0x7fffu) & 0x1fu) |
                  (((i >> 5) & 0x1fu) << 5) | (((i >> 10) & 0x1fu) << 16));
   return 4;
}
#endif

#define N_INSNS (sizeof insns / sizeof insns[0])

/*------------------------------------------------------------*/
/*--- Tests                                                 -*/
/*------------------------------------------------------------*/

/* A repeated call returns the first call's cost and counts the same lookup
 * tier, without decoding again. Longer than 8 bytes always decodes. */
static void test_repeat(void)
{
   for (unsigned i = 0; i < N_INSNS; i++) {
      const Insn* in  = &insns[i];
      Result      ref = reference(in->bytes, in->len);
      int         dec1, dec2;
      Result      r1 = cost(in->bytes, in->len, &dec1);
      Result      r2 = cost(in->bytes, in->len, &dec2);

      check_matches("first call", in->bytes, in->len, r1, ref);
      check_matches("repeated call", in->bytes, in->len, r2, ref);
      CHECK(dec1, "len %u: first call did not decode", in->len);
      if (in->len <= 8)
         CHECK(!dec2, "len %u: repeated call decoded again", in->len);
      else
         CHECK(dec2, "len %u: long instruction was served from the cache",
               in->len);
   }
   printf("repeat: ok\n");
}

/* Instructions longer than 8 bytes never touch the cache. */
static void test_long_bypass(void)
{
#if CLG_CS_ARCH_SEL == 1
   /* movabs rax, imm64 (10 bytes), and the same followed by padding. */
   static const unsigned char movabs[16] = {0x48, 0xb8, 0x11, 0x22, 0x33,
                                            0x44, 0x55, 0x66, 0x77, 0x88};
   static const unsigned      lens[]     = {9, 10, 15};
#else
   /* Three arm64 instructions: only the first is decoded. */
   static const unsigned char movabs[16] = {0x20, 0x00, 0x80, 0xd2, 0x20, 0x00,
                                            0x80, 0xd2, 0x20, 0x00, 0x80, 0xd2};
   static const unsigned      lens[]     = {12};
#endif
   memcpy(saved_cache, decode_cache, sizeof decode_cache);
   for (unsigned i = 0; i < sizeof lens / sizeof lens[0]; i++) {
      Result ref = reference(movabs, lens[i]);
      for (int rep = 0; rep < 3; rep++) {
         int    dec;
         Result r = cost(movabs, lens[i], &dec);
         check_matches("long instruction", movabs, lens[i], r, ref);
         CHECK(dec, "len %u: call %d did not decode", lens[i], rep);
      }
   }
   CHECK(memcmp(saved_cache, decode_cache, sizeof decode_cache) == 0,
         "a long instruction changed the cache");
   printf("long instructions bypass the cache: ok\n");
}

/* Two different instructions that map to the same slot evict each other, and
 * each call still returns its own cost. */
static void test_slot_collision(void)
{
   static unsigned short a_of_slot[CLG_CD_CACHE_SIZE];
   unsigned char         a[16] = {0}, b[16] = {0};
   unsigned              len_a = 0, len_b = 0;
   int                   found = 0;

   for (unsigned i = 1; i <= CLG_CD_CACHE_SIZE * 4; i++) {
      unsigned l                                       = family_a(i, a);
      a_of_slot[cache_index(pack_insn_bytes(a, l), l)] = (unsigned short)i;
   }
   for (unsigned j = 1; j < 0x8000 && !found; j++) {
      len_b      = family_b(j, b);
      unsigned s = cache_index(pack_insn_bytes(b, len_b), len_b);
      if (a_of_slot[s]) {
         len_a = family_a(a_of_slot[s], a);
         found = 1;
      }
   }
   CHECK(found, "no colliding pair found");
   if (!found)
      return;
   CHECK(pack_insn_bytes(a, len_a) != pack_insn_bytes(b, len_b),
         "colliding pair has equal keys");

   Result ref_a = reference(a, len_a);
   Result ref_b = reference(b, len_b);
   for (int rep = 0; rep < 3; rep++) {
      int    dec_a, dec_b;
      Result ra = cost(a, len_a, &dec_a);
      Result rb = cost(b, len_b, &dec_b);
      check_matches("collision A", a, len_a, ra, ref_a);
      check_matches("collision B", b, len_b, rb, ref_b);
      CHECK(dec_a && dec_b, "round %d: an evicted entry was not re-decoded",
            rep);
   }
   printf("slot collision: ok\n");
}

/* The same packed bytes with two lengths are two different entries: trailing
 * zero bytes make the keys equal, so only the length tells them apart. */
static void test_same_key_other_len(void)
{
   unsigned char bytes[16] = {0};
   unsigned      min_len   = insns[0].len;
   Result        ref[9];

   memcpy(bytes, insns[0].bytes, min_len);
   uint64_t key = pack_insn_bytes(bytes, min_len);

   for (unsigned l = min_len; l <= 8; l++) {
      CHECK(pack_insn_bytes(bytes, l) == key, "len %u: key differs", l);
      ref[l] = reference(bytes, l);
      cost(bytes, l, NULL);
   }
   /* Each length has its own slot, so all of them stay cached. */
   for (unsigned l = min_len; l <= 8; l++) {
      int    dec;
      Result r = cost(bytes, l, &dec);
      check_matches("same key", bytes, l, r, ref[l]);
      CHECK(!dec, "len %u: evicted by the same bytes with another length", l);
   }

   /* A slot holding the same key with another length is not a hit. The
    * planted cost would show if it were. */
   for (unsigned l = min_len + 1; l <= 8; l++) {
      ClgCdCacheEntry* slot = &decode_cache[cache_index(key, l)];
      slot->key             = key;
      slot->len             = (uint8_t)(l - 1);
      slot->ct              = 0xBEEF;
      slot->cl              = 0xBEEF;
      slot->tier            = CLG_CD_TIER_EXACT;

      int    dec;
      Result r = cost(bytes, l, &dec);
      check_matches("same key, other length in slot", bytes, l, r, ref[l]);
      CHECK(dec, "len %u: hit an entry of length %u", l, l - 1);
   }
   printf("same bytes, different length: ok\n");
}

/* Many calls through a cache that keeps evicting: the counters still add up
 * and every result matches the uncached one. */
static void test_counters_add_up(void)
{
   ClgCdStats    s;
   unsigned char b[16];

   for (unsigned i = 0; i < 3 * CLG_CD_CACHE_SIZE; i++) {
      unsigned l   = (i & 1) ? family_b(i * 7u, b) : family_a(i * 13u, b);
      Result   ref = reference(b, l);
      Result   r   = cost(b, l, NULL);
      check_matches("stream", b, l, r, ref);
      if (failures)
         break;
   }
   clg_cycledecode_stats(&s);
   CHECK(s.decoded ==
            s.hit_exact + s.hit_width + s.hit_default + s.decode_fail + s.miss,
         "decoded %lu != sum of tiers", s.decoded);
   printf("counters add up: ok\n");
}

int main(void)
{
   ClgCdInit st = clg_cycledecode_init();
   if (st != CLG_CD_OK) {
      printf("init failed: %s\n", clg_cycledecode_init_str(st));
      return 1;
   }

   test_repeat();
   test_long_bypass();
   test_slot_collision();
   test_same_key_other_len();
   test_counters_add_up();

   printf(failures ? "FAILED\n" : "PASSED\n");
   return failures ? 1 : 0;
}
