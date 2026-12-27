/*
 * emubench: what one instruction costs, real and emulated (AV-5, host part;
 * the first numbers for AV-7). Runs on the G5 only (it needs real AltiVec).
 *
 *   emubench [-only NAME]
 *
 * For each form of AV-4's set:
 *   real/ind  the real instruction, 4096 copies in a row that do not depend
 *             on each other (vD = v3, vA = v4, vB = v5, vC = v6): throughput
 *   real/dep  4096 copies where each reads the one before (all fields v3):
 *             latency (the same as ind for forms without a vector input)
 *   emu       one call of av_emu (the kernel's object, gcc-4.2 -mkernel) on
 *             a state in memory
 *   trap      one round trip through a SIGILL handler that does what
 *             avtest -trap does: copy the 32 registers and VSCR out of the
 *             signal context, av_emu, write the context and the unit, step
 *             over the word
 * and once:
 *   null trap VRSAVE all ones / VRSAVE one bit: the handler only steps over
 *             the word
 *   syscall   one getppid system call, for scale: the cheapest round trip
 *             into the kernel and back (not the trap path)
 *
 * Every time is the minimum over several repetitions (the G5 is shared),
 * from mach_absolute_time, converted with mach_timebase_info; cycles from
 * hw.cpufrequency.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <mach/mach_time.h>
#include "av_emu.h"

struct eh_ctx {                     /* harness.s, as in emutest.c */
    unsigned int vr_in[32][4];
    unsigned int vscr_in[4];
    unsigned int vr_out[32][4];
    unsigned int vscr_out[4];
    unsigned int r6, r7;
} __attribute__((aligned(16)));
extern void eh_run(struct eh_ctx *ctx, void (*stub)(void));
extern unsigned int eb_vrsave(unsigned int);
extern void eb_setall(const unsigned int *);

/* AV-4's set (emutest.c). Forms: X = vD,vA,vB; A = vD,vA,vB,vC; D = vD only;
   B = vB only; U = vD,vB; S = dst/dstst (rA = r6, rB = r7, STRM 0); Q = dss. */
struct test { const char *name; unsigned int base; char form; };
static const struct test tests[] = {
    { "vmuloub",    0x10000008, 'X' }, { "vmulouh",    0x10000048, 'X' },
    { "vmulosb",    0x10000108, 'X' }, { "vmulosh",    0x10000148, 'X' },
    { "vmuleub",    0x10000208, 'X' }, { "vmuleuh",    0x10000248, 'X' },
    { "vmulesb",    0x10000308, 'X' }, { "vmulesh",    0x10000348, 'X' },
    { "vsum4ubs",   0x10000608, 'X' }, { "vsum4shs",   0x10000648, 'X' },
    { "vsum2sws",   0x10000688, 'X' }, { "vsum4sbs",   0x10000708, 'X' },
    { "vsumsws",    0x10000788, 'X' }, { "vmhaddshs",  0x10000020, 'A' },
    { "vmhraddshs", 0x10000021, 'A' }, { "vmladduhm",  0x10000022, 'A' },
    { "vmsumubm",   0x10000024, 'A' }, { "vmsummbm",   0x10000025, 'A' },
    { "vmsumuhm",   0x10000026, 'A' }, { "vmsumuhs",   0x10000027, 'A' },
    { "vmsumshm",   0x10000028, 'A' }, { "vmsumshs",   0x10000029, 'A' },
    { "mfvscr",     0x10000604, 'D' }, { "mtvscr",     0x10000644, 'B' },
    { "vaddcuw",    0x10000180, 'X' }, { "vsubcuw",    0x10000580, 'X' },
    { "vpkpx",      0x1000030E, 'X' }, { "vupkhpx",    0x1000034E, 'U' },
    { "vupklpx",    0x100003CE, 'U' }, { "dst",        0x7C0002AC, 'S' },
    { "dstst",      0x7C0002EC, 'S' }, { "dss",        0x7C00066C, 'Q' },
};
#define NTESTS (int)(sizeof tests / sizeof tests[0])

#define F(d, a, b, c) (((d) << 21) | ((a) << 16) | ((b) << 11) | ((c) << 6))

static unsigned int word_of(const struct test *t, int dep)
{
    switch (t->form) {
    case 'X': return t->base | (dep ? F(3, 3, 3, 0) : F(3, 4, 5, 0));
    case 'A': return t->base | (dep ? F(3, 3, 3, 3) : F(3, 4, 5, 6));
    case 'D': return t->base | F(3, 0, 0, 0);
    case 'B': return t->base | F(0, 0, 3, 0);
    case 'U': return t->base | (dep ? F(3, 0, 3, 0) : F(3, 0, 5, 0));
    case 'S': return t->base | F(0, 6, 7, 0);
    }
    return t->base;                 /* Q: dss 0 */
}

