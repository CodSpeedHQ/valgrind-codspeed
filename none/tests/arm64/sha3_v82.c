#include <stdio.h>
#include <assert.h>
#include "simd.h"

/* ---------------------------------------------------------------- */
/* -- Tests, in the same order that they appear in main()        -- */
/* ---------------------------------------------------------------- */

// EOR3 <Vd>.16B, <Vn>.16B, <Vm>.16B, <Va>.16B

GEN_FOURVEC_TEST(eor3_00_01_02_03, "eor3 v0.16b, v1.16b, v2.16b, v3.16b", 0, 1, 2, 3)
GEN_FOURVEC_TEST(eor3_31_30_29_28, "eor3 v31.16b, v30.16b, v29.16b, v28.16b", 31, 30, 29, 28)
GEN_FOURVEC_TEST(eor3_07_19_23_11, "eor3 v7.16b, v19.16b, v23.16b, v11.16b", 7, 19, 23, 11)
GEN_FOURVEC_TEST(eor3_04_04_05_06, "eor3 v4.16b, v4.16b, v5.16b, v6.16b", 4, 4, 5, 6)
GEN_FOURVEC_TEST(eor3_08_09_08_10, "eor3 v8.16b, v9.16b, v8.16b, v10.16b", 8, 9, 8, 10)
GEN_FOURVEC_TEST(eor3_12_13_14_12, "eor3 v12.16b, v13.16b, v14.16b, v12.16b", 12, 13, 14, 12)

// BCAX <Vd>.16B, <Vn>.16B, <Vm>.16B, <Va>.16B

GEN_FOURVEC_TEST(bcax_00_01_02_03, "bcax v0.16b, v1.16b, v2.16b, v3.16b", 0, 1, 2, 3)
GEN_FOURVEC_TEST(bcax_31_30_29_28, "bcax v31.16b, v30.16b, v29.16b, v28.16b", 31, 30, 29, 28)
GEN_FOURVEC_TEST(bcax_07_19_23_11, "bcax v7.16b, v19.16b, v23.16b, v11.16b", 7, 19, 23, 11)
GEN_FOURVEC_TEST(bcax_04_04_05_06, "bcax v4.16b, v4.16b, v5.16b, v6.16b", 4, 4, 5, 6)
GEN_FOURVEC_TEST(bcax_08_09_08_10, "bcax v8.16b, v9.16b, v8.16b, v10.16b", 8, 9, 8, 10)
GEN_FOURVEC_TEST(bcax_12_13_14_12, "bcax v12.16b, v13.16b, v14.16b, v12.16b", 12, 13, 14, 12)

// RAX1 <Vd>.2D, <Vn>.2D, <Vm>.2D

GEN_THREEVEC_TEST(rax1_00_01_02, "rax1 v0.2d, v1.2d, v2.2d", 0, 1, 2)
GEN_THREEVEC_TEST(rax1_31_30_29, "rax1 v31.2d, v30.2d, v29.2d", 31, 30, 29)
GEN_THREEVEC_TEST(rax1_07_19_23, "rax1 v7.2d, v19.2d, v23.2d", 7, 19, 23)
GEN_THREEVEC_TEST(rax1_04_04_05, "rax1 v4.2d, v4.2d, v5.2d", 4, 4, 5)
GEN_THREEVEC_TEST(rax1_08_09_08, "rax1 v8.2d, v9.2d, v8.2d", 8, 9, 8)

// XAR <Vd>.2D, <Vn>.2D, <Vm>.2D, #<imm6>

GEN_THREEVEC_TEST(xar_00_01_02_0,  "xar v0.2d, v1.2d, v2.2d, #0", 0, 1, 2)
GEN_THREEVEC_TEST(xar_00_01_02_1,  "xar v0.2d, v1.2d, v2.2d, #1", 0, 1, 2)
GEN_THREEVEC_TEST(xar_00_01_02_32, "xar v0.2d, v1.2d, v2.2d, #32", 0, 1, 2)
GEN_THREEVEC_TEST(xar_00_01_02_63, "xar v0.2d, v1.2d, v2.2d, #63", 0, 1, 2)
GEN_THREEVEC_TEST(xar_31_30_29_17, "xar v31.2d, v30.2d, v29.2d, #17", 31, 30, 29)
GEN_THREEVEC_TEST(xar_04_04_05_44, "xar v4.2d, v4.2d, v5.2d, #44", 4, 4, 5)
GEN_THREEVEC_TEST(xar_08_09_08_3,  "xar v8.2d, v9.2d, v8.2d, #3", 8, 9, 8)

int main ( void )
{
   assert(sizeof(V128) == 16);

   printf("\nEOR3 <Vd>.16B, <Vn>.16B, <Vm>.16B, <Va>.16B\n\n");

   test_eor3_00_01_02_03(TyB);
   test_eor3_31_30_29_28(TyB);
   test_eor3_07_19_23_11(TyB);
   test_eor3_04_04_05_06(TyB);
   test_eor3_08_09_08_10(TyB);
   test_eor3_12_13_14_12(TyB);

   printf("\nBCAX <Vd>.16B, <Vn>.16B, <Vm>.16B, <Va>.16B\n\n");

   test_bcax_00_01_02_03(TyB);
   test_bcax_31_30_29_28(TyB);
   test_bcax_07_19_23_11(TyB);
   test_bcax_04_04_05_06(TyB);
   test_bcax_08_09_08_10(TyB);
   test_bcax_12_13_14_12(TyB);

   printf("\nRAX1 <Vd>.2D, <Vn>.2D, <Vm>.2D\n\n");

   test_rax1_00_01_02(TyD);
   test_rax1_31_30_29(TyD);
   test_rax1_07_19_23(TyD);
   test_rax1_04_04_05(TyD);
   test_rax1_08_09_08(TyD);

   printf("\nXAR <Vd>.2D, <Vn>.2D, <Vm>.2D, #<imm6>\n\n");

   test_xar_00_01_02_0(TyD);
   test_xar_00_01_02_1(TyD);
   test_xar_00_01_02_32(TyD);
   test_xar_00_01_02_63(TyD);
   test_xar_31_30_29_17(TyD);
   test_xar_04_04_05_44(TyD);
   test_xar_08_09_08_3(TyD);

   return 0;
}
