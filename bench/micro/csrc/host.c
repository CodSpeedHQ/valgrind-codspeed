#include "host.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

void* host_malloc(unsigned long n) { return malloc(n); }
void* host_calloc(unsigned long n, unsigned long size)
{
   return calloc(n, size);
}
void* host_realloc(void* p, unsigned long n) { return realloc(p, n); }
void  host_free(void* p) { free(p); }

int host_vsnprintf(char* buf, unsigned long size, const char* fmt, va_list ap)
{
   return vsnprintf(buf, size, fmt, ap);
}

void host_vprint(const char* fmt, va_list ap) { vfprintf(stderr, fmt, ap); }

_Noreturn void host_exit(int status) { exit(status); }
_Noreturn void host_abort(void) { abort(); }

long host_open(const char* path, int flags, int mode)
{
   int fd = open(path, flags, mode);
   return fd < 0 ? -errno : fd;
}

long host_pread(int fd, void* buf, unsigned long count, long long offset)
{
   ssize_t n = pread(fd, buf, count, offset);
   return n < 0 ? -errno : n;
}

long host_read(int fd, void* buf, unsigned long count)
{
   ssize_t n = read(fd, buf, count);
   return n < 0 ? -errno : n;
}

void host_close(int fd) { close(fd); }

long host_fstat(int fd, unsigned long long* size, unsigned int* mode)
{
   struct stat st;
   if (fstat(fd, &st) < 0)
      return -errno;
   *size = st.st_size;
   *mode = st.st_mode;
   return 0;
}

unsigned int host_millisecond_timer(void)
{
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC, &ts);
   return ts.tv_sec * 1000u + ts.tv_nsec / 1000000u;
}
