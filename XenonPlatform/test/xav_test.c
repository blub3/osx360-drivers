/*
 * xav_test.c: host test of XenonPlatform's AltiVec hook (src/PE/AltiVec/xenon_av_hook.c).
 *   cc -std=c99 -Wall -W -DXAV_HOST_TEST -I src/PE/AltiVec -o /tmp/xav_test \
 *      test/xav_test.c src/PE/AltiVec/xenon_av_hook.c src/PE/AltiVec/av_emu.c && /tmp/xav_test
 * The unit, the per_proc and the savearea are simulated. What it checks:
 *   1. every refusal of xav_decide() alone, from a trap that would be emulated;
 *   2. the whole hook on a simulated unit: vD equals av_emu's result, no other register and
 *      nothing else in the savearea changes, SRR0 moves by 4, VSCR goes to the unit while
 *      featAltivec is off and to save_vscr while it is on, the counters count;
 *   3. every other trap number returns KERN_FAILURE without touching anything;
 *   4. a program trap that arrives with MSR[EE] on is refused and counted before the unit, the
 *      savearea or the MSR is touched (0.0.5d9);
 *   5. the cold case (0.0.5d10, key XenonAltiVecColdEmulate): xav_cold_pick()'s conditions; each of
 *      the 29 forms av_emu knows (the 22 and the 7 in doubt) on 4 input sets emulated on a simulated saved vector context, equal to av_emu
 *      on the same values, the unit untouched; registers not valid in vrvalid AND VRSAVE read as
 *      0x7FFFDEAD; every refusal (key off, kernel, no area, no pfAltivec, a word not among the 22)
 *      stays "no vec" with nothing touched.
 *   6. xav_find_thread_offsets() (0.0.5d26): vec_switch's first words as Tiger and Leopard 10.5.8
 *      have them (encoded here from the instruction formats) give 0x200/0x1B0 and 0x240/0x1F0;
 *      each changed, missing or doubled word gives 0 and leaves the outputs alone.
 *      With a file argument (otool -t output of vec_switch, the address then 4 words a line), it
 *      prints what the function finds in those words instead, for a check against a real kernel.
 * Exit 0 when all pass.
 */
#include <stdio.h>
#include <string.h>
#include "av_emu.h"
#include "xenon_av_hook.h"

extern struct xav_counters xav_count[XAV_MAX_CPUS];

/* ----------------------------------------------------------------------------- the simulation */
static unsigned int  unit_vr[32][4], unit_vscr, sim_sprg2, sim_msr, sim_owner, sim_kword;
static unsigned char sim_pp[0x40];
static int           vec_was_on_at_access = 1;
static int           unit_touches;

unsigned int xav_hw_sprg2(void) { return sim_sprg2; }
unsigned int xav_hw_msr(void) { return sim_msr; }
unsigned long long xav_hw_timebase(void) { static unsigned long long t; return t += 7; }
unsigned int xav_hw_vec_on(void) { unsigned int m = sim_msr; unit_touches++; sim_msr |= 0x02000000u; return m; }
void xav_hw_msr_restore(unsigned int msr) { sim_msr = msr; }
void xav_hw_store(unsigned int n, unsigned int *b)
{
    unit_touches++;
    if (!(sim_msr & 0x02000000u)) vec_was_on_at_access = 0;
    memcpy(b, unit_vr[n], 16);
}
void xav_hw_load(unsigned int n, unsigned int *b)
{
    unit_touches++;
    if (!(sim_msr & 0x02000000u)) vec_was_on_at_access = 0;
    memcpy(unit_vr[n], b, 16);
}
unsigned int xav_hw_get_vscr(unsigned int *b) { (void) b; unit_touches++; return unit_vscr; }
void xav_hw_set_vscr(unsigned int *b, unsigned int v) { (void) b; unit_touches++; unit_vscr = v & 0x00010001u; }
volatile unsigned char *xav_hw_per_proc(void) { return sim_pp; }
unsigned int xav_hw_cpu(volatile unsigned char *pp) { (void) pp; return 0; }
int xav_hw_owner(volatile unsigned char *pp) { (void) pp; return (int) sim_owner; }
unsigned int xav_hw_kernel_word(unsigned int addr) { (void) addr; return sim_kword; }
static volatile unsigned char *sim_cold_area;
static unsigned int            sim_cold_why = XAV_C_NO_SAVE;
static int                     cold_area_calls;
volatile unsigned char *xav_hw_cold_area(volatile unsigned char *pp, void *ssp, unsigned int *why)
{ (void) pp; (void) ssp; cold_area_calls++; if (!sim_cold_area) *why = sim_cold_why; return sim_cold_area; }

