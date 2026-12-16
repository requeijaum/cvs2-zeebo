#include "AEEStdLib.h"
#include "cvs2_brew_clock_compat.h"
#include "frame_log.h"
#include "naomi_host.h"
#include "naomi_state.h"

#include <stdarg.h>
#include <stdint.h>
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

static void out_char(char *dst, size_t cap, size_t *used, char c)
{
    if (dst != NULL && cap != 0 && *used + 1 < cap) {
        dst[*used] = c;
    }
    (*used)++;
}

static void out_pad(char *dst, size_t cap, size_t *used, char c, int n)
{
    while (n-- > 0) {
        out_char(dst, cap, used, c);
    }
}

static int out_text(char *dst, size_t cap, size_t *used, const char *s, int len)
{
    int n = 0;
    if (s == NULL) {
        s = "(null)";
        len = 6;
    }
    while (n < len) {
        out_char(dst, cap, used, s[n]);
        n++;
    }
    return n;
}

static void out_number(char *dst, size_t cap, size_t *used, unsigned long v,
                       unsigned base, int upper, int neg, int plus, int space,
                       int alt, int zero, int left, int width, int prec)
{
    static const char lower_digits[] = "0123456789abcdef";
    static const char upper_digits[] = "0123456789ABCDEF";
    const char *digits = upper ? upper_digits : lower_digits;
    char buf[32];
    char prefix[3];
    int n = 0, i, plen = 0, total;
    if (v == 0 && prec == 0) {
        n = 0;
    } else {
        if (v == 0) {
            buf[n++] = '0';
        }
        while (v != 0 && n < (int)sizeof buf) {
            buf[n++] = digits[v % base];
            v /= base;
        }
    }
    while (n < prec && n < (int)sizeof buf) {
        buf[n++] = '0';
    }
    if (neg) {
        prefix[plen++] = '-';
    } else if (plus) {
        prefix[plen++] = '+';
    } else if (space) {
        prefix[plen++] = ' ';
    }
    if (alt && base == 16) {
        prefix[plen++] = '0';
        prefix[plen++] = upper ? 'X' : 'x';
    }
    total = plen + n;
    if (width > total && !left && !zero) {
        out_pad(dst, cap, used, ' ', width - total);
    }
    if (width > total && !left && zero && prec < 0) {
        for (i = 0; i < plen; i++) {
            out_char(dst, cap, used, prefix[i]);
        }
        out_pad(dst, cap, used, '0', width - total);
        plen = 0;
    } else {
        for (i = 0; i < plen; i++) {
            out_char(dst, cap, used, prefix[i]);
        }
    }
    for (i = n - 1; i >= 0; i--) {
        out_char(dst, cap, used, buf[i]);
    }
    if (width > total && left) {
        out_pad(dst, cap, used, ' ', width - total);
    }
}

