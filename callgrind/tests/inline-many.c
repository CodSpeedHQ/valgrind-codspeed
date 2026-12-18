/* More inlined functions than the thresholds in readdwarf3.c's
   build_subtab_index, so resolve_subprograms looks up every inlined call's
   abstract origin through the subprogram index.  Each inlined body calls
   sink, so every call keeps its own code range and inline marker. */

#include <stdio.h>

__attribute__((noinline)) static unsigned sink(unsigned id, unsigned x)
{
   __asm__ volatile("" : "+r"(x));
   return x * 31u + id;
}

#define INLINED(n)                                                             \
   static inline __attribute__((always_inline)) unsigned inlined_##n(          \
      unsigned x)                                                              \
   {                                                                           \
      return sink(n, x);                                                       \
   }

/* clang-format off */
INLINED(1)
INLINED(2)
INLINED(3)
INLINED(4)
INLINED(5)
INLINED(6)
INLINED(7)
INLINED(8)
INLINED(9)
INLINED(10)
INLINED(11)
INLINED(12)
INLINED(13)
INLINED(14)
INLINED(15)
INLINED(16)
INLINED(17)
INLINED(18)
INLINED(19)
INLINED(20)
INLINED(21)
INLINED(22)
INLINED(23)
INLINED(24)
INLINED(25)
INLINED(26)
INLINED(27)
INLINED(28)
INLINED(29)
INLINED(30)
INLINED(31)
INLINED(32)
INLINED(33)
INLINED(34)
INLINED(35)
INLINED(36)
INLINED(37)
INLINED(38)
INLINED(39)
INLINED(40)
/* clang-format on */

int main(int argc, char** argv)
{
   unsigned x = (unsigned)argc;
   x          = inlined_1(x);
   x          = inlined_2(x);
   x          = inlined_3(x);
   x          = inlined_4(x);
   x          = inlined_5(x);
   x          = inlined_6(x);
   x          = inlined_7(x);
   x          = inlined_8(x);
   x          = inlined_9(x);
   x          = inlined_10(x);
   x          = inlined_11(x);
   x          = inlined_12(x);
   x          = inlined_13(x);
   x          = inlined_14(x);
   x          = inlined_15(x);
   x          = inlined_16(x);
   x          = inlined_17(x);
   x          = inlined_18(x);
   x          = inlined_19(x);
   x          = inlined_20(x);
   x          = inlined_21(x);
   x          = inlined_22(x);
   x          = inlined_23(x);
   x          = inlined_24(x);
   x          = inlined_25(x);
   x          = inlined_26(x);
   x          = inlined_27(x);
   x          = inlined_28(x);
   x          = inlined_29(x);
   x          = inlined_30(x);
   x          = inlined_31(x);
   x          = inlined_32(x);
   x          = inlined_33(x);
   x          = inlined_34(x);
   x          = inlined_35(x);
   x          = inlined_36(x);
   x          = inlined_37(x);
   x          = inlined_38(x);
   x          = inlined_39(x);
   x          = inlined_40(x);
   printf("%u\n", x);
   return 0;
}