static unsigned char save[0x200];
#define S32(off) (*(unsigned int *) (save + (off)))

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* vmsumshs vD,vA,vB,vC (VA-form, XO 41); vmuleub vD,vA,vB (VX-form, XO 520) */
static unsigned int va(unsigned d, unsigned a, unsigned b, unsigned c, unsigned xo)
{ return (4u << 26) | (d << 21) | (a << 16) | (b << 11) | (c << 6) | xo; }
static unsigned int vx(unsigned d, unsigned a, unsigned b, unsigned xo)
{ return (4u << 26) | (d << 21) | (a << 16) | (b << 11) | xo; }

static const char *reason_name[] = { "emulate", "not program", "not illegal", "not passed", "vm",
                                     "no vec", "case B", "not mine", "mismatch", "ints on", "emulate cold" };

/* ----------------------------------------------------------------------- 1. the refusals alone */
static void test_decide(void)
{
    struct xav_trap base = { 0x1C, 0x02081030u, 1, 0, 0, 0, 1, 0 }, t;
    int r;

    base.word = va(3, 4, 5, 6, 41);
    r = xav_decide(&base);
    CHECK(r == XAV_R_EMULATE, "base kernel trap gives %s", reason_name[r]);

    t = base; t.trapno = 0x0C;            CHECK(xav_decide(&t) == XAV_R_NOT_PROGRAM, "trapno");
    t = base; t.srr1 &= ~0x00080000u;     CHECK(xav_decide(&t) == XAV_R_NOT_ILLEGAL, "not illegal");
    t = base; t.misc3 = 0;                CHECK(xav_decide(&t) == XAV_R_NOT_PASSED, "misc3 0");
    t = base; t.spcflags = 0x08000000u;   CHECK(xav_decide(&t) == XAV_R_VM, "running VM");
    t = base; t.srr1 &= ~0x02000000u;     CHECK(xav_decide(&t) == XAV_R_NO_VEC, "VEC off");
    t = base; t.srr1 |= 0x00004000u;      CHECK(xav_decide(&t) == XAV_R_CASE_B, "user, not owner");
    t = base; t.srr1 |= 0x00004000u; t.owner = 1;
    CHECK(xav_decide(&t) == XAV_R_EMULATE, "user, owner");
    t = base; t.word = va(3, 4, 5, 6, 10);   /* vaddfp's XO in VA position: not in the set */
    CHECK(xav_decide(&t) == XAV_R_NOT_MINE, "opcode 4, unknown");
    t = base; t.word = 0x7C0001CEu;       CHECK(xav_decide(&t) == XAV_R_NOT_MINE, "primary 31 (stvx)");
    t = base; t.word = 0;                 CHECK(xav_decide(&t) == XAV_R_NOT_MINE, "word 0");
    t = base; t.word_matches = 0;         CHECK(xav_decide(&t) == XAV_R_MISMATCH, "kernel word differs");
    t = base; t.srr1 &= ~0x10u;           CHECK(xav_decide(&t) == XAV_R_MISMATCH, "kernel DR off");
    t = base; t.word = vx(1, 2, 3, 520);  CHECK(xav_decide(&t) == XAV_R_EMULATE, "vmuleub");
}

/* ----------------------------------------------------------------- 2. the hook on a fake unit */
static void fill_unit(void)
{
    unsigned int n, i;
    for (n = 0; n < 32; n++)
        for (i = 0; i < 4; i++)
            unit_vr[n][i] = 0x7FFF0000u + n * 4 + i + (n == 4 ? 0x10000000u : 0);
}

