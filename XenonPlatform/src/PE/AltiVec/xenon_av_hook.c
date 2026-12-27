/*
 * xenon_av_hook.c: XenonPlatform's AltiVec emulation hook (AV-5, step A). See xenon_av_hook.h.
 *
 * Offsets are xnu-792.24.17's (Tiger 10.4.11), each found in the kernel's code by the altivec
 * thread (altivec/emu/KERNEL-DESIGN.md, sections 3 and 4):
 *   savearea: save_misc2 +0x58, save_misc3 +0x5C, save_srr0 +0x180, save_srr1 +0x188 (64-bit fields,
 *             low word at +4), save_vscr +0x1C0 (word 3 at +0x1CC)
 *   thread:   per_proc +0x200 (ACT_PER_PROC), curctx +0x1B0; SPRG1 is the current thread
 *   per_proc: cpu_number +0x0 (16 bits), spcFlags +0x14, VMX_owner +0x34
 *   facility_context: VMXsave +0x10, VMXlevel +0x14, VMXcpu +0x18, VMXsync +0x1C
 *   PerProcTable: 16 bytes an entry, ppe_vaddr +0xC (the cold path on more than one processor;
 *             checked in the kernel's own words by xav_find_sync before the key is honoured)
 * The registers are reached in the unit ("way 2"): the trapping code had MSR[VEC] on, and with
 * interrupts off nothing saves or changes the unit until the hook returns.
 *
 * No kernel import, no 64-bit division, no floating point. Built into the kext with the host
 * test (test/xav_test.c) compiling the same file with XAV_HOST_TEST and its own xav_hw_*.
 */
#ifndef XAV_HOST_TEST
#define XAV_SYNC_PRIMITIVES             /* xav_sync_* from xenon_av_hook.h: the lock, the claim, the clear */
#endif
#include "av_emu.h"
#include "xenon_av_hook.h"

#define XAV_KERN_SUCCESS   0
#define XAV_KERN_FAILURE   5
#define XAV_T_PROGRAM      0x1C        /* 0x07 * T_VECTOR_SIZE; the census saw 0x1C */

#define XAV_SAVE_MISC2     0x58
#define XAV_SAVE_MISC3     0x5C
#define XAV_SAVE_SRR0_LO   0x184
#define XAV_SAVE_SRR1_LO   0x18C
#define XAV_SAVE_VSCR3     0x1CC
#define XAV_SAVE_VRSAVE    0x1BC       /* savearea.h: save_vrsave, before save_vscr (0x1C0) */
#define XAV_SAV_PREV_LO    0x04        /* savearea_comm: SAVprev+4, the level below this savearea */
#define XAV_SAV_LEVEL      0x18        /* savearea_comm: save_level ("Context ID") */
#define XAV_VEC_VRVALID    0x7C        /* savearea_vec: save_vrvalid, top bit = v0 (vr_load's cntlzw) */
#define XAV_VEC_VR0        0x80        /* savearea_vec: save_vr0 ("offset 0x0080"), 16 bytes each */
#define XAV_VR_EMPTY       0x7FFFDEADu /* what vec_switch loads into a register it has no copy of
                                          (cswtch.s:1549, 2171: v31 = 0x7FFFDEAD in all four words) */

#define XAV_PP_SPCFLAGS    0x14
#define XAV_PP_VMXOWNER    0x34
#define XAV_FC_VMXSAVE     0x10        /* thread.h: facility_context.VMXsave */
#define XAV_FC_VMXCPU      0x18
#define XAV_FC_VMXSYNC     0x1C        /* vec_switch: addi r15,r22,0x1C (la r15,VMXsync(r22)) */
#define XAV_PPE_SIZE       16          /* PerProcTable entry (toss_live_vec: mulli r11,r11,0x10) */
#define XAV_PPE_VADDR      0x0C        /* ppe_vaddr (toss_live_vec: lwz r11,0xC(r11)) */
#define XAV_SYNC_TICKS     50000u      /* the longest wait for VMXsync: 1 ms of Xenon's 50 MHz timebase */

#define XAV_SRR1_PRG_ILL   0x00080000u /* proc_reg.h: SRR1_PRG_ILL_INS, bit 12 */
#define XAV_MSR_VEC        0x02000000u
#define XAV_MSR_EE         0x00008000u
#define XAV_MSR_PR         0x00004000u
#define XAV_MSR_IR_DR      0x00000030u
#define XAV_RUNNING_VM     0x08000000u /* thread.h: runningVM in spcFlags */
#define XAV_PF_ALTIVEC     0x40000000u /* exception.h: pfAltivec; SPRG2 holds the features */

#define R32(p, off)  (*(volatile unsigned int *) ((volatile unsigned char *) (p) + (off)))

struct xav_counters xav_count[XAV_MAX_CPUS];
unsigned int        xav_cold_enabled = 0;
unsigned int        xav_stage_enabled = 0;

/*
 * The cold case's conditions, pure, read under the context's VMXsync: the context exists, is not
 * this processor's VMX_owner, and its top VMXsave area is at the trap's level. VMXcpu may name
 * another processor (the thread moved since its registers were saved): the caller claims the
 * context then; only a number the per_proc table cannot hold is refused. (Up to 0.0.5d28 any
 * other processor was refused as XAV_C_OTHER_CPU.)
 */
unsigned long xav_cold_pick(unsigned int ctx, unsigned int owner, unsigned int ctx_cpu, unsigned int cpu,
                            unsigned int top, unsigned int top_level, unsigned int level, unsigned int *why)
{
    if (ctx == 0)
        *why = XAV_C_NO_CONTEXT;
    else if (owner == ctx)
        *why = XAV_C_LIVE_HERE;
    else if (top == 0)
        *why = XAV_C_NO_SAVE;
    else if (top_level != level)
        *why = XAV_C_LEVEL;
    else if ((ctx_cpu != cpu) && (ctx_cpu >= XAV_MAX_CPUS))
        *why = XAV_C_BAD_CPU;
    else
        return top;
    return 0;
}

