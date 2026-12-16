#include "AEEStdLib.h"
#include "cvs2_brew_clock_compat.h"
#include "frame_log.h"
#include "naomi_host.h"
#include "naomi_state.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

FRAME_LOG fl;
#ifndef CVS2Z_M0_MEM16
uint32_t host_fills;
#endif
int state_barrier;

void state_undo_touch(void *p, size_t n)
{
    (void)p;
    (void)n;
}

static size_t copy_text(char *dst, size_t cap, size_t used, const char *src)
{
    size_t i = 0;
    if (src == NULL) {
        src = "(null)";
    }
    while (src[i] != 0) {
        if (used + i + 1 < cap) {
            dst[used + i] = src[i];
        }
        i++;
    }
    return used + i;
}

int snprintf(char *dst, size_t cap, const char *fmt, ...)
{
    va_list ap;
    size_t used = 0;
    const char *a;
    const char *b;

    va_start(ap, fmt);
    if (strcmp(fmt, "%s") == 0) {
        a = va_arg(ap, const char *);
        used = copy_text(dst, cap, 0, a);
    } else if (strcmp(fmt, "%s/%s") == 0) {
        a = va_arg(ap, const char *);
        b = va_arg(ap, const char *);
        used = copy_text(dst, cap, 0, a);
        if (used + 1 < cap) {
            dst[used] = '/';
        }
        used++;
        used = copy_text(dst, cap, used, b);
    }
    va_end(ap);
    if (cap != 0) {
        dst[used < cap ? used : cap - 1] = 0;
    }
    return (int)used;
}

void *malloc(size_t size)
{
    return size == 0 ? NULL : MALLOC(size);
}

void free(void *ptr)
{
    if (ptr != NULL) {
        FREE(ptr);
    }
}

void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    size_t i;
    for (i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

void *memset(void *dst, int value, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    size_t i;
    for (i = 0; i < n; i++) {
        d[i] = (unsigned char)value;
    }
    return dst;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n] != 0) {
        n++;
    }
    return n;
}

int strcmp(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i] || a[i] == 0) {
            return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
        }
    }
    return 0;
}

char *strcpy(char *dst, const char *src)
{
    char *start = dst;
    while ((*dst++ = *src++) != 0) {
    }
    return start;
}

int atoi(const char *s)
{
    int sign = 1, value = 0;
    if (s == NULL) return 0;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    if (*s == '-' || *s == '+') {
        if (*s++ == '-') sign = -1;
    }
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s++ - '0');
    }
    return sign * value;
}

char *getenv(const char *name)
{
    (void)name;
    return NULL;
}

int clock_gettime(int clock_id, struct timespec *ts)
{
    (void)clock_id;
    if (ts != NULL) {
        ts->tv_sec = 0;
        ts->tv_nsec = 0;
    }
    return 0;
}

FILE *fopen(const char *path, const char *mode)
{
    (void)path;
    (void)mode;
    return NULL;
}

int fclose(FILE *file)
{
    (void)file;
    return 0;
}

int fseek(FILE *file, long offset, int origin)
{
    (void)file;
    (void)offset;
    (void)origin;
    return -1;
}

size_t fread(void *ptr, size_t size, size_t count, FILE *file)
{
    (void)ptr;
    (void)size;
    (void)count;
    (void)file;
    return 0;
}

long ftell(FILE *file)
{
    (void)file;
    return -1;
}

int stat(const char *path, struct stat *st)
{
    (void)path;
    if (st != NULL) {
        memset(st, 0, sizeof *st);
    }
    return -1;
}
