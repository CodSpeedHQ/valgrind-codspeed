/* Large lazily-backed reservations must fit under Valgrind.

   - snmalloc reserves 256 GiB in one piece at startup.
   - V8 places small heap pages at random hints below 256 GiB (38 bits on
     arm64 Linux), then reserves 8 GiB for each WebAssembly memory. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#define GiB (1ULL << 30)
#define PAGE 4096ULL
#define SNMALLOC_RESERVATION (256 * GiB)
#define HINT_LIMIT (256 * GiB)
#define HINTED_PAGES 2000
#define WASM_RESERVATION (8 * GiB)
#define WASM_MEMORIES 16

static void *reserve(void *hint, uint64_t size)
{
   void *p = mmap(hint, size, PROT_NONE,
                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
   return p == MAP_FAILED ? NULL : p;
}

static void snmalloc(void)
{
   void *big = reserve(NULL, SNMALLOC_RESERVATION);
   printf("256 GiB reservation: %s\n", big ? "ok" : "failed");
   if (big)
      munmap(big, SNMALLOC_RESERVATION);
}

static void wasm(void)
{
   uint64_t state = 0x9e3779b97f4a7c15ULL;
   for (int i = 0; i < HINTED_PAGES; i++) {
      state = state * 6364136223846793005ULL + 1442695040888963407ULL;
      uint64_t hint = (state >> 16) % HINT_LIMIT & ~(PAGE - 1);
      reserve((void *)hint, PAGE);
   }

   int memories = 0;
   while (memories < WASM_MEMORIES && reserve(NULL, WASM_RESERVATION))
      memories++;
   printf("8 GiB reservations after hinted pages: %d\n", memories);
}

/* The 256 GiB case needs more than a 39-bit VA, so its vgtest has a
   prereq; the WebAssembly case runs everywhere. */
int main(int argc, char **argv)
{
   if (argc > 1 && strcmp(argv[1], "snmalloc") == 0)
      snmalloc();
   else
      wasm();
   return 0;
}