static void run_hook(unsigned int word, int user, int feat)
{
    struct av_vstate want;
    unsigned int     before[32][4], save_before[0x200 / 4], n, i, vd = (word >> 21) & 31;
    unsigned int     vscr_before, want_vscr;
    int              r;

    memset(save, 0, sizeof save);
    fill_unit();
    unit_vscr = 0x00010000u;                    /* NJ, SAT clear */
    S32(0x58)  = word;                          /* save_misc2 */
    S32(0x5C)  = 1;                             /* save_misc3 */
    S32(0x184) = 0x00012340u;                   /* save_srr0 */
    S32(0x18C) = 0x02081030u | (user ? 0x00004000u : 0);
    S32(0x1CC) = 0x00010000u;                   /* save_vscr word 3 */
    sim_sprg2  = feat ? 0x40000000u : 0;
    sim_msr    = 0x00001030u;
    sim_owner  = 1;
    sim_kword  = word;
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);

    /* the expected result: av_emu on the same registers */
    memcpy(want.vr, unit_vr, sizeof want.vr);
    want.vscr = feat ? S32(0x1CC) : unit_vscr;
    CHECK(av_emu(word, &want) == AV_EMU_DONE, "av_emu takes 0x%08X", word);
    want_vscr = want.vscr;

    memcpy(before, unit_vr, sizeof before);
    memcpy(save_before, save, sizeof save_before);
    vscr_before = unit_vscr;
    vec_was_on_at_access = 1;

    r = xenon_av_hook(0x1C, save, 0, 0);
    CHECK(r == 0, "hook returns %d for 0x%08X", r, word);
    for (n = 0; n < 32; n++)
        for (i = 0; i < 4; i++) {
            if (n == vd)
                CHECK(unit_vr[n][i] == want.vr[n][i], "v%u[%u] %08X want %08X", n, i, unit_vr[n][i], want.vr[n][i]);
            else
                CHECK(unit_vr[n][i] == before[n][i], "v%u changed", n);
        }
    CHECK(S32(0x184) == 0x00012344u, "SRR0 %08X", S32(0x184));
    if (feat) {
        CHECK(S32(0x1CC) == want_vscr, "save_vscr %08X want %08X", S32(0x1CC), want_vscr);
        CHECK(unit_vscr == vscr_before, "unit VSCR touched with featAltivec on");
    } else {
        CHECK(unit_vscr == want_vscr, "unit VSCR %08X want %08X", unit_vscr, want_vscr);
        CHECK(S32(0x1CC) == 0x00010000u, "save_vscr touched with featAltivec off");
    }
    for (i = 0; i < 0x200 / 4; i++)
        if (i != 0x184 / 4 && i != 0x1CC / 4)
            CHECK(((unsigned int *) save)[i] == save_before[i], "savearea word +0x%X changed", i * 4);
    CHECK(sim_msr == 0x00001030u, "MSR not restored");
    CHECK(vec_was_on_at_access, "unit used with VEC off");
    CHECK(xav_count[0].program == 1, "program count");
    CHECK((user ? xav_count[0].emulated_user : xav_count[0].emulated_kernel) == 1, "emulated count");
    CHECK(xav_count[0].ticks > 0, "ticks");
}

static void test_hook(void)
{
    unsigned int words[] = {
        va(3, 4, 5, 6, 41),     /* vmsumshs: saturates with v4's large words */
        va(4, 4, 4, 4, 41),     /* vD = vA = vB = vC */
        vx(31, 0, 31, 520),     /* vmuleub v31,v0,v31 */
        vx(7, 8, 9, 1928),      /* vsumsws */
        va(10, 11, 12, 13, 32), /* vmhaddshs */
    };
    unsigned int k;
    int user, feat;

    for (k = 0; k < sizeof words / sizeof words[0]; k++)
        for (user = 0; user < 2; user++)
            for (feat = 0; feat < 2; feat++)
                run_hook(words[k], user, feat);
}

