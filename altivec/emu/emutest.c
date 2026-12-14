/*
 * emutest: the emulator (av_emu.c) against the real instructions of the G5.
 *
 *   emutest [-scale N] [-only NAME]... [-plant-bit NAME K] [-plant-sat NAME K]
 *           [-swap NAME OTHER]
 *
 * For every instruction of the set: random register numbers (new ones every
 * 256 cases), all 32 vector registers filled at random, the operands filled
 * from one of three input classes, VSCR in one of its four states (NJ, SAT).
 * The word runs on the processor (harness.s) and in the emulator from the
 * same state; all 32 registers and the VSCR word are compared bit for bit.
 *
 *   random  every element uniform               1,048,576 cases
 *   edge    every element from the edge values    262,144 cases
 *   mixed   each element edge or random           262,144 cases
 *
 * The edge values are those of avtest.c (AV-1). The output has no times, so
 * two runs give the same file.
 *
 * Self-tests: -plant-bit flips one bit of the emulator's result in case K of
 * NAME, -plant-sat flips its SAT bit, -swap emulates OTHER's word for NAME's
 * cases. Each must be reported.
 *
 * Runs on the G5 only (it needs real AltiVec). Exit status 0: no mismatch and
 * the self-checks passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "av_emu.h"

/* Offsets used by harness.s. */
struct eh_ctx {
    unsigned int vr_in[32][4];      /* 0x000 */
    unsigned int vscr_in[4];        /* 0x200 */
    unsigned int vr_out[32][4];     /* 0x210 */
    unsigned int vscr_out[4];       /* 0x410 */
    unsigned int r6, r7;            /* 0x420 */
} __attribute__((aligned(16)));

extern void eh_run(struct eh_ctx *ctx, void (*stub)(void));

/* Every form of the AV-1 list with its base word (build/listwords.inc,
   written from instructions.tsv by the Makefile). */
static const struct { const char *name; unsigned int word; } listwords[] = {
#include "listwords.inc"
};
#define NLIST (int)(sizeof listwords / sizeof listwords[0])

/* The set. Forms: X = vD,vA,vB; A = vD,vA,vB,vC; D = vD only; B = vB only;
   U = vD,vB; S = dst/dstst (T, STRM, rA = r6, rB = r7); Q = dss (A, STRM).
   Element sizes of vA, vB, vC in bytes. Base words from the manual; checked
   against the list at the start. */
struct test { const char *name; unsigned int base; char form, sa, sb, sc; };
static const struct test tests[] = {
    { "vmuloub",    0x10000008, 'X', 1, 1, 0 },
    { "vmulouh",    0x10000048, 'X', 2, 2, 0 },
    { "vmulosb",    0x10000108, 'X', 1, 1, 0 },
    { "vmulosh",    0x10000148, 'X', 2, 2, 0 },
    { "vmuleub",    0x10000208, 'X', 1, 1, 0 },
    { "vmuleuh",    0x10000248, 'X', 2, 2, 0 },
    { "vmulesb",    0x10000308, 'X', 1, 1, 0 },
    { "vmulesh",    0x10000348, 'X', 2, 2, 0 },
    { "vsum4ubs",   0x10000608, 'X', 1, 4, 0 },
    { "vsum4shs",   0x10000648, 'X', 2, 4, 0 },
    { "vsum2sws",   0x10000688, 'X', 4, 4, 0 },
    { "vsum4sbs",   0x10000708, 'X', 1, 4, 0 },
    { "vsumsws",    0x10000788, 'X', 4, 4, 0 },
    { "vmhaddshs",  0x10000020, 'A', 2, 2, 2 },
    { "vmhraddshs", 0x10000021, 'A', 2, 2, 2 },
    { "vmladduhm",  0x10000022, 'A', 2, 2, 2 },
    { "vmsumubm",   0x10000024, 'A', 1, 1, 4 },
    { "vmsummbm",   0x10000025, 'A', 1, 1, 4 },
    { "vmsumuhm",   0x10000026, 'A', 2, 2, 4 },
    { "vmsumuhs",   0x10000027, 'A', 2, 2, 4 },
    { "vmsumshm",   0x10000028, 'A', 2, 2, 4 },
    { "vmsumshs",   0x10000029, 'A', 2, 2, 4 },
    { "mfvscr",     0x10000604, 'D', 0, 0, 0 },
    { "mtvscr",     0x10000644, 'B', 0, 4, 0 },
    { "vaddcuw",    0x10000180, 'X', 4, 4, 0 },
    { "vsubcuw",    0x10000580, 'X', 4, 4, 0 },
    { "vpkpx",      0x1000030E, 'X', 4, 4, 0 },
    { "vupkhpx",    0x1000034E, 'U', 0, 2, 0 },
    { "vupklpx",    0x100003CE, 'U', 0, 2, 0 },
    { "dst",        0x7C0002AC, 'S', 0, 0, 0 },
    { "dstst",      0x7C0002EC, 'S', 0, 0, 0 },
    { "dss",        0x7C00066C, 'Q', 0, 0, 0 },
};
#define NTESTS (int)(sizeof tests / sizeof tests[0])