/* ------------------------------------------------ the thread's offsets, from vec_switch (pure) */

/*
 * vec_switch begins (cswtch.s, the same in xnu-792.24.17 and xnu-1228.15.4; otool -tv of both
 * kernels on the G5):
 *   mfsprg r17,1 / lwz r26,ACT_PER_PROC(r17) / ... / lwz r22,VMXowner(r26) / ... /
 *   lwz r27,ACT_MACT_PCB(r17) / lwz r29,curctx(r17) / ... / lwz r18,VMXcpu(r22) / ... /
 *   lwz r30,VMXsave(r22)
 * Tiger: ACT_PER_PROC 0x200, pcb 0x1A8, curctx 0x1B0. Leopard 10.5.8: 0x240, 0x1E8, 0x1F0.
 * Every other offset the hook uses is checked in the same words: VMXowner 0x34, VMXcpu 0x18,
 * VMXsave 0x10; and machine_thread's layout (the same in both): curctx = pcb + 8,
 * per_proc = pcb + 0x58. Returns 1 and the two offsets, or 0 if any word differs.
 */
unsigned int xav_act_per_proc = 0, xav_act_curctx = 0;

#define XAV_W_MFSPRG_R17_1     0x7E3142A6u     /* mfspr r17,sprg1 */
#define XAV_W_LWZ_R26_R17      0x83510000u     /* lwz r26,d(r17) */
#define XAV_W_LWZ_R22_34_R26   0x82DA0034u     /* lwz r22,0x34(r26): VMXowner */
#define XAV_W_LWZ_R27_R17      0x83710000u     /* lwz r27,d(r17): ACT_MACT_PCB */
#define XAV_W_LWZ_R29_R17      0x83B10000u     /* lwz r29,d(r17): curctx */
#define XAV_W_LWZ_R18_18_R22   0x82560018u     /* lwz r18,0x18(r22): VMXcpu */
#define XAV_W_LWZ_R30_10_R22   0x83D60010u     /* lwz r30,0x10(r22): VMXsave */
#define XAV_VS_WORDS           24

int xav_find_thread_offsets(const volatile unsigned int *code, unsigned int *per_proc, unsigned int *curctx)
{
    unsigned int i, w, pp = 0, pcb = 0, cc = 0;
    int n_pp = 0, n_own = 0, n_pcb = 0, n_cc = 0, n_cc29 = 0, n_cpu = 0, n_save = 0;

    if (code[0] != XAV_W_MFSPRG_R17_1)
        return 0;
    for (i = 1; i < XAV_VS_WORDS; i++) {
        w = code[i];
        if ((w & 0xFFFF0000u) == XAV_W_LWZ_R26_R17) {
            pp = w & 0xFFFFu;           /* negative: refused by the sums below */
            n_pp++;
        } else if (w == XAV_W_LWZ_R22_34_R26) {
            n_own += (n_pp == 1);
        } else if ((w & 0xFFFF0000u) == XAV_W_LWZ_R27_R17) {
            n_pcb++;                            /* every pcb load counts; the one must have curctx next */
            if ((i + 1 < XAV_VS_WORDS) && ((code[i + 1] & 0xFFFF0000u) == XAV_W_LWZ_R29_R17)) {
                pcb = w & 0xFFFFu;
                cc  = code[i + 1] & 0xFFFFu;
                n_cc++;
            }
        } else if ((w & 0xFFFF0000u) == XAV_W_LWZ_R29_R17) {
            n_cc29++;                   /* every curctx load, the one after the pcb load included */
        } else if (w == XAV_W_LWZ_R18_18_R22) {
            n_cpu += (n_own == 1);
        } else if (w == XAV_W_LWZ_R30_10_R22) {
            n_save += (n_own == 1);
        }
    }
    /* exactly one of each; the one curctx load is the one right after the one pcb load */
    if ((n_pp != 1) || (n_own != 1) || (n_pcb != 1) || (n_cc != 1) || (n_cc29 != 1) || (n_cpu != 1) || (n_save != 1))
        return 0;
    if ((pp & 0x8000u) || (pcb & 0x8000u) || (cc & 0x8000u) || (cc != pcb + 8) || (pp != pcb + 0x58))
        return 0;
    *per_proc = pp;
    *curctx   = cc;
    return 1;
}

/* ------------------------------------- the lock and the per_proc table, from Tiger's words (pure) */

/*
 * vec_switch addresses the old owner's lock in its first words; toss_live_vec (cswtch.s:1724-1741,
 * tlvnotours) finds the processor a context was live on in seven words in a row. Both read with
 * otool on the G5 in Tiger's and Leopard 10.5.8's kernels, the same words but the table's address:
 *   lwz r11,0x18(r3)     VMXcpu
 *   lis r12,hi           PerProcTable (Tiger 0x0036, Leopard 0x0042)
 *   mulli r11,r11,0x10   ppeSize
 *   ori r12,r12,lo       PerProcTable (Tiger 0x5000, Leopard 0xB000)
 *   li r10,0x34          VMXowner
 *   add r11,r12,r11
 *   lwz r11,0xC(r11)     ppe_vaddr
 */
unsigned int xav_per_proc_table = 0;