/* ---------------------------------------------------------- 3. other traps pass untouched */
static void test_other_traps(void)
{
    unsigned char copy[sizeof save];
    unsigned int  tn;

    memset(save, 0xA5, sizeof save);
    memcpy(copy, save, sizeof save);
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    for (tn = 0; tn < 0x100; tn += 4)
        if (tn != 0x1C)
            CHECK(xenon_av_hook((int) tn, save, 0, 0) == 5, "trap 0x%X not refused", tn);
    CHECK(memcmp(copy, save, sizeof save) == 0, "savearea touched by another trap");
    CHECK(xav_count[0].program == 0, "other traps counted");

    /* a refused program trap counts its reason and changes nothing */
    memset(save, 0, sizeof save);
    S32(0x58) = 0x7C0001CEu; S32(0x5C) = 1; S32(0x18C) = 0x02081030u; S32(0x184) = 0x1000;
    sim_kword = 0x7C0001CEu;
    CHECK(xenon_av_hook(0x1C, save, 0, 0) == 5, "stvx word not refused");
    CHECK(S32(0x184) == 0x1000, "SRR0 moved on a refusal");
    CHECK(xav_count[0].refused[XAV_R_NOT_MINE] == 1, "not-mine count");
}

/* ------------------------------------------------- 4. interrupts on at entry: refused, untouched */
static void test_ints_on(void)
{
    unsigned int  before[32][4], tn;
    unsigned char copy[sizeof save];

    memset(save, 0, sizeof save);
    fill_unit();
    unit_vscr  = 0x00010000u;
    S32(0x58)  = va(3, 4, 5, 6, 41);            /* a word every other condition would emulate */
    S32(0x5C)  = 1;
    S32(0x184) = 0x00012340u;
    S32(0x18C) = 0x02081030u;
    S32(0x1CC) = 0x00010000u;
    sim_sprg2  = 0x40000000u;
    sim_owner  = 1;
    sim_kword  = S32(0x58);
    sim_msr    = 0x00009030u;                   /* EE, IR, DR on */
    memcpy(before, unit_vr, sizeof before);
    memcpy(copy, save, sizeof save);
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    unit_touches = 0;

    CHECK(xenon_av_hook(0x1C, save, 0, 0) == 5, "EE on: not refused");
    CHECK(unit_touches == 0, "EE on: the unit or the MSR was touched (%d)", unit_touches);
    CHECK(memcmp(before, unit_vr, sizeof before) == 0, "EE on: a vector register changed");
    CHECK(unit_vscr == 0x00010000u, "EE on: VSCR changed");
    CHECK(memcmp(copy, save, sizeof save) == 0, "EE on: savearea changed");
    CHECK(sim_msr == 0x00009030u, "EE on: MSR changed");
    CHECK(xav_count[0].program == 1, "EE on: program count");
    CHECK(xav_count[0].refused[XAV_R_INTS_ON] == 1, "EE on: refusal not counted");
    CHECK(xav_count[0].emulated_kernel == 0 && xav_count[0].emulated_user == 0, "EE on: emulated");
    CHECK(xav_count[0].ticks == 0, "EE on: ticks");

    /* every other trap with EE on: untouched and not counted, as with EE off */
    for (tn = 0; tn < 0x100; tn += 4)
        if (tn != 0x1C)
            CHECK(xenon_av_hook((int) tn, save, 0, 0) == 5, "EE on, trap 0x%X not refused", tn);
    CHECK(xav_count[0].program == 1 && xav_count[0].refused[XAV_R_INTS_ON] == 1, "EE on: other traps counted");

    /* the same trap with EE off is emulated: the refusal came from EE alone */
    sim_msr = 0x00001030u;
    CHECK(xenon_av_hook(0x1C, save, 0, 0) == 0, "EE off: the same trap not emulated");
    CHECK(xav_count[0].emulated_kernel == 1, "EE off: not counted as emulated");
    sim_msr = 0x00001030u;
}

/* ------------------------------------------------------------------------- 5. the cold case */
static unsigned char area_raw[0x280 + 16];
#define AREA ((unsigned char *) (((unsigned long) area_raw + 15) & ~15UL))
#define A32(off) (*(unsigned int *) (AREA + (off)))
static unsigned int lcg = 12345;
static unsigned int rnd(void) { lcg = lcg * 1103515245u + 12345u; return (lcg >> 1) ^ (lcg << 15); }

