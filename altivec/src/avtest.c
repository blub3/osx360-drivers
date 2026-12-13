/*
 * avtest: runs every AltiVec instruction on fixed inputs and prints the
 * results as text, one line per run. OSX360 task AV-1.
 *
 * The output of a run on the Power Mac G5 is the reference. The same program
 * is meant to run on the Xbox 360 later (task AV-3), where an instruction may
 * work, trap or give a wrong result. So:
 *   - every instruction runs alone, in a stub of its own (stubs.s, written by
 *     gen from instructions.tsv);
 *   - a signal raised by a stub is caught, reported on that stub's line, and
 *     the program goes on with the next run;
 *   - the C code is built without AltiVec, and the Mach-O header says CPU
 *     subtype ALL (see README.md).
 *
 * Output format (README.md has the full description):
 *   # ...                 a comment; a comparison skips it
 *   in vNNN <32 hex>      an input vector
 *   <key> > <result>      a run whose result must match exactly
 *   <key> ~ <result>      a run of an estimate instruction (see README.md)
 *
 * Build: see the Makefile. Options: avtest -h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <ucontext.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/mman.h>
#include "av_emu.h"

#define AV_FORMAT 1

/* VSCR bits, as measured on the G5 (LOG.md, 2026-12-05): of an all-ones
   write only these two read back; a saturating add sets VSCR_SAT; with
   VSCR_NJ set a denormal operand counts as zero. */
#define VSCR_NJ  0x00010000u
#define VSCR_SAT 0x00000001u

/* CR field 6 (the manual: "CR24:27") in a 32-bit CR image. */
#define CR6_MASK 0x000000F0u

enum { K_AB, K_ABC, K_B, K_NONE, K_MFVSCR, K_MTVSCR, K_LOAD, K_STORE, K_STREAM, K_STOP };
enum { T_INT, T_FP, T_FPEST, T_FX2FP, T_FP2FX, T_BITSHIFT, T_LOAD, T_LOADELEM, T_LVS,
       T_STORE, T_STREAM, T_STREAMSTOP, T_VSCR };

struct form {
    const char *name;       /* mnemonic of this form */
    const char *base;       /* mnemonic of the line in instructions.tsv */
    unsigned int word;      /* the instruction word of the stub */
    int kind, test;
    int has_imm, imm;
    int rc;                 /* record form: CR6 is a result */
    int sub;                /* loads and stores: 1 = the rA field is 0 */
};

static struct form forms[] = {
#include "forms.inc"
};
#define NFORMS ((int)(sizeof forms / sizeof forms[0]))

/* harness.s and stubs.s */
struct av_ctx {
    unsigned char a[16];            /* 0x00  v4 before */
    unsigned char b[16];            /* 0x10  v5 before */
    unsigned char c[16];            /* 0x20  v6 before */
    unsigned char d_in[16];         /* 0x30  v3 before */
    unsigned char vscr_in[16];      /* 0x40 */
    unsigned char d_out[16];        /* 0x50  v3 after */
    unsigned char vscr_out[16];     /* 0x60 */
    unsigned char a_out[16];        /* 0x70  v4 after */
    unsigned char b_out[16];        /* 0x80  v5 after */
    unsigned char c_out[16];        /* 0x90  v6 after */
    unsigned int ra, rb;            /* 0xA0  r6, r7 before */
    unsigned int cr_in, cr_out;     /* 0xA8 */
    unsigned int ra_out, rb_out;    /* 0xB0  r6, r7 after */
    unsigned int pad[2];
    unsigned char vscr_restore[16]; /* 0xC0  VSCR when av_run returns */
};
extern void av_run(struct av_ctx *ctx, const unsigned int *stub);
extern char av_run_end[];
extern unsigned int av_stubs[];
extern unsigned int av_self_illegal[];
extern unsigned int av_pre_mfvrsave(void);
extern void av_pre_mtvrsave(unsigned int);
extern void av_pre_lvx(const void *);
extern void av_pre_stvx(void *);
extern void av_pre_copy(const void *, void *);
extern void av_pre_mfvscr(void);
extern void av_pre_rdvscr(void *);
extern void av_pre_wrvscr(const void *);
extern void av_pre_setall(const unsigned int *);

static struct av_ctx ctx __attribute__((aligned(16)));
static unsigned char membuf[64] __attribute__((aligned(16)));
static unsigned char pbuf[3][16] __attribute__((aligned(16)));

/* ------------------------------------------------------------------ */
/* Inputs. Not const: constants would sit in the text segment, and the
   console's platform driver rewrites words of one shape in executable
   pages (README.md, "The console"). */

/* Byte values: zero, one, the signed and unsigned extremes and their
   neighbours, alternating bits, and every shift count 0..7 in the low bits. */