#define XAV_W_ADDI_R15_R22_1C  0x39F6001Cu     /* addi r15,r22,0x1C: la r15,VMXsync(r22) */
#define XAV_W_LWZ_R11_18_R3    0x81630018u     /* lwz r11,0x18(r3) */
#define XAV_W_LIS_R12          0x3D800000u     /* lis r12,hi */
#define XAV_W_MULLI_R11_10     0x1D6B0010u     /* mulli r11,r11,0x10 */
#define XAV_W_ORI_R12_R12      0x618C0000u     /* ori r12,r12,lo */
#define XAV_W_LI_R10_34        0x39400034u     /* li r10,0x34 */
#define XAV_W_ADD_R11_R12_R11  0x7D6C5A14u     /* add r11,r12,r11 */
#define XAV_W_LWZ_R11_C_R11    0x816B000Cu     /* lwz r11,0xC(r11) */
#define XAV_TLV_WORDS          48              /* toss_live_vec is 40 words in both kernels */

int xav_find_sync(const volatile unsigned int *vs, const volatile unsigned int *tlv,
                  unsigned int per_proc_table_symbol, unsigned int *per_proc_table)
{
    unsigned int i, n_sync = 0, n_seq = 0, table = 0;

    for (i = 0; i < XAV_VS_WORDS; i++)
        n_sync += (vs[i] == XAV_W_ADDI_R15_R22_1C);
    for (i = 0; i + 7 <= XAV_TLV_WORDS; i++)
        if ((tlv[i] == XAV_W_LWZ_R11_18_R3) && ((tlv[i + 1] & 0xFFFF0000u) == XAV_W_LIS_R12) &&
            (tlv[i + 2] == XAV_W_MULLI_R11_10) && ((tlv[i + 3] & 0xFFFF0000u) == XAV_W_ORI_R12_R12) &&
            (tlv[i + 4] == XAV_W_LI_R10_34) && (tlv[i + 5] == XAV_W_ADD_R11_R12_R11) &&
            (tlv[i + 6] == XAV_W_LWZ_R11_C_R11)) {
            table = ((tlv[i + 1] & 0xFFFFu) << 16) | (tlv[i + 3] & 0xFFFFu);
            n_seq++;
        }
    if ((n_sync != 1) || (n_seq != 1) || (table == 0) || (table != per_proc_table_symbol))
        return 0;
    *per_proc_table = table;
    return 1;
}

#ifndef XAV_HOST_TEST
/* ------------------------------------------------------------------ the hardware, PowerPC only */

/*
 * Stubs, written as words so that nothing is compiled with -maltivec. Each table entry is two
 * words: the vector instruction with r3 as the address, then blr. Every buffer is 16-byte aligned.
 */
extern char xav_stvx_table[], xav_lvx_table[];
extern unsigned int xav_mfvscr(void *buf32);
extern void xav_mtvscr(void *buf32, unsigned int vscr);