/* The forms of the list that the emulator must take (the set with the T and
   A variants); every other form of the list it must refuse. */
static const char *const set_forms[] = {
    "vmuloub", "vmulouh", "vmulosb", "vmulosh", "vmuleub", "vmuleuh", "vmulesb", "vmulesh",
    "vsum4ubs", "vsum4shs", "vsum2sws", "vsum4sbs", "vsumsws", "vmhaddshs", "vmhraddshs",
    "vmladduhm", "vmsumubm", "vmsummbm", "vmsumuhm", "vmsumuhs", "vmsumshm", "vmsumshs",
    "mfvscr", "mtvscr", "vaddcuw", "vsubcuw", "vpkpx", "vupkhpx", "vupklpx",
    "dst", "dstt", "dstst", "dststt", "dss", "dssall"
};
#define NSETFORMS (int)(sizeof set_forms / sizeof set_forms[0])

/* Edge values: avtest.c, AV-1. */
static const unsigned char E8[16] = {
    0x00, 0x01, 0x02, 0x7E, 0x7F, 0x80, 0x81, 0xFE, 0xFF, 0x03, 0x55, 0xAA, 0x0C, 0x40, 0xC0, 0x3F
};
static const unsigned short E16[16] = {
    0x0000, 0x0001, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x00FF, 0x0100,
    0xFF00, 0x0080, 0x007F, 0xFF80, 0xFF7F, 0x5555, 0xAAAA, 0x4000
};
static const unsigned int E32[16] = {
    0x00000000, 0x00000001, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0x0000FFFF, 0x00010000,
    0xFFFF0000, 0x00008000, 0x00007FFF, 0xFFFF8000, 0xFFFF7FFF, 0x55555555, 0xAAAAAAAA, 0x40000000
};

#define N_RANDOM 1048576
#define N_EDGE   262144
#define N_MIXED  262144
#define BLOCK    256
#define SEED     0x0A17EC01u

static unsigned int rng;
static unsigned int rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

enum { C_RANDOM, C_EDGE, C_MIXED };

static unsigned int elem(int size, int cls)
{
    unsigned int r = rnd();
    int edge = cls == C_EDGE || (cls == C_MIXED && (r & 0x80000000u));
    if (cls == C_MIXED)
        r = rnd();
    if (size == 1) return edge ? E8[r & 15] : r & 0xFF;
    if (size == 2) return edge ? E16[r & 15] : r & 0xFFFF;
    return edge ? E32[r & 15] : r;
}

static void fill(unsigned int *v, int size, int cls)
{
    int i, j;
    if (size == 0)
        return;
    for (i = 0; i < 4; i++) {
        if (size == 4) {
            v[i] = elem(4, cls);
        } else {
            unsigned int w = 0;
            for (j = 0; j < 4 / size; j++)
                w = (w << (8 * size)) | elem(size, cls);
            v[i] = w;
        }
    }
}

static void flush_stub(void *p)
{
    __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0\n\tsync\n\tisync" : : "r"(p) : "memory");
}

static unsigned int list_word(const char *name, int *found)
{
    int i;
    for (i = 0; i < NLIST; i++)
        if (strcmp(listwords[i].name, name) == 0) {
            *found = 1;
            return listwords[i].word;
        }
    *found = 0;
    return 0;
}

static int in_set(const char *name)
{
    int i;
    for (i = 0; i < NSETFORMS; i++)
        if (strcmp(set_forms[i], name) == 0)
            return 1;
    return 0;
}