static unsigned char E8[16] = {
    0x00, 0x01, 0x02, 0x7E, 0x7F, 0x80, 0x81, 0xFE, 0xFF, 0x03, 0x55, 0xAA, 0x0C, 0x40, 0xC0, 0x3F
};
/* Half-word values: extremes, and the limits of a byte (for the packs). */
static unsigned short E16[16] = {
    0x0000, 0x0001, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x00FF, 0x0100,
    0xFF00, 0x0080, 0x007F, 0xFF80, 0xFF7F, 0x5555, 0xAAAA, 0x4000
};
/* Word values: extremes, and the limits of a half word. */
static unsigned int E32[16] = {
    0x00000000, 0x00000001, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0x0000FFFF, 0x00010000,
    0xFFFF0000, 0x00008000, 0x00007FFF, 0xFFFF8000, 0xFFFF7FFF, 0x55555555, 0xAAAAAAAA, 0x40000000
};
/* Single-precision values. */
static unsigned int FE[32] = {
    0x00000000, 0x80000000,             /* +0, -0 */
    0x00000001, 0x80000001,             /* smallest denormals */
    0x007FFFFF, 0x807FFFFF,             /* largest denormals */
    0x00800000, 0x80800000,             /* smallest normals */
    0x3F800000, 0xBF800000,             /* 1, -1 */
    0x3F000000, 0xBF000000,             /* 0.5, -0.5 */
    0x3FC00000, 0x40200000, 0xC0200000, /* 1.5, 2.5, -2.5 */
    0x3F7FFFFF, 0x3F800001,             /* next below 1, next above 1 */
    0x4F000000, 0xCF000000, 0x4F800000, /* 2^31, -2^31, 2^32 */
    0x4EFFFFFF,                         /* 2^31 - 128 */
    0x4B800000, 0x4AFFFFFF,             /* 2^24, 8388607.5 */
    0x7F7FFFFF, 0xFF7FFFFF,             /* largest finite */
    0x7F800000, 0xFF800000,             /* infinities */
    0x7FC00000, 0xFFC12345,             /* quiet NaNs */
    0x7F800001, 0xFFA5A5A5,             /* signalling NaNs */
    0x3EAAAAAB                          /* 1/3 */
};
/* Values between integers, for rounding and conversion. */
static unsigned int RV[16] = {
    0x3E800000, 0x3F000000, 0x3F400000, 0x3FC00000,     /* 0.25 0.5 0.75 1.5 */
    0x40200000, 0x40600000, 0x4AFFFFFF, 0x3EFFFFFF,     /* 2.5 3.5 8388607.5 0.49999997 */
    0xBE800000, 0xBF000000, 0xBF400000, 0xBFC00000,
    0xC0200000, 0xC0600000, 0xCAFFFFFF, 0xBEFFFFFF
};
/* Exponents and ordinary values, for the estimate instructions. */
static unsigned int EX[16] = {
    0x40000000, 0x40400000, 0x41200000, 0xC1200000,     /* 2 3 10 -10 */
    0x42FE0000, 0x43000000, 0xC2FC0000, 0xC2FE0000,     /* 127 128 -126 -127 */
    0xC3150000, 0xC3160000, 0x42C80000, 0x3DCCCCCD,     /* -149 -150 100 0.1 */
    0x40800000, 0x41100000, 0x41800000, 0x501502F9      /* 4 9 16 1e10 */
};
/* Integers that do not fit in 24 bits, for conversion to floating point. */
static unsigned int RI[8] = {
    0x01000001, 0x01000003, 0x7FFFFFBF, 0x7FFFFFC0, 0xFFFFFF7F, 0xFFFFFF80, 0x00FFFFFF, 0x80000080
};

#define MAXVEC 1200
static unsigned char pool[MAXVEC][16];
static int npool;

struct tri { short a, b, c; };
static struct tri ipair[200], fpair[320];
static int nipair, nfpair, irand0, frand0;
static short fp1_in[64], fp2fx_in[16], fx2fp_in[12], small[8], shA[4], shB[24];
static int nfp1, nfp2fx, nfx2fp;
static int v_pat;