static void test_cold_pick(void)
{
    unsigned int why;

#define PICK(want, w, ...) do { why = 99; CHECK(xav_cold_pick(__VA_ARGS__, &why) == (want) && \
        ((want) != 0 || why == (w)), "pick: %s (why %u)", #w, why); } while (0)
    PICK(0x3000, 99, 0x1000, 0x2000, 0, 0, 0x3000, 0x4000, 0x4000);                 /* the good case */
    PICK(0, XAV_C_NO_CONTEXT, 0, 0x2000, 0, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_LIVE_HERE, 0x1000, 0x1000, 0, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_OTHER_CPU, 0x1000, 0x2000, 1, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_NO_SAVE, 0x1000, 0x2000, 0, 0, 0, 0, 0x4000);
    PICK(0, XAV_C_LEVEL, 0x1000, 0x2000, 0, 0, 0x3000, 0x5000, 0x4000);
    PICK(0x3000, 99, 0x1000, 0, 0, 0, 0x3000, 0, 0);                                /* no owner, level 0 */
    CHECK(why == 99, "pick: why written on the good case");
}

/* one cold trap: area registers from in[], vrvalid and VRSAVE as given; returns the hook's result */
static int cold_trap(unsigned int word, unsigned int in[32][4], unsigned int vscr, unsigned int vrvalid,
                     unsigned int vrsave, int key, int user, int feat, volatile unsigned char *area)
{
    unsigned int n, i;

    memset(save, 0, sizeof save);
    memset(area_raw, 0xEE, sizeof area_raw);
    for (n = 0; n < 32; n++)
        for (i = 0; i < 4; i++)
            A32(0x80 + 16 * n + 4 * i) = in[n][i];
    A32(0x7C)  = vrvalid;
    fill_unit();
    unit_vscr  = 0x00010001u;                   /* someone else's VSCR in the unit */
    S32(0x58)  = word;
    S32(0x5C)  = 1;
    S32(0x184) = 0x00012340u;
    S32(0x18C) = 0x00081030u | (user ? 0x00004000u : 0);     /* VEC off */
    S32(0x1BC) = vrsave;
    S32(0x1CC) = vscr;
    sim_sprg2  = feat ? 0x40000000u : 0;
    sim_msr    = 0x00001030u;
    sim_owner  = 0;
    sim_cold_area = area;
    xav_cold_enabled = key ? 1 : 0;
    unit_touches = 0;
    cold_area_calls = 0;
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    return xenon_av_hook(0x1C, save, 0, 0);
}

static void test_cold_forms(void)
{
    unsigned int words[64], nwords = 0, xo, k, set, n, i, w;
    const char *names[64];
    static unsigned int in[32][4];
    struct av_vstate want;

    for (xo = 0; xo < 2048 && nwords < 64; xo++) {
        w = (4u << 26) | (3u << 21) | (4u << 16) | (5u << 11) | xo;     /* vD 3, vA 4, vB 5, vC from xo */
        if (av_emu_name(w) == 0)
            continue;
        for (k = 0; k < nwords; k++)
            if (strcmp(names[k], av_emu_name(w)) == 0)
                break;
        if (k == nwords) {
            names[nwords] = av_emu_name(w);
            words[nwords++] = w;
        }
    }
    CHECK(nwords == 29, "the forms av_emu knows (the 22 and the 7 in doubt): found %u", nwords);

    for (k = 0; k < nwords; k++)
        for (set = 0; set < 4; set++) {
            unsigned int vscr = (set & 1) ? 0x00010001u : (set == 2 ? 0x00000000u : 0x00010000u);
            int r;

            for (n = 0; n < 32; n++)
                for (i = 0; i < 4; i++)
                    in[n][i] = (set == 3) ? ((rnd() & 1) ? 0x7FFF7FFFu : 0x80008000u) ^ (rnd() & 0x00FF00FFu) : rnd();
            memcpy(want.vr, in, sizeof want.vr);
            want.vscr = vscr;
            CHECK(av_emu(words[k], &want) == AV_EMU_DONE, "av_emu takes %s", names[k]);

            r = cold_trap(words[k], in, vscr, 0xFFFFFFFFu, 0xFFFFFFFFu, 1, 1, 1, AREA);
            CHECK(r == 0, "cold %s set %u: hook returns %d", names[k], set, r);
            for (n = 0; n < 32; n++)
                for (i = 0; i < 4; i++)
                    CHECK(A32(0x80 + 16 * n + 4 * i) == (n == 3 ? want.vr[3][i] : in[n][i]),
                          "cold %s set %u: v%u[%u] %08X", names[k], set, n, i, A32(0x80 + 16 * n + 4 * i));
            CHECK(A32(0x7C) == 0xFFFFFFFFu, "cold %s: vrvalid", names[k]);
            CHECK(S32(0x1CC) == want.vscr, "cold %s set %u: VSCR %08X want %08X", names[k], set, S32(0x1CC), want.vscr);
            CHECK(S32(0x184) == 0x00012344u, "cold %s: SRR0", names[k]);
            CHECK(unit_touches == 0 && unit_vscr == 0x00010001u, "cold %s: the unit was touched", names[k]);
            CHECK(xav_count[0].emulated_cold == 1 && xav_count[0].emulated_user == 1, "cold %s: counts", names[k]);
            CHECK(xav_count[0].refused[XAV_R_NO_VEC] == 0, "cold %s: refused", names[k]);
        }
}

