/*
 * B0: VRSAVE (SPR 256) in user mode (LOG.md, "B0: VRSAVE in user mode").
 * A user program; nothing in the kernel, no privilege. Under step B the
 * commpage's bcopy_970, memset_g5 and bigcopy_970 read and write VRSAVE in
 * user mode (xnu-792.24.17 osfmk/ppc/commpage/bcopy_970.s:299-322); the
 * census's 175 words do not include it.
 *
 * Seven steps, all run before anything is printed (so that no library
 * routine runs between a write and its read back): read the start value;
 * write pattern 1, read it back; write pattern 2, read it back; write the
 * start value back, read it back. The words are in vrsave_stubs.s. A signal
 * inside a step (SIGILL, SIGTRAP, SIGBUS, SIGSEGV, SIGFPE) is caught,
 * recorded with the step, and the next step runs. alarm(10): a hang ends
 * the program by SIGALRM, which is not caught.
 *
 * Exit status: 0 both words work; 2 a word trapped with SIGILL, or a value
 * was not kept (a result); 3 another signal (a stop).
 */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/sysctl.h>

extern unsigned int b0_mfvrsave(void);
extern void b0_mtvrsave(unsigned int v);

#define PATTERN1 0xA5C3F00Fu
#define PATTERN2 0x5A3C0FF0u
#define NSTEPS   7

struct step {
    const char *what;
    int write;                  /* 0: mfspr r3,256; 1: mtspr 256,r3 */
    unsigned int value;         /* written, or read */
    int sig, code;              /* 0, or the signal caught in this step */
    unsigned long addr;         /* si_addr of that signal */
};

static struct step steps[NSTEPS] = {
    { "read the start value", 0, 0, 0, 0, 0 },
    { "write pattern 1", 1, PATTERN1, 0, 0, 0 },
    { "read back pattern 1", 0, 0, 0, 0, 0 },
    { "write pattern 2", 1, PATTERN2, 0, 0, 0 },
    { "read back pattern 2", 0, 0, 0, 0, 0 },
    { "write the start value back", 1, 0, 0, 0, 0 },
    { "read back the start value", 0, 0, 0, 0, 0 },
};

static sigjmp_buf env;
static volatile int cur = -1;
static int k;

static void handler(int sig, siginfo_t *si, void *uc)
{
    (void) uc;
    if (cur >= 0 && cur < NSTEPS) {
        steps[cur].sig = sig;
        steps[cur].code = si ? si->si_code : -1;
        steps[cur].addr = si ? (unsigned long) si->si_addr : 0;
        siglongjmp(env, 1);
    }
    _exit(4);                   /* a signal outside a step: not ours to go on */
}

static int sysctl_int(const char *name)
{
    int v = -1;
    size_t n = sizeof v;
    if (sysctlbyname(name, &v, &n, NULL, 0) != 0)
        return -1;
    return v;
}

static const char *sysctl_str(const char *name, char *buf, size_t size)
{
    size_t n = size;
    if (sysctlbyname(name, buf, &n, NULL, 0) != 0)
        return "?";
    buf[size - 1] = 0;
    return buf;
}

static const char *signame(int s)
{
    switch (s) {
    case SIGILL:  return "SIGILL";
    case SIGTRAP: return "SIGTRAP";
    case SIGBUS:  return "SIGBUS";
    case SIGSEGV: return "SIGSEGV";
    case SIGFPE:  return "SIGFPE";
    default:      return "signal";
    }
}

