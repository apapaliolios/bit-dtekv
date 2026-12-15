// Author: Angelos Papaliolios & Yonatan Hadgu

/* util.c - libc replacements (we link with -nostdlib)
 * GCC may emit calls to memset/memcpy for zeroing loops and struct copies,
 * so they must exist. The volatile pointers stop -O3 from turning these
 * loops back into memset/memcpy calls (infinite recursion). */
#include "util.h"

void *memset(void *dst, int c, unsigned long n) {
    volatile u8 *d = (volatile u8 *)dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

/* regions must not overlap */
void *memcpy(void *dst, const void *src, unsigned long n) {
    volatile u8 *d = (volatile u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}