__asm__(
    ".text\n"
    ".align 4\n"
    ".globl _xav_stvx_table\n"
    "_xav_stvx_table:\n"
    ".long 0x7C0019CE, 0x4E800020\n"   /* stvx v0,0,r3; blr */
    ".long 0x7C2019CE, 0x4E800020\n"   /* stvx v1,0,r3; blr */
    ".long 0x7C4019CE, 0x4E800020\n"   /* stvx v2,0,r3; blr */
    ".long 0x7C6019CE, 0x4E800020\n"   /* stvx v3,0,r3; blr */
    ".long 0x7C8019CE, 0x4E800020\n"   /* stvx v4,0,r3; blr */
    ".long 0x7CA019CE, 0x4E800020\n"   /* stvx v5,0,r3; blr */
    ".long 0x7CC019CE, 0x4E800020\n"   /* stvx v6,0,r3; blr */
    ".long 0x7CE019CE, 0x4E800020\n"   /* stvx v7,0,r3; blr */
    ".long 0x7D0019CE, 0x4E800020\n"   /* stvx v8,0,r3; blr */
    ".long 0x7D2019CE, 0x4E800020\n"   /* stvx v9,0,r3; blr */
    ".long 0x7D4019CE, 0x4E800020\n"   /* stvx v10,0,r3; blr */
    ".long 0x7D6019CE, 0x4E800020\n"   /* stvx v11,0,r3; blr */
    ".long 0x7D8019CE, 0x4E800020\n"   /* stvx v12,0,r3; blr */
    ".long 0x7DA019CE, 0x4E800020\n"   /* stvx v13,0,r3; blr */
    ".long 0x7DC019CE, 0x4E800020\n"   /* stvx v14,0,r3; blr */
    ".long 0x7DE019CE, 0x4E800020\n"   /* stvx v15,0,r3; blr */
    ".long 0x7E0019CE, 0x4E800020\n"   /* stvx v16,0,r3; blr */
    ".long 0x7E2019CE, 0x4E800020\n"   /* stvx v17,0,r3; blr */
    ".long 0x7E4019CE, 0x4E800020\n"   /* stvx v18,0,r3; blr */
    ".long 0x7E6019CE, 0x4E800020\n"   /* stvx v19,0,r3; blr */
    ".long 0x7E8019CE, 0x4E800020\n"   /* stvx v20,0,r3; blr */
    ".long 0x7EA019CE, 0x4E800020\n"   /* stvx v21,0,r3; blr */
    ".long 0x7EC019CE, 0x4E800020\n"   /* stvx v22,0,r3; blr */
    ".long 0x7EE019CE, 0x4E800020\n"   /* stvx v23,0,r3; blr */
    ".long 0x7F0019CE, 0x4E800020\n"   /* stvx v24,0,r3; blr */
    ".long 0x7F2019CE, 0x4E800020\n"   /* stvx v25,0,r3; blr */
    ".long 0x7F4019CE, 0x4E800020\n"   /* stvx v26,0,r3; blr */
    ".long 0x7F6019CE, 0x4E800020\n"   /* stvx v27,0,r3; blr */
    ".long 0x7F8019CE, 0x4E800020\n"   /* stvx v28,0,r3; blr */
    ".long 0x7FA019CE, 0x4E800020\n"   /* stvx v29,0,r3; blr */
    ".long 0x7FC019CE, 0x4E800020\n"   /* stvx v30,0,r3; blr */
    ".long 0x7FE019CE, 0x4E800020\n"   /* stvx v31,0,r3; blr */
    ".globl _xav_lvx_table\n"
    "_xav_lvx_table:\n"
    ".long 0x7C0018CE, 0x4E800020\n"   /* lvx  v0,0,r3; blr */
    ".long 0x7C2018CE, 0x4E800020\n"   /* lvx  v1,0,r3; blr */
    ".long 0x7C4018CE, 0x4E800020\n"   /* lvx  v2,0,r3; blr */
    ".long 0x7C6018CE, 0x4E800020\n"   /* lvx  v3,0,r3; blr */
    ".long 0x7C8018CE, 0x4E800020\n"   /* lvx  v4,0,r3; blr */
    ".long 0x7CA018CE, 0x4E800020\n"   /* lvx  v5,0,r3; blr */
    ".long 0x7CC018CE, 0x4E800020\n"   /* lvx  v6,0,r3; blr */
    ".long 0x7CE018CE, 0x4E800020\n"   /* lvx  v7,0,r3; blr */
    ".long 0x7D0018CE, 0x4E800020\n"   /* lvx  v8,0,r3; blr */
    ".long 0x7D2018CE, 0x4E800020\n"   /* lvx  v9,0,r3; blr */
    ".long 0x7D4018CE, 0x4E800020\n"   /* lvx  v10,0,r3; blr */
    ".long 0x7D6018CE, 0x4E800020\n"   /* lvx  v11,0,r3; blr */
    ".long 0x7D8018CE, 0x4E800020\n"   /* lvx  v12,0,r3; blr */
    ".long 0x7DA018CE, 0x4E800020\n"   /* lvx  v13,0,r3; blr */
    ".long 0x7DC018CE, 0x4E800020\n"   /* lvx  v14,0,r3; blr */
    ".long 0x7DE018CE, 0x4E800020\n"   /* lvx  v15,0,r3; blr */
    ".long 0x7E0018CE, 0x4E800020\n"   /* lvx  v16,0,r3; blr */
    ".long 0x7E2018CE, 0x4E800020\n"   /* lvx  v17,0,r3; blr */
    ".long 0x7E4018CE, 0x4E800020\n"   /* lvx  v18,0,r3; blr */
    ".long 0x7E6018CE, 0x4E800020\n"   /* lvx  v19,0,r3; blr */
    ".long 0x7E8018CE, 0x4E800020\n"   /* lvx  v20,0,r3; blr */
    ".long 0x7EA018CE, 0x4E800020\n"   /* lvx  v21,0,r3; blr */
    ".long 0x7EC018CE, 0x4E800020\n"   /* lvx  v22,0,r3; blr */
    ".long 0x7EE018CE, 0x4E800020\n"   /* lvx  v23,0,r3; blr */
    ".long 0x7F0018CE, 0x4E800020\n"   /* lvx  v24,0,r3; blr */
    ".long 0x7F2018CE, 0x4E800020\n"   /* lvx  v25,0,r3; blr */
    ".long 0x7F4018CE, 0x4E800020\n"   /* lvx  v26,0,r3; blr */
    ".long 0x7F6018CE, 0x4E800020\n"   /* lvx  v27,0,r3; blr */
    ".long 0x7F8018CE, 0x4E800020\n"   /* lvx  v28,0,r3; blr */
    ".long 0x7FA018CE, 0x4E800020\n"   /* lvx  v29,0,r3; blr */
    ".long 0x7FC018CE, 0x4E800020\n"   /* lvx  v30,0,r3; blr */
    ".long 0x7FE018CE, 0x4E800020\n"   /* lvx  v31,0,r3; blr */
    /* xav_mfvscr(buf32): v0 saved in buf[0..15], VSCR image in buf[16..31], v0 back; returns word 3 */
    ".globl _xav_mfvscr\n"
    "_xav_mfvscr:\n"
    ".long 0x7C0019CE\n"               /* stvx   v0,0,r3 */
    ".long 0x10000604\n"               /* mfvscr v0 */
    ".long 0x38830010\n"               /* addi   r4,r3,16 */
    ".long 0x7C0021CE\n"               /* stvx   v0,0,r4 */
    ".long 0x7C0018CE\n"               /* lvx    v0,0,r3 */
    ".long 0x8063001C\n"               /* lwz    r3,28(r3) */
    ".long 0x4E800020\n"               /* blr */
    /* xav_mtvscr(buf32, vscr): v0 saved, VSCR <- vscr through v0 (word 3), v0 back */
    ".globl _xav_mtvscr\n"
    "_xav_mtvscr:\n"
    ".long 0x7C0019CE\n"               /* stvx   v0,0,r3 */
    ".long 0x9083001C\n"               /* stw    r4,28(r3) */
    ".long 0x38A30010\n"               /* addi   r5,r3,16 */
    ".long 0x7C0028CE\n"               /* lvx    v0,0,r5 */
    ".long 0x10000644\n"               /* mtvscr v0 */
    ".long 0x7C0018CE\n"               /* lvx    v0,0,r3 */
    ".long 0x4E800020\n"               /* blr */
);

static inline unsigned int xav_hw_sprg1(void)
{
    unsigned int v;
    __asm__ volatile ("mfsprg %0,1" : "=r" (v));
    return v;
}

static inline unsigned int xav_hw_sprg2(void)
{
    unsigned int v;
    __asm__ volatile ("mfsprg %0,2" : "=r" (v));
    return v;
}

