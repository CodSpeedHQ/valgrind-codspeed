/* Checks that /proc/cpuinfo lists only the features that CPUID reports,
   and the same CPU vendor and model name.  Under Valgrind CPUID is
   emulated and hides what VEX can't run, so a program that reads
   /proc/cpuinfo must not see more. */

#include <cpuid.h>
#include <stdio.h>
#include <string.h>

enum { REG_EAX, REG_EBX, REG_ECX, REG_EDX };

struct cpuid_flag {
   const char* name;
   unsigned    leaf;
   unsigned    subleaf;
   int         reg;
   int         bit;
};

/* A sample of "flags" names, including ones VEX can't run. */
static const struct cpuid_flag flags[] = {
   { "sse4_2",           0x1, 0, REG_ECX, 20 },
   { "aes",              0x1, 0, REG_ECX, 25 },
   { "avx",              0x1, 0, REG_ECX, 28 },
   { "f16c",             0x1, 0, REG_ECX, 29 },
   { "bmi1",             0x7, 0, REG_EBX,  3 },
   { "avx2",             0x7, 0, REG_EBX,  5 },
   { "bmi2",             0x7, 0, REG_EBX,  8 },
   { "avx512f",          0x7, 0, REG_EBX, 16 },
   { "rdseed",           0x7, 0, REG_EBX, 18 },
   { "adx",              0x7, 0, REG_EBX, 19 },
   { "clflushopt",       0x7, 0, REG_EBX, 23 },
   { "clwb",             0x7, 0, REG_EBX, 24 },
   { "sha_ni",           0x7, 0, REG_EBX, 29 },
   { "avx512bw",         0x7, 0, REG_EBX, 30 },
   { "avx512vl",         0x7, 0, REG_EBX, 31 },
   { "avx512vbmi",       0x7, 0, REG_ECX,  1 },
   { "gfni",             0x7, 0, REG_ECX,  8 },
   { "vaes",             0x7, 0, REG_ECX,  9 },
   { "vpclmulqdq",       0x7, 0, REG_ECX, 10 },
   { "avx512_vnni",      0x7, 0, REG_ECX, 11 },
   { "avx512_vpopcntdq", 0x7, 0, REG_ECX, 14 },
   { "rdpid",            0x7, 0, REG_ECX, 22 },
   { "movdiri",          0x7, 0, REG_ECX, 27 },
   { "serialize",        0x7, 0, REG_EDX, 14 },
   { "avx512_fp16",      0x7, 0, REG_EDX, 23 },
   { "amx_tile",         0x7, 0, REG_EDX, 24 },
   { "xsavec",           0xd, 1, REG_EAX,  1 },
   { "rdtscp",           0x80000001, 0, REG_EDX, 27 },
   { "abm",              0x80000001, 0, REG_ECX,  5 },
};

static char flags_line[8192];
static char vendor_line[64];
static char model_name_line[128];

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

static int has_flag ( const char* name )
{
   size_t n = strlen(name);
   for (const char* p = flags_line; (p = strstr(p, name)) != NULL; p += n) {
      int starts = p == flags_line || p[-1] == ' ';
      int ends   = p[n] == 0 || p[n] == ' ';
      if (starts && ends)
         return 1;
   }
   return 0;
}

static int cpuid_has ( const struct cpuid_flag* f )
{
   unsigned regs[4];
   if (__get_cpuid_max(f->leaf & 0x80000000, NULL) < f->leaf)
      return 0;
   __cpuid_count(f->leaf, f->subleaf,
                 regs[REG_EAX], regs[REG_EBX], regs[REG_ECX], regs[REG_EDX]);
   return (regs[f->reg] >> f->bit) & 1;
}

int main ( void )
{
   FILE* f = fopen("/proc/cpuinfo", "r");
   if (!f) {
      printf("cannot open /proc/cpuinfo\n");
      return 1;
   }
   char line[8192];
   while (fgets(line, sizeof line, f)) {
      take_value(line, "flags", flags_line, sizeof flags_line);
      take_value(line, "vendor_id", vendor_line, sizeof vendor_line);
      take_value(line, "model name", model_name_line, sizeof model_name_line);
   }
   fclose(f);

   int ok = 1;
   for (size_t i = 0; i < sizeof flags / sizeof flags[0]; i++) {
      if (has_flag(flags[i].name) && !cpuid_has(&flags[i])) {
         printf("/proc/cpuinfo lists %s, CPUID does not\n", flags[i].name);
         ok = 0;
      }
   }
   if (ok)
      printf("flags match CPUID\n");

   unsigned a, b, c, d;
   char vendor[13];
   __cpuid(0, a, b, c, d);
   memcpy(vendor + 0, &b, 4);
   memcpy(vendor + 4, &d, 4);
   memcpy(vendor + 8, &c, 4);
   vendor[12] = 0;
   printf("vendor %s\n",
          strcmp(vendor, vendor_line) == 0 ? "matches CPUID" : "differs");

   char brand[49] = "";
   if (__get_cpuid_max(0x80000000, NULL) >= 0x80000004) {
      for (unsigned i = 0; i < 3; i++) {
         __cpuid(0x80000002 + i, a, b, c, d);
         memcpy(brand + 16 * i + 0,  &a, 4);
         memcpy(brand + 16 * i + 4,  &b, 4);
         memcpy(brand + 16 * i + 8,  &c, 4);
         memcpy(brand + 16 * i + 12, &d, 4);
      }
      brand[48] = 0;
   }
   const char* name = brand;
   while (*name == ' ')
      name++;
   printf("model name %s\n",
          strcmp(name, model_name_line) == 0 ? "matches CPUID" : "differs");
   return 0;
}
