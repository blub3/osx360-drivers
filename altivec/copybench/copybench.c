/*
 * copybench: memory copy and fill candidates for this processor (altivec thread, AV-8 / CP-7).
 *
 * One binary for the G5 and the Xbox (built on the G5: gcc-4.2 -arch ppc -mcpu=G3 -O2 -fno-builtin,
 * the kernels assembled with -force_cpusubtype_ALL; see Makefile). User space only: no system call in a
 * timed loop, no file written.
 *
 * Every candidate is first checked against a plain byte loop: the destination must equal the source
 * byte for byte, and no byte outside the destination may change (guard bytes, filled with 0xC3 before
 * each check); the source must not change. Small sizes 0 to 300 at many alignments, then odd medium
 * sizes, then every size and alignment of the timing table once. Any failure: exit 1, no timing.
 *
 * Output lines (tab separated):
 *   I key value                         facts about the machine
 *   C kind name tests failures          checks per candidate
 *   F kind name size soff doff what     the first failures (at most 20)
 *   R kind name align size MB/s         the table: best of the trials, MB = 10^6 bytes
 *   P kind name pf size MB/s            the touch-distance sweep
 *   S deadline ...                      the deadline was reached
 *   E rc seconds
 *
 * Options: -q quick (sizes 4 KiB and 1 MiB, one trial, 4 MiB a trial: for a dry run), -b MiB a trial
 * (default 32; a trial is also cut to about 0.15 s by one warm call's time), -n trials (default 3),
 * -V no vector candidates even where the processor has a vector unit, -T the checker's self test,
 * -D seconds: nothing more is timed after this (default 360; those lines show -1, and the exit is 3).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <mach/mach_time.h>
#include "fastcopy.h"

typedef void (*kfn)(char *d, const char *s, unsigned blocks, uintptr_t a6, uintptr_t a7);

#define K(n) extern void n(char *, const char *, unsigned, uintptr_t, uintptr_t)
K(k_w32); K(k_w32t); K(k_d64); K(k_d64t); K(k_d64s); K(k_d64st);
K(k_vxa); K(k_vxat); K(k_vxu); K(k_vxut);
K(k_s32); K(k_s64); K(k_s64t); K(k_vs); K(k_vst);
extern void fc_w32r(char *, const char *, unsigned, unsigned);   /* fastcopy-ppc.s */
extern void fc_d64r(char *, const char *, unsigned, unsigned);

#define PF_DEFAULT 1024u     /* touch distance in bytes for the "t" candidates: 8 lines of 128 */
#define ZCHUNK     32u       /* blocks of 128 cleared by the system's bzero at a time in "z": 4 KiB */

static unsigned pf = PF_DEFAULT;

/* ---- the candidates ---- */

enum { SYS, GEN, FAST, FASTNC };
struct cand {
    const char *name;
    int how;          /* SYS: the library call; GEN: head + kernel + tail; FAST, FASTNC: fastcopy.c */
    unsigned unit;    /* destination alignment the kernel needs: 8 or 16 */
    kfn ka;           /* source aligned to unit (relative to nothing: s & (unit-1) == 0) */
    kfn ku;           /* source not aligned; NULL: ka takes any source */
    int shift;        /* ku takes the source rounded down to 8 and L = 8 * (s & 7) */
    int touch;        /* pass pf */
    int z;            /* clear destination blocks with the system's bzero first (4 KiB at a time) */
    int vec;          /* needs the vector unit */
};

