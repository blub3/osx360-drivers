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
                                   vector context is at this level, not live here, and held under its
                                   VMXsync lock (xav_cold_take in xenon_av_hook.c) */
};

/* Why a cold word (user mode, VEC off, a word av_emu knows, key on) was still refused as "no vec". */
enum {
    XAV_C_NO_FEATURE = 0,   /* pfAltivec off: VSCR is not in the savearea */
    XAV_C_NO_CONTEXT,       /* curctx is 0 */
    XAV_C_LIVE_HERE,        /* curctx is this processor's VMX_owner (VEC off for another reason) */
    XAV_C_OTHER_CPU,        /* up to 0.0.5d28 only: VMXcpu named another processor. Since the
                               multi-processor fix the context is claimed instead; never counted */
    XAV_C_NO_SAVE,          /* no VMXsave area: vec_switch would initialise, there is nothing to change */
    XAV_C_LEVEL,            /* the top VMXsave area belongs to another level */
    XAV_C_LOCK_BUSY,        /* the context's VMXsync stayed taken for XAV_SYNC_TICKS (vec_switch would
                               panic after LockTimeOut); nothing was changed */
    XAV_C_BAD_CPU,          /* VMXcpu names another processor at or above XAV_MAX_CPUS */
    XAV_C_COUNT
};

/*
 * The forms (0.0.5d32): av_emu's set has 32 names (the 22, the 7 in doubt, dst, dstst, dss).
 * Each processor keeps a slot per form it has emulated, keyed by the pointer av_emu_name()
 * returns, so the hook holds no copy of av_emu's encodings and needs no string compare.
 */
#define XAV_FORM_SLOTS 32

/* The parts of an emulated word's time in the hook (key XenonAltiVecStageTicks, 0.0.5d32). With
   the key on they add up to ticks; each part costs one more timebase read. */
enum {
    XAV_S_DECIDE = 0,   /* warm: from the first stamp to the decision (the trap's fields, owner, xav_decide) */
    XAV_S_SAVE,         /* warm: VEC on, the 4 named registers out of the unit, VSCR read */
    XAV_S_EMU,          /* warm: av_emu */
    XAV_S_BACK,         /* warm: vD into the unit, VSCR written, MSR back, SRR0 + 4, the counters */
    XAV_S_COLD_TAKE,    /* cold: from the first stamp until the saved area is held (decide, lock, claim) */
    XAV_S_COLD_EMU,     /* cold: av_emu on the saved area, the area written, the lock let go, the counters */
    XAV_S_COUNT
};

/* Counters, one set per processor (each written only with interrupts off on its own processor). */
struct xav_counters {
    unsigned int       program;             /* T_PROGRAM traps seen */
    unsigned int       emulated_kernel;
    unsigned int       emulated_user;       /* the cold ones included */
    unsigned int       emulated_cold;       /* of emulated_user: on the saved context */
    unsigned int       cold_claimed;        /* of emulated_cold: VMXcpu named another processor, and
                                               the context was claimed for this one (states C and D) */
    unsigned int       cold_owner_cleared;  /* of cold_claimed: that processor's VMX_owner still named
                                               the context and was cleared (state D) */
    unsigned int       cold_lock_waits;     /* cold words that found the context's VMXsync taken */
    unsigned int       cold_refused[XAV_C_COUNT];   /* of refused[XAV_R_NO_VEC], key on only */
    unsigned int       refused[XAV_R_COUNT];
    unsigned long long ticks;               /* timebase ticks inside the hook, emulated words only */
    unsigned long long ticks_cold;          /* of ticks: the cold words (0.0.5d32) */
    unsigned long long stage[XAV_S_COUNT];  /* key XenonAltiVecStageTicks only (0.0.5d32) */
    const char        *form_name[XAV_FORM_SLOTS];   /* av_emu_name()'s string of each form, in the
                                                       order first seen here; 0 = free (0.0.5d32) */
    unsigned int       form_count[XAV_FORM_SLOTS];  /* emulated words of that form: warm and cold,
                                                       user and kernel */
    unsigned int       form_other;          /* emulated words that found no free slot: never expected */
};

/* The key XenonAltiVecStageTicks (0.0.5d32): set by XenonPE before the hook is installed; 0 = off. */
extern unsigned int xav_stage_enabled;

/*
 * The key XenonAltiVecColdEmulate: set by XenonPE before the hook is installed; 0 keeps 0.0.5d9's path.
 * ANY NUMBER OF PROCESSORS (altivec/mp-cold-fix; up to 0.0.5d28 one processor only): the cold path
 * changes the saved vector area under the context's VMXsync lock, taken as vec_switch takes it,
 * and claims the context for this processor as vec_switch does when VMXcpu names another one
 * (xav_cold_take in xenon_av_hook.c, and altivec/LOG.md, "the cold path on more than one
 * processor"). XenonPE clears the key when xav_find_sync() does not find the lock's words.
 */
