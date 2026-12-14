/* Repeated memset and memcpy over buffers larger than L1 (32 KiB in the
 * CodSpeed config): glibc uses REP STOSB/MOVSB or wide vector loops for these
 * sizes, so this exercises Valgrind's bulk-copy modelling and the data cache
 * simulation.
 *
 * Usage: memcpy_heavy [rounds] */

#include <stdlib.h>
#include <string.h>

#define DEFAULT_ROUNDS 30L
#define BUFFER_SIZE    (256 * 1024)

static unsigned char          src[BUFFER_SIZE];
static unsigned char          dst[BUFFER_SIZE];
static volatile unsigned char sink;

int main(int argc, char** argv)
{
   long rounds = argc > 1 ? atol(argv[1]) : DEFAULT_ROUNDS;

   for (long i = 0; i < rounds; i++) {
      memset(src, (int)i, BUFFER_SIZE);
      memcpy(dst, src, BUFFER_SIZE);
      /* Each round fully overwrites the previous one; without this barrier
       * GCC may treat the earlier rounds' stores as dead. */
      __asm__ volatile("" ::: "memory");
   }

   sink = dst[BUFFER_SIZE - 1];
   return 0;
}