static const struct cand copies[] = {
    { "sys-memcpy", SYS, 0, 0, 0, 0, 0, 0, 0 },
    { "w32",   GEN, 8,  k_w32,  0,       0, 0, 0, 0 },
    { "w32t",  GEN, 8,  k_w32t, 0,       0, 1, 0, 0 },
    { "w32z",  GEN, 8,  k_w32,  0,       0, 0, 1, 0 },
    { "d64",   GEN, 8,  k_d64,  0,       0, 0, 0, 0 },
    { "d64t",  GEN, 8,  k_d64t, 0,       0, 1, 0, 0 },
    { "d64z",  GEN, 8,  k_d64,  0,       0, 0, 1, 0 },
    { "d64zt", GEN, 8,  k_d64t, 0,       0, 1, 1, 0 },
    { "d64s",  GEN, 8,  k_d64,  k_d64s,  1, 0, 0, 0 },
    { "d64st", GEN, 8,  k_d64t, k_d64st, 1, 1, 0, 0 },
    { "d64sz", GEN, 8,  k_d64,  k_d64s,  1, 0, 1, 0 },
    { "vx",    GEN, 16, k_vxa,  k_vxu,   0, 0, 0, 1 },
    { "vxt",   GEN, 16, k_vxat, k_vxut,  0, 1, 0, 1 },
    { "vxz",   GEN, 16, k_vxa,  k_vxu,   0, 0, 1, 1 },
    { "w32r",  GEN, 8,  (kfn)fc_w32r, 0, 0, 1, 0, 0 },       /* the source touched only */
    { "d64r",  GEN, 8,  (kfn)fc_d64r, 0, 0, 1, 0, 0 },
    { "fastcopy",    FAST,   0, 0, 0, 0, 0, 0, 0 },
    { "fastcopy_nc", FASTNC, 0, 0, 0, 0, 0, 0, 0 },
};
#define NCOPY (int)(sizeof copies / sizeof copies[0])

struct fcand {
    const char *name;
    int how;          /* 0 bzero, 1 memset, 2 kernel, 3 bzero then kernel (4 KiB at a time), 4 fastfill,
                         5 fastfill_nc */
    unsigned unit;
    kfn k;
    int touch, vec;
    int zero_only;    /* bzero: pattern 0 only */
};

static const struct fcand fills[] = {
    { "sys-bzero",  0, 0,  0,      0, 0, 1 },
    { "sys-memset", 1, 0,  0,      0, 0, 0 },
    { "s32",        2, 8,  k_s32,  0, 0, 0 },
    { "s64",        2, 8,  k_s64,  0, 0, 0 },
    { "s64t",       2, 8,  k_s64t, 1, 0, 0 },
    { "zs64",       3, 8,  k_s64,  0, 0, 0 },
    { "vs",         2, 16, k_vs,   0, 1, 0 },
    { "vst",        2, 16, k_vst,  1, 1, 0 },
    { "fastfill",   4, 0,  0,      0, 0, 0 },
    { "fastfill_nc", 5, 0, 0,      0, 0, 0 },
};
#define NFILL (int)(sizeof fills / sizeof fills[0])

static void bytes(char *d, const char *s, size_t n) { while (n--) *d++ = *s++; }
static void bytefill(char *d, int c, size_t n) { while (n--) *d++ = (char)c; }

static void runk(const struct cand *c, char *d, const char *s, unsigned nb)
{
    uintptr_t off = (uintptr_t)s & (c->unit - 1);
    kfn k = (off && c->ku) ? c->ku : c->ka;
    if (off && c->shift)
        k(d, s - (off & 7), nb, 8 * (off & 7), pf);
    else
        k(d, s, nb, pf, 0);
}

static int broken;   /* -T only: 1 one block too many when the tail is short, 2 a wrong shift, 3 no tail */

static void gcopy(const struct cand *c, char *d, const char *s, size_t n)
{
    size_t al, h, nb;
    if (c->how == SYS) { memcpy(d, s, n); return; }
    if (c->how == FAST) { fastcopy(d, s, n); return; }
    if (c->how == FASTNC) { fastcopy_nc(d, s, n); return; }
    al = c->z ? 128 : c->unit;
    if (n < al + 128) { bytes(d, s, n); return; }
    h = (size_t)(-(uintptr_t)d) & (al - 1);
    bytes(d, s, h); d += h; s += h; n -= h;
    nb = n >> 7;
    if (broken == 2 && c->shift && ((uintptr_t)s & 7)) {
        uintptr_t off = (uintptr_t)s & 7;
        k_d64s(d, s - off, (unsigned)nb, 8 * (off == 7 ? 1 : off + 1), 0);
        d += nb << 7; s += nb << 7;
    } else if (!c->z) {
        runk(c, d, s, (unsigned)nb + (broken == 1 && (n & 127) < 64));
        d += nb << 7; s += nb << 7;
    } else {
        while (nb) {
            unsigned m = nb > ZCHUNK ? ZCHUNK : (unsigned)nb;
            bzero(d, (size_t)m << 7);
            runk(c, d, s, m);
            d += (size_t)m << 7; s += (size_t)m << 7; nb -= m;
        }
    }
    if (broken != 3) bytes(d, s, n & 127);
}

