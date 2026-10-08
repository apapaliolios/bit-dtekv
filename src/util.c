/* util.c - tiny replacements for C library functions (we link with
 * -nostdlib, so there is no C library at all).
 *
 * Why memset / memcpy must exist even though the game never calls them by
 * name: GCC may turn code such as a zeroing loop or a struct assignment
 * (a = b with a big struct) into calls to memset / memcpy, even with
 * -fno-builtin. Without these definitions the link would fail with
 * "undefined reference to memset".
 *
 * Why the volatile pointer: at -O3 GCC recognises "a loop that stores c
 * into n bytes" and replaces it with ... a call to memset. Inside memset
 * itself that would be infinite recursion. Writing through a volatile
 * pointer forbids that transformation, because every single store must
 * happen exactly as written. */
#include "util.h"

/* Write the byte value c into n consecutive bytes starting at dst.
 * c is an int (standard signature) but only its low 8 bits are used. */
void *memset(void *dst, int c, unsigned long n) {
    volatile u8 *d = (volatile u8 *)dst;
    while (n--) *d++ = (u8)c;       /* n-- tests the old value: runs n times */
    return dst;                     /* the standard says: return dst */
}

/* Copy n bytes from src to dst, one byte at a time. The areas must not
 * overlap (that would need memmove). Byte-by-byte is slow but always
 * correct, whatever the alignment of the two pointers. */
void *memcpy(void *dst, const void *src, unsigned long n) {
    volatile u8 *d = (volatile u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

/* Small pseudo-random number generator: xorshift32 (George Marsaglia,
 * 2003). Not used by the current game, but available for things like
 * random enemy behaviour.
 *
 * Each step mixes the bits by XOR-ing the number with shifted copies of
 * itself (x ^= x << a moves low bits up, x ^= x >> b moves high bits
 * down). With the shift amounts 13, 17, 5 - one of the triples Marsaglia
 * proved to work - the sequence visits all 2^32 - 1 non-zero 32-bit
 * values before it repeats. Costs 6 cheap instructions, no multiply.
 * The state must never be 0: 0 shifted and XOR-ed with 0 stays 0
 * forever, so rng_seed replaces a 0 seed with 1. */
static u32 s_rng = 2463534242u;                  /* the seed used in Marsaglia's paper */
void rng_seed(u32 seed) { s_rng = seed ? seed : 1u; }
u32 rng_next(void) {
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}