/* 64-bit timebase in 32-bit mode; the result is only ever subtracted. */
static inline unsigned long long xav_hw_timebase(void)
{
    unsigned int hi, lo, hi2;
    do {
        __asm__ volatile ("mftbu %0" : "=r" (hi));
        __asm__ volatile ("mftb %0"  : "=r" (lo));
        __asm__ volatile ("mftbu %0" : "=r" (hi2));
    } while (hi != hi2);
    return ((unsigned long long) hi << 32) | lo;
}

static inline unsigned int xav_hw_msr(void)
{
    unsigned int msr;
    __asm__ volatile ("mfmsr %0" : "=r" (msr));
    return msr;
}

static inline unsigned int xav_hw_vec_on(void)
{
    unsigned int msr;
    __asm__ volatile ("mfmsr %0" : "=r" (msr));
    __asm__ volatile ("mtmsr %0; isync" : : "r" (msr | XAV_MSR_VEC) : "memory");
    return msr;
}

static inline void xav_hw_msr_restore(unsigned int msr)
{
    __asm__ volatile ("mtmsr %0; isync" : : "r" (msr) : "memory");
}

static inline void xav_hw_store(unsigned int n, unsigned int *buf16)
{
    ((void (*)(unsigned int *)) (xav_stvx_table + 8 * n))(buf16);
}

static inline void xav_hw_load(unsigned int n, unsigned int *buf16)
{
    ((void (*)(unsigned int *)) (xav_lvx_table + 8 * n))(buf16);
}

static inline unsigned int xav_hw_get_vscr(unsigned int *buf32)
{
    return xav_mfvscr(buf32);
}

static inline void xav_hw_set_vscr(unsigned int *buf32, unsigned int vscr)
{
    xav_mtvscr(buf32, vscr);
}

static inline volatile unsigned char *xav_hw_per_proc(void)
{
    return (volatile unsigned char *) R32(xav_hw_sprg1(), xav_act_per_proc);
}

static inline unsigned int xav_hw_cpu(volatile unsigned char *pp)
{
    return *(volatile unsigned short *) pp;
}

/* User mode, case A: this processor's VMX_owner is the thread's context, and its VMXcpu is here. */
static inline int xav_hw_owner(volatile unsigned char *pp)
{
    unsigned int ctx = R32(xav_hw_sprg1(), xav_act_curctx);

    return (ctx != 0) && (R32(pp, XAV_PP_VMXOWNER) == ctx) &&
           (R32(ctx, XAV_FC_VMXCPU) == xav_hw_cpu(pp));
}

/* The cold case's memory: kernel addresses, 32 bits. */
static inline unsigned int xav_hw_curctx(void)
{
    return R32(xav_hw_sprg1(), xav_act_curctx);
}

static inline unsigned int xav_hw_r32(unsigned int addr)
{
    return *(volatile unsigned int *) addr;
}

static inline volatile unsigned char *xav_hw_ptr(unsigned int addr)
{
    return (volatile unsigned char *) addr;
}

static inline int xav_hw_sync_try(unsigned int addr)
{
    return xav_sync_try((volatile unsigned int *) addr);
}

static inline void xav_hw_sync_release(unsigned int addr)
{
    xav_sync_release((volatile unsigned int *) addr);
}

static inline void xav_hw_claim(unsigned int addr, unsigned int cpu)
{
    xav_sync_claim((volatile unsigned int *) addr, cpu);
}

static inline int xav_hw_owner_clear(unsigned int addr, unsigned int ctx)
{
    return xav_sync_owner_clear((volatile unsigned int *) addr, ctx);
}

static inline unsigned int xav_hw_kernel_word(unsigned int addr)
{
    return *(volatile unsigned int *) addr;
}

#else
/* ----------------------------------------------------------------- the host test supplies these */
unsigned int                xav_hw_sprg2(void);
unsigned int                xav_hw_msr(void);
unsigned long long          xav_hw_timebase(void);
unsigned int                xav_hw_vec_on(void);
void                        xav_hw_msr_restore(unsigned int msr);
void                        xav_hw_store(unsigned int n, unsigned int *buf16);
void                        xav_hw_load(unsigned int n, unsigned int *buf16);
unsigned int                xav_hw_get_vscr(unsigned int *buf32);
void                        xav_hw_set_vscr(unsigned int *buf32, unsigned int vscr);
volatile unsigned char     *xav_hw_per_proc(void);
unsigned int                xav_hw_cpu(volatile unsigned char *pp);
int                         xav_hw_owner(volatile unsigned char *pp);
unsigned int                xav_hw_curctx(void);
unsigned int                xav_hw_r32(unsigned int addr);
volatile unsigned char     *xav_hw_ptr(unsigned int addr);
int                         xav_hw_sync_try(unsigned int addr);
void                        xav_hw_sync_release(unsigned int addr);
void                        xav_hw_claim(unsigned int addr, unsigned int cpu);
int                         xav_hw_owner_clear(unsigned int addr, unsigned int ctx);
unsigned int                xav_hw_kernel_word(unsigned int addr);
#endif

/* ------------------------------------------------------------------------- the decision, pure */

int xav_decide(const struct xav_trap *t)
{
    int user = (t->srr1 & XAV_MSR_PR) != 0;

    if (t->trapno != XAV_T_PROGRAM)
        return XAV_R_NOT_PROGRAM;
    if ((t->srr1 & XAV_SRR1_PRG_ILL) == 0)
        return XAV_R_NOT_ILLEGAL;
    if (t->misc3 != 1)
        return XAV_R_NOT_PASSED;
    if (t->spcflags & XAV_RUNNING_VM)
        return XAV_R_VM;
    if ((t->srr1 & XAV_MSR_VEC) == 0) {
        if (user && t->cold && ((t->word >> 26) == 4) && (av_emu_name(t->word) != 0))
            return XAV_R_EMULATE_COLD;
        return XAV_R_NO_VEC;
    }
    if (user && !t->owner)
        return XAV_R_CASE_B;
    if (((t->word >> 26) != 4) || (av_emu_name(t->word) == 0))
        return XAV_R_NOT_MINE;
    if (!user && (((t->srr1 & XAV_MSR_IR_DR) != XAV_MSR_IR_DR) || !t->word_matches))
        return XAV_R_MISMATCH;
    return XAV_R_EMULATE;
}

