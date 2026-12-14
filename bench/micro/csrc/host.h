/* libc services for csrc/shim.c, with plain C types only.
 *
 * shim.c includes Valgrind's headers, which clash with libc's, so it reaches
 * libc through this header and host.c includes only libc's. */

#ifndef VGB_HOST_H
#define VGB_HOST_H

#include <stdarg.h>

void* host_malloc(unsigned long n);
void* host_calloc(unsigned long n, unsigned long size);
void* host_realloc(void* p, unsigned long n);
void  host_free(void* p);

int  host_vsnprintf(char* buf, unsigned long size, const char* fmt, va_list ap);
void host_vprint(const char* fmt, va_list ap); /* to stderr */
_Noreturn void host_exit(int status);
_Noreturn void host_abort(void);

/* Return -errno on failure. */
long host_open(const char* path, int flags, int mode);
long host_pread(int fd, void* buf, unsigned long count, long long offset);
long host_read(int fd, void* buf, unsigned long count);
void host_close(int fd);
/* File size and st_mode of fd. */
long host_fstat(int fd, unsigned long long* size, unsigned int* mode);

unsigned int host_millisecond_timer(void);

#endif
