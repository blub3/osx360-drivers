/*
 * avcost: the full cost of one trapped AltiVec word, seen from user space (platform, 2026-12-07).
 * Times N back-to-back vmsumshs (one of the 22 the Xbox emulates), N vaddshs (native on both
 * machines) and the empty loop, with the timebase. On the Xbox with XenonAltiVecEmulate on, every
 * vmsumshs is a program trap + the hook + the return; the difference to vaddshs is that cost.
 * On the G5 all three run natively: the reference.
 *
 *   avcost [N]        N words per kind (default 200000), each kind 3 times; prints ns per word
 *
 * Build on the G5 (since 2026-12-27; a plain gcc build is ppc7400, which Tiger refuses on the Xbox:
 * "Bad CPU type in executable"):
 *   gcc-4.0 -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -force_cpusubtype_ALL -static-libgcc \
 *     -O1 -maltivec -mcpu=G4 -o avcost avcost.c
 * No result is checked: vmsumshs's value is the emulator test's business (xav_test, altivec's b2b).
 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/sysctl.h>

static unsigned long long tb(void)
{
    unsigned int hi, lo, hi2;
    do {
        __asm__ volatile ("mftbu %0" : "=r" (hi));
        __asm__ volatile ("mftb %0"  : "=r" (lo));
        __asm__ volatile ("mftbu %0" : "=r" (hi2));
    } while (hi != hi2);
    return ((unsigned long long) hi << 32) | lo;
}

#define EIGHT(x) x x x x x x x x

/* kind 0: 8 vmsumshs per pass; 1: 8 vaddshs; 2: the loop alone. Returns timebase ticks. */
static unsigned long long run(int kind, unsigned int passes)
{
    unsigned long long t0, t1;
    unsigned int n = passes;

    __asm__ volatile ("vspltish v1,3\n\tvspltish v2,5\n\tvspltisw v3,1" ::: "v1", "v2", "v3");
    t0 = tb();
    if (kind == 0)
        __asm__ volatile ("mtctr %0\n1:\n" EIGHT("\tvmsumshs v0,v1,v2,v3\n") "\tbdnz 1b"
                          :: "r" (n) : "ctr", "v0");
    else if (kind == 1)
        __asm__ volatile ("mtctr %0\n1:\n" EIGHT("\tvaddshs v0,v1,v2\n") "\tbdnz 1b"
                          :: "r" (n) : "ctr", "v0");
    else
        __asm__ volatile ("mtctr %0\n1:\n\tbdnz 1b" :: "r" (n) : "ctr");
    t1 = tb();
    return t1 - t0;
}

/* hw.tbfrequency is 8 bytes (sysctl -b, on Tiger and on Leopard); a 4-byte read works on the G5's Leopard but
 * failed on the Xbox's Tiger (2026-12-27): read 8, and take 4 where the kernel gives 4 (big-endian: first). */
static unsigned int tbfreq(void)
{
    unsigned long long q = 0;
    size_t len = sizeof q;

    if (sysctlbyname("hw.tbfrequency", &q, &len, 0, 0) != 0)
        return 0;
    return (len == 4) ? *(unsigned int *) &q : (unsigned int) q;
}

int main(int argc, char **argv)
{
    unsigned int words = (argc > 1) ? (unsigned int) strtoul(argv[1], 0, 0) : 200000;
    unsigned int passes = words / 8, freq = tbfreq(), r;
    const char *name[3] = { "vmsumshs (one of the 22)", "vaddshs (native)", "loop alone" };
    double ns[3][3];
    int k;

    if (passes == 0 || freq == 0) {
        fprintf(stderr, "avcost: no words or no hw.tbfrequency\n");
        return 2;
    }
    (void) run(1, 1000);                        /* own the vector unit before timing */
    for (r = 0; r < 3; r++)
        for (k = 0; k < 3; k++)
            ns[k][r] = (double) run(k, passes) * 1e9 / freq / (passes * (k == 2 ? 1 : 8));
    printf("avcost: timebase %u Hz, %u words per kind, 3 rounds\n", freq, passes * 8);
    for (k = 0; k < 3; k++)
        printf("avcost: %-26s %10.1f %10.1f %10.1f ns per %s\n", name[k], ns[k][0], ns[k][1], ns[k][2],
               k == 2 ? "pass" : "word");
    for (r = 0; r < 3; r++)
        printf("avcost: round %u: a trapped word costs %.1f ns more than a native one\n", r + 1, ns[0][r] - ns[1][r]);
    return 0;
}
