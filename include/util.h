/* util.h - small helpers that a normal program would get from the C
 * library, which this project does not link (-nostdlib). */
#ifndef UTIL_H
#define UTIL_H
#include "hw.h"

void *memset(void *dst, int c, unsigned long n);              /* fill n bytes with (u8)c; returns dst */
void *memcpy(void *dst, const void *src, unsigned long n);    /* copy n bytes, src -> dst; returns dst */
void rng_seed(u32 seed);       /* restart the random sequence from seed (0 becomes 1) */
u32  rng_next(void);           /* next pseudo-random 32-bit number                    */

/* Macros, so they work for any numeric type. Caution: an argument may be
 * evaluated twice, so never pass something with a side effect like i++. */
#define MIN(a, b)        ((a) < (b) ? (a) : (b))           /* smaller of a, b      */
#define MAX(a, b)        ((a) > (b) ? (a) : (b))           /* larger of a, b       */
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))  /* lo <= result <= hi */
#define ABS(v)           ((v) < 0 ? -(v) : (v))            /* absolute value       */

#endif