/* xorshift32 (shifts 13, 17, 5), seed 0x0A17EC01. */
static unsigned int rng_state = 0x0A17EC01u;
static unsigned int rnd(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static int vec_add(const unsigned char *b)
{
    int i;
    for (i = 0; i < npool; i++)
        if (memcmp(pool[i], b, 16) == 0)
            return i;
    if (npool == MAXVEC) {
        fprintf(stderr, "avtest: input pool full\n");
        exit(2);
    }
    memcpy(pool[npool], b, 16);
    return npool++;
}

static int vec_h(const unsigned short *h)
{
    unsigned char b[16];
    int i;
    for (i = 0; i < 8; i++) {
        b[2 * i] = (unsigned char)(h[i] >> 8);
        b[2 * i + 1] = (unsigned char)h[i];
    }
    return vec_add(b);
}

static void put_w(unsigned char *b, unsigned int w)
{
    b[0] = (unsigned char)(w >> 24);
    b[1] = (unsigned char)(w >> 16);
    b[2] = (unsigned char)(w >> 8);
    b[3] = (unsigned char)w;
}

static unsigned int get_w(const unsigned char *b)
{
    return (unsigned int)b[0] << 24 | (unsigned int)b[1] << 16 | (unsigned int)b[2] << 8 | b[3];
}

static int vec_w(const unsigned int *w)
{
    unsigned char b[16];
    int i;
    for (i = 0; i < 4; i++)
        put_w(b + 4 * i, w[i]);
    return vec_add(b);
}

static int vec_fill(int first, int step)
{
    unsigned char b[16];
    int i;
    for (i = 0; i < 16; i++)
        b[i] = (unsigned char)(first + i * step);
    return vec_add(b);
}

static int vec_random(void)
{
    unsigned int w[4];
    int i;
    for (i = 0; i < 4; i++)
        w[i] = rnd();
    return vec_w(w);
}

/* Random single-precision values of ordinary size: any sign, exponent
   field 96..159 (2^-31 to 2^32), any fraction. */
static int vec_random_float(void)
{
    unsigned int w[4];
    int i;
    for (i = 0; i < 4; i++) {
        unsigned int r = rnd();
        w[i] = (r & 0x80000000u) | ((96 + ((r >> 23) & 63)) << 23) | (r & 0x007FFFFFu);
    }
    return vec_w(w);
}

static void ipair_add(int a, int b)
{
    int i;
    for (i = 0; i < nipair; i++)
        if (ipair[i].a == a && ipair[i].b == b)
            return;         /* a line's key must be unique */
    ipair[nipair].a = (short)a;
    ipair[nipair].b = (short)b;
    nipair++;
}

static void build_inputs(void)
{
    unsigned char r8[16];
    unsigned short r16[16];
    unsigned int r32[32];
    int i, j, k, zero, ones, s1, s2, s3;

    /* Integer pairs. Byte elements: every pair of two values of E8. */
    for (k = 0; k < 16; k++) {
        for (i = 0; i < 16; i++)
            r8[i] = E8[(i + k) & 15];
        ipair_add(vec_add(E8), vec_add(r8));
    }
    /* Half-word elements: every pair of two values of E16. */
    for (k = 0; k < 16; k++) {
        for (i = 0; i < 16; i++)
            r16[i] = E16[(i + k) & 15];
        ipair_add(vec_h(E16), vec_h(r16));
        ipair_add(vec_h(E16 + 8), vec_h(r16 + 8));
    }
    /* Word elements: every pair of two values of E32. */
    for (k = 0; k < 16; k++) {
        for (i = 0; i < 16; i++)
            r32[i] = E32[(i + k) & 15];
        for (j = 0; j < 4; j++)
            ipair_add(vec_w(E32 + 4 * j), vec_w(r32 + 4 * j));
    }
    /* Patterns. */
    zero = vec_fill(0x00, 0);
    ones = vec_fill(0xFF, 0);
    s1 = vec_fill(0x00, 1);
    s2 = vec_fill(0x10, 1);
    s3 = vec_fill(0xF0, 1);
    {
        static unsigned char pat[16] = { 0xA5, 0x5A, 0xC3, 0x3C, 0x81, 0x7E, 0xFF, 0x00,
                                         0x0F, 0xF0, 0x99, 0x66, 0x01, 0x80, 0xFE, 0x7F };
        v_pat = vec_add(pat);
    }
    ipair_add(zero, ones);
    ipair_add(ones, zero);
    ipair_add(s1, s2);
    ipair_add(s2, s1);
    ipair_add(s3, s1);
    ipair_add(s1, s3);
    ipair_add(v_pat, s1);
    ipair_add(v_pat, s3);
    /* Every shift count of a half word (0..15) and of a word (0..31). */
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 8; i++)
            r16[i] = (unsigned short)(8 * j + i);
        ipair_add(v_pat, vec_h(r16));
    }
    for (j = 0; j < 8; j++) {
        for (i = 0; i < 4; i++)
            r32[i] = (unsigned int)(4 * j + i);
        ipair_add(v_pat, vec_w(r32));
    }
    /* Pseudo-random. */
    irand0 = nipair;
    for (i = 0; i < 32; i++) {
        int a = vec_random();
        ipair_add(a, vec_random());
    }
    for (i = 0; i < nipair; i++)
        ipair[i].c = ipair[(i * 7 + 3) % nipair].b;

    /* Floating-point pairs: every pair of two values of FE; the third
       operand is FE turned by another amount. */
    for (k = 0; k < 32; k++) {
        unsigned int r3[32];
        for (i = 0; i < 32; i++) {
            r32[i] = FE[(i + k) & 31];
            r3[i] = FE[(i + 7 * k + 13) & 31];
        }
        for (j = 0; j < 8; j++) {
            fpair[nfpair].a = (short)vec_w(FE + 4 * j);
            fpair[nfpair].b = (short)vec_w(r32 + 4 * j);
            fpair[nfpair].c = (short)vec_w(r3 + 4 * j);
            nfpair++;
        }
    }
    frand0 = nfpair;
    for (i = 0; i < 32; i++) {
        /* 16 triples of any bit patterns, then 16 of ordinary values */
        fpair[nfpair].a = (short)(i < 16 ? vec_random() : vec_random_float());
        fpair[nfpair].b = (short)(i < 16 ? vec_random() : vec_random_float());
        fpair[nfpair].c = (short)(i < 16 ? vec_random() : vec_random_float());
        nfpair++;
    }

    /* One-operand floating-point inputs. */
    for (j = 0; j < 8; j++)
        fp1_in[nfp1++] = (short)vec_w(FE + 4 * j);
    for (j = 0; j < 4; j++)
        fp1_in[nfp1++] = (short)vec_w(RV + 4 * j);
    for (j = 0; j < 4; j++)
        fp1_in[nfp1++] = (short)vec_w(EX + 4 * j);
    for (i = 0; i < 32; i++)
        fp1_in[nfp1++] = fpair[frand0 + i].b;
    /* Floating point to fixed point. */
    for (j = 0; j < 8; j++)
        fp2fx_in[nfp2fx++] = (short)vec_w(FE + 4 * j);
    for (j = 0; j < 4; j++)
        fp2fx_in[nfp2fx++] = (short)vec_w(RV + 4 * j);
    for (i = 0; i < 4; i++)
        fp2fx_in[nfp2fx++] = fpair[frand0 + 16 + i].a;
    /* Fixed point to floating point. */
    for (j = 0; j < 4; j++)
        fx2fp_in[nfx2fp++] = (short)vec_w(E32 + 4 * j);
    for (j = 0; j < 2; j++)
        fx2fp_in[nfx2fp++] = (short)vec_w(RI + 4 * j);
    for (i = 0; i < 6; i++)
        fx2fp_in[nfx2fp++] = ipair[irand0 + i].a;
    /* A short list for the instructions with many immediates. */
    small[0] = (short)s1;
    small[1] = (short)s3;
    small[2] = (short)vec_add(E8);
    small[3] = (short)vec_h(E16);
    small[4] = (short)vec_w(E32);
    small[5] = (short)v_pat;
    small[6] = ipair[irand0].a;
    small[7] = ipair[irand0].b;
    /* vsl and vsr: the manual defines the result only when the low three
       bits of all bytes of vB are the same. Three such vB per shift count. */
    shA[0] = (short)v_pat;
    shA[1] = (short)ones;
    shA[2] = (short)s1;
    shA[3] = ipair[irand0].a;
    for (k = 0; k < 8; k++) {
        shB[3 * k] = (short)vec_fill(k, 0);
        shB[3 * k + 1] = (short)vec_fill(k | 0xF8, 0);
        for (i = 0; i < 16; i++)
            r8[i] = (unsigned char)(k | (((i * 5 + 1) & 0x1F) << 3));
        shB[3 * k + 2] = (short)vec_add(r8);
    }
}

/* ------------------------------------------------------------------ */
/* Signals. */

static sigjmp_buf av_jb;
static volatile sig_atomic_t in_test;
static volatile int t_sig, t_code;
static volatile unsigned int t_pc;

/*
 * Task AV-5, host part (LOG.md, 2026-12-06): forms made to trap, and AV-4's
 * emulator on the trap. A chosen form runs from a copy of its stub in a page
 * of its own (tpage) whose word has primary opcode 1 in place of 4 or 31; all
 * other bits stay. (Not opcode 0: on the 970, opcode 0 with extended opcode
 * 256 is attn, and 4 -> 0 would turn vaddubs into it. Whether attn is
 * enabled on this G5 is not known, so it is not tried.) The SIGILL handler
 * takes a trap only at such a word in tpage: it puts the primary opcode back
 * from the table (the word's other 26 bits come from the trapping word), runs
 * av_emu on the vector state of the signal context (32 registers and VSCR),
 * writes them back into the context and into the live registers, steps SRR0
 * over the word and returns. (Measured on the G5, Mac OS X 10.5.8, 12:34:
 * sigreturn takes SRR0 from the context but not the vector registers; what
 * the handler leaves in the unit is what the thread sees. LOG.md.) Every
 * other signal goes on as before.
 */
