#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

static atomic_int worker_started = 0;
static atomic_ulong worker_iters = 0;
static atomic_int done = 0;

__attribute__((noinline))
static int sleeper_fn(void)
{
   struct timespec ts = { .tv_sec = 0, .tv_nsec = 20 * 1000 * 1000 };
   while (!atomic_load_explicit(&worker_started, memory_order_acquire)) {
      sched_yield();
   }
   for (int attempt = 0; attempt < 5; attempt++) {
      unsigned long before = atomic_load_explicit(&worker_iters, memory_order_acquire);
      nanosleep(&ts, NULL);
      unsigned long after = atomic_load_explicit(&worker_iters, memory_order_acquire);
      if (after != before) {
         atomic_store_explicit(&done, 1, memory_order_release);
         return 0;
      }
   }
   atomic_store_explicit(&done, 1, memory_order_release);
   fprintf(stderr, "worker_fn did not make progress during nanosleep\n");
   return 1;
}

__attribute__((noinline))
static void* worker_fn(void* arg)
{
   (void)arg;
   unsigned long iters = 0;
   atomic_store_explicit(&worker_started, 1, memory_order_release);
   while (!atomic_load_explicit(&done, memory_order_acquire)) {
      atomic_store_explicit(&worker_iters, ++iters, memory_order_relaxed);
   }
   return NULL;
}

int main(void)
{
   pthread_t t;
   if (pthread_create(&t, NULL, worker_fn, NULL) != 0)
      return 1;
   int rc = sleeper_fn();
   if (pthread_join(t, NULL) != 0)
      return 1;
   return rc;
}