static unsigned char pat16[16] __attribute__((aligned(16)));

static void gfill(const struct fcand *f, char *d, int v, size_t n)
{
    size_t al, h, nb;
    unsigned p32 = (unsigned char)v * 0x01010101u;
    if (f->how == 0) { bzero(d, n); return; }
    if (f->how == 1) { memset(d, v, n); return; }
    if (f->how == 4) { fastfill(d, v, n); return; }
    if (f->how == 5) { fastfill_nc(d, v, n); return; }
    al = (f->how == 3) ? 128 : f->unit;
    if (n < al + 128) { bytefill(d, v, n); return; }
    h = (size_t)(-(uintptr_t)d) & (al - 1);
    bytefill(d, v, h); d += h; n -= h;
    nb = n >> 7;
    memset(pat16, v, 16);
    if (f->how == 2) {
        f->k(d, 0, (unsigned)nb, f->vec ? pf : p32, f->vec ? (uintptr_t)pat16 : pf);
        d += nb << 7;
    } else {
        while (nb) {
            unsigned m = nb > ZCHUNK ? ZCHUNK : (unsigned)nb;
            bzero(d, (size_t)m << 7);
            f->k(d, 0, m, p32, pf);
            d += (size_t)m << 7; nb -= m;
        }
    }
    bytefill(d, v, n & 127);
}

/* ---- buffers, checks ---- */

#define GUARD 4096u
#define MAXN  (16u << 20)
static char *sbuf, *dbuf;          /* each GUARD + 256 + MAXN + GUARD, 4096-aligned */
static size_t blen;
static int vecok, quick;
static long nfail_total;
static int nfail_printed;

