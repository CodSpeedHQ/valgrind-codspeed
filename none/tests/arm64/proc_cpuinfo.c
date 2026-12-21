/* Checks that /proc/cpuinfo lists exactly the features in AT_HWCAP and
   AT_HWCAP2, hides the CPU core, and that the SVE vector length can't be
   queried.  Under Valgrind the HWCAPs hide what VEX can't run, so a
   program that reads /proc/cpuinfo must not see more. */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/prctl.h>

#ifndef AT_HWCAP2
#define AT_HWCAP2 26
#endif
#ifndef PR_SVE_GET_VL
#define PR_SVE_GET_VL 51
#endif

/* As Linux prints them, indexed by bit. */
static const char* const hwcap_names[] = {
   "fp", "asimd", "evtstrm", "aes", "pmull", "sha1", "sha2", "crc32",
   "atomics", "fphp", "asimdhp", "cpuid", "asimdrdm", "jscvt", "fcma",
   "lrcpc", "dcpop", "sha3", "sm3", "sm4", "asimddp", "sha512", "sve",
   "asimdfhm", "dit", "uscat", "ilrcpc", "flagm", "ssbs", "sb", "paca",
   "pacg",
};
static const char* const hwcap2_names[] = {
   "dcpodp", "sve2", "sveaes", "svepmull", "svebitperm", "svesha3",
   "svesm4", "flagm2", "frint", "svei8mm", "svef32mm", "svef64mm",
   "svebf16", "i8mm", "bf16", "dgh", "rng", "bti", "mte",
};

#define N_ELEMS(a) (sizeof (a) / sizeof (a)[0])

static void add_names ( char* out, size_t out_size, unsigned long bits,
                        const char* const* names, size_t n_names )
{
   for (size_t bit = 0; bit < n_names; bit++) {
      if (!((bits >> bit) & 1))
         continue;
      if (out[0])
         strncat(out, " ", out_size - strlen(out) - 1);
      strncat(out, names[bit], out_size - strlen(out) - 1);
   }
}

/* Copies the value of the first "KEY<blanks>: value" line into OUT. */
static void take_value ( const char* line, const char* key,
                         char* out, size_t out_size )
{
   size_t n = strlen(key);
   if (out[0] || strncmp(line, key, n) != 0)
      return;
   const char* p = line + n;
   while (*p == '\t' || *p == ' ')
      p++;
   if (*p != ':')
      return;
   p++;
   if (*p == ' ')
      p++;
   snprintf(out, out_size, "%s", p);
   out[strcspn(out, "\n")] = 0;
}

int main ( void )
{
   char features[4096] = "", implementer[32] = "", part[32] = "";

   FILE* f = fopen("/proc/cpuinfo", "r");
   if (!f) {
      printf("cannot open /proc/cpuinfo\n");
      return 1;
   }
   char line[4096];
   while (fgets(line, sizeof line, f)) {
      take_value(line, "Features", features, sizeof features);
      take_value(line, "CPU implementer", implementer, sizeof implementer);
      take_value(line, "CPU part", part, sizeof part);
   }
   fclose(f);

   char expected[4096] = "";
   add_names(expected, sizeof expected, getauxval(AT_HWCAP),
             hwcap_names, N_ELEMS(hwcap_names));
   add_names(expected, sizeof expected, getauxval(AT_HWCAP2),
             hwcap2_names, N_ELEMS(hwcap2_names));
   if (strcmp(features, expected) == 0) {
      printf("Features match the HWCAPs\n");
   } else {
      printf("Features: %s\n", features);
      printf("HWCAPs:   %s\n", expected);
   }

   printf("CPU implementer %s\n",
          strcmp(implementer, "0x00") == 0 ? "hidden" : "visible");
   printf("CPU part %s\n", strcmp(part, "0x000") == 0 ? "hidden" : "visible");

   errno = 0;
   int vl = prctl(PR_SVE_GET_VL, 0, 0, 0, 0);
   printf("PR_SVE_GET_VL %s\n",
          vl == -1 && errno == EINVAL ? "fails with EINVAL" : "succeeds");
   return 0;
}