void xav_sum_counters(struct xav_counters *sum)
{
    unsigned int c, r;

    sum->program = sum->emulated_kernel = sum->emulated_user = sum->emulated_cold = 0;
    sum->cold_claimed = sum->cold_owner_cleared = sum->cold_lock_waits = 0;
    sum->ticks = sum->ticks_cold = 0;
    sum->form_other = 0;
    for (r = 0; r < XAV_S_COUNT; r++)
        sum->stage[r] = 0;
    for (r = 0; r < XAV_FORM_SLOTS; r++) {
        sum->form_name[r] = 0;          /* per form: xav_sum_forms() */
        sum->form_count[r] = 0;
    }
    for (r = 0; r < XAV_R_COUNT; r++)
        sum->refused[r] = 0;
    for (r = 0; r < XAV_C_COUNT; r++)
        sum->cold_refused[r] = 0;
    for (c = 0; c < XAV_MAX_CPUS; c++) {
        sum->program         += xav_count[c].program;
        sum->emulated_kernel += xav_count[c].emulated_kernel;
        sum->emulated_user   += xav_count[c].emulated_user;
        sum->emulated_cold   += xav_count[c].emulated_cold;
        sum->cold_claimed    += xav_count[c].cold_claimed;
        sum->cold_owner_cleared += xav_count[c].cold_owner_cleared;
        sum->cold_lock_waits += xav_count[c].cold_lock_waits;
        for (r = 0; r < XAV_C_COUNT; r++)
            sum->cold_refused[r] += xav_count[c].cold_refused[r];
        sum->ticks           += xav_count[c].ticks;
        sum->ticks_cold      += xav_count[c].ticks_cold;
        sum->form_other      += xav_count[c].form_other;
        for (r = 0; r < XAV_S_COUNT; r++)
            sum->stage[r] += xav_count[c].stage[r];
        for (r = 0; r < XAV_R_COUNT; r++)
            sum->refused[r] += xav_count[c].refused[r];
    }
}

unsigned int xav_sum_forms(const char **name, unsigned int *count, unsigned int max, unsigned int *other)
{
    unsigned int c, i, k, n = 0;
    const char  *p;

    *other = 0;
    for (c = 0; c < XAV_MAX_CPUS; c++) {
        *other += xav_count[c].form_other;
        for (i = 0; i < XAV_FORM_SLOTS; i++) {
            p = xav_count[c].form_name[i];
            if (p == 0)
                break;                  /* the slots fill in order */
            for (k = 0; (k < n) && (name[k] != p); k++)
                ;
            if (k == n) {
                if (n == max) {
                    *other += xav_count[c].form_count[i];
                    continue;
                }
                name[n]  = p;
                count[n] = 0;
                n++;
            }
            count[k] += xav_count[c].form_count[i];
        }
    }
    return n;
}

/*
 * One more emulated word of its form on this processor (0.0.5d32). The slot's name is written
 * before its count, so a reader on another processor sees a count only under a name.
 */
static void xav_count_form(struct xav_counters *c, unsigned int word)
{
    const char  *name = av_emu_name(word);
    unsigned int i;

    for (i = 0; i < XAV_FORM_SLOTS; i++) {
        if (c->form_name[i] == name) {
            c->form_count[i]++;
            return;
        }
        if (c->form_name[i] == 0) {
            c->form_name[i]  = name;
            c->form_count[i] = 1;
            return;
        }
    }
    c->form_other++;
}

/* ------------------------------------------- the cold case on more than one processor: the lock */

/*
 * Takes the context's VMXsync as vec_switch takes it (cswtch.s:1318-1374): sniff the word, then
 * lwarx and store 1 if it is 0, then isync. Where vec_switch panics after LockTimeOut, this gives
 * up after XAV_SYNC_TICKS and returns 0 without storing anything.
 * The hook may wait here: it runs with interrupts off from a user-mode trap, so this processor
 * holds no kernel lock, and a holder elsewhere (vec_switch or vec_save on the processor the thread
 * came from, act_machine_sv_free) keeps it for a few hundred instructions and takes no lock the
 * hook holds. The hook holds only this one lock and waits for nothing while it holds it.
 */
static int xav_cold_lock(unsigned int sync, struct xav_counters *c)
{
    unsigned long long t0;

    if (xav_hw_sync_try(sync))
        return 1;
    c->cold_lock_waits++;
    t0 = xav_hw_timebase();
    for (;;) {
        if ((xav_hw_r32(sync) == 0) && xav_hw_sync_try(sync))
            return 1;
        if (xav_hw_timebase() - t0 > XAV_SYNC_TICKS)
            return 0;
    }
}

/*
 * The cold case's saved context, on any number of processors. Under the context's VMXsync it reads
 * what vec_switch reads again under that lock (VMXcpu, VMXsave, the top area's level) and picks the
 * area (xav_cold_pick). If VMXcpu names another processor, the thread moved there since its
 * registers were saved, and the context is claimed for this processor as vec_switch claims it
 * (cswtch.s:1508-1546): VMXcpu = this processor, eieio, then that processor's VMX_owner cleared if
 * it still names the context. After that only VMXcpu's processor may name the context as its owner,
 * as Tiger keeps it: chkfac on the old processor cannot enable the stale registers still in its
 * unit (vmxchkena, hw_exception.s:1333-1340, wants VMX_owner, VMXlevel and VMXcpu all to match),
 * and toss_live_vec, which clears only VMXcpu's owner, leaves no processor naming a freed context.
 * Returns the area with the lock held and *ctx_out set (the caller releases it after the write),
 * or 0 with the lock free (or never taken) and *why set. Nothing is changed when it returns 0.
 */