static uint32_t crc32b(const unsigned char *p, size_t n)
{
    static uint32_t t[256];
    uint32_t c;
    size_t i;
    if (!t[1]) {
        for (i = 0; i < 256; i++) {
            int k;
            c = (uint32_t)i;
            for (k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
    }
    c = 0xFFFFFFFFu;
    for (i = 0; i < n; i++) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static void fail(const char *kind, const char *name, size_t n, unsigned so, unsigned dof, const char *what)
{
    nfail_total++;
    if (nfail_printed++ < 20)
        printf("F\t%s\t%s\t%lu\t%u\t%u\t%s\n", kind, name, (unsigned long)n, so, dof, what);
}

/* The region d[0..n) inside [lo, hi): guards are [lo, d) and [d+n, hi). */
static int guards_ok(const char *lo, const char *d, size_t n, const char *hi)
{
    const char *p;
    for (p = lo; p < d; p++) if ((unsigned char)*p != 0xC3) return 0;
    for (p = d + n; p < hi; p++) if ((unsigned char)*p != 0xC3) return 0;
    return 1;
}

/* One checked copy in the big buffers at source offset so, destination offset dof (from a 4 KiB start). */
static int check_copy(const struct cand *c, size_t n, unsigned so, unsigned dof)
{
    char *s = sbuf + GUARD + so, *d = dbuf + GUARD + dof;
    char *lo = d - GUARD, *hi = d + n + GUARD;
    int ok;
    memset(lo, 0xC3, (size_t)(hi - lo));
    gcopy(c, d, s, n);
    ok = guards_ok(lo, d, n, hi);
    if (!ok) fail("copy", c->name, n, so, dof, "guard bytes changed");
    if (memcmp(d, s, n) != 0) { fail("copy", c->name, n, so, dof, "destination differs from the source"); ok = 0; }
    return ok;
}

static int check_fill(const struct fcand *f, int v, size_t n, unsigned dof)
{
    char *d = dbuf + GUARD + dof;
    char *lo = d - GUARD, *hi = d + n + GUARD;
    size_t i;
    int ok;
    memset(lo, 0xC3, (size_t)(hi - lo));
    gfill(f, d, v, n);
    ok = guards_ok(lo, d, n, hi);
    if (!ok) fail("fill", f->name, n, (unsigned)v, dof, "guard bytes changed");
    for (i = 0; i < n; i++)
        if ((unsigned char)d[i] != (unsigned char)v) { fail("fill", f->name, n, (unsigned)v, dof, "wrong value"); ok = 0; break; }
    return ok;
}

/* Small sizes in a buffer of their own, checked whole. */
static char small_s[1024] __attribute__((aligned(128)));
static char small_d[1024] __attribute__((aligned(128)));
static char mid_s[4096] __attribute__((aligned(128)));    /* the deliverable's sweep, sizes 300 to 1400 */
static char mid_d[4096] __attribute__((aligned(128)));

static const size_t mid[] = { 255, 256, 257, 383, 384, 385, 511, 512, 513, 640, 4095, 4096, 4097,
                              65535, 65536, 65537, 1048573, 4194307 };

static void checks_one(const struct cand *c)
{
    static const unsigned dofs[] = { 0, 1, 4, 7, 8, 13 };
    static const unsigned offs[][2] = { {0,0}, {4,0}, {3,0}, {13,5}, {0,7}, {8,0}, {1,1}, {9,2}, {6,14} };
    int i, j;
    size_t n;
    unsigned so, k;
    long t = 0, f0 = nfail_total;
    for (i = 0; i < 1024; i++) small_s[i] = (char)(i * 7 + 3);
    {
        for (n = 0; n <= 300; n++)
            for (so = 0; so < 16; so++)
                for (k = 0; k < sizeof dofs / sizeof dofs[0]; k++) {
                    char *s = small_s + 256 + so, *d = small_d + 256 + dofs[k];
                    memset(small_d, 0xC3, sizeof small_d);
                    gcopy(c, d, s, n);
                    t++;
                    if (!guards_ok(small_d, d, n, small_d + sizeof small_d))
                        fail("copy", c->name, n, so, dofs[k], "guard bytes changed (small)");
                    else if (memcmp(d, s, n) != 0)
                        fail("copy", c->name, n, so, dofs[k], "destination differs (small)");
                }
        for (j = 0; j < (int)(sizeof mid / sizeof mid[0]); j++)
            for (k = 0; k < sizeof offs / sizeof offs[0]; k++) {
                if (quick && mid[j] > 70000) continue;
                check_copy(c, mid[j], offs[k][0], offs[k][1]);
                t++;
            }
        if (c->how == FAST || c->how == FASTNC) {
            for (i = 0; i < 4096; i++) mid_s[i] = (char)(i * 13 + 5);
            for (n = 300; n <= 1400; n++)
                for (so = 0; so < 16; so++)
                    for (k = 0; k < sizeof dofs / sizeof dofs[0]; k++) {
                        char *s = mid_s + 512 + so, *d = mid_d + 512 + dofs[k];
                        memset(mid_d, 0xC3, sizeof mid_d);
                        gcopy(c, d, s, n);
                        t++;
                        if (!guards_ok(mid_d, d, n, mid_d + sizeof mid_d))
                            fail("copy", c->name, n, so, dofs[k], "guard bytes changed (sweep)");
                        else if (memcmp(d, s, n) != 0)
                            fail("copy", c->name, n, so, dofs[k], "destination differs (sweep)");
                    }
        }
        printf("C\tcopy\t%s\t%ld\t%ld\n", c->name, t, nfail_total - f0);
    }
}

static void checks(void)
{
    int i, j;
    size_t n;
    unsigned k;
    for (i = 0; i < NCOPY; i++) {
        if (copies[i].vec && !vecok) continue;
        checks_one(&copies[i]);
    }
    for (i = 0; i < NFILL; i++) {
        const struct fcand *f = &fills[i];
        static const int vals[] = { 0, 0x5A, 0xFF };
        long t = 0, f0 = nfail_total;
        int vi;
        if (f->vec && !vecok) continue;
        for (vi = 0; vi < 3; vi++) {
            int v = vals[vi];
            if (f->zero_only && v) continue;
            for (n = 0; n <= 300; n++)
                for (k = 0; k < 16; k++) {
                    char *d = small_d + 256 + k;
                    size_t m;
                    memset(small_d, 0xC3, sizeof small_d);
                    gfill(f, d, v, n);
                    t++;
                    if (!guards_ok(small_d, d, n, small_d + sizeof small_d))
                        fail("fill", f->name, n, (unsigned)v, k, "guard bytes changed (small)");
                    else
                        for (m = 0; m < n; m++)
                            if ((unsigned char)d[m] != (unsigned char)v) { fail("fill", f->name, n, (unsigned)v, k, "wrong value (small)"); break; }
                }
            for (j = 0; j < (int)(sizeof mid / sizeof mid[0]); j++)
                for (k = 0; k < 5; k++) {
                    static const unsigned fd[] = { 0, 3, 8, 13, 100 };
                    if (quick && mid[j] > 70000) continue;
                    check_fill(f, v, mid[j], fd[k]);
                    t++;
                }
        }
        if (f->how >= 4)
            for (vi = 0; vi < 3; vi++)
                for (n = 300; n <= 1400; n++)
                    for (k = 0; k < 16; k++) {
                        char *d = mid_d + 512 + k;
                        size_t m;
                        memset(mid_d, 0xC3, sizeof mid_d);
                        gfill(f, d, vals[vi], n);
                        t++;
                        if (!guards_ok(mid_d, d, n, mid_d + sizeof mid_d))
                            fail("fill", f->name, n, (unsigned)vals[vi], k, "guard bytes changed (sweep)");
                        else
                            for (m = 0; m < n; m++)
                                if ((unsigned char)d[m] != (unsigned char)vals[vi]) { fail("fill", f->name, n, (unsigned)vals[vi], k, "wrong value (sweep)"); break; }
                    }
        printf("C\tfill\t%s\t%ld\t%ld\n", f->name, t, nfail_total - f0);
    }
}

/* ---- timing ---- */

static double tick_ns;

static double now_ns(void) { return (double)mach_absolute_time() * tick_ns; }

static const size_t sizes_full[] = { 4096, 16384, 65536, 262144, 1048576, 4194304, 16777216 };
static const size_t sizes_quick[] = { 4096, 1048576 };
static const size_t *sizes;
static int nsizes, trials = 3;
static double trial_bytes = 32.0 * 1048576;

struct align { const char *name; unsigned so, dof; };
static const struct align caligns[] = { { "A", 0, 0 }, { "W4", 4, 0 }, { "B3", 3, 0 } };
static const struct align faligns[] = { { "A", 0, 0 }, { "B3", 0, 3 } };

/* Repetitions per trial: trial_bytes worth, but no more than about TRIAL_NS by one warm call's time, so that a
   slow case (a misaligned access that traps, say) stays short. After the deadline (-D) nothing more is timed. */
#define TRIAL_NS 150e6
static double t_start, deadline_s = 360;
static int deadline_hit;

static long reps_for(double one_ns, size_t n)
{
    double rb = trial_bytes / (double)n, rt = TRIAL_NS / (one_ns > 1 ? one_ns : 1);
    long r = (long)(rb < rt ? rb : rt);
    return r < 1 ? 1 : r;
}

static int past_deadline(void)
{
    if (!deadline_hit && (now_ns() - t_start) / 1e9 > deadline_s) deadline_hit = 1;
    return deadline_hit;
}

static double time_copy(const struct cand *c, size_t n, unsigned so, unsigned dof)
{
    char *s = sbuf + GUARD + so, *d = dbuf + GUARD + dof;
    long reps, r;
    double best = 1e30, t0;
    int t;
    if (past_deadline()) return -1;
    t0 = now_ns(); gcopy(c, d, s, n);
    reps = reps_for(now_ns() - t0, n);
    for (t = 0; t < trials; t++) {
        double dt;
        t0 = now_ns();
        for (r = 0; r < reps; r++) gcopy(c, d, s, n);
        dt = now_ns() - t0;
        if (dt < best) best = dt;
    }
    return (double)n * (double)reps / best * 1e3;   /* bytes per ns * 1e3 = MB/s */
}

static double time_fill(const struct fcand *f, int v, size_t n, unsigned dof)
{
    char *d = dbuf + GUARD + dof;
    long reps, r;
    double best = 1e30, t0;
    int t;
    if (past_deadline()) return -1;
    t0 = now_ns(); gfill(f, d, v, n);
    reps = reps_for(now_ns() - t0, n);
    for (t = 0; t < trials; t++) {
        double dt;
        t0 = now_ns();
        for (r = 0; r < reps; r++) gfill(f, d, v, n);
        dt = now_ns() - t0;
        if (dt < best) best = dt;
    }
    return (double)n * (double)reps / best * 1e3;
}

static void info_sysctl(const char *name, int is_string)
{
    char buf[256];
    size_t len = sizeof buf - 1;
    if (sysctlbyname(name, buf, &len, NULL, 0) != 0) { printf("I\t%s\t-\n", name); return; }
    if (is_string) { buf[len] = 0; printf("I\t%s\t%s\n", name, buf); }
    else if (len == 4) { uint32_t x; memcpy(&x, buf, 4); printf("I\t%s\t%lu\n", name, (unsigned long)x); }
    else if (len == 8) { int64_t x; memcpy(&x, buf, 8); printf("I\t%s\t%lld\n", name, (long long)x); }
    else printf("I\t%s\t(length %lu)\n", name, (unsigned long)len);
}

int main(int argc, char **argv)
{
    static const char *names[] = { "hw.model", "hw.machine", "hw.ncpu", "hw.cpufrequency", "hw.cachelinesize",
                                   "hw.l1dcachesize", "hw.l2cachesize", "hw.vectorunit", "hw.physmem",
                                   "kern.osrelease" };
    mach_timebase_info_data_t tb;
    int i, j, a, ch, novec = 0;
    unsigned char *p;
    uint32_t crc0, crc1;
    int vu = 0, selftest = 0;
    size_t len = sizeof vu;

    while ((ch = getopt(argc, argv, "qb:n:VTD:")) != -1) {
        if (ch == 'q') quick = 1;
        else if (ch == 'T') selftest = 1;
        else if (ch == 'b') trial_bytes = atof(optarg) * 1048576;
        else if (ch == 'n') trials = atoi(optarg);
        else if (ch == 'D') deadline_s = atof(optarg);
        else if (ch == 'V') novec = 1;
        else { fprintf(stderr, "usage: copybench [-q] [-b MiB] [-n trials] [-V] [-T] [-D seconds]\n"); return 2; }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    mach_timebase_info(&tb);
    tick_ns = (double)tb.numer / (double)tb.denom;
    t_start = now_ns();
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        info_sysctl(names[i], i < 2 || i == (int)(sizeof names / sizeof names[0]) - 1);
    if (sysctlbyname("hw.vectorunit", &vu, &len, NULL, 0) != 0) vu = 0;
    vecok = vu && !novec;
    printf("I\tcommpage_capabilities\t0x%08x\n", *(volatile unsigned *)0xFFFF8020);
    printf("I\ttimebase\t%u/%u\n", tb.numer, tb.denom);
    printf("I\tvector_candidates\t%s\n", vecok ? "yes" : "no");
    printf("I\tpf_default\t%u\n", pf);
    if (quick) { sizes = sizes_quick; nsizes = 2; trials = 1; trial_bytes = 4.0 * 1048576; }
    else { sizes = sizes_full; nsizes = (int)(sizeof sizes_full / sizeof sizes_full[0]); }
    printf("I\ttrials\t%d\n", trials);
    printf("I\ttrial_bytes\t%.0f\n", trial_bytes);

    blen = GUARD + 256 + MAXN + GUARD;
    sbuf = malloc(blen + 4096);
    dbuf = malloc(blen + 4096);
    if (!sbuf || !dbuf) { printf("E\t2\tno memory\n"); return 2; }
    sbuf = (char *)(((uintptr_t)sbuf + 4095) & ~(uintptr_t)4095);
    dbuf = (char *)(((uintptr_t)dbuf + 4095) & ~(uintptr_t)4095);
    {   /* the source: xorshift32 bytes, the same on every machine */
        uint32_t x = 2463534242u;
        for (p = (unsigned char *)sbuf; p < (unsigned char *)sbuf + blen; p++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            *p = (unsigned char)(x >> 24);
        }
    }
    memset(dbuf, 0xC3, blen);
    crc0 = crc32b((unsigned char *)sbuf, blen);
    printf("I\tsource_crc32\t%08x\n", crc0);

    if (selftest) {
        /* The checker must catch each broken variant: d64 that writes one block too many (past the end
           only when the tail is short), d64s with a wrong shift, d64 without its tail. Then the same two
           candidates unbroken must give no failure. */
        static const char *what[] = { "", "one block too many", "a wrong shift", "no tail" };
        int b, bad = 0;
        quick = 1;
        for (b = 1; b <= 3; b++) {
            long f0 = nfail_total;
            broken = b;
            nfail_printed = 100;
            checks_one(b == 2 ? &copies[8] : &copies[4]);
            printf("T\t%s\t%ld failures found\n", what[b], nfail_total - f0);
            if (nfail_total == f0) bad++;
        }
        broken = 0;
        nfail_total = 0;
        nfail_printed = 0;
        checks_one(&copies[4]);
        checks_one(&copies[8]);
        printf("T\tthe same two unbroken\t%ld failures found\n", nfail_total);
        bad += nfail_total != 0;
        printf("E\t%d\tself test %s\n", bad ? 1 : 0, bad ? "FAIL" : "PASS");
        return bad ? 1 : 0;
    }
    checks();
    /* every timed size and alignment once, checked */
    for (i = 0; i < NCOPY; i++) {
        const struct cand *c = &copies[i];
        long f0 = nfail_total, t = 0;
        if (c->vec && !vecok) continue;
        for (j = 0; j < nsizes; j++)
            for (a = 0; a < 3; a++) { check_copy(c, sizes[j], caligns[a].so, caligns[a].dof); t++; }
        printf("C\tcopy-table\t%s\t%ld\t%ld\n", c->name, t, nfail_total - f0);
    }
    for (i = 0; i < NFILL; i++) {
        const struct fcand *f = &fills[i];
        long f0 = nfail_total, t = 0;
        if (f->vec && !vecok) continue;
        for (j = 0; j < nsizes; j++)
            for (a = 0; a < 2; a++) {
                check_fill(f, 0, sizes[j], faligns[a].dof); t++;
                if (!f->zero_only) { check_fill(f, 0x5A, sizes[j], faligns[a].dof); t++; }
            }
        printf("C\tfill-table\t%s\t%ld\t%ld\n", f->name, t, nfail_total - f0);
    }
    crc1 = crc32b((unsigned char *)sbuf, blen);
    if (crc1 != crc0) fail("copy", "any", 0, 0, 0, "the source buffer changed");
    printf("C\tall\tchecks\t-\t%ld\n", nfail_total);
    if (nfail_total) { printf("E\t1\t%.1f\n", (now_ns() - t_start) / 1e9); return 1; }

    for (i = 0; i < NCOPY; i++) {
        const struct cand *c = &copies[i];
        if (c->vec && !vecok) continue;
        for (a = 0; a < 3; a++) {
            if (c->shift && caligns[a].so % 8 == 0) continue;   /* the same code as d64 there */
            for (j = 0; j < nsizes; j++)
                printf("R\tcopy\t%s\t%s\t%lu\t%.1f\n", c->name, caligns[a].name, (unsigned long)sizes[j],
                       time_copy(c, sizes[j], caligns[a].so, caligns[a].dof));
        }
    }
    {   /* the fill rows: which candidate with which value */
        static const struct { int f, v; } rows[] = { {0, 0}, {1, 0}, {1, 0x5A}, {2, 0}, {3, 0}, {3, 0x5A},
                                                    {4, 0}, {5, 0x5A}, {6, 0}, {7, 0}, {8, 0}, {8, 0x5A},
                                                    {9, 0}, {9, 0x5A} };
        int r;
        for (r = 0; r < (int)(sizeof rows / sizeof rows[0]); r++) {
            const struct fcand *f = &fills[rows[r].f];
            if (f->vec && !vecok) continue;
            for (a = 0; a < 2; a++)
                for (j = 0; j < nsizes; j++)
                    printf("R\tfill%s\t%s\t%s\t%lu\t%.1f\n", rows[r].v ? "5a" : "0", f->name, faligns[a].name,
                           (unsigned long)sizes[j], time_fill(f, rows[r].v, sizes[j], faligns[a].dof));
        }
    }
    {   /* touch distance: d64t and s64t at the largest size, aligned */
        static const unsigned pfs[] = { 128, 256, 512, 1024, 2048, 4096 };
        size_t n = sizes[nsizes - 1];
        unsigned keep = pf;
        int k;
        for (k = 0; k < 6; k++) {
            pf = pfs[k];
            printf("P\tcopy\td64t\t%u\t%lu\t%.1f\n", pf, (unsigned long)n, time_copy(&copies[5], n, 0, 0));
            printf("P\tfill0\ts64t\t%u\t%lu\t%.1f\n", pf, (unsigned long)n, time_fill(&fills[4], 0, n, 0));
        }
        pf = keep;
    }
    if (deadline_hit) {
        printf("S\tdeadline\t%.0f s: the lines with -1 were not timed\n", deadline_s);
        printf("E\t3\t%.1f\n", (now_ns() - t_start) / 1e9);
        return 3;
    }
    printf("E\t0\t%.1f\n", (now_ns() - t_start) / 1e9);
    return 0;
}
