#include <AEEStdLib.h>
#include <stdlib.h>
#include <string.h>
#include <naomi_host.h>
#include <naomi_state.h>
#include "nl_port.h"

uint32_t host_tex_serials;
int host_stubs_quiet;
int fl_timing;

int memcmp(const void *left, const void *right, size_t n)
{
    const unsigned char *a = (const unsigned char *)left;
    const unsigned char *b = (const unsigned char *)right;
    size_t i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return (int)a[i] - (int)b[i];
        }
    }
    return 0;
}

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    size_t i;
    if ((uintptr_t)d < (uintptr_t)s) {
        for (i = 0; i < n; i++) d[i] = s[i];
    } else if ((uintptr_t)d > (uintptr_t)s) {
        for (i = n; i != 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}

void state_add_kept(void *p, size_t n, const char *name)
{
    (void)p;
    (void)n;
    (void)name;
}

uint64_t host_time_us(void)
{
    return (uint64_t)host_frame() * 28000u;
}

uint64_t host_clock_us(void)
{
    return host_time_us();
}

int *__errno(void)
{
    static int value;
    return &value;
}

void *host_try_malloc(size_t bytes)
{
    return malloc((unsigned int)bytes);
}

void *host_try_calloc(size_t n, size_t size)
{
    if (size != 0 && n > (size_t)-1 / size) {
        return NULL;
    }
    return calloc((unsigned int)n, (unsigned int)size);
}

void host_out_of_memory(const char *what, size_t bytes)
{
    DBGPRINTF("cvs2z-nl: allocation failed %s %lu", what,
              (unsigned long)bytes);
}
