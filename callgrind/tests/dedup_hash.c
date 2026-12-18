/* Unit test for the key hash of the dedup pool allocator.

   Built as a normal host program: m_deduppoolalloc.c and the modules it uses
   are included directly, so the test reaches the static ddpa_hash.  The
   Valgrind core functions they call are replaced by libc-backed versions. */

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "pub_core_basics.h"
#include "pub_core_debuglog.h"
#include "pub_core_libcassert.h"
#include "pub_core_libcbase.h"
#include "pub_core_libcprint.h"
#include "pub_core_mallocfree.h"
#include "pub_core_options.h"

#undef vg_assert
#define vg_assert(e) assert(e)
#undef vg_assert2
#define vg_assert2(e, fmt, args...) assert(e)

void* VG_(malloc)(const HChar* cc, SizeT nbytes) { return malloc(nbytes); }
void* VG_(calloc)(const HChar* cc, SizeT n, SizeT sz) { return calloc(n, sz); }
void* VG_(realloc)(const HChar* cc, void* p, SizeT size)
{
   return realloc(p, size);
}
void VG_(free)(void* p) { free(p); }
void* VG_(memcpy)(void* d, const void* s, SizeT n) { return memcpy(d, s, n); }
void* VG_(memmove)(void* d, const void* s, SizeT n) { return memmove(d, s, n); }
void* VG_(memset)(void* d, Int c, SizeT n) { return memset(d, c, n); }
Int VG_(memcmp)(const void* a, const void* b, SizeT n)
{
   return memcmp(a, b, n);
}
Int VG_(strcmp)(const HChar* a, const HChar* b) { return strcmp(a, b); }
SizeT VG_(strlen)(const HChar* s) { return strlen(s); }
void VG_(ssort)(void* base,
                SizeT nmemb,
                SizeT size,
                Int (*compar)(const void*, const void*))
{
   qsort(base, nmemb, size, (int (*)(const void*, const void*))compar);
}
UInt VG_(printf)(const HChar* format, ...) { return 0; }
UInt VG_(message)(VgMsgKind kind, const HChar* format, ...) { return 0; }
void VG_(vcbprintf)(void (*char_sink)(HChar, void* opaque),
                    void*        opaque,
                    const HChar* format,
                    va_list      vargs)
{
}
void VG_(debugLog)(Int level, const HChar* modulename, const HChar* format, ...)
{
}
Int VG_(debugLog_getLevel)(void) { return 0; }
Bool VG_(clo_stats)    = False;
Int VG_(clo_verbosity) = 0;

#include "coregrind/m_deduppoolalloc.c"
#include "coregrind/m_hashtable.c"
#include "coregrind/m_poolalloc.c"
#include "coregrind/m_xarray.c"

#define MAX_LEN    64
#define MAX_OFFSET 16

static void* alloc_fn(const HChar* cc, SizeT szB) { return malloc(szB); }

static void fill(UChar* p, SizeT len, UChar seed)
{
   for (SizeT i = 0; i < len; i++)
      p[i] = (UChar)(seed + 37 * i + 1);
}

/* Hash keys that end right before an unreadable page: a read past the key
   faults. Covers every path: 16-byte loop, 8-, 4- and 1-byte tails. */
static void test_no_overread(void)
{
   long   page = sysconf(_SC_PAGESIZE);
   UChar* map  = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
   assert(map != MAP_FAILED);
   assert(mprotect(map + page, page, PROT_NONE) == 0);

   for (SizeT len = 0; len <= MAX_LEN; len++) {
      UChar* key = map + page - len;
      fill(key, len, (UChar)len);
      (void)ddpa_hash(key, len);
   }
   munmap(map, 2 * page);
   printf("keys ending at an unreadable page: ok\n");
}

/* Equal bytes at different addresses must hash equally, or the pool stores
   duplicates. */
static void test_alignment_independent(void)
{
   static UChar    buf[MAX_OFFSET + MAX_LEN + 1];
   DedupPoolAlloc* elts = VG_(newDedupPA)(4096, 1, alloc_fn, "elts", free);
   DedupPoolAlloc* strs = VG_(newDedupPA)(4096, 1, alloc_fn, "strs", free);

   for (SizeT len = 1; len <= MAX_LEN; len++) {
      const void* first_elt = NULL;
      UInt        first_str = 0;
      for (SizeT off = 0; off < MAX_OFFSET; off++) {
         UChar* key = buf + off;
         fill(key, len, (UChar)len);

         const void* elt = VG_(allocEltDedupPA)(elts, len, key);
         if (off == 0)
            first_elt = elt;
         assert(elt == first_elt);

         /* Same length including the terminating NUL. */
         key[len - 1] = 0;
         for (SizeT i = 0; i + 1 < len; i++)
            if (key[i] == 0)
               key[i] = 1;
         Bool is_new;
         UInt str = VG_(allocStrDedupPA)(strs, (const HChar*)key, &is_new);
         if (off == 0)
            first_str = str;
         assert(is_new == (off == 0));
         assert(str == first_str);
      }
   }
   VG_(deleteDedupPA)(elts);
   VG_(deleteDedupPA)(strs);
   printf("equal keys at %d offsets dedup: ok\n", MAX_OFFSET);
}

/* A step that drops bytes would make keys differing only there collide. */
static void test_every_bit_matters(void)
{
   UChar key[MAX_LEN];
   UChar zeros[MAX_LEN] = {0};
   UWord zero_hash[MAX_LEN + 1];

   for (SizeT len = 1; len <= MAX_LEN; len++) {
      fill(key, len, (UChar)len);
      UWord h = ddpa_hash(key, len);
      for (SizeT bit = 0; bit < 8 * len; bit++) {
         key[bit / 8] ^= (UChar)(1 << (bit % 8));
         assert(ddpa_hash(key, len) != h);
         key[bit / 8] ^= (UChar)(1 << (bit % 8));
      }
   }

   for (SizeT len = 0; len <= MAX_LEN; len++) {
      zero_hash[len] = ddpa_hash(zeros, len);
      for (SizeT shorter = 0; shorter < len; shorter++)
         assert(zero_hash[shorter] != zero_hash[len]);
   }
   printf("every bit and the length change the hash: ok\n");
}

int main(void)
{
   test_no_overread();
   test_alignment_independent();
   test_every_bit_matters();
   return 0;
}