#define TPAGE_BYTES 8192
#define TRAP_OPCD 1u
static unsigned int *tpage;
static char *trapl[64];
static int ntrap, trap_emu_all, trap_nowrite;
static volatile unsigned int n_emulated, n_notvalid, n_refused;
static unsigned int live[33][4] __attribute__((aligned(16)));

static unsigned int force_word(unsigned int w)
{
    return (w & 0x03FFFFFFu) | (TRAP_OPCD << 26);
}

/* 1 if the signal was an emulated trap and the thread goes on after the word. */
static int emulate_trap(ucontext_t *uc)
{
    unsigned int pc, w, r, k, fi;
    struct av_vstate st;

    if (tpage == NULL || uc == NULL)
        return 0;
    pc = (unsigned int)uc->uc_mcontext->ss.srr0;
    if (pc < (unsigned int)tpage || pc >= (unsigned int)tpage + TPAGE_BYTES || (pc & 7) != 0)
        return 0;
    fi = (pc - (unsigned int)tpage) / 8;
    w = *(unsigned int *)pc;
    if ((w >> 26) != TRAP_OPCD || fi >= (unsigned int)NFORMS || tpage[2 * fi] != w)
        return 0;
    w = (w & 0x03FFFFFFu) | (av_stubs[2 * fi] & 0xFC000000u);
    if (uc->uc_mcontext->vs.save_vrvalid != 0xFFFFFFFFu) {
        n_notvalid++;   /* a register is not in the context: do not guess */
        return 0;
    }
    for (r = 0; r < 32; r++)
        for (k = 0; k < 4; k++)
            st.vr[r][k] = uc->uc_mcontext->vs.save_vr[r][k];
    st.vscr = uc->uc_mcontext->vs.save_vscr[3];
    if (av_emu(w, &st) != AV_EMU_DONE) {
        n_refused++;
        return 0;
    }
    if (!trap_nowrite) {
        /* Into the context, for a system whose sigreturn loads it ... */
        for (r = 0; r < 32; r++)
            for (k = 0; k < 4; k++)
                live[r][k] = uc->uc_mcontext->vs.save_vr[r][k] = st.vr[r][k];
        uc->uc_mcontext->vs.save_vscr[3] = st.vscr;
        /* ... and into the unit, because the G5's (10.5.8) does not (LOG.md). */
        live[32][0] = live[32][1] = live[32][2] = 0;
        live[32][3] = st.vscr;
        av_pre_setall(&live[0][0]);
    }
    uc->uc_mcontext->ss.srr0 = pc + 4;
    n_emulated++;
    return 1;
}

static void on_signal(int sig, siginfo_t *si, void *uv)
{
    ucontext_t *uc = (ucontext_t *)uv;
    if (sig == SIGILL && emulate_trap(uc))
        return;
    if (!in_test) {
        static const char msg[] = "avtest: signal outside a test, stopping\n";
        if (sig == SIGALRM)
            return;
        write(2, msg, sizeof msg - 1);
        _exit(3);
    }
    t_sig = sig;
    t_code = si ? si->si_code : 0;
    t_pc = uc ? (unsigned int)uc->uc_mcontext->ss.srr0 : 0;
    in_test = 0;
    siglongjmp(av_jb, 1);
}

static const char *signame(int sig)
{
    switch (sig) {
    case SIGILL:  return "ILL";
    case SIGBUS:
    case SIGSEGV: return "MEM";     /* which of the two differs between 10.4 and 10.5 */
    case SIGFPE:  return "FPE";
    case SIGTRAP: return "TRAP";
    case SIGEMT:  return "EMT";
    case SIGSYS:  return "SYS";
    case SIGALRM: return "HANG";
    }
    return "OTHER";
}

static int n_lines, n_traps;

/* The rest of a line after a trap. code: the instruction under test. */
static void print_trap(const unsigned int *code, int in_harness)
{
    unsigned int pc = t_pc, at = (unsigned int)code;
    printf("TRAP %s at=", signame(t_sig));
    if (pc == at)
        printf("insn");
    else if (!in_harness && pc > at && pc < at + 64)
        printf("insn+%u", pc - at);
    else if (pc == at + 4)
        printf("insn+4");
    else if (in_harness && pc >= (unsigned int)av_run && pc < (unsigned int)av_run_end)
        printf("harness+0x%x word=%08x", pc - (unsigned int)av_run, *(unsigned int *)pc);
    else
        printf("elsewhere");
    printf("\n#trap sig=%d code=%d\n", t_sig, t_code);
    n_traps++;
}

/* ------------------------------------------------------------------ */
/* Running a stub. */

static int swap_from = -1, swap_to = -1;
static unsigned int n_cases;

static void hex(const unsigned char *p, int n)
{
    static const char digits[] = "0123456789abcdef";
    char buf[2 * 64 + 1];
    int i;
    for (i = 0; i < n; i++) {
        buf[2 * i] = digits[p[i] >> 4];
        buf[2 * i + 1] = digits[p[i] & 15];
    }
    buf[2 * n] = 0;
    fputs(buf, stdout);
}

static const unsigned int *stub_of(int fi)
{
    if (fi == swap_from)
        fi = swap_to;
    if (tpage != NULL && tpage[2 * fi] != 0)
        return tpage + 2 * fi;
    return av_stubs + 2 * fi;
}

/* Fills the context with the values every run starts from. */
static void ctx_reset(unsigned int vscr)
{
    int i;
    for (i = 0; i < 16; i++) {
        ctx.a[i] = (unsigned char)(0xA0 + i);
        ctx.b[i] = (unsigned char)(0xB0 + i);
        ctx.c[i] = (unsigned char)(0xC0 + i);
        ctx.d_in[i] = (unsigned char)(0xD0 + i);
    }
    memset(ctx.vscr_in, 0, 16);
    put_w(ctx.vscr_in + 12, vscr);
    memset(ctx.d_out, 0xEE, 16);
    memset(ctx.vscr_out, 0xEE, 16);
    ctx.ra = (unsigned int)(membuf + 16);
    ctx.rb = 0;
    ctx.cr_in = (n_cases++ & 1) ? 0xFFFFFFFFu : 0;
    ctx.cr_out = ~ctx.cr_in;
}

/* Returns 0 if the stub returned, 1 if a signal ended it. */
static int run_stub(const unsigned int *stub)
{
    in_test = 1;
    if (sigsetjmp(av_jb, 1) == 0) {
        av_run(&ctx, stub);
        in_test = 0;
        return 0;
    }
    in_test = 0;
    return 1;
}

