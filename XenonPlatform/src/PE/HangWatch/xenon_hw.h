/*
 * xenon_hw.h: the hang watch (platform, 2026-12-08; docs/platform-log.md, "a record of where each
 * processor is at a hang", W1 to W3). Behind the personality key XenonHangWatch, off by default.
 *
 * W1: a hook on perfIntHook (osfmk/ppc/interrupt.c, xnu-792.24.17: called for every interrupt type
 *     before the switch; a return other than KERN_SUCCESS goes on to the normal handling). On each
 *     decrementer interrupt (T_DECREMENTER, 0x24) it writes SRR0, SRR1, LR, SPRG1 (the thread) and the
 *     timebase into its own processor's ring of 8. Each processor writes only its own ring: no lock.
 * W2: once a period (timebase >> shift; 26 is 1.35 s at 49.875 MHz), the first processor to see the
 *     new period claims it (lwarx/stwcx.) and checks: a processor that has ticked before and had no
 *     decrementer for cpu_limit periods in a row, or a user heartbeat (XenonPE property
 *     XenonHangWatchBeat, set once a second by xhwbeat) unchanged for beat_limit periods once armed.
 * W3: on a trigger, the record (all rings) goes to emit(): the RAM record, the screen, and the panic
 *     sinks behind XenonHangWatchSinks. At most max_fires records, refire periods apart. No panic.
 *
 * Kernel rules: no new import (perfIntHook and interrupt() are found at run time), no 64-bit
 * division, no lock, no allocation, no logging at interrupt time.
 */
#ifndef XENON_HW_H
#define XENON_HW_H

#define XHW_MAX_CPUS       6
#define XHW_SAMPLES        8          /* a power of two */
#define XHW_T_DECREMENTER  0x24       /* exception.h: 0x09 * T_VECTOR_SIZE (4) */
#define XHW_NOT_HANDLED    5          /* KERN_FAILURE: interrupt() goes on as without the hook */

/* savearea (osfmk/ppc/savearea.h): 64-bit save_srr0 at 0x180, save_srr1 0x188, save_lr 0x198; low words. */
#define XHW_SAVE_SRR0_LO   0x184
#define XHW_SAVE_SRR1_LO   0x18C
#define XHW_SAVE_LR_LO     0x19C
#define XHW_ACT_PER_PROC   0x200      /* thread (SPRG1) -> per_proc, as the AltiVec hook reads it */
#define XHW_MSR_PR         0x4000     /* SRR1: the interrupted code ran in user mode */

struct xhw_sample {
    unsigned int tb;                  /* timebase, low word */
    unsigned int srr0;                /* where the processor was */
    unsigned int srr1;                /* its MSR (PR: user mode) */
    unsigned int lr;
    unsigned int thread;              /* SPRG1 */
};

struct xhw_cpu {                      /* 256 bytes: two of the Xenon's 128-byte lines, one per processor */
    volatile unsigned int ticks;      /* decrementer interrupts seen; s[ticks % XHW_SAMPLES] is next */
    unsigned int          pad0[3];
    struct xhw_sample     s[XHW_SAMPLES];
    unsigned int          pad1[(256 - 16 - XHW_SAMPLES * 20) / 4];
} __attribute__((aligned(128)));

struct xhw_state {
    volatile unsigned int enabled;
    volatile unsigned int period;     /* the last period claimed for a check */
    unsigned int          shift;      /* a period is 2^shift timebase ticks */
    volatile unsigned int beats;      /* the user heartbeat's counter; 0: not armed */
    unsigned int          cpu_limit, beat_limit, refire, max_fires;
    /* written only by the processor that holds the current period */
    unsigned int          checks, fires, fire_check;
    unsigned int          seen_ticks[XHW_MAX_CPUS], same[XHW_MAX_CPUS];
    unsigned int          seen_beats, beat_same;
    unsigned int          last_mask, last_beat_stalled;
    void                (*emit)(const char *text, unsigned int len);
};

extern struct xhw_cpu   xhw_cpus[XHW_MAX_CPUS];
extern struct xhw_state xhw;

int  xenon_hw_hook(int type, void *ssp, unsigned int dsisr, unsigned long long dar);
void xenon_hw_park_self(void);        /* d14: XenonCPU::quiesceCPU (this processor goes offline) */
void xenon_hw_off(void);              /* d14: XenonPE::haltRestart (shutdown, restart) */

/* The parts without hardware access (host test: test/xhw_test.c). */
void         xhw_park(struct xhw_cpu *c);
void         xhw_note(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
                      unsigned int lr, unsigned int thread);
int          xhw_check(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu,
                       unsigned int *mask, int *beat_stalled);
unsigned int xhw_format(char *buf, unsigned int max, const struct xhw_state *st, const struct xhw_cpu *cpus,
                        unsigned int ncpu, unsigned int mask, int beat_stalled, const char *why);
int          xhw_claim(volatile unsigned int *period, unsigned int seen, unsigned int now);
unsigned int xhw_period(unsigned int tbu, unsigned int tbl, unsigned int shift);

#endif
