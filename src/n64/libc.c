/* libc.c - the few C library functions the game uses; weak, so libultra's own win if they are linked */
#include <stddef.h>
#define WEAK __attribute__((weak, optimize("no-tree-loop-distribute-patterns")))
WEAK void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
WEAK void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }
WEAK int memcmp(const void *x, const void *y, size_t n)
{
    const unsigned char *a = x, *b = y;
    for (; n--; a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
WEAK size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