/* The base mnemonic of a set form: dstt -> dst, dststt -> dstst, dssall -> dss. */
static const char *base_name(const char *n)
{
    if (strcmp(n, "dstt") == 0) return "dst";
    if (strcmp(n, "dststt") == 0) return "dstst";
    if (strcmp(n, "dssall") == 0) return "dss";
    return n;
}

static int self_checks(void)
{
    int i, bad = 0, mine = 0, other = 0, found;
    struct av_vstate s;
    /* Words with a reserved field set: taken as their base form, as the G5
       does (LOG.md, 2026-12-07; the registers are checked by rsvcheck.c). */
    static const struct { unsigned int word; const char *name; } reserved[] = {
        { 0x10000604 | 1u << 16, "mfvscr" }, { 0x10000604 | 1u << 11, "mfvscr" },   /* vA, vB */
        { 0x10000644 | 1u << 21, "mtvscr" }, { 0x10000644 | 1u << 16, "mtvscr" },   /* vD, vA */
        { 0x1000034E | 1u << 16, "vupkhpx" }, { 0x100003CE | 1u << 16, "vupklpx" }, /* vA */
        { 0x7C00066C | 1u << 16, "dss" }, { 0x7C00066C | 1u << 11, "dss" },         /* rA, rB */
        { 0x7C0002AC | 1u, "dst" }, { 0x7C0002AC | 1u << 23, "dst" },              /* bit 31, bit 8 */
        { 0x7C0002EC | 1u << 24, "dstst" },                                        /* bit 7 */
    };
    static const unsigned int notmine[] = {
        0x10000023,                                        /* VA form XO 35: not AltiVec */
    };

    /* E3: the test's base words are the manual's. */
    for (i = 0; i < NTESTS; i++) {
        unsigned int w = list_word(tests[i].name, &found);
        if (!found || w != tests[i].base) {
            printf("selfcheck word %s test=0x%08X list=0x%08X%s\n", tests[i].name, tests[i].base, w,
                   found ? "" : " (not in the list)");
            bad++;
        }
    }
    /* E8: the emulator takes exactly the set's forms of the list. */
    memset(&s, 0, sizeof s);
    for (i = 0; i < NLIST; i++) {
        const char *got = av_emu_name(listwords[i].word);
        int want = in_set(listwords[i].name);
        int rc = av_emu(listwords[i].word, &s);
        if (want) {
            mine++;
            if (!got || strcmp(got, base_name(listwords[i].name)) != 0 || rc != AV_EMU_DONE) {
                printf("selfcheck list %s 0x%08X: emulator says %s rc=%d\n", listwords[i].name,
                       listwords[i].word, got ? got : "not mine", rc);
                bad++;
            }
        } else {
            other++;
            if (got || rc != AV_EMU_NOT_MINE) {
                printf("selfcheck list %s 0x%08X: emulator takes it as %s\n", listwords[i].name,
                       listwords[i].word, got ? got : "?");
                bad++;
            }
        }
    }
    printf("selfcheck list forms=%d set=%d other=%d\n", NLIST, mine, other);
    if (mine != NSETFORMS) {
        printf("selfcheck list: %d set forms found in the list, %d expected\n", mine, NSETFORMS);
        bad++;
    }
    for (i = 0; i < (int)(sizeof reserved / sizeof reserved[0]); i++) {
        const char *got = av_emu_name(reserved[i].word);
        if (!got || strcmp(got, reserved[i].name) != 0 || av_emu(reserved[i].word, &s) != AV_EMU_DONE) {
            printf("selfcheck reserved 0x%08X: taken as %s, not as %s\n", reserved[i].word,
                   got ? got : "not mine", reserved[i].name);
            bad++;
        }
    }
    printf("selfcheck reserved n=%d taken as the base form\n", (int)(sizeof reserved / sizeof reserved[0]));
    for (i = 0; i < (int)(sizeof notmine / sizeof notmine[0]); i++) {
        if (av_emu(notmine[i], &s) != AV_EMU_NOT_MINE) {
            printf("selfcheck notmine 0x%08X: taken as %s\n", notmine[i], av_emu_name(notmine[i]));
            bad++;
        }
    }
    printf("selfcheck notmine n=%d\n", (int)(sizeof notmine / sizeof notmine[0]));
    printf("selfcheck bad=%d\n", bad);
    return bad;
}