/* Prints what a run changed and should not have. d_stays: v3 is no result. */
static void print_side_effects(const struct form *f, int d_stays)
{
    unsigned int vin = get_w(ctx.vscr_in + 12), vout = get_w(ctx.vscr_out + 12);
    static const unsigned char zero[12];

    if (f->kind != K_MTVSCR && ((vin ^ vout) & ~VSCR_SAT))
        printf(" vscr=%08x", vout);
    if (memcmp(ctx.vscr_out, zero, 12) != 0) {
        printf(" vscrhi=");
        hex(ctx.vscr_out, 12);
    }
    if ((ctx.cr_in ^ ctx.cr_out) & (f->rc ? ~CR6_MASK : 0xFFFFFFFFu))
        printf(" cr=%08x", ctx.cr_out);
    if (memcmp(ctx.a, ctx.a_out, 16) != 0) {
        printf(" a!=");
        hex(ctx.a_out, 16);
    }
    if (memcmp(ctx.b, ctx.b_out, 16) != 0) {
        printf(" b!=");
        hex(ctx.b_out, 16);
    }
    if (memcmp(ctx.c, ctx.c_out, 16) != 0) {
        printf(" c!=");
        hex(ctx.c_out, 16);
    }
    if (d_stays && memcmp(ctx.d_in, ctx.d_out, 16) != 0) {
        printf(" d!=");
        hex(ctx.d_out, 16);
    }
    if (ctx.ra != ctx.ra_out)
        printf(" ra%+d", (int)(ctx.ra_out - ctx.ra));
    if (ctx.rb != ctx.rb_out)
        printf(" rb%+d", (int)(ctx.rb_out - ctx.rb));
}

static void print_sat(void)
{
    printf(" sat=%u", get_w(ctx.vscr_out + 12) & VSCR_SAT);
}

/*
 * One run of a form whose result is a vector register.
 * nj: -1 = integer form (VSCR[NJ] = 0, not shown), else 0 or 1.
 * ia, ib, ic: pool indices, or -1 for an operand the form does not have.
 * prefix: "" or "#undef " (a run the manual leaves undefined: a comment).
 */
static void vcase(int fi, int nj, int sat0, int ia, int ib, int ic, const char *prefix)
{
    const struct form *f = &forms[fi];
    const unsigned int *stub = stub_of(fi);

    ctx_reset((nj == 1 ? VSCR_NJ : 0) | (sat0 ? VSCR_SAT : 0));
    if (ia >= 0)
        memcpy(ctx.a, pool[ia], 16);
    if (ib >= 0)
        memcpy(ctx.b, pool[ib], 16);
    if (ic >= 0)
        memcpy(ctx.c, pool[ic], 16);

    printf("%s%s", prefix, f->name);
    if (f->has_imm)
        printf(" i=%d", f->imm);
    if (nj >= 0)
        printf(" nj=%d", nj);
    if (sat0)
        printf(" sat0=1");
    if (ia >= 0)
        printf(" a=v%03d", ia);
    if (ib >= 0)
        printf(" b=v%03d", ib);
    if (ic >= 0)
        printf(" c=v%03d", ic);
    printf(f->test == T_FPEST ? " ~ " : " > ");
    if (run_stub(stub)) {
        print_trap(stub, 1);
        if (!prefix[0])
            n_lines++;
        return;
    }
    printf("d=");
    hex(ctx.d_out, 16);
    print_sat();
    if (f->rc)
        printf(" cr6=%x", (ctx.cr_out & CR6_MASK) >> 4);
    print_side_effects(f, 0);
    putchar('\n');
    if (!prefix[0])
        n_lines++;
}

static void fill_membuf(void)
{
    int i;
    for (i = 0; i < 64; i++)
        membuf[i] = (unsigned char)(i * 7 + 0x11);
}

/*
 * Loads, stores, lvsl and lvsr: the low four bits of the address 0..15, and
 * three ways to form it. The stub with rA = r6 runs with r6 = address, r7 =
 * offset, and with r6 = address + 0x100, r7 = offset - 0x100 (the sum
 * wraps). The stub with the rA field 0 runs with r7 = address + offset.
 */
static void memcase(int fi, int way, int off)
{
    const struct form *f = &forms[fi];
    const unsigned int *stub = stub_of(fi);
    unsigned int base = (unsigned int)(membuf + 16);
    static const char *ways[3] = { "r6+r7", "r6+r7:wrap", "0+r7" };
    int size = 0, first, i;

    ctx_reset(0);
    fill_membuf();
    memcpy(ctx.a, pool[v_pat], 16);
    if (f->test == T_LVS)       /* no memory access: any address will do */
        base = way == 0 ? 0x12345670u : way == 1 ? 0xFFFFFEF0u : 0xFFFFFFF0u;
    if (way == 0) {
        ctx.ra = base;
        ctx.rb = (unsigned int)off;
    } else if (way == 1) {
        ctx.ra = base + 0x100;
        ctx.rb = (unsigned int)off - 0x100;
    } else {
        ctx.ra = 0x0BAD0BAD;    /* r6 is not used by this stub */
        ctx.rb = base + (unsigned int)off;
    }
    printf("%s ea=%s off=%d > ", f->name, ways[way], off);
    if (run_stub(stub)) {
        print_trap(stub, 1);
        n_lines++;
        return;
    }
    if (f->kind == K_STORE) {
        printf("mem=");
        hex(membuf, 48);
    } else if (f->test == T_LOADELEM) {
        /* The manual defines only the element that was loaded. */
        size = f->base[2] == 'e' && f->base[3] == 'b' ? 1 : f->base[3] == 'h' ? 2 : 4;
        first = off & ~(size - 1);
        printf("d=");
        for (i = 0; i < 16; i++) {
            if (i >= first && i < first + size)
                hex(ctx.d_out + i, 1);
            else
                fputs("..", stdout);
        }
    } else {
        printf("d=");
        hex(ctx.d_out, 16);
    }
    print_sat();
    print_side_effects(f, f->kind == K_STORE);
    putchar('\n');
    n_lines++;
    if (size) {     /* what the processor left in the undefined bytes */
        printf("#raw %s ea=%s off=%d d=", f->name, ways[way], off);
        hex(ctx.d_out, 16);
        putchar('\n');
    }
}

