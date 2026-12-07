/*
 * xenon_av_hook.h: XenonPlatform's AltiVec emulation hook (AV-5, step A).
 *
 * The plan: docs/platform-log.md on platform/sc1-sensors, entry "AltiVec in the kernel, a plan"
 * (2026-12-07), with its additions. trap() calls perfTrapHook first, with interrupts off
 * (xnu-792.24.17 osfmk/ppc/trap.c:138-139). This hook emulates a word av_emu knows when every
 * condition of xav_decide() holds, and returns KERN_FAILURE otherwise, so Tiger goes on exactly
 * as without a hook. It imports nothing from the kernel.
 */
#ifndef XENON_AV_HOOK_H
#define XENON_AV_HOOK_H

#define XAV_MAX_CPUS 8

/* Why the hook did or did not emulate a program trap. */
enum {
    XAV_R_EMULATE = 0,      /* every condition holds */
    XAV_R_NOT_PROGRAM,      /* not T_PROGRAM (never counted: every other trap passes through here) */
    XAV_R_NOT_ILLEGAL,      /* SRR1 does not say "illegal instruction" */
    XAV_R_NOT_PASSED,       /* save_misc3 is not 1: Emulate64 did not pass the word along */
    XAV_R_VM,               /* the thread runs a virtual machine: save_misc2 is stale */
    XAV_R_NO_VEC,           /* MSR[VEC] was off at the trap: the registers are not live */
    XAV_R_CASE_B,           /* user mode, but this thread does not own the unit here */
    XAV_R_NOT_MINE,         /* not primary opcode 4, or not a word av_emu knows */
    XAV_R_MISMATCH,         /* kernel mode: save_misc2 is not the word at SRR0, or no translation */
    XAV_R_INTS_ON,          /* MSR[EE] was on at the hook's entry: never expected (trap.c:138-139);
                               checked by the hook itself before anything else, not by xav_decide() */
    XAV_R_COUNT
};

/* What xav_decide() looks at. owner and word_matches are filled in only where they apply. */
struct xav_trap {
    unsigned int trapno;
    unsigned int srr1;          /* low word of save_srr1 */
    unsigned int misc3;         /* save_misc3 */
    unsigned int spcflags;      /* per_proc spcFlags */
    unsigned int word;          /* save_misc2: the word Emulate64 fetched */
    int          owner;         /* user mode: VMX_owner is this thread's context on this processor */
    int          word_matches;  /* kernel mode: the word at SRR0 equals save_misc2 */
};

/* Counters, one set per processor (each written only with interrupts off on its own processor). */
struct xav_counters {
    unsigned int       program;             /* T_PROGRAM traps seen */
    unsigned int       emulated_kernel;
    unsigned int       emulated_user;
    unsigned int       refused[XAV_R_COUNT];
    unsigned long long ticks;               /* timebase ticks inside the hook, emulated words only */
};

int  xav_decide(const struct xav_trap *t);
void xav_sum_counters(struct xav_counters *sum);
int  xenon_av_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar);

#endif
