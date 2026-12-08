/*
 * tbcheck: a user-mode check of the processor's timebase (platform, 2026-12-08; docs/platform-log.md,
 * entry "the timebase check"). Linux's Xbox 360 port gives the Xenon CPU_FTR_CELL_TB_BUG, and with it
 * Linux reads the timebase again whenever the low 32 bits read as 0 (arch/powerpc/include/asm/vdso/
 * timebase.h). This loop looks for such reads from a 32-bit Tiger process.
 *
 *   tbcheck [SECONDS] [64|32]     default 300 s and mode 64
 *
 * Mode 64: one mfspr 268 (mftb) gives all 64 bits in one register (a 64-bit processor in 32-bit mode),
 *          the read Linux guards. Mode 32: the usual mftbu/mftb/mftbu pair, as 32-bit code reads it.
 * Each read is compared with the one before it:
 *   zero_low   reads whose low word is 0; "at a carry" when the high word went up by one (a true wrap),
 *              "same tick" when it equals the read before, "spurious" when the value is below the read
 *              before (the low word dropped to 0 without a carry);
 *   backward   any read below the read before (listed, at most 20);
 *   max step   the largest forward step (the process was preempted or an interrupt ran).
 * Exit 0 when no read went backward, 1 otherwise, 2 on a usage error.
 *
 * Build on the G5 against the 10.4 SDK (a Leopard-linked build dies on Tiger):
 *   MACOSX_DEPLOYMENT_TARGET=10.4 gcc -O2 -Wall -arch ppc -mcpu=970 -mpowerpc64 -force_cpusubtype_ALL \
 *     -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -o tbcheck tbcheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/time.h>

static inline unsigned long long tb64(void)
{
    unsigned int hi, lo;
    /* mftb fills the whole 64-bit register; srdi takes its top half. Both are one instruction apart,
       and Tiger keeps the full 64-bit registers of a 32-bit process on a 64-bit processor. */
    __asm__ volatile ("mftb %1\n\tsrdi %0,%1,32" : "=r" (hi), "=r" (lo));
    return ((unsigned long long) hi << 32) | lo;
}

static inline unsigned long long tb32(void)
{
    unsigned int hi, lo, hi2;
    do {
        __asm__ volatile ("mftbu %0" : "=r" (hi));
        __asm__ volatile ("mftb %0" : "=r" (lo));
        __asm__ volatile ("mftbu %0" : "=r" (hi2));
    } while (hi != hi2);
    return ((unsigned long long) hi << 32) | lo;
}

static double now(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1e6;
}

int main(int argc, char **argv)
{
    int seconds = 300, mode = 64, shown = 0;
    unsigned long long freq = 0, prev, cur, first, d, maxstep = 0, n = 0;
    unsigned long long zero = 0, zcarry = 0, zsame = 0, zspur = 0, back = 0, carries = 0;
    unsigned long long maxat = 0;
    size_t len = sizeof(freq);
    unsigned int f32 = 0;
    double t0, t1, end;

    if (argc > 1) seconds = atoi(argv[1]);
    if (argc > 2) mode = atoi(argv[2]);
    if (seconds <= 0 || (mode != 64 && mode != 32)) {
        fprintf(stderr, "usage: tbcheck [SECONDS] [64|32]\n");
        return 2;
    }
    if (sysctlbyname("hw.tbfrequency", &freq, &len, NULL, 0) != 0) {
        freq = 0;
    } else if (len == sizeof(f32)) {      /* a 32-bit value */
        memcpy(&f32, &freq, sizeof(f32));
        freq = f32;
    }
    printf("TBCHECK mode %d seconds %d hw.tbfrequency %llu\n", mode, seconds, freq);
    fflush(stdout);

    t0 = now();
    end = t0 + seconds;
    first = prev = (mode == 64) ? tb64() : tb32();
    for (;;) {
        cur = (mode == 64) ? tb64() : tb32();
        n++;
        if ((unsigned int) cur == 0) {
            zero++;
            if (cur < prev) zspur++;
            else if (cur == prev) zsame++;
            else if ((cur >> 32) == (prev >> 32) + 1) zcarry++;
        }
        if (cur < prev) {
            back++;
            if (shown < 20) {
                printf("BACK read %llu: before 0x%016llx now 0x%016llx (%llu ticks back)\n", n, prev, cur, prev - cur);
                shown++;
            }
        } else {
            d = cur - prev;
            if (d > maxstep) { maxstep = d; maxat = n; }
            if ((cur >> 32) != (prev >> 32)) carries += (cur >> 32) - (prev >> 32);
        }
        prev = cur;
        if ((n & 0xFFFFF) == 0 && now() >= end) break;
    }
    t1 = now();
    printf("reads %llu in %.1f s (%.1f million a second)\n", n, t1 - t0, n / (t1 - t0) / 1e6);
    printf("first 0x%016llx last 0x%016llx; %llu ticks, %.0f ticks a second by the system clock\n",
           first, prev, prev - first, (prev - first) / (t1 - t0));
    printf("carries of the low word %llu\n", carries);
    printf("zero_low %llu (at a carry %llu, same tick %llu, spurious %llu, other %llu)\n",
           zero, zcarry, zsame, zspur, zero - zcarry - zsame - zspur);
    printf("backward %llu\n", back);
    printf("max forward step %llu ticks (%.1f us at hw.tbfrequency) at read %llu\n",
           maxstep, freq ? maxstep * 1e6 / freq : 0.0, maxat);
    printf("TBCHECK %s\n", back ? "BACKWARD READS SEEN" : "CLEAN");
    return back ? 1 : 0;
}
