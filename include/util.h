// Author: Angelos Papaliolios

/* util.h - small helpers we'd normally get from the C library (code in util.c) */
#ifndef UTIL_H
#define UTIL_H
#include "hw.h"

void *memset(void *dst, int c, unsigned long n);              /* fill memory with a byte */
void *memcpy(void *dst, const void *src, unsigned long n);    /* copy memory */
void rng_seed(u32 seed);       /* seed the random number generator */
u32  rng_next(void);           /* next random number */

/* careful: these evaluate their arguments twice, don't pass i++ */
#define MIN(a, b)        ((a) < (b) ? (a) : (b))
#define MAX(a, b)        ((a) > (b) ? (a) : (b))
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))
#define ABS(v)           ((v) < 0 ? -(v) : (v))

#endif
