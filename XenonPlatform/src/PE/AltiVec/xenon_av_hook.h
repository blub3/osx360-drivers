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
    XAV_R_EMULATE_COLD,     /* not a refusal: user mode, VEC off, emulated on the thread's saved vector
                               context (key XenonAltiVecColdEmulate; xav_emulate_cold()) */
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
    int          cold;          /* user mode, VEC off: the key is on, pfAltivec, and the thread's saved
                                   vector context is at this level and live nowhere (xav_hw_cold_area) */
};

/* Why a cold word (user mode, VEC off, a word av_emu knows, key on) was still refused as "no vec". */
enum {
    XAV_C_NO_FEATURE = 0,   /* pfAltivec off: VSCR is not in the savearea */
    XAV_C_NO_CONTEXT,       /* curctx is 0 */
    XAV_C_LIVE_HERE,        /* curctx is this processor's VMX_owner (VEC off for another reason) */
    XAV_C_OTHER_CPU,        /* VMXcpu is another processor: the context may be live there */
    XAV_C_NO_SAVE,          /* no VMXsave area: vec_switch would initialise, there is nothing to change */
    XAV_C_LEVEL,            /* the top VMXsave area belongs to another level */
    XAV_C_COUNT
};

/* Counters, one set per processor (each written only with interrupts off on its own processor). */
struct xav_counters {
    unsigned int       program;             /* T_PROGRAM traps seen */
    unsigned int       emulated_kernel;
    unsigned int       emulated_user;       /* the cold ones included */
    unsigned int       emulated_cold;       /* of emulated_user: on the saved context */
    unsigned int       cold_refused[XAV_C_COUNT];   /* of refused[XAV_R_NO_VEC], key on only */
    unsigned int       refused[XAV_R_COUNT];
    unsigned long long ticks;               /* timebase ticks inside the hook, emulated words only */
};

/*
 * The key XenonAltiVecColdEmulate: set by XenonPE before the hook is installed; 0 keeps 0.0.5d9's path.
 * ONE PROCESSOR ONLY: the cold path changes a saved vector area without taking the context's
 * VMXsync lock (vec_switch and vec_save take it). With one processor running, interrupts off in
 * the hook and the thread itself trapping, nothing else can touch the area; with more it could.
 * CLAUDE.md section 12 keeps every AltiVec profile at one processor.
 */
extern unsigned int xav_cold_enabled;

/*
 * The key XenonAltiVecTrapPages (off by default): which user pages the emulated words come from.
 * One table per processor, written only by its own processor with interrupts off in the hook.
 * page[] holds (address >> 12) + 1, 0 = empty; a page that finds no free slot counts in other.
 */
#define XAV_PAGE_SLOTS 32
struct xav_pages {
    unsigned int page[XAV_PAGE_SLOTS];
    unsigned int count[XAV_PAGE_SLOTS];
    unsigned int other;
};
extern unsigned int     xav_pages_enabled;
extern struct xav_pages xav_pages[XAV_MAX_CPUS];
void xav_page_note(struct xav_pages *p, unsigned int addr);

int  xav_decide(const struct xav_trap *t);
void xav_emulate_cold(void *ssp, volatile unsigned char *area, unsigned int word);
unsigned long xav_cold_pick(unsigned int ctx, unsigned int owner, unsigned int ctx_cpu, unsigned int cpu,
                            unsigned int top, unsigned int top_level, unsigned int level, unsigned int *why);
void xav_sum_counters(struct xav_counters *sum);
int  xenon_av_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar);

#endif
