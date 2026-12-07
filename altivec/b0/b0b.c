/*
 * B0b: VRSAVE timed (LOG.md, "B0b, VRSAVE timed"). A user program; nothing
 * in the kernel. B0 found that VRSAVE reads 0 after every user write on
 * the Xbox, with no signal. Three readings:
 *   H1 the Xenon keeps no user write to SPR 256;
 *   H2 the mtspr enters the kernel without a signal, and the exception
 *      exit writes VRSAVE := 0 (lowmem_vectors.s:2037, :2064, :3465);
 *   H3 an exception between write and read (a system call, a fault, an
 *      interrupt) clears it, whatever the register does.
 * b0b_stubs.s puts the write, the read back and three timebase reads into
 * consecutive instructions (nothing called between them), N times, with a
 * control stub (mr in place of mtspr/mfspr) interleaved. A kernel round
 * trip is timed as well (getppid(), a system call) for scale.
 *
 * Exit status: 0 the run finished; 3 a signal (a stop). The verdict is in
 * the output, by the criteria W4.
 */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mach/mach_time.h>
#include <sys/types.h>
#include <sys/sysctl.h>

struct rec { unsigned int pattern, tb0, tb1, value, tb2, before; };

extern void b0b_probe(unsigned int pattern, struct rec *r);
extern void b0b_ctrl(unsigned int pattern, struct rec *r);
extern unsigned int b0b_tb(void);
extern unsigned int b0b_mfvrsave(void);
extern void b0b_mtvrsave(unsigned int v);

#define N        4000
#define NSYS     200
#define SENTINEL 0x13579BDFu

static struct rec probe[N], ctrl[N];
static unsigned int sys_ticks[NSYS];
static volatile int got_sig;
static sigjmp_buf env;

static void handler(int sig, siginfo_t *si, void *uc)
{
    (void) si; (void) uc;
    got_sig = sig;
    siglongjmp(env, 1);
}

static int sysctl_int(const char *name)
{
    int v = -1;
    size_t n = sizeof v;
    if (sysctlbyname(name, &v, &n, NULL, 0) != 0)
        return -1;
    return v;
}

static int cmp_u(const void *a, const void *b)
{
    unsigned int x = *(const unsigned int *) a, y = *(const unsigned int *) b;
    return x < y ? -1 : x > y;
}

static unsigned int tmp[N];

/* Distribution of n tick counts: min, median, 99th, max, and buckets. */
static void dist(const char *name, const unsigned int *t, int n)
{
    static const unsigned int edge[] = { 0, 1, 2, 3, 4, 5, 10, 20, 50, 100, 1000, 10000 };
    int nb = sizeof edge / sizeof edge[0], i, j, c;

    memcpy(tmp, t, n * sizeof *t);
    qsort(tmp, n, sizeof *tmp, cmp_u);
    printf("ticks %-10s n=%d min=%u median=%u p99=%u max=%u |", name, n, tmp[0], tmp[n / 2],
           tmp[(n * 99) / 100], tmp[n - 1]);
    for (j = 0; j < nb; j++) {
        unsigned int lo = edge[j], hi = (j + 1 < nb) ? edge[j + 1] : 0xFFFFFFFFu;
        for (c = 0, i = 0; i < n; i++)
            if (t[i] >= lo && t[i] < hi)
                c++;
        if (c && j + 1 < nb)
            printf(" [%u,%u)=%d", lo, hi, c);
        else if (c)
            printf(" [%u,inf)=%d", lo, c);
    }
    printf("\n");
}

