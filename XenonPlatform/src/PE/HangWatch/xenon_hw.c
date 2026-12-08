/*
 * xenon_hw.c: the hang watch's hook, check and record (xenon_hw.h). Plain C: the same file is
 * compiled into the host test (test/xhw_test.c) with XHW_HOST_TEST, where the PowerPC parts are
 * replaced.
 */
#include "xenon_hw.h"

struct xhw_cpu   xhw_cpus[XHW_MAX_CPUS];
struct xhw_state xhw;

#define R32(base, off) (*(volatile unsigned int *) ((volatile unsigned char *) (base) + (off)))

void xhw_note(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
              unsigned int lr, unsigned int thread)
{
    struct xhw_sample *s = &c->s[c->ticks & (XHW_SAMPLES - 1)];

    s->tb     = tb;
    s->srr0   = srr0;
    s->srr1   = srr1;
    s->lr     = lr;
    s->thread = thread;
    c->ticks  = c->ticks + 1;         /* after the sample: a reader of ticks finds it complete */
}

/* d14: a processor taken offline is no longer watched. Its count goes back to 0 ("never started");
 * its next start counts from 1 and is watched again. Called by that processor itself, with
 * interrupts off, so no decrementer of its own can write the count in between. */
void xhw_park(struct xhw_cpu *c)
{
    c->ticks = 0;
}

/* The period of a 64-bit timebase, without 64-bit arithmetic (0 < shift < 32). */
unsigned int xhw_period(unsigned int tbu, unsigned int tbl, unsigned int shift)
{
    return (tbu << (32 - shift)) | (tbl >> shift);
}

/* One check a period. Returns 1 when a record is due; *mask: processors without decrementers. */
int xhw_check(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu,
              unsigned int *mask, int *beat_stalled)
{
    unsigned int i, m = 0, beats = st->beats;
    int b = 0;

    st->checks++;
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        unsigned int t = cpus[i].ticks;
        if (t == 0) {                 /* never started, or parked (xhw_park): not watched */
            st->same[i] = 0;
            st->seen_ticks[i] = 0;    /* d14: a restart after a park counts from 1 again */
            continue;
        }
        if (t == st->seen_ticks[i]) {
            st->same[i]++;
        } else {
            st->same[i] = 0;
            st->seen_ticks[i] = t;
        }
        if (st->same[i] >= st->cpu_limit) {
            m |= 1u << i;
        }
    }
    if (beats == 0) {                 /* not armed, or disarmed */
        st->seen_beats = 0;
        st->beat_same = 0;
    } else if (beats == st->seen_beats) {
        st->beat_same++;
        b = (st->beat_same >= st->beat_limit);
    } else {
        st->seen_beats = beats;
        st->beat_same = 0;
    }
    *mask = m;
    *beat_stalled = b;
    st->last_mask = m;
    st->last_beat_stalled = (unsigned int) b;
    if ((m == 0 && !b) || st->fires >= st->max_fires) {
        return 0;
    }
    if (st->fires != 0 && st->checks - st->fire_check < st->refire) {
        return 0;
    }
    st->fires++;
    st->fire_check = st->checks;
    return 1;
}

/* Text helpers: no snprintf, nothing that could take a lock. */
static unsigned int put(char *b, unsigned int n, unsigned int max, const char *s)
{
    while (*s != 0 && n + 1 < max) {
        b[n++] = *s++;
    }
    b[n] = 0;
    return n;
}

static unsigned int puthex(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    static const char hex[] = "0123456789abcdef";
    int k;
    for (k = 28; k >= 0 && n + 1 < max; k -= 4) {
        b[n++] = hex[(v >> k) & 15];
    }
    b[n] = 0;
    return n;
}

static unsigned int putdec(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    /* By repeated subtraction of powers of ten: no division. */
    static const unsigned int p[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
                                        10000u, 1000u, 100u, 10u, 1u };
    unsigned int i, d;
    int started = 0;

    for (i = 0; i < 10; i++) {
        for (d = 0; v >= p[i]; d++) {
            v -= p[i];
        }
        if (d != 0 || started || i == 9) {
            started = 1;
            if (n + 1 < max) {
                b[n++] = (char) ('0' + d);
            }
        }
    }
    b[n] = 0;
    return n;
}

