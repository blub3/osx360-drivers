/*
 * AV-3 census: which AltiVec instructions exist on the Xbox 360's processor.
 * Design and every source: DESIGN.md. Shared by the kext (AVCensus, built
 * with CS_KERNEL) and its twin for the G5 (a user program, the reference).
 *
 * Plain C: no includes, no vector types, no floating point, no library
 * calls in the core.
 */
#ifndef CENSUS_H
#define CENSUS_H

#define CS_NWORDS   175   /* forms of instructions.tsv, checked by words.awk */
#define CS_NSETS    4     /* input sets of phase B */

/*
 * The context the harness reads and writes (harness.s; the offsets are
 * fixed there). 16-byte aligned.
 */
struct cs_ctx {
    unsigned int gpr[5];      /* 0x00: r0, r2, r4, r5, r6 before the word */
    unsigned int phase;       /* 0x14: 0 = A (no vector instruction but the word), 1 = B */
    unsigned int msr_before;  /* 0x18: kernel: MSR after VEC was set (twin: 0) */
    unsigned int msr_after;   /* 0x1C: kernel: MSR right after the word (twin: 0) */
    unsigned int cr_out;      /* 0x20: CR right after the word (CR is 0 before it) */
    unsigned int skipped;     /* 0x24: kernel: 1 if VEC could not be set, the word did not run */
    unsigned int pad[2];      /* 0x28 */
    unsigned int vscr_in[4];  /* 0x30: B: mtvscr from this before the inputs */
    unsigned int vin[4][4];   /* 0x40: B: v3, v4, v5, v6 before the word */
    unsigned int vout[4];     /* 0x80: B: v3 after the word */
    unsigned int vscr_out[4]; /* 0x90: B: mfvscr after the word */
};                            /* 0xA0 */

/* Outcomes. */
#define CS_RAN     0   /* the word ran, no trap */
#define CS_TRAP    1   /* the word trapped; trapno and SRR1 recorded */
#define CS_VECOFF  2   /* MSR[VEC] could not be set; the word was not run */
#define CS_NOTRUN  3   /* not run (phase B: the word trapped in A, or B is off) */
#define CS_EMUL    4   /* the word trapped and the earlier hook (XenonPlatform's) emulated it;
                          trapno and SRR1 recorded. Only with the plist key AVCensusChain */

struct cs_rec_a {             /* 24 bytes, big-endian words */
    unsigned int word;
    unsigned int outcome;
    unsigned int trapno;
    unsigned int srr1;
    unsigned int msr_before;
    unsigned int msr_after;
};

struct cs_rec_b {             /* 96 bytes */
    unsigned int word;
    unsigned int set;
    unsigned int outcome;
    unsigned int cr;
    unsigned int vd[4];
    unsigned int vscr;
    unsigned int pad[3];
    unsigned int mem[8];      /* scratch bytes S-16 .. S+15 after the word */
    unsigned int trapno;
    unsigned int srr1;
    unsigned int pad2[2];
};

struct cs_result {
    struct cs_rec_a a[CS_NWORDS];
    struct cs_rec_b b[CS_NWORDS * CS_NSETS];
    unsigned int ran, trapped, vecoff, b_run, b_done, emulated;
};

/* The cost group (AVCensusCost = n): vaddshs and vmsumshs, n each, CS_COST_K
   words per window with interrupts off; a window over 1 ms stops the group.
   Index 0 vaddshs, 1 vmsumshs. Published as CensusCost, big-endian. */
#define CS_COST_K  8
struct cs_cost {
    unsigned long long ticks[2], ns[2], max_ns[2];
    unsigned int n, k, windows[2], emulated[2], caught[2], stopped, pad;
};
extern unsigned int cs_cost_stubs[2 * (CS_COST_K + 1)];
int cs_cost_run(struct cs_cost *k, unsigned int n);