int main(void)
{
    static const int sigs[] = { SIGILL, SIGTRAP, SIGBUS, SIGSEGV, SIGFPE };
    static unsigned int dt[N];
    struct sigaction sa;
    mach_timebase_info_data_t tbi;
    static unsigned int start, after;          /* static: siglongjmp may not restore locals */
    static int i, k, eq[2], zero[2], sent[2], other[2];

    alarm(30);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (k = 0; k < (int) (sizeof sigs / sizeof sigs[0]); k++)
        sigaction(sigs[k], &sa, NULL);

    /* Touch everything first: the records, the stubs' page (one call of each). */
    memset(probe, 0, sizeof probe);
    memset(ctrl, 0, sizeof ctrl);
    if (sigsetjmp(env, 1) == 0) {
        start = b0b_mfvrsave();
        b0b_ctrl(0x11111111u, &ctrl[0]);
        b0b_probe(0x11111111u, &probe[0]);
        for (i = 0; i < N; i++) {
            unsigned int p = (0xA5C3F00Fu ^ ((unsigned int) i * 0x9E3779B9u)) | 1u;
            b0b_ctrl(p, &ctrl[i]);
            b0b_probe(p, &probe[i]);
        }
        b0b_mtvrsave(start);
        after = b0b_mfvrsave();
        for (i = 0; i < NSYS; i++) {
            unsigned int t0 = b0b_tb();
            (void) getppid();
            sys_ticks[i] = b0b_tb() - t0;
        }
    }
    if (got_sig) {
        printf("STOP: signal %d during the run (i=%d)\nend\n", got_sig, i);
        return 3;
    }

    mach_timebase_info(&tbi);
    printf("# b0b: VRSAVE timed, write and read back in one stub (OSX360, B0b)\n");
    printf("# machine ncpu=%d tbfrequency=%d timebase numer/denom=%u/%u commpage capabilities=0x%08x\n",
           sysctl_int("hw.ncpu"), sysctl_int("hw.tbfrequency"), tbi.numer, tbi.denom,
           *(volatile unsigned int *) 0xFFFF8020u);
    printf("words probe:");
    for (k = 0; k < 13; k++)
        printf(" %08X", ((const unsigned int *) b0b_probe)[k]);
    printf("\n");
    printf("vrsave start=0x%08X after restore=0x%08X\n", start, after);
    for (k = 0; k < 2; k++) {
        struct rec *r = k ? probe : ctrl;
        for (i = 0; i < N; i++) {
            if (r[i].value == r[i].pattern)
                eq[k]++;
            else if (r[i].value == 0)
                zero[k]++;
            else if (r[i].value == SENTINEL)
                sent[k]++;
            else
                other[k]++;
        }
        printf("readback %-5s n=%d equal=%d zero=%d sentinel(rD not written)=%d other=%d\n",
               k ? "probe" : "ctrl", N, eq[k], zero[k], sent[k], other[k]);
    }
    for (i = 0; i < N; i++) dt[i] = ctrl[i].tb1 - ctrl[i].tb0;
    dist("ctrl-mr1", dt, N);
    for (i = 0; i < N; i++) dt[i] = ctrl[i].tb2 - ctrl[i].tb1;
    dist("ctrl-mr2", dt, N);
    for (i = 0; i < N; i++) dt[i] = probe[i].tb1 - probe[i].tb0;
    dist("mtspr", dt, N);
    for (i = 0; i < N; i++) dt[i] = probe[i].tb2 - probe[i].tb1;
    dist("mfspr", dt, N);
    dist("getppid", sys_ticks, NSYS);
    /* The first 8 probe records as they are, and every one whose read equals its pattern
       or whose window is long (an interrupt can only be there). */
    for (i = 0, k = 0; i < N; i++) {
        struct rec *r = &probe[i];
        unsigned int w = r->tb2 - r->tb0;
        if (i < 8 || (r->value == r->pattern && k < 40) || (w >= 100 && k < 40)) {
            printf("rec %4d pattern=%08X value=%08X before=%08X mtspr=%u mfspr=%u\n", i, r->pattern, r->value,
                   r->before, r->tb1 - r->tb0, r->tb2 - r->tb1);
            if (i >= 8)
                k++;
        }
    }
    printf("end n=%d\n", N);
    return 0;
}