int vsnprintf(char *dst, size_t cap, const char *fmt, va_list ap)
{
    size_t used = 0;
    if (fmt == NULL) {
        if (dst != NULL && cap != 0) {
            dst[0] = 0;
        }
        return 0;
    }
    while (*fmt != 0) {
        int left = 0, zero = 0, plus = 0, space = 0, alt = 0;
        int width = 0, prec = -1, is_long = 0;
        char conv;
        if (*fmt != '%') {
            out_char(dst, cap, &used, *fmt++);
            continue;
        }
        fmt++;
        for (;;) {
            if (*fmt == '-') {
                left = 1;
            } else if (*fmt == '0') {
                zero = 1;
            } else if (*fmt == '+') {
                plus = 1;
            } else if (*fmt == ' ') {
                space = 1;
            } else if (*fmt == '#') {
                alt = 1;
            } else {
                break;
            }
            fmt++;
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                left = 1;
                width = -width;
            }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') {
                width = width * 10 + (*fmt - '0');
                fmt++;
            }
        }
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                fmt++;
            } else {
                while (*fmt >= '0' && *fmt <= '9') {
                    prec = prec * 10 + (*fmt - '0');
                    fmt++;
                }
            }
        }
        while (*fmt == 'l') {
            is_long++;
            fmt++;
        }
        conv = *fmt == 0 ? 0 : *fmt++;
        switch (conv) {
        case 'd':
        case 'i': {
            long v = is_long ? va_arg(ap, long) : (long)va_arg(ap, int);
            int neg = v < 0;
            unsigned long uv = neg ? (unsigned long)(-(v + 1)) + 1ul : (unsigned long)v;
            out_number(dst, cap, &used, uv, 10, 0, neg, plus, space, alt, zero, left, width, prec);
            break;
        }
        case 'u':
        case 'x':
        case 'X': {
            unsigned long v = is_long ? va_arg(ap, unsigned long) : (unsigned long)va_arg(ap, unsigned int);
            out_number(dst, cap, &used, v, conv == 'u' ? 10u : 16u, conv == 'X', 0, 0, 0, alt, zero, left, width, prec);
            break;
        }
        case 'p': {
            unsigned long v = (unsigned long)(uintptr_t)va_arg(ap, void *);
            out_number(dst, cap, &used, v, 16u, 0, 0, 0, 0, 1, zero, left, width, prec);
            break;
        }
        case 'c': {
            char c = (char)va_arg(ap, int);
            int pad = width > 1 ? width - 1 : 0;
            if (!left) {
                out_pad(dst, cap, &used, ' ', pad);
            }
            out_char(dst, cap, &used, c);
            if (left) {
                out_pad(dst, cap, &used, ' ', pad);
            }
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            int len = 0;
            int pad;
            if (s == NULL) {
                s = "(null)";
            }
            while (s[len] != 0 && (prec < 0 || len < prec)) {
                len++;
            }
            pad = width > len ? width - len : 0;
            if (!left) {
                out_pad(dst, cap, &used, ' ', pad);
            }
            out_text(dst, cap, &used, s, len);
            if (left) {
                out_pad(dst, cap, &used, ' ', pad);
            }
            break;
        }
        case '%':
            out_char(dst, cap, &used, '%');
            break;
        case 0:
            break;
        default:
            out_char(dst, cap, &used, '%');
            out_char(dst, cap, &used, conv);
            break;
        }
    }
    if (dst != NULL && cap != 0) {
        dst[used < cap ? used : cap - 1] = 0;
    }
    return (int)used;
}

int vsprintf(char *dst, const char *fmt, va_list ap)
{
    return vsnprintf(dst, (size_t)-1, fmt, ap);
}

int sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(dst, (size_t)-1, fmt, ap);
    va_end(ap);
    return n;
}

int snprintf(char *dst, size_t cap, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(dst, cap, fmt, ap);
    va_end(ap);
    return n;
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

int abs(int x)
{
    return x < 0 ? -x : x;
}

char *strncpy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    while (i < n && src[i] != 0) {
        dst[i] = src[i];
        i++;
    }
    while (i < n) {
        dst[i] = 0;
        i++;
    }
    return dst;
}

char *strcat(char *dst, const char *src)
{
    char *p = dst;
    while (*p != 0) p++;
    while ((*p++ = *src++) != 0) {
    }
    return dst;
}

char *strchr(const char *s, int c)
{
    char ch = (char)c;
    for (;; s++) {
        if (*s == ch) return (char *)s;
        if (*s == 0) return NULL;
    }
}

size_t strcspn(const char *s, const char *reject)
{
    size_t n = 0;
    while (s[n] != 0) {
        const char *r = reject;
        for (; *r != 0; r++) {
            if (s[n] == *r) return n;
        }
        n++;
    }
    return n;
}

char *strstr(const char *haystack, const char *needle)
{
    size_t i, j;
    if (needle[0] == 0) return (char *)haystack;
    for (i = 0; haystack[i] != 0; i++) {
        for (j = 0; needle[j] != 0; j++) {
            if (haystack[i + j] != needle[j]) break;
        }
        if (needle[j] == 0) return (char *)(haystack + i);
    }
    return NULL;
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