/* G14 (LOG.md, "G14, VRSAVE in supervisor mode"; executable AVCensus-g14
   only): mtspr/mfspr 256, MSR[VEC] off (records 0..6), then on (7..13), each
   word armed alone. Steps: read, write pattern 1, read, write pattern 2,
   read, write the start value, read. value: what was written or read (a read
   the census caught returns the sentinel 0x13579BDF); pattern: what a read
   should return. Published as CensusVRSave, 448 bytes, big-endian. */
#define CS_VR_STEPS 7
#define CS_VR_N     (2 * CS_VR_STEPS)
struct cs_vr {
    unsigned int vec, step, word, outcome, trapno, srr1, value, pattern;
};
void cs_vr_w(unsigned int v);                   /* vrstubs.s: mtspr 256,r3 */
unsigned int cs_vr_r(unsigned int sentinel);    /* vrstubs.s: mfspr r3,256 */
int  cs_vr_run(struct cs_vr *r);                /* census_vr.c */
const char *cs_vr_verdict(const struct cs_vr *r, unsigned int vec);
/* Provided by the environment. Kext: interrupts off, MSR[VEC] as asked and
   checked (non-zero if it could not be set) / VEC off, interrupts back; arm
   and disarm as cs_arm and cs_disarm without the MSR and interrupt parts. */
int  cs_vr_begin(unsigned int vec);
void cs_vr_end(void);
void cs_vr_arm(const unsigned int *word);
int  cs_vr_disarm(unsigned int *trapno, unsigned int *srr1);

/* The words in census order (words.inc) and their stubs (stubs.s: word, blr). */
struct cs_word { const char *name; unsigned int word; };
extern const struct cs_word cs_words[CS_NWORDS];
extern unsigned int cs_stubs[2 * CS_NWORDS];

/* harness.s */
void cs_probe(struct cs_ctx *ctx, const unsigned int *stub);

/*
 * Provided by the environment. The kext: interrupts off and the trap hook on
 * for exactly this word (cs_arm), then hook off, VEC off, interrupts back on,
 * and the trap fields (cs_disarm returns 1 if the word trapped). The twin:
 * nothing (no trap is expected on the G5).
 */
void cs_arm(const unsigned int *word, unsigned int nwords);
/* 0: ran; 1: trapped and caught by the census; 2: trapped and emulated by
   the earlier hook. trapno and SRR1 of the first trap. */
int  cs_disarm(unsigned int *trapno, unsigned int *srr1);
/* Since the last cs_arm: words emulated by the earlier hook, words caught. */
void cs_counts(unsigned int *emulated, unsigned int *caught);
/* Timebase ticks to nanoseconds (kext: absolutetime_to_nanoseconds). */
unsigned long long cs_ns(unsigned long long ticks);

/* census_hook.c: the census's perfTrapHook (kext and host test). */
extern volatile unsigned int *cs_hook_ptr;   /* &perfTrapHook */
extern volatile unsigned int cs_hook_prev;   /* the word found there: 0 or XenonPE's hook */
int  cs_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long dar);
void cs_hook_set(const unsigned int *word, unsigned int nwords);
int  cs_hook_clear(unsigned int *trapno, unsigned int *srr1);
void cs_hook_counts(unsigned int *emulated, unsigned int *caught);

/*
 * Runs the words first .. first + count - 1 (one group of groups.txt per
 * load, so that a stop names its group). Without do_b: phase A over the
 * range. With do_b: phase A over the range and over lvx, stvx, mtvscr and
 * mfvscr, then phase B over the words of the range that ran in A, if those
 * four ran. Every record outside what ran says CS_NOTRUN and carries its
 * word, so the records of several loads can be merged by range.
 * Returns 0; -1 if phase B was wanted but not possible; -2 for a range
 * outside 0 .. CS_NWORDS (nothing run).
 */
int cs_run(struct cs_result *r, int first, int count, int do_b);

#endif