static unsigned int make_word(const struct test *t, int *rd, int *ra, int *rb, int *rc)
{
    unsigned int w = t->base;
    *rd = rnd() & 31; *ra = rnd() & 31; *rb = rnd() & 31; *rc = rnd() & 31;
    switch (t->form) {
    case 'X': w |= *rd << 21 | *ra << 16 | *rb << 11; break;
    case 'A': w |= *rd << 21 | *ra << 16 | *rb << 11 | *rc << 6; break;
    case 'D': w |= *rd << 21; break;
    case 'B': w |= *rb << 11; break;
    case 'U': w |= *rd << 21 | *rb << 11; break;
    case 'S': w |= (rnd() & 1) << 25 | (rnd() & 3) << 21 | 6 << 16 | 7 << 11; break;
    case 'Q': w |= (rnd() & 1) << 25 | (rnd() & 3) << 21; break;
    }
    return w;
}

static void hex4(const unsigned int *v)
{
    printf("%08X%08X%08X%08X", v[0], v[1], v[2], v[3]);
}

int main(int argc, char **argv)
{
    static struct eh_ctx ctx;
    static struct av_vstate es;
    static unsigned char touch[4096] __attribute__((aligned(128)));
    static const unsigned int vscr_states[4] = { 0, AV_VSCR_SAT, AV_VSCR_NJ, AV_VSCR_NJ | AV_VSCR_SAT };
    const char *only[64], *plant_bit = 0, *plant_sat = 0, *swap = 0, *swap_other = 0;
    long plant_bit_k = -1, plant_sat_k = -1;
    int nonly = 0, scale = 1, ti, i, bad;
    unsigned int *stub, swapxor = 0;
    long long total_cases = 0, total_mis = 0;
    int ninstr = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-scale") == 0 && i + 1 < argc) scale = atoi(argv[++i]);
        else if (strcmp(argv[i], "-only") == 0 && i + 1 < argc && nonly < 64) only[nonly++] = argv[++i];
        else if (strcmp(argv[i], "-plant-bit") == 0 && i + 2 < argc) { plant_bit = argv[++i]; plant_bit_k = atol(argv[++i]); }
        else if (strcmp(argv[i], "-plant-sat") == 0 && i + 2 < argc) { plant_sat = argv[++i]; plant_sat_k = atol(argv[++i]); }
        else if (strcmp(argv[i], "-swap") == 0 && i + 2 < argc) { swap = argv[++i]; swap_other = argv[++i]; }
        else { fprintf(stderr, "usage: emutest [-scale N] [-only NAME]... [-plant-bit NAME K] [-plant-sat NAME K] [-swap NAME OTHER]\n"); return 2; }
    }
    if (scale < 1) scale = 1;

    printf("emutest format 1\n");
    printf("seed 0x%08X scale %d block %d\n", SEED, scale, BLOCK);
    bad = self_checks();

    if (swap) {
        unsigned int a = 0, b = 0;
        for (ti = 0; ti < NTESTS; ti++) {
            if (strcmp(tests[ti].name, swap) == 0) a = tests[ti].base;
            if (strcmp(tests[ti].name, swap_other) == 0) b = tests[ti].base;
        }
        if (!a || !b) { fprintf(stderr, "emutest: -swap: unknown name\n"); return 2; }
        swapxor = a ^ b;
        printf("# self-test: %s's cases are emulated with %s's word\n", swap, swap_other);
    }
    if (plant_bit) printf("# self-test: one result bit flipped in case %ld of %s\n", plant_bit_k, plant_bit);
    if (plant_sat) printf("# self-test: SAT flipped in case %ld of %s\n", plant_sat_k, plant_sat);

    stub = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (stub == MAP_FAILED) { perror("mmap"); return 2; }

    for (ti = 0; ti < NTESTS; ti++) {
        const struct test *t = &tests[ti];
        long n_r = N_RANDOM / scale, n_e = N_EDGE / scale, n_m = N_MIXED / scale;
        long total = n_r + n_e + n_m, k, mis = 0, sat_set = 0, blocks = 0;
        int rd = 0, ra = 0, rb = 0, rc = 0, shown = 0;
        unsigned int word = 0;

        if (nonly) {
            for (i = 0; i < nonly; i++)
                if (strcmp(only[i], t->name) == 0)
                    break;
            if (i == nonly)
                continue;
        }
        rng = SEED ^ (0x9E3779B9u * (unsigned int)(ti + 1));
        for (k = 0; k < total; k++) {
            int cls = k < n_r ? C_RANDOM : k < n_r + n_e ? C_EDGE : C_MIXED;
            unsigned int emw;

            if (k % BLOCK == 0) {
                word = make_word(t, &rd, &ra, &rb, &rc);
                stub[0] = word;
                stub[1] = 0x4E800020;   /* blr */
                flush_stub(stub);
                for (i = 0; i < 128; i++)
                    ctx.vr_in[i >> 2][i & 3] = rnd();
                blocks++;
            }
            switch (t->form) {
            case 'X': fill(ctx.vr_in[ra], t->sa, cls); fill(ctx.vr_in[rb], t->sb, cls); break;
            case 'A': fill(ctx.vr_in[ra], t->sa, cls); fill(ctx.vr_in[rb], t->sb, cls);
                      fill(ctx.vr_in[rc], t->sc, cls); break;
            case 'B': case 'U': fill(ctx.vr_in[rb], t->sb, cls); break;
            }
            /* VSCR in one of its four states; mtvscr's vB is random, reserved bits included */
            ctx.vscr_in[0] = ctx.vscr_in[1] = ctx.vscr_in[2] = 0;
            ctx.vscr_in[3] = vscr_states[rnd() & 3];
            ctx.r6 = (unsigned int)touch;
            ctx.r7 = rnd();

            eh_run(&ctx, (void (*)(void))stub);

            memcpy(es.vr, ctx.vr_in, sizeof es.vr);
            es.vscr = ctx.vscr_in[3];
            emw = word;
            if (swap && strcmp(t->name, swap) == 0)
                emw ^= swapxor;
            if (av_emu(emw, &es) != AV_EMU_DONE) {
                printf("NOT TAKEN %s word=0x%08X\n", t->name, emw);
                mis++;
                continue;
            }
            if (plant_bit && k == plant_bit_k && strcmp(t->name, plant_bit) == 0)
                es.vr[0][0] ^= 0x80000000u;
            if (plant_sat && k == plant_sat_k && strcmp(t->name, plant_sat) == 0)
                es.vscr ^= AV_VSCR_SAT;

            if (!(ctx.vscr_in[3] & AV_VSCR_SAT) && (ctx.vscr_out[3] & AV_VSCR_SAT))
                sat_set++;
            if (memcmp(es.vr, ctx.vr_out, sizeof es.vr) != 0 || es.vscr != ctx.vscr_out[3]) {
                mis++;
                if (shown < 3) {
                    int r;
                    shown++;
                    printf("MISMATCH %s case=%ld word=0x%08X vscr_in=%08X", t->name, k, word, ctx.vscr_in[3]);
                    if (t->form == 'X' || t->form == 'A') { printf(" a="); hex4(ctx.vr_in[ra]); }
                    if (t->form != 'D' && t->form != 'S' && t->form != 'Q') { printf(" b="); hex4(ctx.vr_in[rb]); }
                    if (t->form == 'A') { printf(" c="); hex4(ctx.vr_in[rc]); }
                    printf("\n");
                    for (r = 0; r < 32; r++)
                        if (memcmp(es.vr[r], ctx.vr_out[r], 16) != 0) {
                            printf("    v%d real=", r); hex4(ctx.vr_out[r]);
                            printf(" emu="); hex4(es.vr[r]); printf("\n");
                        }
                    if (es.vscr != ctx.vscr_out[3])
                        printf("    vscr real=%08X emu=%08X\n", ctx.vscr_out[3], es.vscr);
                }
            }
        }
        printf("%-10s base=0x%08X cases=%ld random=%ld edge=%ld mixed=%ld blocks=%ld sat_set=%ld mismatches=%ld\n",
               t->name, t->base, total, n_r, n_e, n_m, blocks, sat_set, mis);
        fflush(stdout);
        total_cases += total;
        total_mis += mis;
        ninstr++;
    }
    printf("end instructions=%d cases=%lld mismatches=%lld selfcheck_bad=%d\n", ninstr, total_cases, total_mis, bad);
    return (total_mis || bad) ? 1 : 0;
}