static unsigned int xav_cold_take(volatile unsigned char *pp, unsigned int level, unsigned int *ctx_out,
                                  unsigned int *why, struct xav_counters *c)
{
    unsigned int ctx = xav_hw_curctx(), cpu = xav_hw_cpu(pp), ctx_cpu, top, area, other;

    if (ctx == 0) {
        *why = XAV_C_NO_CONTEXT;
        return 0;
    }
    if (!xav_cold_lock(ctx + XAV_FC_VMXSYNC, c)) {
        *why = XAV_C_LOCK_BUSY;
        return 0;
    }
    ctx_cpu = xav_hw_r32(ctx + XAV_FC_VMXCPU);
    top     = xav_hw_r32(ctx + XAV_FC_VMXSAVE);
    area    = (unsigned int) xav_cold_pick(ctx, R32(pp, XAV_PP_VMXOWNER), ctx_cpu, cpu, top,
                                           top ? xav_hw_r32(top + XAV_SAV_LEVEL) : 0, level, why);
    if (area == 0) {
        xav_hw_sync_release(ctx + XAV_FC_VMXSYNC);
        return 0;
    }
    if (ctx_cpu != cpu) {
        other = xav_hw_r32(xav_per_proc_table + XAV_PPE_SIZE * ctx_cpu + XAV_PPE_VADDR);
        xav_hw_claim(ctx + XAV_FC_VMXCPU, cpu);
        c->cold_claimed++;
        if ((other != 0) && xav_hw_owner_clear(other + XAV_PP_VMXOWNER, ctx))
            c->cold_owner_cleared++;
    }
    *ctx_out = ctx;
    return area;
}

/* ---------------------------------------------------------------------------------- the hook */

/* Key XenonAltiVecStageTicks: the time since *tprev goes to part s, and *tprev moves on (0.0.5d32). */
static void xav_stamp(struct xav_counters *c, unsigned int s, unsigned long long *tprev)
{
    unsigned long long now;

    if (!xav_stage_enabled)
        return;
    now = xav_hw_timebase();
    c->stage[s] += now - *tprev;
    *tprev = now;
}

static void xav_copy4(unsigned int *to, const unsigned int *from)
{
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
}

/*
 * Emulates the word on the live unit. vA, vB, vC and vD go into the state at their own numbers
 * (vD too, so that a word that does not write vD gives it back unchanged); only vD comes back.
 * VSCR: with featAltivec on, the exception entry saved the trapping code's VSCR in save_vscr
 * and gave the kernel its own, so it is read and written there; with it off nothing saved it,
 * and the unit still holds the trapping code's VSCR.
 */
static void xav_emulate(void *ssp, unsigned int word, struct xav_counters *c, unsigned long long *tprev)
{
    struct av_vstate st;
    unsigned int     raw[8 + 4];
    unsigned int    *buf = (unsigned int *) (((unsigned long) raw + 15) & ~15UL);   /* 32 bytes */
    unsigned int     regs[4], i, msr;
    int              vscr_saved = (xav_hw_sprg2() & XAV_PF_ALTIVEC) != 0;

    regs[0] = (word >> 16) & 31;    /* vA */
    regs[1] = (word >> 11) & 31;    /* vB */
    regs[2] = (word >> 6) & 31;     /* vC (part of the opcode in VX-form: stored, never used) */
    regs[3] = (word >> 21) & 31;    /* vD */

    msr = xav_hw_vec_on();
    for (i = 0; i < 4; i++) {
        xav_hw_store(regs[i], buf);
        xav_copy4(st.vr[regs[i]], buf);
    }
    st.vscr = vscr_saved ? R32(ssp, XAV_SAVE_VSCR3) : xav_hw_get_vscr(buf);
    xav_stamp(c, XAV_S_SAVE, tprev);

    (void) av_emu(word, &st);
    xav_stamp(c, XAV_S_EMU, tprev);

    xav_copy4(buf, st.vr[regs[3]]);
    xav_hw_load(regs[3], buf);
    if (vscr_saved)
        R32(ssp, XAV_SAVE_VSCR3) = st.vscr;
    else
        xav_hw_set_vscr(buf, st.vscr);
    xav_hw_msr_restore(msr);

    R32(ssp, XAV_SAVE_SRR0_LO) = R32(ssp, XAV_SAVE_SRR0_LO) + 4;
}

/*
 * The cold case: emulates the word on the thread's saved vector context (xav_cold_take). The
 * operands are what vec_switch would load: save_vrN where save_vrvalid AND the trap's VRSAVE have
 * bit N (top bit = v0), else 0x7FFFDEAD in all four words (cswtch.s:1549, 1570-1572, 2171). vD goes
 * back with its vrvalid bit set, so the next vec_switch loads it (if VRSAVE names it, as for any
 * register). VSCR is the trap savearea's: every exception saves the unit's VSCR there and every
 * exit restores it (lowmem_vectors.s:2053-2055, 3273-3275). The unit is not touched.
 */
