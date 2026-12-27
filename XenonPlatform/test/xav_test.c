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
 *      on the same values, the unit untouched, under the context's lock and nothing else in the
 *      kernel's memory changed; registers not valid in vrvalid AND VRSAVE read as 0x7FFFDEAD; every
 *      refusal (key off, kernel, no pfAltivec, a word not among the 22, no context, live here, no
 *      area, another level, a processor number the table cannot hold, the lock never free) stays
 *      "no vec" with the kernel's memory, the lock word included, untouched.
 *   6. xav_find_thread_offsets() (0.0.5d26): vec_switch's first words as Tiger and Leopard 10.5.8
 *      have them (encoded here from the instruction formats) give 0x200/0x1B0 and 0x240/0x1F0;
 *      each changed, missing or doubled word gives 0 and leaves the outputs alone.
 *      With a file argument (otool -t output of vec_switch, the address then 4 words a line), it
 *      prints what the function finds in those words instead, for a check against a real kernel.
 *   7. more than one processor (altivec/mp-cold-fix; the states of altivec/LOG.md, "the cold path on
 *      more than one processor"): states A, C and D on three simulated processors: VMXcpu claimed,
 *      the old processor's VMX_owner cleared only if it named the context, every other word of the
 *      kernel's memory unchanged, v3 written before the lock is let go; another processor holding
 *      the lock when the hook comes and, while the hook waits, pushing a save, taking the area,
 *      changing its level or making the context its own: the hook reads it all again; a try lost
 *      at the last moment; a lock never let go (refused, the holder's lock left alone). Then a
 *      round trip through Tiger's code as read (save on leaving 0, cold trap on 1, back on 0:
 *      chkfac must not enable 0's stale unit, vec_switch loads the result) and toss_live_vec after
 *      it (no processor left naming the context).
 *   8. xav_find_sync(): vec_switch's and toss_live_vec's words as both kernels have them give the
 *      table; each changed, missing, doubled or misplaced word, or another symbol, gives 0.
 *      With --sync <symbol>, otool -t lines on stdin (6 of vec_switch, then 12 of toss_live_vec)
 *      are checked instead, against a real kernel.
 *   9. two threads, the lock for real: the hook against a second thread doing what vec_switch does
 *      to the context under its lock; every pass of the second thread must find all of the hook's
 *      work or none of it. On the G5 with the hook's own lwarx/stwcx. words, elsewhere with C11
 *      atomics. --rounds <n> sets the second thread's passes (100000).
 *  10. the forms and the parts of the time (0.0.5d32): every emulated word, warm or cold, counts once
 *      under av_emu_name()'s pointer; xav_sum_forms() merges three processors by name, sends what
 *      does not fit max and every form_other to *other; ticks_cold holds the cold words' ticks only;
 *      with XenonAltiVecStageTicks the warm parts (decide, save, emu, back) or the cold parts (take,
 *      emu) add up to ticks exactly and the others stay 0; with it off every part stays 0.
 *   cc -std=c99 -Wall -W -pthread ... as above (-pthread for 9).
 * Exit 0 when all pass.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "av_emu.h"
#if defined(__ppc__)
#define XAV_SYNC_PRIMITIVES             /* test 9 on the G5: the hook's own lwarx/stwcx. words */
#endif
#include "xenon_av_hook.h"

extern struct xav_counters xav_count[XAV_MAX_CPUS];

/* ----------------------------------------------------------------------------- the simulation */
static unsigned int  unit_vr[32][4], unit_vscr, sim_sprg2, sim_msr, sim_owner, sim_kword;
static int           vec_was_on_at_access = 1;
static int           unit_touches;

unsigned int xav_hw_sprg2(void) { return sim_sprg2; }
unsigned int xav_hw_msr(void) { return sim_msr; }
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
int xav_hw_owner(volatile unsigned char *pp) { (void) pp; return (int) sim_owner; }
unsigned int xav_hw_kernel_word(unsigned int addr) { (void) addr; return sim_kword; }

/*
 * The kernel's memory for the cold case, at 32-bit addresses from SIM_BASE (the hook keeps kernel
 * addresses in 32 bits, as the kernel has them): the per_proc table (16 bytes an entry, ppe_vaddr at
 * +0xC; entries 3 to 7 empty), a per_proc for each of three processors (spcFlags +0x14, VMX_owner
 * +0x34), the thread's facility_context (VMXsave +0x10, VMXlevel +0x14, VMXcpu +0x18, VMXsync
 * +0x1C), another thread's, and two saved vector areas (SAVprev +0x04, SAVlevel +0x18).
 */
#define SIM_BASE    0x00100000u
#define SIM_SIZE    0x1000u
#define SIM_PPT     (SIM_BASE + 0x000u)
#define SIM_PP(n)   (SIM_BASE + 0x100u + 0x80u * (n))
#define SIM_CPUS    3
#define SIM_CTX     (SIM_BASE + 0x280u)
#define SIM_OTHER   (SIM_BASE + 0x2C0u)
#define SIM_AREA    (SIM_BASE + 0x400u)
#define SIM_AREA2   (SIM_BASE + 0x900u)
#define OWNER(n)    (SIM_PP(n) + 0x34u)
#define VMXSAVE     (SIM_CTX + 0x10u)
#define VMXLEVEL    (SIM_CTX + 0x14u)
#define VMXCPU      (SIM_CTX + 0x18u)
#define VMXSYNC     (SIM_CTX + 0x1Cu)
#define VR(area, n, k) ((area) + 0x80u + 16u * (n) + 4u * (k))
#define VRVALID(area)  ((area) + 0x7Cu)
static unsigned char sim_raw[SIM_SIZE + 16];
#define SIM_MEM     ((unsigned char *) (((unsigned long) sim_raw + 15) & ~15UL))
static unsigned char sim_before[SIM_SIZE];
static unsigned int  sim_cpu, sim_ctx;
static int           sim_errors;                /* an address outside, or the lock misused */

volatile unsigned char *xav_hw_ptr(unsigned int a)
{
    static unsigned char junk[0x400];

    if ((a < SIM_BASE) || (a + 4 > SIM_BASE + SIM_SIZE)) {
        sim_errors++;
        printf("  (an access at 0x%08X, outside the simulated memory)\n", a);
        return junk;
    }
    return SIM_MEM + (a - SIM_BASE);
}
#define M32(a) (*(volatile unsigned int *) xav_hw_ptr(a))
unsigned int xav_hw_r32(unsigned int a) { return M32(a); }
unsigned int xav_hw_curctx(void) { return sim_ctx; }
volatile unsigned char *xav_hw_per_proc(void) { return xav_hw_ptr(SIM_PP(sim_cpu)); }
unsigned int xav_hw_cpu(volatile unsigned char *pp) { (void) pp; return sim_cpu; }

/*
 * The lock. One thread: another processor may hold VMXsync when the hook comes (the word is 1) and
 * lets it go at sim_release_at on the timebase, after doing sim_action (its save, a pop, ...); a
 * try may lose to another processor taking it at that moment (sim_steal). Test 9, two threads:
 * the real thing (sim_real), the hook's own words on the G5, C11 atomics elsewhere.
 */
static int                sim_real;
static unsigned long long sim_tb, sim_release_at;
static void             (*sim_action)(void);
static int                sim_steal, sync_tries, sync_releases;
static unsigned int       v3_at_release[4];     /* the written area's v3 when the lock was let go */
static unsigned int       sim_target;           /* the area the hook should write */

#if defined(__ppc__)
#define REAL_KIND "lwarx/stwcx. (xenon_av_hook.h, as in the kernel)"
static int  real_try(volatile unsigned int *w) { return xav_sync_try(w); }
static void real_release(volatile unsigned int *w) { xav_sync_release(w); }
static void real_claim(volatile unsigned int *w, unsigned int v) { xav_sync_claim(w, v); }
static int  real_clear(volatile unsigned int *w, unsigned int c) { return xav_sync_owner_clear(w, c); }
#else
#define REAL_KIND "C11 atomics (not the PowerPC words; those run on the G5)"
static int  real_try(volatile unsigned int *w)
{ unsigned int z = 0; return __atomic_compare_exchange_n((unsigned int *) w, &z, 1u, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED); }
static void real_release(volatile unsigned int *w) { __atomic_store_n((unsigned int *) w, 0u, __ATOMIC_RELEASE); }
static void real_claim(volatile unsigned int *w, unsigned int v) { __atomic_store_n((unsigned int *) w, v, __ATOMIC_RELEASE); }
static int  real_clear(volatile unsigned int *w, unsigned int c)
{ unsigned int e = c; return __atomic_compare_exchange_n((unsigned int *) w, &e, 0u, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED); }
#endif

unsigned long long xav_hw_timebase(void)
{
    sim_tb += 7;
    if (sim_release_at && (sim_tb >= sim_release_at)) {
        sim_release_at = 0;
        if (sim_action)
            sim_action();
        M32(VMXSYNC) = 0;                       /* the other processor lets go */
    }
    return sim_tb;
}

int xav_hw_sync_try(unsigned int a)
{
    volatile unsigned int *w = (volatile unsigned int *) xav_hw_ptr(a);

    if (a != sim_ctx + 0x1Cu)
        sim_errors++;                           /* only the thread's own context's lock */
    sync_tries++;
    if (sim_real)
        return real_try(w);
    if (sim_steal > 0) {                        /* another processor takes it right now */
        sim_steal--;
        *w = 1;
        sim_release_at = sim_tb + 70;
        return 0;
    }
    if (*w != 0)
        return 0;
    *w = 1;
    return 1;
}

void xav_hw_sync_release(unsigned int a)
{
    volatile unsigned int *w = (volatile unsigned int *) xav_hw_ptr(a);
    unsigned int k;

    if ((a != sim_ctx + 0x1Cu) || (*w != 1))
        sim_errors++;                           /* not the lock the hook holds */
    sync_releases++;
    if (sim_real) {
        real_release(w);
        return;
    }
    if (sim_target)
        for (k = 0; k < 4; k++)
            v3_at_release[k] = M32(VR(sim_target, 3, k));
    *w = 0;
}

void xav_hw_claim(unsigned int a, unsigned int cpu)
{
    if ((a != sim_ctx + 0x18u) || (M32(sim_ctx + 0x1Cu) != 1))
        sim_errors++;                           /* only VMXcpu, only under the lock */
    if (sim_real)
        real_claim((volatile unsigned int *) xav_hw_ptr(a), cpu);
    else
        M32(a) = cpu;
}

int xav_hw_owner_clear(unsigned int a, unsigned int ctx)
{
    if (M32(sim_ctx + 0x1Cu) != 1)
        sim_errors++;
    if (sim_real)
        return real_clear((volatile unsigned int *) xav_hw_ptr(a), ctx);
    if (M32(a) != ctx)
        return 0;
    M32(a) = 0;
    return 1;
}

/*
 * State A unless changed: the thread on processor `cpu`, its context last live on `ctx_cpu`, each
 * processor's VMX_owner another thread's context (or, with `d`, ctx_cpu's still this one: state D),
 * the top VMXsave area at the trap's level 0, the lock free.
 */
static void sim_state(unsigned int cpu, unsigned int ctx_cpu, int d)
{
    unsigned int n;

    memset(SIM_MEM, 0, SIM_SIZE);
    for (n = 0; n < SIM_CPUS; n++) {
        M32(SIM_PPT + 16 * n + 0xC) = SIM_PP(n);
        M32(OWNER(n)) = SIM_OTHER;
    }
    M32(VMXSAVE)  = SIM_AREA;
    M32(VMXLEVEL) = 0;
    M32(VMXCPU)   = ctx_cpu;
    if (d)
        M32(OWNER(ctx_cpu)) = SIM_CTX;
    sim_cpu = cpu;
    sim_ctx = SIM_CTX;
    xav_per_proc_table = SIM_PPT;
    sim_release_at = 0;
    sim_action = 0;
    sim_steal = 0;
    sim_errors = 0;
    sim_target = SIM_AREA;
    sync_tries = sync_releases = 0;
    memset(v3_at_release, 0, sizeof v3_at_release);
}

/* 1 if the hook changed no word of the simulated memory but the n given; names the others */
static int sim_only(const unsigned int *allowed, unsigned int n, const char *what)
{
    unsigned int a, k;
    int ok = 1;

    for (a = SIM_BASE; a < SIM_BASE + SIM_SIZE; a += 4) {
        if (M32(a) == *(unsigned int *) (sim_before + (a - SIM_BASE)))
            continue;
        for (k = 0; (k < n) && (allowed[k] != a); k++)
            ;
        if (k == n) {
            printf("  %s: +0x%03X changed\n", what, a - SIM_BASE);
            ok = 0;
        }
    }
    return ok;
}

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
/* 10: one emulated word on processor 0, warm or cold: its form once, the ticks and the parts */
static void check_one_word(unsigned int word, int cold, const char *what)
{
    const struct xav_counters *c = &xav_count[0];
    unsigned long long parts = 0, other = 0;
    unsigned int s;

    CHECK(c->form_name[0] == av_emu_name(word) && c->form_count[0] == 1 && c->form_name[1] == 0 &&
          c->form_other == 0, "%s 0x%08X: the form not counted once", what, word);
    CHECK(c->ticks > 0 && c->ticks_cold == (cold ? c->ticks : 0), "%s 0x%08X: ticks_cold", what, word);
    for (s = 0; s < XAV_S_COUNT; s++) {
        int mine = cold ? (s == XAV_S_COLD_TAKE || s == XAV_S_COLD_EMU) : (s <= XAV_S_BACK);
        if (mine)
            parts += c->stage[s];
        else
            other += c->stage[s];
        if (xav_stage_enabled && mine)
            CHECK(c->stage[s] > 0, "%s 0x%08X: part %u is 0", what, word, s);
    }
    if (xav_stage_enabled)
        CHECK(parts == c->ticks && other == 0, "%s 0x%08X: parts %llu other %llu ticks %llu", what, word,
              parts, other, c->ticks);
    else
        CHECK(parts == 0 && other == 0, "%s 0x%08X: parts counted with the key off", what, word);
}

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
    check_one_word(word, 0, "warm");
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
#define AREA ((unsigned char *) xav_hw_ptr(SIM_AREA))
#define A32(off) (*(unsigned int *) (AREA + (off)))
static unsigned int lcg = 12345;
static unsigned int rnd(void) { lcg = lcg * 1103515245u + 12345u; return (lcg >> 1) ^ (lcg << 15); }

static void test_cold_pick(void)
{
    unsigned int why;

#define PICK(want, w, ...) do { why = 99; CHECK(xav_cold_pick(__VA_ARGS__, &why) == (want) && \
        ((want) != 0 || why == (w)), "pick: %s (why %u)", #w, why); } while (0)
    PICK(0x3000, 99, 0x1000, 0x2000, 0, 0, 0x3000, 0x4000, 0x4000);                 /* state A */
    PICK(0, XAV_C_NO_CONTEXT, 0, 0x2000, 0, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_LIVE_HERE, 0x1000, 0x1000, 0, 0, 0x3000, 0x4000, 0x4000);         /* state B */
    PICK(0, XAV_C_LIVE_HERE, 0x1000, 0x1000, 1, 0, 0x3000, 0x4000, 0x4000);
    PICK(0x3000, 99, 0x1000, 0x2000, 1, 0, 0x3000, 0x4000, 0x4000);                 /* C, D: the caller claims */
    PICK(0x3000, 99, 0x1000, 0x2000, 7, 0, 0x3000, 0x4000, 0x4000);                 /* the table's last entry */
    PICK(0, XAV_C_BAD_CPU, 0x1000, 0x2000, 8, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_BAD_CPU, 0x1000, 0x2000, 0xFFFFFFFFu, 0, 0x3000, 0x4000, 0x4000);
    PICK(0, XAV_C_NO_SAVE, 0x1000, 0x2000, 0, 0, 0, 0, 0x4000);                     /* state F */
    PICK(0, XAV_C_NO_SAVE, 0x1000, 0x2000, 8, 0, 0, 0, 0x4000);
    PICK(0, XAV_C_LEVEL, 0x1000, 0x2000, 0, 0, 0x3000, 0x5000, 0x4000);
    PICK(0, XAV_C_LEVEL, 0x1000, 0x2000, 1, 0, 0x3000, 0x5000, 0x4000);
    PICK(0x3000, 99, 0x1000, 0, 0, 0, 0x3000, 0, 0);                                /* no owner, level 0 */
    CHECK(why == 99, "pick: why written on the good case");
}

/* an area's registers from in[] and its vrvalid; SAVlevel stays as sim_state left it */
static void fill_area(unsigned int area, unsigned int in[32][4], unsigned int vrvalid)
{
    unsigned int n, k;

    for (n = 0; n < 32; n++)
        for (k = 0; k < 4; k++)
            M32(VR(area, n, k)) = in[n][k];
    M32(VRVALID(area)) = vrvalid;
}

/* a user-mode program trap with VEC off on the simulated state as it stands; returns the hook's result */
static int trap_now(unsigned int word, unsigned int vscr, unsigned int vrsave, int key, int user, int feat)
{
    memset(save, 0, sizeof save);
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
    xav_cold_enabled = key ? 1 : 0;
    unit_touches = 0;
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    memcpy(sim_before, SIM_MEM, SIM_SIZE);
    return xenon_av_hook(0x1C, save, 0, 0);
}

/* one cold trap: the area's registers from in[], vrvalid and VRSAVE as given */
static int cold_trap(unsigned int word, unsigned int in[32][4], unsigned int vscr, unsigned int vrvalid,
                     unsigned int vrsave, int key, int user, int feat)
{
    fill_area(SIM_AREA, in, vrvalid);
    return trap_now(word, vscr, vrsave, key, user, feat);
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
            unsigned int allowed[5];
            int r;

            for (n = 0; n < 32; n++)
                for (i = 0; i < 4; i++)
                    in[n][i] = (set == 3) ? ((rnd() & 1) ? 0x7FFF7FFFu : 0x80008000u) ^ (rnd() & 0x00FF00FFu) : rnd();
            memcpy(want.vr, in, sizeof want.vr);
            want.vscr = vscr;
            CHECK(av_emu(words[k], &want) == AV_EMU_DONE, "av_emu takes %s", names[k]);

            sim_state(0, 0, 0);
            r = cold_trap(words[k], in, vscr, 0xFFFFFFFFu, 0xFFFFFFFFu, 1, 1, 1);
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
            /* state A: under the lock, no claim, nothing else in the kernel's memory */
            for (i = 0; i < 4; i++)
                allowed[i] = VR(SIM_AREA, 3, i);
            allowed[4] = VRVALID(SIM_AREA);
            CHECK(sim_only(allowed, 5, names[k]), "cold %s: other kernel memory changed", names[k]);
            CHECK(sync_tries == 1 && sync_releases == 1 && M32(VMXSYNC) == 0, "cold %s: the lock", names[k]);
            CHECK(memcmp(v3_at_release, want.vr[3], 16) == 0, "cold %s: v3 written after the release", names[k]);
            CHECK(xav_count[0].cold_claimed == 0 && xav_count[0].cold_lock_waits == 0 && sim_errors == 0,
                  "cold %s: claimed, waited or misused", names[k]);
            check_one_word(words[k], 1, "cold");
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
        sim_state(0, 0, 0);
        if (which == 1)
            r = cold_trap(w, in, 0x00010000u, 0xFFFFFFFFu, vm, 1, 1, 1);   /* VRSAVE lacks v5 */
        else
            r = cold_trap(w, in, 0x00010000u, vm, 0xFFFFFFFFu, 1, 1, 1);   /* vrvalid lacks it */
        CHECK(r == 0, "empty %d: hook returns %d", which, r);
        for (i = 0; i < 4; i++)
            CHECK(A32(0x80 + 48 + 4 * i) == want.vr[3][i], "empty %d: v3[%u] %08X want %08X", which, i,
                  A32(0x80 + 48 + 4 * i), want.vr[3][i]);
        CHECK(A32(0x7C) & (0x80000000u >> 3), "empty %d: v3's vrvalid bit", which);
        CHECK(S32(0x1CC) == want.vscr, "empty %d: VSCR", which);
    }
}

/*
 * Every refusal stays "no vec", with the kernel's memory (the lock word included), the savearea's
 * SRR0 and the unit untouched; the lock is never tried where the context is not looked at.
 */
enum { S_A, S_NO_CTX, S_LIVE, S_NO_SAVE, S_LEVEL, S_BAD_CPU, S_BUSY };

static void test_cold_refused(void)
{
    static unsigned int in[32][4];
    unsigned int w = va(3, 4, 5, 6, 41), n, i;
    struct { const char *what; unsigned int word; int key, user, feat; int state; int why; int tried; } c[] = {
        { "key off",          0, 0, 1, 1, S_A,       -1,                 0 },
        { "kernel mode",      0, 1, 0, 1, S_A,       -1,                 0 },
        { "no pfAltivec",     0, 1, 1, 0, S_A,       XAV_C_NO_FEATURE,   0 },
        { "not among the 22", 0x10632000u /* vaddubm v3,v3,v4: native */, 1, 1, 1, S_A, -1, 0 },
        { "no context (G)",   0, 1, 1, 1, S_NO_CTX,  XAV_C_NO_CONTEXT,   0 },
        { "live here (B)",    0, 1, 1, 1, S_LIVE,    XAV_C_LIVE_HERE,    1 },
        { "no save (F)",      0, 1, 1, 1, S_NO_SAVE, XAV_C_NO_SAVE,      1 },
        { "level (F)",        0, 1, 1, 1, S_LEVEL,   XAV_C_LEVEL,        1 },
        { "bad cpu",          0, 1, 1, 1, S_BAD_CPU, XAV_C_BAD_CPU,      1 },
        { "lock never free",  0, 1, 1, 1, S_BUSY,    XAV_C_LOCK_BUSY,    1 },
    };
    unsigned int k;
    int r;

    for (n = 0; n < 32; n++)
        for (i = 0; i < 4; i++)
            in[n][i] = rnd();
    for (k = 0; k < sizeof c / sizeof c[0]; k++) {
        unsigned int q, sumc = 0;

        sim_state(0, 0, 0);
        switch (c[k].state) {
        case S_NO_CTX:  sim_ctx = 0; break;
        case S_LIVE:    M32(OWNER(0)) = SIM_CTX; M32(VMXLEVEL) = 0x4000; break;
        case S_NO_SAVE: M32(VMXSAVE) = 0; break;
        case S_LEVEL:   M32(SIM_AREA + 0x18) = 0x4000; break;
        case S_BAD_CPU: M32(VMXCPU) = 9; break;
        case S_BUSY:    M32(VMXSYNC) = 1; break;        /* held elsewhere, never let go */
        }
        r = cold_trap(c[k].word ? c[k].word : w, in, 0x00010000u, 0xFFFFFFFFu, 0xFFFFFFFFu, c[k].key,
                      c[k].user, c[k].feat);
        CHECK(r == 5, "%s: hook returns %d", c[k].what, r);
        CHECK(xav_count[0].refused[XAV_R_NO_VEC] == 1, "%s: not counted as no vec", c[k].what);
        CHECK(xav_count[0].emulated_cold == 0 && xav_count[0].emulated_user == 0, "%s: emulated", c[k].what);
        CHECK(unit_touches == 0, "%s: unit touched", c[k].what);
        CHECK(S32(0x184) == 0x00012340u, "%s: SRR0 changed", c[k].what);
        CHECK(sim_only(0, 0, c[k].what), "%s: the kernel's memory changed", c[k].what);
        CHECK((sync_tries > 0) == c[k].tried, "%s: the lock tried %d times", c[k].what, sync_tries);
        CHECK(sync_releases == ((c[k].tried && c[k].state != S_BUSY) ? 1 : 0), "%s: %d releases", c[k].what, sync_releases);
        CHECK(sim_errors == 0, "%s: memory or lock misused", c[k].what);
        CHECK(xav_count[0].cold_lock_waits == (c[k].state == S_BUSY ? 1u : 0u), "%s: lock waits", c[k].what);
        for (q = 0; q < XAV_C_COUNT; q++)
            sumc += xav_count[0].cold_refused[q];
        if (c[k].why >= 0)
            CHECK(xav_count[0].cold_refused[c[k].why] == 1 && sumc == 1, "%s: cold reason not counted", c[k].what);
        else
            CHECK(sumc == 0, "%s: a cold reason counted", c[k].what);
    }
    CHECK(xav_count[0].cold_refused[XAV_C_OTHER_CPU] == 0, "OTHER_CPU counted");
    xav_cold_enabled = 0;
    sim_state(0, 0, 0);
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

/* ------------------------------------- 7. more than one processor: the states, the wait, a round trip */
static unsigned int mp_in[32][4], mp_in2[32][4];

static void mp_fill(void)
{
    unsigned int n, k;

    for (n = 0; n < 32; n++)
        for (k = 0; k < 4; k++) {
            mp_in[n][k]  = rnd();
            mp_in2[n][k] = rnd();
        }
    fill_area(SIM_AREA, mp_in, 0xFFFFFFFFu);
    fill_area(SIM_AREA2, mp_in2, 0xFFFFFFFFu);
    M32(SIM_AREA2 + 0x04) = SIM_AREA;           /* SAVprev: a save pushed on top of the first */
}

/* what vmsumshs v3,v4,v5,v6 gives on an area's registers */
static void mp_want(unsigned int in[32][4], unsigned int out[4])
{
    struct av_vstate st;

    memcpy(st.vr, in, sizeof st.vr);
    st.vscr = 0x00010000u;
    av_emu(va(3, 4, 5, 6, 41), &st);
    memcpy(out, st.vr[3], 16);
}

/* the other processor's part while the hook waits */
static void act_push(void)   { M32(VMXSAVE) = SIM_AREA2; }                         /* vec_save pushed a new area */
static void act_pop(void)    { M32(VMXSAVE) = 0; }                                 /* the area was taken away */
static void act_level(void)  { M32(SIM_AREA + 0x18) = 0x4000; }                    /* now another level's */
static void act_own(void)    { M32(VMXCPU) = 0; M32(OWNER(0)) = SIM_CTX; }         /* made its own on 0 */

/*
 * One cold trap of vmsumshs v3,v4,v5,v6 on processor `cpu` with the state set up by the caller.
 * `area` is the area v3 must go to (0: refused with `why`); `claim` and `clear` what the hook must
 * have done (VMXcpu set to cpu; `from`'s VMX_owner cleared). Checks every word of the kernel's
 * memory: nothing else may change but what the other processor's part (`extra`) changed.
 */
static void mp_case(const char *what, unsigned int area, int why, int claim, int clear, unsigned int from,
                    int waited, const unsigned int *extra, unsigned int n_extra)
{
    unsigned int allowed[16], n = 0, want[4], k, cpu = sim_cpu;
    struct xav_counters *c = &xav_count[cpu];
    int r;

    sim_target = area;
    r = trap_now(va(3, 4, 5, 6, 41), 0x00010000u, 0xFFFFFFFFu, 1, 1, 1);
    for (k = 0; k < n_extra; k++)
        allowed[n++] = extra[k];
    if (area) {
        mp_want(area == SIM_AREA2 ? mp_in2 : mp_in, want);
        CHECK(r == 0, "%s: hook returns %d", what, r);
        CHECK(memcmp((const void *) xav_hw_ptr(VR(area, 3, 0)), want, 16) == 0, "%s: v3 not in the right area", what);
        CHECK(memcmp(v3_at_release, want, 16) == 0, "%s: v3 not written before the release", what);
        CHECK(c->emulated_cold == 1, "%s: not counted on processor %u", what, cpu);
        for (k = 0; k < 4; k++)
            allowed[n++] = VR(area, 3, k);
    } else {
        CHECK(r == 5, "%s: hook returns %d", what, r);
        CHECK(c->cold_refused[why] == 1 && c->emulated_cold == 0, "%s: refusal %d not counted", what, why);
    }
    if (claim) {
        CHECK(M32(VMXCPU) == cpu, "%s: VMXcpu %u, not claimed for %u", what, M32(VMXCPU), cpu);
        allowed[n++] = VMXCPU;
    }
    if (clear) {
        CHECK(M32(OWNER(from)) == 0, "%s: processor %u still names the context", what, from);
        allowed[n++] = OWNER(from);
    }
    CHECK(c->cold_claimed == (unsigned int) claim && c->cold_owner_cleared == (unsigned int) clear,
          "%s: claimed %u cleared %u", what, c->cold_claimed, c->cold_owner_cleared);
    CHECK(c->cold_lock_waits == (unsigned int) waited, "%s: lock waits %u", what, c->cold_lock_waits);
    CHECK(sim_only(allowed, n, what), "%s: other kernel memory changed", what);
    CHECK(M32(VMXSYNC) == 0 || why == XAV_C_LOCK_BUSY, "%s: the lock left taken", what);
    CHECK(sim_errors == 0, "%s: memory or lock misused", what);
    for (k = 0; k < SIM_CPUS; k++)          /* no processor but the one VMXcpu names may name the context */
        if (M32(OWNER(k)) == SIM_CTX)
            CHECK(M32(VMXCPU) == k, "%s: processor %u names the context, VMXcpu is %u", what, k, M32(VMXCPU));
}

static void test_mp_states(void)
{
    unsigned int e[2];

    /* states A, C, D after a move, on the processors the test has */
    sim_state(0, 0, 0); mp_fill(); mp_case("A on 0", SIM_AREA, -1, 0, 0, 0, 0, 0, 0);
    sim_state(2, 2, 0); mp_fill(); mp_case("A on 2", SIM_AREA, -1, 0, 0, 0, 0, 0, 0);
    sim_state(1, 0, 0); mp_fill(); mp_case("C: from 0 to 1", SIM_AREA, -1, 1, 0, 0, 0, 0, 0);
    CHECK(M32(OWNER(0)) == SIM_OTHER, "C: 0's owner (another thread's) was changed");
    sim_state(1, 0, 1); mp_fill(); mp_case("D: from 0 to 1", SIM_AREA, -1, 1, 1, 0, 0, 0, 0);
    sim_state(0, 2, 1); mp_fill(); mp_case("D: from 2 to 0", SIM_AREA, -1, 1, 1, 2, 0, 0, 0);
    sim_state(1, 5, 0); mp_fill(); mp_case("C: from 5, not in the table", SIM_AREA, -1, 1, 0, 0, 0, 0, 0);
    sim_state(1, 0, 0); mp_fill(); M32(VMXCPU) = 8;
    mp_case("VMXcpu 8", 0, XAV_C_BAD_CPU, 0, 0, 0, 0, 0, 0);

    /* another processor holds the lock when the hook comes: the hook waits, then reads it all again */
    e[0] = VMXSYNC; e[1] = VMXSAVE;
    sim_state(1, 0, 1); mp_fill(); M32(VMXSYNC) = 1; sim_action = act_push; sim_release_at = sim_tb + 700;
    mp_case("D, a save pushed while waiting", SIM_AREA2, -1, 1, 1, 0, 1, e, 2);
    CHECK(M32(VMXSAVE) == SIM_AREA2, "a save pushed while waiting: VMXsave");
    sim_state(1, 0, 1); mp_fill(); M32(VMXSYNC) = 1; sim_action = act_pop; sim_release_at = sim_tb + 700;
    mp_case("D, the area taken while waiting", 0, XAV_C_NO_SAVE, 0, 0, 0, 1, e, 2);
    CHECK(M32(OWNER(0)) == SIM_CTX && M32(VMXCPU) == 0, "the area taken while waiting: claimed after a refusal");
    e[1] = SIM_AREA + 0x18;
    sim_state(1, 0, 1); mp_fill(); M32(VMXSYNC) = 1; sim_action = act_level; sim_release_at = sim_tb + 700;
    mp_case("D, another level while waiting", 0, XAV_C_LEVEL, 0, 0, 0, 1, e, 2);
    sim_state(1, 1, 0); mp_fill(); M32(VMXSYNC) = 1; sim_action = act_own; sim_release_at = sim_tb + 700;
    e[1] = VMXCPU;
    mp_case("A, made its own on 0 while waiting", SIM_AREA, -1, 1, 1, 0, 1, e, 1);
    sim_state(1, 0, 1); mp_fill(); sim_steal = 1;
    mp_case("D, a try lost to another processor", SIM_AREA, -1, 1, 1, 0, 1, e, 1);
    sim_state(1, 0, 1); mp_fill(); M32(VMXSYNC) = 1;
    mp_case("D, the lock never free", 0, XAV_C_LOCK_BUSY, 0, 0, 0, 1, 0, 0);
    CHECK(M32(VMXSYNC) == 1 && sync_releases == 0, "the lock never free: let go by the hook");
    sim_state(0, 0, 0);
}

/*
 * Tiger's side, as read in xnu-792.24.17, reduced to what the cold path meets: each processor's
 * unit; the save when a thread leaves a processor with more than one (pcb.c:142-152, vec_save:
 * the area pushed at VMXlevel, VMX_owner kept); chkfac on the way back to user mode (vmxchkena,
 * hw_exception.s:1333-1351: VEC on only if VMX_owner, VMXlevel and VMXcpu all match, and then the
 * unit is trusted and the copy dropped); vec_switch's load (cswtch.s:1508-1561: claim, the old
 * processor's owner cleared, the top area at this level loaded); toss_live_vec (cswtch.s:1724-1741).
 */
static unsigned int tiger_unit[SIM_CPUS][32][4];

static void tiger_live(unsigned int p, unsigned int in[32][4])
{
    memcpy(tiger_unit[p], in, sizeof tiger_unit[p]);
    M32(VMXCPU) = p;
    M32(OWNER(p)) = SIM_CTX;
    M32(VMXLEVEL) = 0;
    M32(VMXSAVE) = 0;
}

static void tiger_switch_out(unsigned int p)
{
    if ((M32(OWNER(p)) == SIM_CTX) && (M32(VMXCPU) == p)) {
        fill_area(SIM_AREA, tiger_unit[p], 0xFFFFFFFFu);
        M32(SIM_AREA + 0x04) = 0;
        M32(SIM_AREA + 0x18) = M32(VMXLEVEL);
        M32(VMXSAVE) = SIM_AREA;
    }
}

/* the thread back in user mode on p reads v3; 1 if VEC was on with p's unit as it stood */
static int tiger_back_on(unsigned int p, unsigned int out[4])
{
    unsigned int old, ppe, top, k;

    if ((M32(OWNER(p)) == SIM_CTX) && (M32(VMXLEVEL) == 0) && (M32(VMXCPU) == p)) {
        M32(VMXSAVE) = 0;
        memcpy(out, tiger_unit[p][3], 16);
        return 1;
    }
    old = M32(VMXCPU);
    M32(VMXCPU) = p;
    ppe = (old < 8) ? M32(SIM_PPT + 16 * old + 0xC) : 0;
    if (ppe && (M32(ppe + 0x34) == SIM_CTX))
        M32(ppe + 0x34) = 0;
    M32(OWNER(p)) = SIM_CTX;
    top = M32(VMXSAVE);
    for (k = 0; k < 4; k++)
        out[k] = (top && (M32(top + 0x18) == 0) && (M32(VRVALID(top)) & (0x80000000u >> 3))) ? M32(VR(top, 3, k))
                                                                                           : 0x7FFFDEADu;
    memcpy(tiger_unit[p][3], out, 16);
    if (top && (M32(top + 0x18) == 0))
        M32(VMXSAVE) = M32(top + 0x04);
    return 0;
}

static void tiger_toss(void)
{
    unsigned int ppe = M32(SIM_PPT + 16 * M32(VMXCPU) + 0xC);

    if (ppe && (M32(ppe + 0x34) == SIM_CTX))
        M32(ppe + 0x34) = 0;
}

static unsigned int tiger_named(void)
{
    unsigned int k, n = 0;

    for (k = 0; k < SIM_CPUS; k++)
        n += (M32(OWNER(k)) == SIM_CTX);
    return n;
}

static void test_round_trip(void)
{
    unsigned int want[4], out[4], d;
    int r;

    for (d = 0; d < 2; d++) {
        const char *what = d ? "D" : "C";

        /* live on 0, left 0 (saved, 0 keeps the owner), on 1 the cold trap, back on 0 */
        sim_state(0, 0, 0);
        mp_fill();
        tiger_live(0, mp_in);
        tiger_switch_out(0);
        if (!d)
            M32(OWNER(0)) = SIM_OTHER;              /* C: another thread used vectors on 0 since */
        mp_want(mp_in, want);
        CHECK(memcmp(tiger_unit[0][3], want, 16) != 0, "%s: the test's v3 already holds the result", what);
        sim_cpu = 1;
        r = trap_now(va(3, 4, 5, 6, 41), 0x00010000u, 0xFFFFFFFFu, 1, 1, 1);
        CHECK(r == 0, "round trip %s: hook returns %d (0.0.5d28: OTHER_CPU, a SIGILL)", what, r);
        CHECK(tiger_named() == 0, "round trip %s: a processor still names the context", what);
        CHECK(tiger_back_on(0, out) == 0, "round trip %s: VEC on with processor 0's stale unit", what);
        CHECK(memcmp(out, want, 16) == 0, "round trip %s: back on 0, v3 is %08X, not the result %08X", what, out[0], want[0]);

        /* the same up to the trap, then the thread ends: toss_live_vec leaves no owner behind */
        sim_state(0, 0, 0);
        mp_fill();
        tiger_live(0, mp_in);
        tiger_switch_out(0);
        if (!d)
            M32(OWNER(0)) = SIM_OTHER;
        sim_cpu = 1;
        r = trap_now(va(3, 4, 5, 6, 41), 0x00010000u, 0xFFFFFFFFu, 1, 1, 1);
        tiger_toss();
        CHECK(r == 0 && tiger_named() == 0, "round trip %s, then toss_live_vec: %u processors name a freed context",
              what, tiger_named());
    }
    sim_state(0, 0, 0);
}

/* ------------------------------------------- 8. the lock and the table from the kernel's words */
static unsigned int enc_d(unsigned int op, unsigned int rt, unsigned int ra, unsigned int d)
{
    return (op << 26) | (rt << 21) | (ra << 16) | (d & 0xFFFFu);
}

/* toss_live_vec's 48 words with the seven at `at` for the table `t`; others are fillers */
static void make_tlv(unsigned int *w, unsigned int at, unsigned int t)
{
    unsigned int i;

    for (i = 0; i < 48; i++)
        w[i] = 0x60000000u;
    w[at]     = enc_lwz(11, 0x18, 3);
    w[at + 1] = enc_d(15, 12, 0, t >> 16);                    /* lis r12,hi */
    w[at + 2] = enc_d(7, 11, 11, 0x10);                       /* mulli r11,r11,0x10 */
    w[at + 3] = enc_d(24, 12, 12, t & 0xFFFFu);               /* ori r12,r12,lo (rS in the rt field) */
    w[at + 4] = enc_d(14, 10, 0, 0x34);                       /* li r10,0x34 */
    w[at + 5] = (31u << 26) | (11u << 21) | (12u << 16) | (11u << 11) | (266u << 1);   /* add r11,r12,r11 */
    w[at + 6] = enc_lwz(11, 0xC, 11);
}

static void expect_no_sync(const unsigned int *vs, const unsigned int *tlv, unsigned int sym, const char *what)
{
    unsigned int t = 0xAAAA;

    CHECK(xav_find_sync(vs, tlv, sym, &t) == 0 && t == 0xAAAA, "sync: %s accepted", what);
}

static void test_find_sync(void)
{
    unsigned int vs[24], tlv[48], t = 0;

    /* the encoders give the words read with otool from both kernels on the G5 */
    CHECK(enc_d(14, 15, 22, 0x1C) == 0x39F6001Cu, "encoder: addi r15,r22,0x1C");
    make_tlv(tlv, 21, 0x00365000u);
    CHECK(tlv[21] == 0x81630018u && tlv[22] == 0x3D800036u && tlv[23] == 0x1D6B0010u && tlv[24] == 0x618C5000u &&
          tlv[25] == 0x39400034u && tlv[26] == 0x7D6C5A14u && tlv[27] == 0x816B000Cu, "encoder: Tiger's seven words");

    make_vs(vs, 0x200, 0x1A8, 0x1B0); vs[12] = 0x39F6001Cu;
    make_tlv(tlv, 21, 0x00365000u);
    CHECK(xav_find_sync(vs, tlv, 0x00365000u, &t) == 1 && t == 0x00365000u, "sync: Tiger 0x%X", t);
    make_vs(vs, 0x240, 0x1E8, 0x1F0); vs[12] = 0x39F6001Cu;
    make_tlv(tlv, 21, 0x0042B000u);
    CHECK(xav_find_sync(vs, tlv, 0x0042B000u, &t) == 1 && t == 0x0042B000u, "sync: Leopard 0x%X", t);
    make_tlv(tlv, 41, 0x0042B000u);
    CHECK(xav_find_sync(vs, tlv, 0x0042B000u, &t) == 1, "sync: the seven at the last place");
    make_tlv(tlv, 0, 0x0042B000u);
    CHECK(xav_find_sync(vs, tlv, 0x0042B000u, &t) == 1, "sync: the seven at the first place");

    make_tlv(tlv, 21, 0x0042B000u);
    vs[12] = 0x60000000u;                       expect_no_sync(vs, tlv, 0x0042B000u, "no la r15,VMXsync(r22)");
    vs[12] = enc_d(14, 15, 22, 0x20);           expect_no_sync(vs, tlv, 0x0042B000u, "VMXsync at 0x20");
    vs[12] = 0x39F6001Cu; vs[20] = 0x39F6001Cu; expect_no_sync(vs, tlv, 0x0042B000u, "two la r15,VMXsync(r22)");
    vs[20] = 0x60000000u;
    CHECK(xav_find_sync(vs, tlv, 0x0042B000u, &t) == 1, "sync: the base case again");
    expect_no_sync(vs, tlv, 0x00365000u, "table not the symbol");
    expect_no_sync(vs, tlv, 0, "no symbol");
    make_tlv(tlv, 21, 0); expect_no_sync(vs, tlv, 0, "table 0");
    make_tlv(tlv, 21, 0x0042B000u); tlv[23] = enc_d(7, 11, 11, 0x20);  expect_no_sync(vs, tlv, 0x0042B000u, "entries of 32");
    make_tlv(tlv, 21, 0x0042B000u); tlv[25] = enc_d(14, 10, 0, 0x38);  expect_no_sync(vs, tlv, 0x0042B000u, "VMXowner at 0x38");
    make_tlv(tlv, 21, 0x0042B000u); tlv[27] = enc_lwz(11, 0x8, 11);    expect_no_sync(vs, tlv, 0x0042B000u, "ppe_vaddr at 0x8");
    make_tlv(tlv, 21, 0x0042B000u); tlv[21] = enc_lwz(11, 0x1C, 3);    expect_no_sync(vs, tlv, 0x0042B000u, "VMXcpu at 0x1C");
    make_tlv(tlv, 21, 0x0042B000u); tlv[24] = 0x60000000u; tlv[30] = enc_d(24, 12, 12, 0xB000);
                                                                       expect_no_sync(vs, tlv, 0x0042B000u, "not seven in a row");
    make_tlv(tlv, 21, 0x0042B000u); memcpy(tlv + 2, tlv + 21, 7 * sizeof tlv[0]);
                                                                       expect_no_sync(vs, tlv, 0x0042B000u, "the seven twice");
    make_tlv(tlv, 21, 0x0042B000u); memmove(tlv + 42, tlv + 21, 6 * sizeof tlv[0]); memset(tlv + 21, 0, 7 * sizeof tlv[0]);
                                                                       expect_no_sync(vs, tlv, 0x0042B000u, "the seven past the end");
}

/* otool -t output on stdin: 6 lines of vec_switch, then 12 of toss_live_vec; the table's symbol given */
static int sync_from_stdin(const char *sym)
{
    unsigned int w[72], n = 0, a, v[4], t = 0, s = (unsigned int) strtoul(sym, 0, 16);
    char line[256];
    int k, r;

    while ((n < 72) && fgets(line, sizeof line, stdin)) {
        k = sscanf(line, "%x %x %x %x %x", &a, &v[0], &v[1], &v[2], &v[3]);
        for (r = 1; (r < k) && (n < 72); r++)
            w[n++] = v[r - 1];
    }
    if (n < 72) {
        printf("stdin: %u words, 72 needed\n", n);
        return 2;
    }
    r = xav_find_sync(w, w + 24, s, &t);
    printf("sync: found %d, PerProcTable 0x%X (symbol 0x%X)\n", r, t, s);
    return r ? 0 : 1;
}

/* ------------------------------------------------- 9. two threads: the lock for real */
/*
 * The hook on "processor 1" (this thread) against "processor 0" (a second thread) doing what
 * vec_switch and vec_save do to the context under its VMXsync: a new generation of registers in
 * the area, v3 marked, VMXcpu 0 and processor 0's VMX_owner the context, as when the thread had
 * gone back to 0 and been saved again. With the lock right, each pass of the second thread finds
 * either all of the hook's work for the last generation or none of it: VMXcpu 1, processor 0's
 * owner cleared and v3 = vmsumshs of that generation together, or none of the three.
 */
#define MARK 0x4D41524Bu
static volatile int  t_done;
static unsigned int  t_passes, t_seen, t_bad;
static unsigned int  t_rounds = 100000;

static void t_generation(unsigned int g)
{
    unsigned int n, k;

    for (n = 4; n < 7; n++)
        for (k = 0; k < 4; k++)
            M32(VR(SIM_AREA, n, k)) = (g * 0x9E3779B9u) ^ (n * 0x01010101u) ^ (k << 28);
    for (k = 0; k < 4; k++)
        M32(VR(SIM_AREA, 3, k)) = MARK;
    M32(VMXCPU) = 0;
    M32(OWNER(0)) = SIM_CTX;
}

static void *t_tiger(void *arg)
{
    volatile unsigned int *sync = (volatile unsigned int *) xav_hw_ptr(VMXSYNC);
    unsigned int g, k, want[4], n;
    struct av_vstate st;
    volatile unsigned int spin;

    (void) arg;
    for (g = 1; g <= t_rounds; g++) {
        while (!((*sync == 0) && real_try(sync)))
            ;
        {
            int a = (M32(VMXCPU) == 1), b = (M32(OWNER(0)) == 0), c = (M32(VR(SIM_AREA, 3, 0)) != MARK);

            if ((a != b) || (b != c))
                t_bad++;
            if (c) {
                for (n = 0; n < 32; n++)
                    for (k = 0; k < 4; k++)
                        st.vr[n][k] = M32(VR(SIM_AREA, n, k));
                st.vscr = 0x00010000u;
                av_emu(va(3, 4, 5, 6, 41), &st);
                memcpy(want, st.vr[3], 16);
                for (k = 0; k < 4; k++)
                    if (M32(VR(SIM_AREA, 3, k)) != want[k])
                        t_bad++;
                t_seen++;
            }
        }
        t_generation(g);
        for (spin = 0; spin < 40; spin++)
            ;
        real_release(sync);
        t_passes++;
        for (spin = 0; spin < (g & 63); spin++)
            ;
    }
    t_done = 1;
    return 0;
}

static void test_two_threads(void)
{
    pthread_t    th;
    unsigned int calls = 0, ok = 0, busy = 0, other = 0;
    struct xav_counters *c = &xav_count[1];
    int r;

    sim_state(1, 0, 1);
    fill_area(SIM_AREA, mp_in, 0xFFFFFFFFu);
    t_generation(0);
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    memset(save, 0, sizeof save);
    S32(0x58)  = va(3, 4, 5, 6, 41);
    S32(0x5C)  = 1;
    S32(0x18C) = 0x00085030u;                   /* user, VEC off */
    S32(0x1BC) = 0xFFFFFFFFu;
    sim_sprg2  = 0x40000000u;
    sim_msr    = 0x00001030u;
    xav_cold_enabled = 1;
    t_done = 0; t_passes = t_seen = t_bad = 0;
    sim_real = 1;
    CHECK(pthread_create(&th, 0, t_tiger, 0) == 0, "two threads: no second thread");
    while (!t_done) {
        S32(0x184) = 0x00012340u;
        S32(0x1CC) = 0x00010000u;
        r = xenon_av_hook(0x1C, save, 0, 0);
        calls++;
        if (r == 0)
            ok++;
        else if (c->cold_refused[XAV_C_LOCK_BUSY] == busy + 1)
            busy++;
        else
            other++;
    }
    pthread_join(th, 0);
    sim_real = 0;
    printf("two threads, %s: %u hook calls (%u emulated, %u lock busy), %u passes of the other, "
           "%u of them found the hook's work; %u lock waits, %u claims, %u owners cleared\n",
           REAL_KIND, calls, ok, busy, t_passes, t_seen, c->cold_lock_waits, c->cold_claimed, c->cold_owner_cleared);
    CHECK(t_bad == 0, "two threads: %u passes found part of the hook's work", t_bad);
    CHECK(other == 0, "two threads: %u other refusals", other);
    CHECK(c->emulated_cold == ok, "two threads: emulated %u, counted %u", ok, c->emulated_cold);
    CHECK(c->cold_claimed == c->cold_owner_cleared, "two threads: claims %u, owners cleared %u", c->cold_claimed,
          c->cold_owner_cleared);
    CHECK(t_seen <= c->cold_claimed && c->cold_claimed <= t_seen + 1, "two threads: seen %u, claims %u", t_seen,
          c->cold_claimed);
    CHECK(t_seen > 0 && c->cold_lock_waits > 0, "two threads: no interleaving (seen %u, waits %u)", t_seen,
          c->cold_lock_waits);
    CHECK(sim_errors == 0, "two threads: memory or lock misused");
    xav_cold_enabled = 0;
    sim_state(0, 0, 0);
}

/* 10: xav_sum_forms() merges by name across processors */
static void test_sum_forms(void)
{
    static const char a[] = "a", b[] = "b", c[] = "c";
    const char  *name[XAV_FORM_SLOTS];
    unsigned int count[XAV_FORM_SLOTS], other, n, k;
    struct xav_counters sum;

    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
    xav_count[0].form_name[0] = a; xav_count[0].form_count[0] = 3;
    xav_count[0].form_name[1] = b; xav_count[0].form_count[1] = 2;
    xav_count[1].form_name[0] = b; xav_count[1].form_count[0] = 5;
    xav_count[1].form_name[1] = c; xav_count[1].form_count[1] = 1;
    xav_count[1].form_count[2] = 9;             /* no name: a slot not yet filled, never read */
    xav_count[2].form_other = 4;
    n = xav_sum_forms(name, count, XAV_FORM_SLOTS, &other);
    CHECK(n == 3 && name[0] == a && count[0] == 3 && name[1] == b && count[1] == 7 && name[2] == c &&
          count[2] == 1 && other == 4, "sum of forms: n %u other %u", n, other);
    n = xav_sum_forms(name, count, 2, &other);
    CHECK(n == 2 && count[0] == 3 && count[1] == 7 && other == 5, "sum of forms, max 2: n %u other %u", n, other);
    for (k = 0; k < XAV_FORM_SLOTS; k++) {      /* a full table: the 33rd form goes to form_other */
        xav_count[3].form_name[k] = a + 0;      /* the same name in every slot cannot happen; only fill */
        xav_count[3].form_count[k] = 1;
    }
    xav_sum_counters(&sum);
    CHECK(sum.form_other == 4 && sum.form_name[0] == 0, "sum_counters: form_other %u", sum.form_other);
    memset(xav_count, 0, sizeof (struct xav_counters) * XAV_MAX_CPUS);
}

int main(int argc, char **argv)
{
    struct xav_counters sum;

    if ((argc > 2) && (strcmp(argv[1], "--sync") == 0))
        return sync_from_stdin(argv[2]);
    if ((argc > 2) && (strcmp(argv[1], "--rounds") == 0))
        t_rounds = (unsigned int) strtoul(argv[2], 0, 10);
    else if (argc > 1)
        return offsets_from_file(argv[1]);
    sim_state(0, 0, 0);
    test_thread_offsets();
    test_find_sync();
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
    test_mp_states();
    test_round_trip();
    test_two_threads();
    xav_cold_enabled = 1;           /* the live path is the same with the key on */
    test_hook();
    xav_cold_enabled = 0;
    xav_sum_counters(&sum);
    CHECK(sum.emulated_cold == 0, "sum: cold counted on the live path");
    test_sum_forms();
    xav_stage_enabled = 1;          /* 10: the parts of the time, warm and cold */
    test_hook();
    test_cold_forms();
    xav_stage_enabled = 0;
    printf("%s: %d failures\n", failures ? "XAV TEST FAIL" : "XAV TEST PASS", failures);
    return failures ? 1 : 0;
}