int main(void)
{
    static const int sigs[] = { SIGILL, SIGTRAP, SIGBUS, SIGSEGV, SIGFPE };
    struct sigaction sa;
    char model[64], rel[64];
    unsigned int caps, w_mf, w_mt;
    int i, trapped_mf = 0, trapped_mt = 0, other = 0, kept = 1;

    alarm(10);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (i = 0; i < (int) (sizeof sigs / sizeof sigs[0]); i++)
        sigaction(sigs[i], &sa, NULL);

    /* The steps. The start value goes into step 5 once step 0 has read it.
       The counter is static: siglongjmp may not restore a local one. */
    for (k = 0; k < NSTEPS; k++) {
        if (sigsetjmp(env, 1) == 0) {
            cur = k;
            if (k == 5)
                steps[5].value = steps[0].value;
            if (steps[k].write)
                b0_mtvrsave(steps[k].value);
            else
                steps[k].value = b0_mfvrsave();
        }
        cur = -1;
    }

    /* Only now print: the machine, the commpage, the words, the steps. */
    w_mf = *(volatile unsigned int *) b0_mfvrsave;
    w_mt = *(volatile unsigned int *) b0_mtvrsave;
    caps = *(volatile unsigned int *) 0xFFFF8020u;   /* _COMM_PAGE_CPU_CAPABILITIES */
    printf("# b0: VRSAVE (SPR 256) in user mode (OSX360, B0)\n");
    printf("# machine cputype=%d cpusubtype=%d altivec=%d ncpu=%d model=%s osrelease=%s\n",
           sysctl_int("hw.cputype"), sysctl_int("hw.cpusubtype"), sysctl_int("hw.optional.altivec"),
           sysctl_int("hw.ncpu"), sysctl_str("hw.model", model, sizeof model),
           sysctl_str("kern.osrelease", rel, sizeof rel));
    printf("# commpage capabilities=0x%08x:%s%s%s%s%s%s%s%s%s%s ncpus=%u\n", caps,
           caps & 0x1 ? " kHasAltivec" : "", caps & 0x2 ? " k64Bit" : "",
           caps & 0x4 ? " kCache32" : "", caps & 0x8 ? " kCache64" : "", caps & 0x10 ? " kCache128" : "",
           caps & 0x100 ? " kDataStreamsAvailable" : "", caps & 0x400 ? " kDcbtStreamsAvailable" : "",
           caps & 0x800 ? " kFastThreadLocalStorage" : "", caps & 0x8000 ? " kUP" : "",
           caps & 0x08000000 ? " kHasGraphicsOps" : "", (caps >> 16) & 0xFF);
    printf("words mfspr_r3_256=0x%08X at 0x%08lx mtspr_256_r3=0x%08X at 0x%08lx\n",
           w_mf, (unsigned long) b0_mfvrsave, w_mt, (unsigned long) b0_mtvrsave);
    for (i = 0; i < NSTEPS; i++) {
        struct step *s = &steps[i];
        printf("step %d %s 0x%08X %s > ", i, s->write ? "mtspr_256_r3" : "mfspr_r3_256",
               s->write ? w_mt : w_mf, s->what);
        if (s->sig) {
            printf("TRAP %s code=%d addr=0x%08lx\n", signame(s->sig), s->code, s->addr);
            if (s->sig == SIGILL) {
                if (s->write)
                    trapped_mt = 1;
                else
                    trapped_mf = 1;
            } else
                other = 1;
        } else if (s->write)
            printf("ran wrote=0x%08X\n", s->value);
        else
            printf("ran value=0x%08X\n", s->value);
    }
    /* A read back must equal what the step before it wrote (if both ran). */
    for (i = 2; i < NSTEPS; i += 2)
        if (!steps[i].sig && !steps[i - 1].sig && steps[i].value != steps[i - 1].value) {
            printf("not kept: step %d read 0x%08X, step %d wrote 0x%08X\n", i, steps[i].value, i - 1,
                   steps[i - 1].value);
            kept = 0;
        }
    printf("verdict mfspr_r3_256 %s\n", trapped_mf ? "traps" : "runs");
    printf("verdict mtspr_256_r3 %s\n", trapped_mt ? "traps" : "runs");
    printf("verdict VRSAVE %s\n", other ? "STOP: a signal other than SIGILL" :
           (trapped_mf || trapped_mt) ? "traps in user mode" :
           kept ? "works: both patterns and the start value read back" : "does not keep its value");
    printf("end steps=%d\n", NSTEPS);
    fflush(stdout);
    return other ? 3 : (trapped_mf || trapped_mt || !kept) ? 2 : 0;
}
