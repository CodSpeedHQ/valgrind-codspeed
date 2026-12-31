/* An emulated CPUID with AVX2 must report ADX, as VEX runs ADCX and ADOX on
   any host. */
#include <cpuid.h>
#include <stdio.h>

int main(void)
{
   unsigned a, b, c, d;
   __cpuid_count(7, 0, a, b, c, d);
   unsigned avx2 = (b >> 5) & 1, adx = (b >> 19) & 1;
   printf("%s\n", adx >= avx2 ? "ok" : "ADX is not reported");
   return 0;
}