void xav_emulate_cold(void *ssp, volatile unsigned char *area, unsigned int word)
{
    struct av_vstate st;
    unsigned int     regs[4], valid, i, k, n;

    regs[0] = (word >> 16) & 31;    /* vA */
    regs[1] = (word >> 11) & 31;    /* vB */
    regs[2] = (word >> 6) & 31;     /* vC */
    regs[3] = (word >> 21) & 31;    /* vD */

    valid = R32(area, XAV_VEC_VRVALID) & R32(ssp, XAV_SAVE_VRSAVE);
    for (i = 0; i < 4; i++) {
        n = regs[i];
        for (k = 0; k < 4; k++)
            st.vr[n][k] = (valid & (0x80000000u >> n)) ? R32(area, XAV_VEC_VR0 + 16 * n + 4 * k)
                                                        : XAV_VR_EMPTY;
    }
    st.vscr = R32(ssp, XAV_SAVE_VSCR3);

    (void) av_emu(word, &st);

    n = regs[3];
    for (k = 0; k < 4; k++)
        R32(area, XAV_VEC_VR0 + 16 * n + 4 * k) = st.vr[n][k];
    R32(area, XAV_VEC_VRVALID) = R32(area, XAV_VEC_VRVALID) | (0x80000000u >> n);
    R32(ssp, XAV_SAVE_VSCR3) = st.vscr;
    R32(ssp, XAV_SAVE_SRR0_LO) = R32(ssp, XAV_SAVE_SRR0_LO) + 4;
}

int xenon_av_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar)
{
    volatile unsigned char *pp;
    struct xav_counters    *c;
    struct xav_trap         t;
    unsigned long long      t0, tprev, end;
    unsigned int            msr = xav_hw_msr();     /* first: the state trap() called us in */
    unsigned int            area = 0, ctx = 0;  /* the cold case: the area, under ctx's VMXsync */
    unsigned int            why = XAV_C_COUNT;     /* XAV_C_COUNT: the cold case was not looked at */
    int                     r;

    (void) dsisr;
    (void) dar;
    if (trapno != XAV_T_PROGRAM)        /* every other trap: at once, untouched */
        return XAV_KERN_FAILURE;

    pp = xav_hw_per_proc();
    c  = &xav_count[xav_hw_cpu(pp) & (XAV_MAX_CPUS - 1)];
    c->program++;

    /*
     * Way 2 needs interrupts off from the trap to our return: nothing may save or change the
     * unit in between. trap() calls us before it enables them (trap.c:138-139); should that
     * ever not hold, count it and let Tiger go on as without a hook, before the unit is touched.
     */
    if (msr & XAV_MSR_EE) {
        c->refused[XAV_R_INTS_ON]++;
        return XAV_KERN_FAILURE;
    }

    t0 = xav_hw_timebase();
    tprev = t0;

    t.trapno       = (unsigned int) trapno;
    t.srr1         = R32(ssp, XAV_SAVE_SRR1_LO);
    t.misc3        = R32(ssp, XAV_SAVE_MISC3);
    t.spcflags     = R32(pp, XAV_PP_SPCFLAGS);
    t.word         = R32(ssp, XAV_SAVE_MISC2);
    t.owner        = 0;
    t.word_matches = 0;
    t.cold         = 0;
    if ((t.srr1 & XAV_SRR1_PRG_ILL) && (t.srr1 & XAV_MSR_VEC)) {
        if (t.srr1 & XAV_MSR_PR)
            t.owner = xav_hw_owner(pp);
        else if ((t.srr1 & XAV_MSR_IR_DR) == XAV_MSR_IR_DR)
            t.word_matches = (xav_hw_kernel_word(R32(ssp, XAV_SAVE_SRR0_LO)) == t.word);
    } else if ((t.srr1 & XAV_SRR1_PRG_ILL) && (t.srr1 & XAV_MSR_PR) && xav_cold_enabled) {
        /* the context and its lock only for a word the cold path would take, nothing else refusing */
        t.cold = 1;
        if (xav_decide(&t) == XAV_R_EMULATE_COLD) {
            if (xav_hw_sprg2() & XAV_PF_ALTIVEC)
                area = xav_cold_take(pp, R32(ssp, XAV_SAV_PREV_LO), &ctx, &why, c);
            else
                why = XAV_C_NO_FEATURE;
        }
        t.cold = (area != 0);
        if (area != 0)
            xav_stamp(c, XAV_S_COLD_TAKE, &tprev);
    }

    r = (area != 0) ? XAV_R_EMULATE_COLD : xav_decide(&t);     /* an area: the lock is held, release it */
    if (r == XAV_R_EMULATE_COLD) {
        xav_emulate_cold(ssp, xav_hw_ptr(area), t.word);
        xav_hw_sync_release(ctx + XAV_FC_VMXSYNC);
        c->emulated_user++;
        c->emulated_cold++;
        xav_count_form(c, t.word);
        end = xav_hw_timebase();
        c->ticks      += end - t0;
        c->ticks_cold += end - t0;
        if (xav_stage_enabled)
            c->stage[XAV_S_COLD_EMU] += end - tprev;
        return XAV_KERN_SUCCESS;
    }
    if (r != XAV_R_EMULATE) {
        if ((r == XAV_R_NO_VEC) && (why < XAV_C_COUNT) && ((t.word >> 26) == 4) && (av_emu_name(t.word) != 0))
            c->cold_refused[why]++;         /* a cold word the key could not take, and why */
        c->refused[r]++;
        return XAV_KERN_FAILURE;
    }

    xav_stamp(c, XAV_S_DECIDE, &tprev);
    xav_emulate(ssp, t.word, c, &tprev);
    if (t.srr1 & XAV_MSR_PR)
        c->emulated_user++;
    else
        c->emulated_kernel++;
    xav_count_form(c, t.word);
    end = xav_hw_timebase();
    c->ticks += end - t0;
    if (xav_stage_enabled)
        c->stage[XAV_S_BACK] += end - tprev;
    return XAV_KERN_SUCCESS;
}