#define NCOPY  4096
#define NREP   40
#define NEMU   200000
#define NTRAP  4000

static double ns_per_tick, cpu_hz;
static unsigned int *block, *empty, *tpage;
static struct eh_ctx ctx;
static unsigned int live[33][4] __attribute__((aligned(16)));
static unsigned char dbuf[4096] __attribute__((aligned(128)));
static volatile int null_handler;
static volatile unsigned int n_bad, n_notvalid, n_refused, n_trap_full;
static volatile int first_notvalid = -1;

static void flush(unsigned int *p, int nwords)
{
    int i;
    for (i = 0; i < nwords; i += 8)
        __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0" : : "r"(p + i) : "memory");
    __asm__ volatile("sync\n\tisync" : : : "memory");
}

static unsigned int rng = 0x0A17EC01u;
static unsigned int rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void on_ill(int sig, siginfo_t *si, void *uv)
{
    ucontext_t *uc = uv;
    unsigned int pc = uc->uc_mcontext->ss.srr0, w, r, k;
    struct av_vstate st;
    (void)sig; (void)si;
    if (pc != (unsigned int)tpage) {
        n_bad++;
        abort();
    }
    if (!null_handler) {
        w = (*(unsigned int *)pc & 0x03FFFFFFu) | (tpage[2] & 0xFC000000u);    /* tpage[2]: the original word */
        n_trap_full++;
        if (uc->uc_mcontext->vs.save_vrvalid != 0xFFFFFFFFu) {
            if (n_notvalid++ == 0)
                first_notvalid = n_trap_full;
        }
        for (r = 0; r < 32; r++)
            for (k = 0; k < 4; k++)
                st.vr[r][k] = uc->uc_mcontext->vs.save_vr[r][k];
        st.vscr = uc->uc_mcontext->vs.save_vscr[3];
        if (av_emu(w, &st) != AV_EMU_DONE)
            n_refused++;
        for (r = 0; r < 32; r++)
            for (k = 0; k < 4; k++)
                live[r][k] = uc->uc_mcontext->vs.save_vr[r][k] = st.vr[r][k];
        uc->uc_mcontext->vs.save_vscr[3] = live[32][3] = st.vscr;
        eb_setall(&live[0][0]);
    }
    uc->uc_mcontext->ss.srr0 = pc + 4;
}

/* Minimum ticks of one eh_run over the code at p. */
static unsigned long long time_run(unsigned int *p)
{
    unsigned long long best = ~0ULL, t0, t1;
    int i;
    for (i = 0; i < NREP; i++) {
        t0 = mach_absolute_time();
        eh_run(&ctx, (void (*)(void))p);
        t1 = mach_absolute_time();
        if (t1 - t0 < best)
            best = t1 - t0;
    }
    return best;
}

static double real_ns(unsigned int word, unsigned long long base)
{
    int i;
    for (i = 0; i < NCOPY; i++)
        block[i] = word;
    block[NCOPY] = 0x4E800020u;
    flush(block, NCOPY + 1);
    return (double)(time_run(block) - base) * ns_per_tick / NCOPY;
}

static double emu_ns(unsigned int word)
{
    static struct av_vstate st;
    unsigned long long best = ~0ULL, t0, t1;
    int i, k;
    for (i = 0; i < 32; i++)
        for (k = 0; k < 4; k++)
            st.vr[i][k] = rnd();
    st.vscr = 0x00010000u;
    for (k = 0; k < 5; k++) {
        t0 = mach_absolute_time();
        for (i = 0; i < NEMU; i++)
            av_emu(word, &st);
        t1 = mach_absolute_time();
        if (t1 - t0 < best)
            best = t1 - t0;
    }
    return (double)best * ns_per_tick / NEMU;
}

/* One trap round trip, ns. The forced word is tpage[0], the original tpage[2]. */
static double trap_ns(unsigned int word, int null, unsigned int vrsave)
{
    void (*f)(void) = (void (*)(void))tpage;
    unsigned long long best = ~0ULL, t0, t1;
    unsigned int old;
    int i, k;
    tpage[0] = (word & 0x03FFFFFFu) | 0x04000000u;
    tpage[1] = 0x4E800020u;
    tpage[2] = word;
    flush(tpage, 3);
    null_handler = null;
    old = eb_vrsave(vrsave);
    for (k = 0; k < 5; k++) {
        t0 = mach_absolute_time();
        for (i = 0; i < NTRAP; i++)
            f();
        t1 = mach_absolute_time();
        if (t1 - t0 < best)
            best = t1 - t0;
    }
    eb_vrsave(old);
    return (double)best * ns_per_tick / NTRAP;
}