/* registers not in vrvalid AND VRSAVE read as 0x7FFFDEAD; vD's bit is set afterwards */
static void test_cold_empty(void)
{
    static unsigned int in[32][4];
    struct av_vstate want;
    unsigned int w = va(3, 4, 5, 6, 41), n, i, vm;     /* vmsumshs v3,v4,v5,v6 */
    int r, which;

    for (which = 0; which < 3; which++) {
        for (n = 0; n < 32; n++)
            for (i = 0; i < 4; i++)
                in[n][i] = rnd();
        memcpy(want.vr, in, sizeof want.vr);
        for (i = 0; i < 4; i++)
            want.vr[4 + which][i] = 0x7FFFDEADu;            /* v4, v5 or v6 has no copy */
        want.vscr = 0x00010000u;
        av_emu(w, &want);
        vm = 0xFFFFFFFFu & ~(0x80000000u >> (4 + which)) & ~(0x80000000u >> 3);   /* v3 not valid either */
        if (which == 1)
            r = cold_trap(w, in, 0x00010000u, 0xFFFFFFFFu, vm, 1, 1, 1, AREA);   /* VRSAVE lacks v5 */
        else
            r = cold_trap(w, in, 0x00010000u, vm, 0xFFFFFFFFu, 1, 1, 1, AREA);   /* vrvalid lacks it */
        CHECK(r == 0, "empty %d: hook returns %d", which, r);
        for (i = 0; i < 4; i++)
            CHECK(A32(0x80 + 48 + 4 * i) == want.vr[3][i], "empty %d: v3[%u] %08X want %08X", which, i,
                  A32(0x80 + 48 + 4 * i), want.vr[3][i]);
        CHECK(A32(0x7C) & (0x80000000u >> 3), "empty %d: v3's vrvalid bit", which);
        CHECK(S32(0x1CC) == want.vscr, "empty %d: VSCR", which);
    }
}