/* dst, dstt, dstst, dststt, dss, dssall: nothing to see but a trap. */
static void streamcase(int fi)
{
    const struct form *f = &forms[fi];
    const unsigned int *stub = stub_of(fi);

    ctx_reset(0);
    fill_membuf();
    ctx.ra = (unsigned int)membuf;
    ctx.rb = 0x01010010u;       /* block size 1, block count 1, stride 16 */
    printf("%s", f->name);
    if (f->has_imm)
        printf(" i=%d", f->imm);
    printf(" > ");
    if (run_stub(stub)) {
        print_trap(stub, 1);
        n_lines++;
        return;
    }
    printf("ok");
    print_sat();
    print_side_effects(f, 1);
    putchar('\n');
    n_lines++;
}

static void vscrcase(int fi)
{
    const struct form *f = &forms[fi];
    const unsigned int *stub = stub_of(fi);
    static const unsigned int in[4] = { 0, VSCR_SAT, VSCR_NJ, VSCR_NJ | VSCR_SAT };
    static const unsigned int wr[6] = { 0, VSCR_SAT, VSCR_NJ, VSCR_NJ | VSCR_SAT, 0xFFFFFFFFu, 0xFFFEFFFEu };
    int i, hi;

    if (f->kind == K_MFVSCR) {
        for (i = 0; i < 4; i++) {
            ctx_reset(in[i]);
            printf("%s in=%08x > ", f->name, in[i]);
            if (run_stub(stub)) {
                print_trap(stub, 1);
                n_lines++;
                continue;
            }
            printf("d=");
            hex(ctx.d_out, 16);
            print_side_effects(f, 0);
            putchar('\n');
            n_lines++;
        }
        return;
    }
    /* mtvscr: the low word of vB, with zeros or other bits above it */
    for (hi = 0; hi < 2; hi++)
        for (i = 0; i < 6; i++) {
            ctx_reset(0);
            memset(ctx.b, hi ? 0xA5 : 0, 12);
            put_w(ctx.b + 12, wr[i]);
            printf("%s w=%08x hi=%d > ", f->name, wr[i], hi);
            if (run_stub(stub)) {
                print_trap(stub, 1);
                n_lines++;
                continue;
            }
            printf("vscr=%08x", get_w(ctx.vscr_out + 12));
            print_side_effects(f, 1);
            putchar('\n');
            n_lines++;
        }
}

/* True if the manual defines vsl and vsr for this vB. */
static int bitshift_defined(const unsigned char *b)
{
    int i;
    for (i = 0; i < 16; i++)
        if ((b[i] & 7) != (b[15] & 7))
            return 0;
    return 1;
}

static void run_form(int fi)
{
    const struct form *f = &forms[fi];
    int i, j, nj, nj0 = -1, nj1 = -1;

    if (f->test == T_FP || f->test == T_FPEST || f->test == T_FX2FP || f->test == T_FP2FX) {
        nj0 = 0;
        nj1 = 1;
    }
    switch (f->test) {
    case T_INT:
    case T_FP:
    case T_FPEST:
    case T_FX2FP:
    case T_FP2FX:
        for (nj = nj0; nj <= nj1; nj++) {
            if (f->test == T_INT && f->kind == K_AB && f->has_imm) {
                for (j = 0; j < 8; j++)
                    vcase(fi, nj, 0, small[j], small[(j + 3) & 7], -1, "");
            } else if (f->test == T_INT && f->kind == K_B && f->has_imm) {
                for (j = 0; j < 8; j++)
                    vcase(fi, nj, 0, -1, small[j], -1, "");
            } else if (f->test == T_INT && f->kind == K_NONE) {
                vcase(fi, nj, 0, -1, -1, -1, "");
            } else if (f->test == T_INT && f->kind == K_B) {
                for (i = 0; i < nipair; i++) {      /* each vB once */
                    for (j = 0; j < i; j++)
                        if (ipair[j].b == ipair[i].b)
                            break;
                    if (j == i)
                        vcase(fi, nj, 0, -1, ipair[i].b, -1, "");
                }
            } else if (f->test == T_INT) {
                for (i = 0; i < nipair; i++)
                    vcase(fi, nj, 0, ipair[i].a, ipair[i].b, f->kind == K_ABC ? ipair[i].c : -1, "");
            } else if (f->test == T_FX2FP) {
                for (i = 0; i < nfx2fp; i++)
                    vcase(fi, nj, 0, -1, fx2fp_in[i], -1, "");
            } else if (f->test == T_FP2FX) {
                for (i = 0; i < nfp2fx; i++)
                    vcase(fi, nj, 0, -1, fp2fx_in[i], -1, "");
            } else if (f->kind == K_B) {
                for (i = 0; i < nfp1; i++)
                    vcase(fi, nj, 0, -1, fp1_in[i], -1, "");
            } else {
                for (i = 0; i < nfpair; i++)
                    vcase(fi, nj, 0, fpair[i].a, fpair[i].b, f->kind == K_ABC ? fpair[i].c : -1, "");
            }
        }
        break;
    case T_BITSHIFT:
        for (i = 0; i < 4; i++)
            for (j = 0; j < 24; j++)
                vcase(fi, -1, 0, shA[i], shB[j], -1, "");
        for (i = irand0; i < nipair; i++)
            vcase(fi, -1, 0, ipair[i].a, ipair[i].b, -1,
                  bitshift_defined(pool[ipair[i].b]) ? "" : "#undef ");
        break;
    case T_LOAD:
    case T_LOADELEM:
    case T_LVS:
    case T_STORE:
        for (j = (f->sub ? 2 : 0); j <= (f->sub ? 2 : 1); j++)
            for (i = 0; i < 16; i++)
                memcase(fi, j, i);
        return;
    case T_STREAM:
    case T_STREAMSTOP:
        streamcase(fi);
        return;
    case T_VSCR:
        vscrcase(fi);
        return;
    }
    /* VSCR[SAT] is sticky: one run that starts with it set. */
    if (f->test == T_INT && f->kind == K_NONE)
        vcase(fi, nj0, 1, -1, -1, -1, "");
    else if (f->test == T_INT && f->has_imm)
        vcase(fi, nj0, 1, f->kind == K_AB ? small[0] : -1, f->kind == K_AB ? small[3] : small[0], -1, "");
    else if (f->test == T_INT || f->test == T_BITSHIFT)
        vcase(fi, nj0, 1, f->kind == K_B ? -1 : ipair[0].a, f->test == T_BITSHIFT ? shB[0] : ipair[0].b,
              f->kind == K_ABC ? ipair[0].c : -1, "");
    else if (f->test == T_FX2FP)
        vcase(fi, nj0, 1, -1, fx2fp_in[0], -1, "");
    else if (f->kind == K_B)
        vcase(fi, nj0, 1, -1, fp1_in[2], -1, "");
    else
        vcase(fi, nj0, 1, fpair[8].a, fpair[8].b, f->kind == K_ABC ? fpair[8].c : -1, "");
}

