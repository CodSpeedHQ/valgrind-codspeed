/* A short loop with a data-dependent branch. Under Callgrind its cost is the
 * per-block entry helper (setup_bbcc) and the cache simulation helpers, not
 * instrumentation or call tracking.
 *
 * Usage: tight_loop [iterations] */

#include <stdint.h>
#include <stdlib.h>

#define DEFAULT_ITERATIONS 3000000L

static volatile uint64_t sink;

int main(int argc, char** argv)
{
   long     iterations = argc > 1 ? atol(argv[1]) : DEFAULT_ITERATIONS;
   uint32_t x          = 1;
   uint64_t acc        = 0;

   for (long i = 0; i < iterations; i++) {
      /* xorshift32: the branch below is unpredictable. */
      x ^= x << 13;
      x ^= x >> 17;
      x ^= x << 5;
      if (x & 1) {
         acc += x;
         /* Keeps GCC from if-converting the branch into a cmov, which would
          * make the loop a single block. */
         __asm__ volatile("");
      } else {
         acc ^= (uint64_t)i;
      }
   }

   sink = acc;
   return 0;
}
