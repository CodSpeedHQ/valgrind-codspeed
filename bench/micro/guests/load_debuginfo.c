/* Loads the given shared libraries and exits. Valgrind reads each library's
 * debug info the first time code in it runs (here: its initializers), so the
 * run is dominated by debuginfo loading (coregrind/m_debuginfo: image.c,
 * readelf.c, readdwarf.c, readdwarf3.c, ...) on top of Valgrind's startup.
 *
 * Loading the same library again does not help: Callgrind caches what it
 * looked up per block, so a reloaded library's debug info is never read
 * again. Pass distinct files instead.
 *
 * Usage: load_debuginfo <library.so>... */

#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char** argv)
{
   if (argc < 2) {
      fprintf(stderr, "usage: %s <library.so>...\n", argv[0]);
      return 2;
   }
   for (int i = 1; i < argc; i++) {
      if (!dlopen(argv[i], RTLD_NOW)) {
         fprintf(stderr, "dlopen: %s\n", dlerror());
         return 1;
      }
   }
   return 0;
}
