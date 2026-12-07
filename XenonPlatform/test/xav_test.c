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
 *      savearea or the MSR is touched (0.0.5d9).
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
                                     "no vec", "case B", "not mine", "mismatch", "ints on" };

/* ----------------------------------------------------------------------- 1. the refusals alone */
static void test_decide(void)
{
    struct xav_trap base = { 0x1C, 0x02081030u, 1, 0, 0, 0, 1 }, t;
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

int main(void)
{
    struct xav_counters sum;

    test_decide();
    test_hook();
    test_other_traps();
    xav_sum_counters(&sum);
    CHECK(sum.refused[XAV_R_NOT_MINE] == 1, "sum of counters");
    test_ints_on();
    xav_sum_counters(&sum);
    CHECK(sum.refused[XAV_R_INTS_ON] == 1 && sum.program == 2, "sum of counters with EE");
    printf("%s: %d failures\n", failures ? "XAV TEST FAIL" : "XAV TEST PASS", failures);
    return failures ? 1 : 0;
}
