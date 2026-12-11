/*
 * xhw-lt-g5: test (C)'s take loop (XenonPlatform/src/PE/HangWatch/xenon_hw_lt.h, the same text as the
 * kernel's copy) on the G5 in user space: two threads, each N takes of a lock word with a counter inside;
 * a lost update would be a double take. The reference: a real Mac with two processors should lose none.
 * Four arrangements: the counter in the lock's line or its own, the wait with or without its kill. Then the
 * control (the lead's, 2026-12-11): the take's stwcx. as a plain stw, a lock that does not hold, in both lines;
 * it must lose updates, or the detector is blind. "inside": takes that found the inside word set.
 * (platform, 2026-12-11, d21; docs/platform-log.md entry "d21".)
 *
 * Build and run on the G5 (gcc 4.0 or 4.2, 32-bit; the rldicl word runs on a 970 in 32-bit mode too):
 *   gcc -O1 -arch ppc -I XenonPlatform/src/PE/HangWatch -o xhw-lt-g5 tools/host/hangwatch/xhw-lt-g5.c
 *   ./xhw-lt-g5 [LOG2_TAKES]          default 24
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include "xenon_hw_lt.h"

static unsigned int area[3 * 32] __attribute__((aligned(128)));   /* lock line, counter line, kill line */

struct arg {
    unsigned int *lock, *counter, *kill, n, nokill, broken;
    unsigned int takes, waits, fails, inside;
};

#define XHW_LT_RUN(TAKE, KILL) \
    __asm__ volatile ( \
        "mr r16,%4\n mr r10,%5\n mr r17,%6\n mtctr %7\n li r11,0\n li r12,0\n li r14,0\n li r15,0\n" \
        XHW_LT_CORE(TAKE, KILL) \
        "mr %0,r12\n mr %1,r14\n mr %2,r15\n mr %3,r11\n" \
        : "=&r" (a->takes), "=&r" (a->waits), "=&r" (a->fails), "=&r" (a->inside) \
        : "r" (a->lock), "r" (a->counter), "r" (a->kill), "r" (a->n) \
        : "r0", "r2", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "r14", "r15", "r16", "r17", "r23", \
          "ctr", "cr0", "xer", "memory")

static void *run(void *p)
{
    struct arg *a = (struct arg *) p;
    if (a->broken) {
        XHW_LT_RUN("stw     r5,0(r9)\n", "stwcx.  r5,0,r5\n");
    } else if (a->nokill) {
        XHW_LT_RUN("stwcx.  r5,0,r9\n", "nop\n");
    } else {
        XHW_LT_RUN("stwcx.  r5,0,r9\n", "stwcx.  r5,0,r5\n");
    }
    return NULL;
}

int main(int argc, char **argv)
{
    unsigned int log2n = (argc > 1) ? (unsigned int) atoi(argv[1]) : 24, v, fail = 0;
    for (v = 0; v < 6; v++) {
        struct arg a[2];
        pthread_t t[2];
        struct timeval t0, t1;
        unsigned int k, own = v & 1, nokill = (v >> 1) & 1, broken = v >= 4, takes, counter;
        for (k = 0; k < 3 * 32; k++) area[k] = 0;
        for (k = 0; k < 2; k++) {
            a[k].lock = &area[0];
            a[k].counter = own ? &area[32] : &area[1];
            a[k].kill = &area[64];
            a[k].n = 1u << log2n;
            a[k].nokill = nokill && !broken;
            a[k].broken = broken;
        }
        gettimeofday(&t0, NULL);
        for (k = 0; k < 2; k++) pthread_create(&t[k], NULL, run, &a[k]);
        for (k = 0; k < 2; k++) pthread_join(t[k], NULL);
        gettimeofday(&t1, NULL);
        takes = a[0].takes + a[1].takes;
        counter = *a[0].counter;
        printf("%s%s, %s: takes %u + %u = %u, counter %u, lost %d, inside %u %u, waits %u %u, fails %u %u, lock %u, %.2f s\n",
               broken ? "CONTROL (lock broken), " : "", (nokill && !broken) ? "no kill" : "kill",
               own ? "counter in its own line" : "counter in the lock's line",
               a[0].takes, a[1].takes, takes, counter, (int) (takes - counter), a[0].inside, a[1].inside,
               a[0].waits, a[1].waits, a[0].fails, a[1].fails, area[0],
               (t1.tv_sec - t0.tv_sec) + (t1.tv_usec - t0.tv_usec) / 1e6);
        if (a[0].takes != (1u << log2n) || a[1].takes != (1u << log2n)) fail++;
        if (!broken && (takes != counter || a[0].inside + a[1].inside != 0)) fail++;    /* the lock holds */
        if (broken && (takes == counter || a[0].inside + a[1].inside == 0)) fail++;     /* the detector sees */
    }
    printf(fail ? "XHW-LT-G5 FAIL\n" : "XHW-LT-G5 PASS\n");
    return fail != 0;
}