static double syscall_ns(void)
{
    unsigned long long best = ~0ULL, t0, t1;
    int i, k;
    for (k = 0; k < 5; k++) {
        t0 = mach_absolute_time();
        for (i = 0; i < NEMU; i++)
            syscall(SYS_getppid);
        t1 = mach_absolute_time();
        if (t1 - t0 < best)
            best = t1 - t0;
    }
    return (double)best * ns_per_tick / NEMU;
}

static double sysctl_num(const char *name)
{
    unsigned long long v = 0;
    unsigned int v32;
    size_t n = sizeof v;
    if (sysctlbyname(name, &v, &n, NULL, 0) != 0)
        return 0;
    if (n == 4) {
        memcpy(&v32, &v, 4);
        return v32;
    }
    return (double)v;
}

int main(int argc, char **argv)
{
    mach_timebase_info_data_t tb;
    struct sigaction sa;
    unsigned long long base;
    const char *only = NULL;
    int i, k;

    if (argc == 3 && strcmp(argv[1], "-only") == 0)
        only = argv[2];
    else if (argc != 1) {
        fprintf(stderr, "usage: emubench [-only NAME]\n");
        return 2;
    }
    mach_timebase_info(&tb);
    ns_per_tick = (double)tb.numer / tb.denom;
    cpu_hz = sysctl_num("hw.cpufrequency");
    printf("# emubench (AV-5, host part): hw.cpufrequency %.0f, hw.tbfrequency %.0f, ncpu %.0f, %.3f ns per tick\n",
           cpu_hz, sysctl_num("hw.tbfrequency"), sysctl_num("hw.ncpu"), ns_per_tick);
    printf("# real: %d copies, minimum of %d runs; emu: %d calls, trap: %d round trips, minimum of 5\n",
           NCOPY, NREP, NEMU, NTRAP);

    block = mmap(0, 4 * (NCOPY + 64), PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    empty = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    tpage = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (block == MAP_FAILED || empty == MAP_FAILED || tpage == MAP_FAILED) {
        perror("emubench: mmap");
        return 2;
    }
    empty[0] = 0x4E800020u;
    flush(empty, 1);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_ill;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGILL, &sa, NULL);

    for (i = 0; i < 32; i++)
        for (k = 0; k < 4; k++)
            ctx.vr_in[i][k] = rnd();
    ctx.vscr_in[3] = 0x00010000u;
    ctx.r6 = (unsigned int)dbuf;
    ctx.r7 = 0x01010010u;           /* dst: 1 block of 16 bytes, stride 16 */
    base = time_run(empty);
    printf("# eh_run with an empty stub: %.1f ns\n", base * ns_per_tick);

    printf("%-11s %8s %6s %8s %6s %8s %6s %9s %7s\n", "form", "real/ind", "cyc", "real/dep", "cyc",
           "emu", "cyc", "trap", "trap/ind");
    for (i = 0; i < NTESTS; i++) {
        const struct test *t = &tests[i];
        double ri, rd, e, tr;
        if (only && strcmp(only, t->name) != 0)
            continue;
        ri = real_ns(word_of(t, 0), base);
        rd = real_ns(word_of(t, 1), base);
        e = emu_ns(word_of(t, 0));
        tr = trap_ns(word_of(t, 0), 0, 0xFFFFFFFFu);
        printf("%-11s %8.2f %6.1f %8.2f %6.1f %8.1f %6.0f %9.0f %7.0f\n", t->name,
               ri, ri * cpu_hz / 1e9, rd, rd * cpu_hz / 1e9, e, e * cpu_hz / 1e9, tr, tr / (ri > 0.05 ? ri : 0.05));
    }
    printf("null trap, VRSAVE 0xFFFFFFFF: %.0f ns\n", trap_ns(tests[0].base | F(3, 4, 5, 0), 1, 0xFFFFFFFFu));
    printf("null trap, VRSAVE 0x10000000: %.0f ns\n", trap_ns(tests[0].base | F(3, 4, 5, 0), 1, 0x10000000u));
    printf("syscall getppid: %.0f ns\n", syscall_ns());
    printf("full traps %u: context without all registers %u (the first at trap %d), refused %u, other %u\n",
           n_trap_full, n_notvalid, first_notvalid, n_refused, n_bad);
    return n_bad != 0 || n_refused != 0;
}