extern unsigned int xav_cold_enabled;

/*
 * The thread's per_proc and curctx offsets (0.0.5d26), taken from vec_switch's first words by
 * xav_find_thread_offsets() before the hook is installed: Tiger 0x200 and 0x1B0, Leopard 10.5.8
 * 0x240 and 0x1F0. The hook is not installed if the words differ.
 */
extern unsigned int xav_act_per_proc, xav_act_curctx;
int  xav_find_thread_offsets(const volatile unsigned int *code, unsigned int *per_proc, unsigned int *curctx);

/*
 * The lock and the per_proc table for the cold path (altivec/mp-cold-fix), checked in Tiger's own
 * words before the key is honoured: vec_switch's first words address VMXsync at 0x1C of the context
 * (addi r15,r22,0x1C), and toss_live_vec reaches the processor a context was live on through
 * PerProcTable with entries of 16 bytes, ppe_vaddr at 0xC and VMX_owner at 0x34 of the per_proc,
 * the table's address in its lis/ori equal to the symbol _PerProcTable. Returns 1 and the table's
 * address, or 0 if any word differs. Tiger 0x365000, Leopard 10.5.8 0x42B000 (otool, the G5).
 */
extern unsigned int xav_per_proc_table;
int  xav_find_sync(const volatile unsigned int *vec_switch, const volatile unsigned int *toss_live_vec,
                   unsigned int per_proc_table_symbol, unsigned int *per_proc_table);

#if defined(XAV_SYNC_PRIMITIVES) && defined(__ppc__)
/*
 * The lock, the claim and the compare-and-clear as Tiger does them (xnu-792.24.17 cswtch.s; the same
 * words in Tiger's and Leopard's kernels on the G5). Used by the hook in the kernel, and by the host
 * test on the G5 with two threads on two processors. No kernel symbol, nothing privileged.
 */

/* One try at a VMXsync word (vec_switch, cswtch.s:1495-1503): lwarx; if 0, stwcx. 1 and isync.
   Returns 1 if taken. If held, 0, and the reservation is given up by storing back the value read
   (stwcx. stores only if nothing else stored since the lwarx), where vec_switch stores to
   lgKillResv. */
static __inline__ int xav_sync_try(volatile unsigned int *w)
{
    unsigned int old;

    __asm__ __volatile__ (
        "1:     lwarx   %0,0,%2\n"
        "       cmpwi   %0,0\n"
        "       bne-    2f\n"
        "       stwcx.  %1,0,%2\n"
        "       bne-    1b\n"
        "       isync\n"
        "       b       3f\n"
        "2:     stwcx.  %0,0,%2\n"
        "3:\n"
        : "=&r" (old) : "r" (1u), "r" (w) : "cr0", "memory");
    return old == 0;
}

/* Release (vec_switch, cswtch.s:1578-1580, has eieio; sync also orders the area's loads). */
static __inline__ void xav_sync_release(volatile unsigned int *w)
{
    __asm__ __volatile__ ("sync" : : : "memory");
    *w = 0;
}

/* The claim (vec_switch, cswtch.s:1513: "Claim context for us", stw VMXcpu then eieio). */
static __inline__ void xav_sync_claim(volatile unsigned int *vmxcpu, unsigned int cpu)
{
    *vmxcpu = cpu;
    __asm__ __volatile__ ("eieio" : : : "memory");
}

/* VMX_owner cleared if it is ctx, else stored back unchanged, retried until the stwcx. holds: the
   loop of vswinvothr and tlvinvothr (cswtch.s:1538-1546, 1733-1741). Returns 1 if it was ctx. */
static __inline__ int xav_sync_owner_clear(volatile unsigned int *owner, unsigned int ctx)
{
    unsigned int old, keep;

    __asm__ __volatile__ (
        "1:     lwarx   %0,0,%3\n"
        "       li      %1,0\n"
        "       cmplw   %0,%2\n"
        "       beq-    2f\n"
        "       mr      %1,%0\n"
        "2:     stwcx.  %1,0,%3\n"
        "       bne-    1b\n"
        : "=&r" (old), "=&r" (keep) : "r" (ctx), "r" (owner) : "cr0", "memory");
    return old == ctx;
}
#endif

int  xav_decide(const struct xav_trap *t);
void xav_emulate_cold(void *ssp, volatile unsigned char *area, unsigned int word);
unsigned long xav_cold_pick(unsigned int ctx, unsigned int owner, unsigned int ctx_cpu, unsigned int cpu,
                            unsigned int top, unsigned int top_level, unsigned int level, unsigned int *why);
void xav_sum_counters(struct xav_counters *sum);
/* The forms of all processors, merged by name: up to max of them into name[] and count[]; returns
   how many. Words of a form beyond max, and every processor's form_other, go into *other. */
unsigned int xav_sum_forms(const char **name, unsigned int *count, unsigned int max, unsigned int *other);
int  xenon_av_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar);

#endif