/* every refusal stays "no vec", with the area, the savearea and the unit untouched */
static void test_cold_refused(void)
{
    static unsigned int in[32][4];
    static unsigned char area_before[sizeof area_raw], save_before[sizeof save];
    unsigned int w = va(3, 4, 5, 6, 41), n, i;
    struct { const char *what; unsigned int word; int key, user, feat; int area; int why; } c[] = {
        { "key off",          0, 0, 1, 1, 1, -1 },
        { "kernel mode",      0, 1, 0, 1, 1, -1 },
        { "no context",       0, 1, 1, 1, 0, XAV_C_NO_CONTEXT },
        { "live here",        0, 1, 1, 1, 0, XAV_C_LIVE_HERE },
        { "other cpu",        0, 1, 1, 1, 0, XAV_C_OTHER_CPU },
        { "no save",          0, 1, 1, 1, 0, XAV_C_NO_SAVE },
        { "level",            0, 1, 1, 1, 0, XAV_C_LEVEL },
        { "no pfAltivec",     0, 1, 1, 0, 1, XAV_C_NO_FEATURE },
        { "not among the 22", 0x10632000u /* vaddubm v3,v3,v4: native */, 1, 1, 1, 1, -1 },
    };
    unsigned int k;
    int r;

    for (n = 0; n < 32; n++)
        for (i = 0; i < 4; i++)
            in[n][i] = rnd();
    for (k = 0; k < sizeof c / sizeof c[0]; k++) {
        unsigned int q, sumc = 0;

        sim_cold_why = (c[k].why >= 0) ? (unsigned int) c[k].why : XAV_C_NO_SAVE;
        r = cold_trap(c[k].word ? c[k].word : w, in, 0x00010000u, 0xFFFFFFFFu, 0xFFFFFFFFu, c[k].key,
                      c[k].user, c[k].feat, c[k].area ? AREA : 0);
        memcpy(area_before, area_raw, sizeof area_raw);
        memcpy(save_before, save, sizeof save);
        CHECK(r == 5, "%s: hook returns %d", c[k].what, r);
        CHECK(xav_count[0].refused[XAV_R_NO_VEC] == 1, "%s: not counted as no vec", c[k].what);
        CHECK(xav_count[0].emulated_cold == 0 && xav_count[0].emulated_user == 0, "%s: emulated", c[k].what);
        CHECK(unit_touches == 0, "%s: unit touched", c[k].what);
        CHECK(S32(0x184) == 0x00012340u && A32(0x7C) == 0xFFFFFFFFu, "%s: SRR0 or vrvalid changed", c[k].what);
        CHECK(A32(0x80 + 48) == in[3][0], "%s: v3 changed", c[k].what);
        if (!c[k].key || !c[k].user || !c[k].feat)
            CHECK(cold_area_calls == 0, "%s: the saved context was looked at", c[k].what);
        for (q = 0; q < XAV_C_COUNT; q++)
            sumc += xav_count[0].cold_refused[q];
        if (c[k].why >= 0)
            CHECK(xav_count[0].cold_refused[c[k].why] == 1 && sumc == 1, "%s: cold reason not counted", c[k].what);
        else
            CHECK(sumc == 0, "%s: a cold reason counted", c[k].what);
    }
    xav_cold_enabled = 0;
    sim_cold_area = 0;
}

/* ----------------------------------------------------------- 6. the thread's offsets (d26) */
static unsigned int enc_lwz(unsigned int rd, unsigned int d, unsigned int ra)
{
    return (32u << 26) | (rd << 21) | (ra << 16) | (d & 0xFFFFu);
}

static unsigned int enc_mfspr(unsigned int rd, unsigned int spr)
{
    return (31u << 26) | (rd << 21) | ((spr & 31u) << 16) | ((spr >> 5) << 11) | (339u << 1);
}

/* vec_switch's first 24 words with the given ACT_PER_PROC, pcb and curctx; others are fillers. */
static void make_vs(unsigned int *w, unsigned int pp, unsigned int pcb, unsigned int cc)
{
    unsigned int i;

    for (i = 0; i < 24; i++)
        w[i] = 0x60000000u;                     /* nop */
    w[0]  = enc_mfspr(17, 273);                 /* mfsprg r17,1 */
    w[1]  = enc_lwz(26, pp, 17);
    w[2]  = 0x7E6000A6u;                        /* mfmsr r19 */
    w[5]  = enc_lwz(22, 0x34, 26);
    w[8]  = enc_lwz(27, pcb, 17);
    w[9]  = enc_lwz(29, cc, 17);
    w[10] = 0xA21A0000u;                        /* lhz r16,0(r26) */
    w[14] = enc_lwz(18, 0x18, 22);
    w[16] = enc_lwz(30, 0x10, 22);
}

static void expect_none(const unsigned int *w, const char *what)
{
    unsigned int pp = 0xAAAA, cc = 0xBBBB;

    CHECK(xav_find_thread_offsets(w, &pp, &cc) == 0 && pp == 0xAAAA && cc == 0xBBBB, "offsets: %s accepted", what);
}