/* ------------------------------------------------------------------ */
/* The instructions the harness needs, and the two self-tests. */

static int pre_ok(const char *name, const void *code)
{
    printf("pre %s > ", name);
    n_lines++;
    if (t_sig) {
        print_trap((const unsigned int *)code, 0);
        return 0;
    }
    printf("ok\n");
    return 1;
}

#define GUARDED(call)                               \
    do {                                            \
        t_sig = 0;                                  \
        in_test = 1;                                \
        if (sigsetjmp(av_jb, 1) == 0) { call; }     \
        in_test = 0;                                \
    } while (0)

static void pre_tests(void)
{
    volatile unsigned int vrsave = 0;
    int i;

    GUARDED(vrsave = av_pre_mfvrsave());
    if (pre_ok("mfspr-vrsave", av_pre_mfvrsave))
        printf("# vrsave at start %08x\n", (unsigned int)vrsave);
    /* The harness sets VRSAVE itself for every run (harness.s). */
    GUARDED(av_pre_mtvrsave(0xFFFFFFFFu));
    pre_ok("mtspr-vrsave", av_pre_mtvrsave);

    for (i = 0; i < 16; i++) {
        pbuf[0][i] = (unsigned char)(0x30 + i);
        pbuf[1][i] = 0;
    }
    GUARDED(av_pre_lvx(pbuf[0]));
    pre_ok("lvx", av_pre_lvx);
    GUARDED(av_pre_stvx(pbuf[2]));
    pre_ok("stvx", av_pre_stvx);
    GUARDED(av_pre_copy(pbuf[0], pbuf[1]));
    if (pre_ok("lvx-stvx", av_pre_copy)) {
        printf("pre lvx-stvx-copy > %s\n", memcmp(pbuf[0], pbuf[1], 16) == 0 ? "same" : "DIFFERENT");
        n_lines++;
    }
    GUARDED(av_pre_mfvscr());
    pre_ok("mfvscr", av_pre_mfvscr);
    memset(pbuf[2], 0, 16);
    GUARDED(av_pre_rdvscr(pbuf[2]));
    if (pre_ok("mfvscr-stvx", av_pre_rdvscr))
        printf("# vscr at start %08x\n", get_w(pbuf[2] + 12));
    else
        memset(pbuf[2], 0, 16);
    memcpy(ctx.vscr_restore, pbuf[2], 16);
    GUARDED(av_pre_wrvscr(pbuf[2]));
    pre_ok("lvx-mtvscr", av_pre_wrvscr);
}

static void self_tests(void)
{
    int i;

    /* A word that is no instruction: the trap must be caught here. */
    ctx_reset(0);
    printf("selftest illegal > ");
    n_lines++;
    if (run_stub(av_self_illegal))
        print_trap(av_self_illegal, 1);
    else
        printf("NO TRAP\n");
    /* A load from page zero, which no program can read. */
    for (i = 0; i < NFORMS; i++)
        if (strcmp(forms[i].name, "lvx") == 0 && forms[i].sub == 1)
            break;
    if (i < NFORMS) {
        ctx_reset(0);
        ctx.rb = 0x100;
        printf("selftest badaddr > ");
        n_lines++;
        if (run_stub(av_stubs + 2 * i))
            print_trap(av_stubs + 2 * i, 1);
        else
            printf("NO TRAP\n");
    }
}

/* ------------------------------------------------------------------ */

static unsigned int crc32_update(unsigned int crc, const unsigned char *p, size_t n)
{
    int k;
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static int sysctl_int(const char *name)
{
    int v = -1;
    size_t n = sizeof v;
    if (sysctlbyname(name, &v, &n, NULL, 0) != 0)
        return -1;
    return v;
}

static const char *sysctl_str(const char *name, char *buf, size_t size)
{
    size_t n = size - 1;
    memset(buf, 0, size);
    if (sysctlbyname(name, buf, &n, NULL, 0) != 0)
        return "?";
    return buf;
}

static void header(void)
{
    char rel[64], model[64];
    unsigned int crc = 0;
    int i, bad = 0;

    printf("# avtest: every AltiVec instruction on fixed inputs (OSX360, task AV-1)\n");
    printf("format %d\n", AV_FORMAT);
    printf("# machine cputype=%d cpusubtype=%d altivec=%d ncpu=%d model=%s osrelease=%s\n",
           sysctl_int("hw.cputype"), sysctl_int("hw.cpusubtype"), sysctl_int("hw.optional.altivec"),
           sysctl_int("hw.ncpu"), sysctl_str("hw.model", model, sizeof model),
           sysctl_str("kern.osrelease", rel, sizeof rel));
    /* The stubs as they are in memory now, against the table. */
    for (i = 0; i < NFORMS; i++) {
        unsigned char w[4];
        if (av_stubs[2 * i] != forms[i].word || av_stubs[2 * i + 1] != 0x4E800020u)
            bad++;
        put_w(w, av_stubs[2 * i]);
        crc = crc32_update(crc, w, 4);
    }
    printf("stubs n=%d crc=%08x changed=%d\n", NFORMS, crc, bad);
    crc = 0;
    for (i = 0; i < npool; i++)
        crc = crc32_update(crc, pool[i], 16);
    printf("inputs n=%d crc=%08x\n", npool, crc);
    for (i = 0; i < npool; i++) {
        printf("in v%03d ", i);
        hex(pool[i], 16);
        putchar('\n');
    }
    n_lines += 3 + npool;
}

static int name_in(const struct form *f, char **list, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(list[i], f->name) == 0 || strcmp(list[i], f->base) == 0)
            return 1;
    return 0;
}

