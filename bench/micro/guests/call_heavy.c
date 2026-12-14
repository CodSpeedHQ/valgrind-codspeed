/* Naive recursive Fibonacci: almost every executed block is a call or a
 * return, so Callgrind's call/return tracking (callstack.c) dominates.
 *
 * Usage: call_heavy [n] */

#include <stdlib.h>

#define DEFAULT_N 30

static volatile long sink;

__attribute__((noinline)) static long fib(long n)
{
   if (n < 2)
      return n;
   return fib(n - 1) + fib(n - 2);
}

int main(int argc, char** argv)
{
   long n = argc > 1 ? atol(argv[1]) : DEFAULT_N;
   sink   = fib(n);
   return 0;
}
