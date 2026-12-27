/*
 * fastcopy.c: see fastcopy.h. The choices follow copybench's measurements on the Xbox (RESULTS.md):
 *  - Tiger's memcpy here is the commpage's bcopy_64: ld/std without touches inside the loop. With dcbt on the
 *    source and dcbtst on the destination 1,024 bytes ahead, once a 128-byte line, the same ld/std copy is about
 *    2.8 times as fast from memory to memory (16 MiB: 1,398 against 498 MB/s).
 *  - A source 4 bytes past the destination's 8-byte alignment: 32-bit lwz/stw (every load aligned) beats
 *    misaligned ld. Any other misalignment: misaligned ld, as bcopy_64 does. Shifting aligned doublewords
 *    together (sld/srd) is slow on this processor.
 *  - Up to 16 KiB (the L1 data cache is 32 KiB) the touches cost more than they bring.
 *  - Fills: 0 is the system's bzero (dcbz128). Another value from 512 KiB up: bzero on 4 KiB, then the pattern
 *    stored over it, so that no line is read from memory first.
 */
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include "fastcopy.h"

extern void fc_w32(char *, const char *, unsigned, unsigned);
extern void fc_w32t(char *, const char *, unsigned, unsigned);
extern void fc_w32r(char *, const char *, unsigned, unsigned);
extern void fc_d64(char *, const char *, unsigned, unsigned);
extern void fc_d64t(char *, const char *, unsigned, unsigned);
extern void fc_d64r(char *, const char *, unsigned, unsigned);
extern void fc_s64(char *, const char *, unsigned, unsigned);

#define FC_SMALL     512u          /* below this: the system's memcpy / memset */
#define FC_TOUCH_MIN (16u << 10)   /* from this size up: touches */
#define FC_PF        1024u         /* touch distance in bytes (copybench's sweep: 1,024 and 2,048 best) */
#define FC_ZFILL_MIN (512u << 10)  /* fastfill: bzero first from this size up */
#define FC_ZCHUNK    4096u

typedef void (*fc_kernel)(char *, const char *, unsigned, unsigned);

static void copy_with(char *d, const char *s, size_t n, int nc)
{
    size_t h, nb;
    fc_kernel k;
    int touch;
    if (n < FC_SMALL) { memcpy(d, s, n); return; }
    h = (size_t)(-(uintptr_t)d) & 7;
    if (h) { memcpy(d, s, h); d += h; s += h; n -= h; }
    touch = n >= FC_TOUCH_MIN;
    if (((uintptr_t)s & 7) == 4)
        k = touch ? (nc ? fc_w32r : fc_w32t) : fc_w32;
    else
        k = touch ? (nc ? fc_d64r : fc_d64t) : fc_d64;
    nb = n >> 7;
    k(d, s, (unsigned)nb, FC_PF);
    d += nb << 7; s += nb << 7;
    if (n & 127) memcpy(d, s, n & 127);
}

void fastcopy(void *dst, const void *src, size_t n) { copy_with(dst, src, n, 0); }
void fastcopy_nc(void *dst, const void *src, size_t n) { copy_with(dst, src, n, 1); }

void fastfill(void *dst, int c, size_t n)
{
    char *d = dst;
    size_t h, nb;
    unsigned p32 = (unsigned char)c * 0x01010101u;
    if (c == 0) { bzero(d, n); return; }
    if (n < FC_ZFILL_MIN) { memset(d, c, n); return; }
    h = (size_t)(-(uintptr_t)d) & 127;
    if (h) { memset(d, c, h); d += h; n -= h; }
    nb = n >> 7;
    while (nb) {
        unsigned m = nb > FC_ZCHUNK / 128 ? FC_ZCHUNK / 128 : (unsigned)nb;
        bzero(d, (size_t)m << 7);
        fc_s64(d, 0, m, p32);
        d += (size_t)m << 7; nb -= m;
    }
    if (n & 127) memset(d, c, n & 127);
}

void fastfill_nc(void *dst, int c, size_t n)
{
    char *d = dst;
    size_t h, nb;
    unsigned p32 = (unsigned char)c * 0x01010101u;
    if (n < FC_SMALL) { while (n--) *d++ = (char)c; return; }
    h = (size_t)(-(uintptr_t)d) & 7;
    while (h--) { *d++ = (char)c; n--; }
    nb = n >> 7;
    fc_s64(d, 0, (unsigned)nb, p32);
    d += nb << 7; n &= 127;
    while (n--) *d++ = (char)c;
}