/* 1 if av_emu takes the form's word (only primary opcodes 4 and 31 are forced). */
static int emu_takes(int fi)
{
    unsigned int op = forms[fi].word >> 26;
    return (op == 4 || op == 31) && av_emu_name(forms[fi].word) != 0;
}

static void list_emu(void)
{
    const char *last = "";
    int i;
    for (i = 0; i < NFORMS; i++)
        if (emu_takes(i) && strcmp(last, forms[i].name) != 0) {
            last = forms[i].name;
            printf("%s\n", last);
        }
}

/* Copies the stubs of the chosen forms into tpage with the forced word. */
static void trap_setup(void)
{
    int i, n = 0;
    if ((int)sizeof(unsigned int) * 2 * NFORMS > TPAGE_BYTES) {
        fprintf(stderr, "avtest: %d stubs do not fit in the trap page\n", NFORMS);
        exit(2);
    }
    tpage = mmap(0, TPAGE_BYTES, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (tpage == (unsigned int *)MAP_FAILED) {
        perror("avtest: mmap");
        exit(2);
    }
    for (i = 0; i < NFORMS; i++) {
        unsigned int *p = tpage + 2 * i;
        int k, chosen = trap_emu_all;
        for (k = 0; k < ntrap; k++)     /* the exact name: -trap dst does not take dstt */
            if (strcmp(trapl[k], forms[i].name) == 0)
                chosen = 1;
        if (!chosen || !emu_takes(i))
            continue;
        p[0] = force_word(av_stubs[2 * i]);
        p[1] = 0x4E800020u;     /* blr */
        __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0\n\tsync\n\tisync" : : "r"(p) : "memory");
        n++;
    }
    if (n == 0) {
        fprintf(stderr, "avtest: no form to trap (see -list-emu)\n");
        exit(2);
    }
    fprintf(stderr, "avtest: %d stubs forced to trap\n", n);
}

static int find_form(const char *name)
{
    int i;
    for (i = 0; i < NFORMS; i++)
        if (strcmp(forms[i].name, name) == 0)
            return i;
    fprintf(stderr, "avtest: no instruction named %s\n", name);
    exit(2);
}

static void usage(void)
{
    fprintf(stderr,
        "usage: avtest [-s] [-only NAME]... [-skip NAME]... [-swap NAME OTHER] [-list]\n"
        "  -s          flush and sync the output before each instruction starts\n"
        "              (so that the last line names the instruction if the machine stops)\n"
        "  -only NAME  run only this instruction (may be given several times)\n"
        "  -skip NAME  leave this instruction out (may be given several times)\n"
        "  -swap NAME OTHER  self-test: run NAME's tests with OTHER's stub\n"
        "  -list       print every stub and its instruction word, run nothing\n"
        "  -trap NAME  AV-5 test: NAME's stubs run with an illegal opcode and the\n"
        "              SIGILL handler emulates them with av_emu (may be given several times)\n"
        "  -trap-emu   the same for every form av_emu takes\n"
        "  -trap-nowrite  self-test: the handler steps over the word but writes nothing back\n"
        "  -list-emu   print the names of the forms av_emu takes, run nothing\n"
        "The results go to standard output.\n");
    exit(2);
}

int main(int argc, char **argv)
{
    static const int sigs[] = { SIGILL, SIGBUS, SIGSEGV, SIGFPE, SIGTRAP, SIGEMT, SIGSYS, SIGALRM };
    struct sigaction sa;
    char *only[64], *skip[64];
    int nonly = 0, nskip = 0, do_sync = 0, do_list = 0, i;
    const char *last = "";

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-s") == 0)
            do_sync = 1;
        else if (strcmp(argv[i], "-list") == 0)
            do_list = 1;
        else if (strcmp(argv[i], "-only") == 0 && i + 1 < argc && nonly < 64)
            only[nonly++] = argv[++i];
        else if (strcmp(argv[i], "-skip") == 0 && i + 1 < argc && nskip < 64)
            skip[nskip++] = argv[++i];
        else if (strcmp(argv[i], "-swap") == 0 && i + 2 < argc) {
            swap_from = find_form(argv[i + 1]);
            swap_to = find_form(argv[i + 2]);
            i += 2;
        } else if (strcmp(argv[i], "-trap") == 0 && i + 1 < argc && ntrap < 64)
            trapl[ntrap++] = argv[++i];
        else if (strcmp(argv[i], "-trap-emu") == 0)
            trap_emu_all = 1;
        else if (strcmp(argv[i], "-trap-nowrite") == 0)
            trap_nowrite = 1;
        else if (strcmp(argv[i], "-list-emu") == 0) {
            list_emu();
            return 0;
        } else
            usage();
    }
    if (trap_nowrite && !(ntrap || trap_emu_all))
        usage();
    if (ntrap || trap_emu_all)
        trap_setup();
    if (do_list) {
        for (i = 0; i < NFORMS; i++) {
            printf("%d %s", i, forms[i].name);
            if (forms[i].has_imm)
                printf(" i=%d", forms[i].imm);
            if (forms[i].kind == K_LOAD || forms[i].kind == K_STORE)
                printf(" ea=%s", forms[i].sub ? "0+r7" : "r6+r7");
            printf(" %08x\n", forms[i].word);
        }
        return 0;
    }

    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_signal;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (i = 0; i < (int)(sizeof sigs / sizeof sigs[0]); i++)
        sigaction(sigs[i], &sa, NULL);

    build_inputs();
    header();
    if (swap_from >= 0)
        printf("# self-test: %s runs with the stub of %s\n", forms[swap_from].name, forms[swap_to].name);
    if (do_sync) {
        fflush(stdout);
        fsync(1);
    }
    pre_tests();
    self_tests();
    for (i = 0; i < NFORMS; i++) {
        if (nonly && !name_in(&forms[i], only, nonly))
            continue;
        if (name_in(&forms[i], skip, nskip))
            continue;
        if (strcmp(last, forms[i].name) != 0) {
            last = forms[i].name;
            printf("# %s\n", last);
            if (do_sync) {
                fflush(stdout);
                fsync(1);
            }
        }
        alarm(60);
        run_form(i);
    }
    alarm(0);
    printf("end lines=%d traps=%d\n", n_lines + 1, n_traps);
    fflush(stdout);
    if (tpage != NULL)
        fprintf(stderr, "avtest: emulated %u traps (context without all registers %u, refused %u)\n",
                n_emulated, n_notvalid, n_refused);
    return 0;
}