static void test_thread_offsets(void)
{
    unsigned int w[24], pp = 0, cc = 0;

    CHECK(enc_mfspr(17, 273) == 0x7E3142A6u, "encoder: mfspr r17,sprg1");
    make_vs(w, 0x200, 0x1A8, 0x1B0);
    CHECK(xav_find_thread_offsets(w, &pp, &cc) == 1 && pp == 0x200 && cc == 0x1B0, "offsets: Tiger %x %x", pp, cc);
    make_vs(w, 0x240, 0x1E8, 0x1F0);
    CHECK(xav_find_thread_offsets(w, &pp, &cc) == 1 && pp == 0x240 && cc == 0x1F0, "offsets: Leopard %x %x", pp, cc);

    make_vs(w, 0x240, 0x1E8, 0x1F0); w[0] = 0x60000000u;            expect_none(w, "no mfsprg r17,1 first");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[0] = enc_mfspr(17, 272);     expect_none(w, "sprg0 instead of sprg1");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[1] = 0x60000000u;            expect_none(w, "no per_proc load");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[1] = enc_lwz(25, 0x240, 17); expect_none(w, "per_proc into r25");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[3] = enc_lwz(26, 0x240, 17); expect_none(w, "two per_proc loads");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[5] = enc_lwz(22, 0x38, 26);  expect_none(w, "VMXowner at 0x38");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[5] = 0x60000000u; w[3] = enc_lwz(22, 0x34, 26); w[1] = 0x60000000u; w[4] = enc_lwz(26, 0x240, 17);
                                                                    expect_none(w, "VMXowner before per_proc");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[9] = 0x60000000u; w[11] = enc_lwz(29, 0x1F0, 17);
                                                                    expect_none(w, "curctx not next to pcb");
    make_vs(w, 0x240, 0x1E8, 0x1F4);                                expect_none(w, "curctx not pcb + 8");
    make_vs(w, 0x244, 0x1E8, 0x1F0);                                expect_none(w, "per_proc not pcb + 0x58");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[14] = enc_lwz(18, 0x1C, 22); expect_none(w, "VMXcpu at 0x1C");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[16] = enc_lwz(30, 0x14, 22); expect_none(w, "VMXsave at 0x14");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[20] = enc_lwz(18, 0x18, 22); expect_none(w, "two VMXcpu loads");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[23] = enc_lwz(27, 0x1E8, 17); expect_none(w, "two pcb loads");
    make_vs(w, 0x8240, 0x81E8, 0x81F0);                             expect_none(w, "negative displacements");
    make_vs(w, 0x240, 0x1E8, 0x1F0); w[14] = 0x60000000u; w[23] = 0x60000000u;
                                                                    expect_none(w, "VMXcpu missing");
}

/* otool -t output of vec_switch: "address w w w w" lines; the first 24 words are used. */
static int offsets_from_file(const char *path)
{
    FILE *f = fopen(path, "r");
    unsigned int w[24], n = 0, pp = 0, cc = 0, a, v[4];
    char line[256];
    int k, r;

    if (f == NULL) {
        printf("cannot open %s\n", path);
        return 2;
    }
    while ((n < 24) && fgets(line, sizeof line, f)) {
        k = sscanf(line, "%x %x %x %x %x", &a, &v[0], &v[1], &v[2], &v[3]);
        for (r = 1; (r < k) && (n < 24); r++)
            w[n++] = v[r - 1];
    }
    fclose(f);
    if (n < 24) {
        printf("%s: %u words, 24 needed\n", path, n);
        return 2;
    }
    r = xav_find_thread_offsets(w, &pp, &cc);
    printf("%s: found %d, per_proc 0x%X, curctx 0x%X\n", path, r, pp, cc);
    return r ? 0 : 1;
}

int main(int argc, char **argv)
{
    struct xav_counters sum;

    if (argc > 1)
        return offsets_from_file(argv[1]);
    test_thread_offsets();
    test_decide();
    test_hook();
    test_other_traps();
    xav_sum_counters(&sum);
    CHECK(sum.refused[XAV_R_NOT_MINE] == 1, "sum of counters");
    test_ints_on();
    xav_sum_counters(&sum);
    CHECK(sum.refused[XAV_R_INTS_ON] == 1 && sum.program == 2, "sum of counters with EE");
    test_cold_pick();
    test_cold_forms();
    test_cold_empty();
    test_cold_refused();
    xav_cold_enabled = 1;           /* the live path is the same with the key on */
    test_hook();
    xav_cold_enabled = 0;
    xav_sum_counters(&sum);
    CHECK(sum.emulated_cold == 0, "sum: cold counted on the live path");
    printf("%s: %d failures\n", failures ? "XAV TEST FAIL" : "XAV TEST PASS", failures);
    return failures ? 1 : 0;
}
