#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>

static atomic_int ready = 0;
static atomic_int done = 0;

__attribute__((noinline))
static void sleeper_fn(void)
{
   struct timespec ts = { .tv_sec = 0, .tv_nsec = 20 * 1000 * 1000 };
   atomic_store_explicit(&ready, 1, memory_order_release);
   nanosleep(&ts, NULL);
   atomic_store_explicit(&done, 1, memory_order_release);
}

__attribute__((noinline))
static void* worker_fn(void* arg)
{
   (void)arg;
   while (!atomic_load_explicit(&ready, memory_order_acquire)) {
   }
   volatile unsigned long x = 0;
   while (!atomic_load_explicit(&done, memory_order_acquire)) {
      x++;
   }
   return NULL;
}

int main(void)
{
   pthread_t t;
   if (pthread_create(&t, NULL, worker_fn, NULL) != 0)
      return 1;
   sleeper_fn();
   if (pthread_join(t, NULL) != 0)
      return 1;
   return 0;
}