unsigned int xhw_format(char *b, unsigned int max, const struct xhw_state *st, const struct xhw_cpu *cpus,
                        unsigned int ncpu, unsigned int mask, int beat_stalled, const char *why)
{
    unsigned int n = 0, i, j;

    if (max == 0) {
        return 0;
    }
    b[0] = 0;
    n = put(b, n, max, why);
    n = put(b, n, max, ": record ");
    n = putdec(b, n, max, st->fires);
    n = put(b, n, max, " of ");
    n = putdec(b, n, max, st->max_fires);
    n = put(b, n, max, ", check ");
    n = putdec(b, n, max, st->checks);
    n = put(b, n, max, ".\nProcessors without a decrementer for ");
    n = putdec(b, n, max, st->cpu_limit);
    n = put(b, n, max, " periods:");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        if (mask & (1u << i)) {
            n = put(b, n, max, " ");
            n = putdec(b, n, max, i);
        }
    }
    n = put(b, n, max, mask ? "" : " none");
    n = put(b, n, max, ". User heartbeat: ");
    if (st->beats == 0) {
        n = put(b, n, max, "not armed");
    } else {
        n = putdec(b, n, max, st->beats);
        n = put(b, n, max, " beats, unchanged for ");
        n = putdec(b, n, max, st->beat_same);
        n = put(b, n, max, beat_stalled ? " periods: STOPPED" : " periods");
    }
    n = put(b, n, max, ".\nPer processor, newest sample first: k or u (kernel or user), pc/lr; then the threads (SPRG1).\n");
    for (i = 0; i < ncpu && i < XHW_MAX_CPUS; i++) {
        const struct xhw_cpu *c = &cpus[i];
        unsigned int t = c->ticks, k;
        n = put(b, n, max, "cpu");
        n = putdec(b, n, max, i);
        n = put(b, n, max, " ticks ");
        n = putdec(b, n, max, t);
        n = put(b, n, max, " still ");
        n = putdec(b, n, max, st->same[i]);
        n = put(b, n, max, (mask & (1u << i)) ? " STOPPED:" : ":");
        k = (t < XHW_SAMPLES) ? t : XHW_SAMPLES;
        for (j = 0; j < k; j++) {
            const struct xhw_sample *s = &c->s[(t - 1 - j) & (XHW_SAMPLES - 1)];
            n = put(b, n, max, (s->srr1 & XHW_MSR_PR) ? " u" : " k");
            n = puthex(b, n, max, s->srr0);
            n = put(b, n, max, "/");
            n = puthex(b, n, max, s->lr);
        }
        n = put(b, n, max, "\n     th");
        for (j = 0; j < k; j++) {
            const struct xhw_sample *s = &c->s[(t - 1 - j) & (XHW_SAMPLES - 1)];
            n = put(b, n, max, " ");
            n = puthex(b, n, max, s->thread);
        }
        n = put(b, n, max, "\n");
    }
    return n;
}

#ifndef XHW_HOST_TEST

static char xhw_text[3072];

int xhw_claim(volatile unsigned int *period, unsigned int seen, unsigned int now)
{
    unsigned int prev;

    __asm__ volatile (
        "1: lwarx   %0,0,%1\n"
        "   cmpw    %0,%2\n"
        "   bne-    2f\n"
        "   stwcx.  %3,0,%1\n"
        "   bne-    1b\n"
        "   isync\n"
        "2:\n"
        : "=&r" (prev) : "r" (period), "r" (seen), "r" (now) : "cc", "memory");
    return prev == seen;
}

static inline unsigned int xhw_sprg1(void)
{
    unsigned int v;
    __asm__ volatile ("mfsprg %0,1" : "=r" (v));
    return v;
}

/* This processor's number, as the hook reads it (SPRG1 -> per_proc's cpu_number); -1 if unknown. */
static int xhw_self(void)
{
    unsigned int thread = xhw_sprg1(), cpu;

    if (thread == 0) {
        return -1;
    }
    cpu = *(volatile unsigned short *) R32(thread, XHW_ACT_PER_PROC);
    return (cpu < XHW_MAX_CPUS) ? (int) cpu : -1;
}

/* d14: XenonCPU::quiesceCPU, on the processor that goes offline, interrupts off. */
void xenon_hw_park_self(void)
{
    int cpu = xhw_self();

    if (cpu >= 0) {
        xhw_park(&xhw_cpus[cpu]);
        __asm__ volatile ("sync" ::: "memory");
    }
}

/* d14: XenonPE::haltRestart. Tiger's shutdown and restart do not stop the other processors
 * (halt_all_cpus calls PEHaltRestart directly), so the watch is switched off first: no record
 * of a machine that is going down on purpose. */
void xenon_hw_off(void)
{
    xhw.enabled = 0;
    __asm__ volatile ("sync" ::: "memory");
}

int xenon_hw_hook(int type, void *ssp, unsigned int dsisr, unsigned long long dar)
{
    unsigned int thread, cpu, tbu, tbl, tbu2, now, seen, mask;
    int beat_stalled;

    (void) dsisr;
    (void) dar;
    if (type != XHW_T_DECREMENTER || !xhw.enabled) {
        return XHW_NOT_HANDLED;
    }
    thread = xhw_sprg1();
    if (thread == 0) {
        return XHW_NOT_HANDLED;
    }
    cpu = *(volatile unsigned short *) R32(thread, XHW_ACT_PER_PROC);   /* per_proc's cpu_number */
    if (cpu >= XHW_MAX_CPUS) {
        return XHW_NOT_HANDLED;
    }
    do {
        __asm__ volatile ("mftbu %0" : "=r" (tbu));
        __asm__ volatile ("mftb %0"  : "=r" (tbl));
        __asm__ volatile ("mftbu %0" : "=r" (tbu2));
    } while (tbu != tbu2);
    xhw_note(&xhw_cpus[cpu], tbl, R32(ssp, XHW_SAVE_SRR0_LO), R32(ssp, XHW_SAVE_SRR1_LO),
             R32(ssp, XHW_SAVE_LR_LO), thread);

    now  = xhw_period(tbu, tbl, xhw.shift);
    seen = xhw.period;
    if (now == seen || !xhw_claim(&xhw.period, seen, now)) {
        return XHW_NOT_HANDLED;
    }
    __asm__ volatile ("sync" ::: "memory");
    if (xhw_check(&xhw, xhw_cpus, XHW_MAX_CPUS, &mask, &beat_stalled) && xhw.emit != 0) {
        unsigned int len = xhw_format(xhw_text, sizeof(xhw_text), &xhw, xhw_cpus, XHW_MAX_CPUS, mask,
                                      beat_stalled, "XenonPE hang watch (no panic)");
        xhw.emit(xhw_text, len);
    }
    __asm__ volatile ("sync" ::: "memory");
    return XHW_NOT_HANDLED;
}

#endif
