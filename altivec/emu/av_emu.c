/*
 * av_emu: see av_emu.h. Every function below follows the pseudocode of the
 * manual page named above it ("AltiVec Technology Programming Environments
 * Manual", chapter 6; the page numbers are those of instructions.tsv).
 *
 * Elements are numbered as in the manual: byte 0, half word 0 and word 0 are
 * the most significant. Every input is copied before vD is written, so vD may
 * be the same register as vA, vB or vC.
 */
#include "av_emu.h"

typedef unsigned int u32;
typedef int s32;
typedef unsigned long long u64;
typedef long long s64;

/* The fields of the instruction word (IBM bit numbers in the comments). */
#define OPCD(w)  ((w) >> 26)            /* bits 0-5 */
#define F_D(w)   (((w) >> 21) & 31)     /* bits 6-10: vD, vS, or T/A + STRM */
#define F_A(w)   (((w) >> 16) & 31)     /* bits 11-15: vA or rA */
#define F_B(w)   (((w) >> 11) & 31)     /* bits 16-20: vB or rB */
#define F_C(w)   (((w) >> 6) & 31)      /* bits 21-25: vC (VA form) */
#define XO_VX(w) ((w) & 0x7FF)          /* bits 21-31 */
#define XO_VA(w) ((w) & 0x3F)           /* bits 26-31 */
#define XO_X(w)  (((w) >> 1) & 0x3FF)   /* bits 21-30, X form */

/* Element access on a 4-word register image. */
static u32 ub(const u32 *v, int i) { return (v[i >> 2] >> (24 - 8 * (i & 3))) & 0xFF; }
static s32 sb(const u32 *v, int i) { return (s32)(signed char)ub(v, i); }
static u32 uh(const u32 *v, int i) { return (v[i >> 1] >> (16 - 16 * (i & 1))) & 0xFFFF; }
static s32 sh(const u32 *v, int i) { return (s32)(short)uh(v, i); }

static void put_h(u32 *v, int i, u32 x)
{
    int s = 16 - 16 * (i & 1);
    v[i >> 1] = (v[i >> 1] & ~(0xFFFFu << s)) | ((x & 0xFFFF) << s);
}

/* SItoSIsat and UItoUIsat. */
static u32 sat_s32(s64 t, u32 *sat)
{
    if (t > 0x7FFFFFFFLL) { *sat = 1; return 0x7FFFFFFFu; }
    if (t < -0x80000000LL) { *sat = 1; return 0x80000000u; }
    return (u32)t;
}
static u32 sat_u32(u64 t, u32 *sat)
{
    if (t > 0xFFFFFFFFULL) { *sat = 1; return 0xFFFFFFFFu; }
    return (u32)t;
}
static u32 sat_s16(s32 t, u32 *sat)
{
    if (t > 32767) { *sat = 1; return 0x7FFF; }
    if (t < -32768) { *sat = 1; return 0x8000; }
    return (u32)t & 0xFFFF;
}

/* 6-101 to 6-108: multiply even and odd. odd = 1 takes elements 1, 3, ... */
static void mul_b(u32 *d, const u32 *a, const u32 *b, int odd, int sgn)
{
    int i;
    for (i = 0; i < 8; i++) {
        int e = 2 * i + odd;
        u32 p = sgn ? (u32)(sb(a, e) * sb(b, e)) : ub(a, e) * ub(b, e);
        put_h(d, i, p);
    }
}
static void mul_h(u32 *d, const u32 *a, const u32 *b, int odd, int sgn)
{
    int i;
    for (i = 0; i < 4; i++) {
        int e = 2 * i + odd;
        d[i] = sgn ? (u32)(sh(a, e) * sh(b, e)) : uh(a, e) * uh(b, e);
    }
}

/* 6-170 vsum4ubs, 6-168 vsum4sbs, 6-169 vsum4shs. */
static void sum4ubs(u32 *d, const u32 *a, const u32 *b, u32 *sat)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        u64 t = b[i];
        for (j = 0; j < 4; j++)
            t += ub(a, 4 * i + j);
        d[i] = sat_u32(t, sat);
    }
}
static void sum4sbs(u32 *d, const u32 *a, const u32 *b, u32 *sat)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        s64 t = (s32)b[i];
        for (j = 0; j < 4; j++)
            t += sb(a, 4 * i + j);
        d[i] = sat_s32(t, sat);
    }
}
static void sum4shs(u32 *d, const u32 *a, const u32 *b, u32 *sat)
{
    int i;
    for (i = 0; i < 4; i++) {
        s64 t = (s32)b[i];
        t += sh(a, 2 * i);
        t += sh(a, 2 * i + 1);
        d[i] = sat_s32(t, sat);
    }
}

/* 6-167 vsum2sws: words 1 and 3; words 0 and 2 are cleared. */
static void sum2sws(u32 *d, const u32 *a, const u32 *b, u32 *sat)
{
    int i;
    for (i = 0; i < 4; i += 2) {
        s64 t = (s32)b[i + 1];
        t += (s32)a[i];
        t += (s32)a[i + 1];
        d[i] = 0;
        d[i + 1] = sat_s32(t, sat);
    }
}

/* 6-166 vsumsws: word 3; words 0 to 2 are cleared. */
static void sumsws(u32 *d, const u32 *a, const u32 *b, u32 *sat)
{
    s64 t = (s32)b[3];
    int i;
    for (i = 0; i < 4; i++)
        t += (s32)a[i];
    d[0] = d[1] = d[2] = 0;
    d[3] = sat_s32(t, sat);
}

/* 6-79 vmhaddshs and 6-80 vmhraddshs: bits 0-16 of the (rounded) 32-bit
   product, that is the product shifted right by 15 with its sign, plus vC. */
static void mhadd(u32 *d, const u32 *a, const u32 *b, const u32 *c, int round, u32 *sat)
{
    int i;
    for (i = 0; i < 8; i++) {
        s32 p = sh(a, i) * sh(b, i);
        if (round)
            p += 0x4000;
        put_h(d, i, sat_s16((p >> 15) + sh(c, i), sat));
    }
}

/* 6-88 vmladduhm: the low 16 bits of the product plus vC. */
static void mladduhm(u32 *d, const u32 *a, const u32 *b, const u32 *c)
{
    int i;
    for (i = 0; i < 8; i++)
        put_h(d, i, uh(a, i) * uh(b, i) + uh(c, i));
}

/* 6-98 vmsumubm and 6-95 vmsummbm: four byte products per word plus vC,
   modulo 2^32. vmsummbm: vA signed, vB unsigned. */
static void msumb(u32 *d, const u32 *a, const u32 *b, const u32 *c, int mixed)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        u32 t = c[i];
        for (j = 0; j < 4; j++) {
            int e = 4 * i + j;
            t += mixed ? (u32)(sb(a, e) * (s32)ub(b, e)) : ub(a, e) * ub(b, e);
        }
        d[i] = t;
    }
}

/* 6-99 vmsumuhm, 6-100 vmsumuhs, 6-96 vmsumshm, 6-97 vmsumshs: two half-word
   products per word plus vC, modulo 2^32 or saturated. */
static void msumuh(u32 *d, const u32 *a, const u32 *b, const u32 *c, int satur, u32 *sat)
{
    int i;
    for (i = 0; i < 4; i++) {
        u64 t = c[i];
        t += uh(a, 2 * i) * uh(b, 2 * i);
        t += uh(a, 2 * i + 1) * uh(b, 2 * i + 1);
        d[i] = satur ? sat_u32(t, sat) : (u32)t;
    }
}
static void msumsh(u32 *d, const u32 *a, const u32 *b, const u32 *c, int satur, u32 *sat)
{
    int i;
    for (i = 0; i < 4; i++) {
        s64 t = (s32)c[i];
        t += sh(a, 2 * i) * sh(b, 2 * i);
        t += sh(a, 2 * i + 1) * sh(b, 2 * i + 1);
        d[i] = satur ? sat_s32(t, sat) : (u32)t;
    }
}

/* 6-30 vaddcuw: the carry out of the 32-bit sum.
   6-155 vsubcuw: the complement of the borrow of vA - vB, that is vA >= vB. */
static void addcuw(u32 *d, const u32 *a, const u32 *b)
{
    int i;
    for (i = 0; i < 4; i++)
        d[i] = (a[i] + b[i]) < a[i];
}
static void subcuw(u32 *d, const u32 *a, const u32 *b)
{
    int i;
    for (i = 0; i < 4; i++)
        d[i] = a[i] >= b[i];
}

/* 6-113 vpkpx: word = bit 7, bits 8-12, 16-20, 24-28 -> 1 + 5 + 5 + 5 bits.
   vA gives half words 0-3, vB 4-7. */
static u32 pkpx1(u32 w)
{
    return ((w >> 24) & 1) << 15 | ((w >> 19) & 0x1F) << 10 | ((w >> 11) & 0x1F) << 5 | ((w >> 3) & 0x1F);
}
static void pkpx(u32 *d, const u32 *a, const u32 *b)
{
    int i;
    for (i = 0; i < 4; i++) {
        put_h(d, i, pkpx1(a[i]));
        put_h(d, i + 4, pkpx1(b[i]));
    }
}

/* 6-171 vupkhpx (half words 0-3), 6-174 vupklpx (4-7): bit 0 sign-extended to
   a byte, then the three 5-bit fields zero-extended to a byte each. */
static void upkpx(u32 *d, const u32 *b, int low)
{
    int i;
    for (i = 0; i < 4; i++) {
        u32 h = uh(b, i + 4 * low);
        d[i] = ((h & 0x8000) ? 0xFF000000u : 0) | ((h >> 10) & 0x1F) << 16 | ((h >> 5) & 0x1F) << 8 | (h & 0x1F);
    }
}

/* The decoder. One entry per word pattern: the value of the fixed fields and
   which fields must be zero. */
enum {
    OP_NONE, OP_MULOUB, OP_MULOUH, OP_MULOSB, OP_MULOSH, OP_MULEUB, OP_MULEUH, OP_MULESB, OP_MULESH,
    OP_SUM4UBS, OP_SUM4SHS, OP_SUM2SWS, OP_SUM4SBS, OP_SUMSWS,
    OP_MHADDSHS, OP_MHRADDSHS, OP_MLADDUHM, OP_MSUMUBM, OP_MSUMMBM, OP_MSUMUHM, OP_MSUMUHS, OP_MSUMSHM, OP_MSUMSHS,
    OP_MFVSCR, OP_MTVSCR, OP_ADDCUW, OP_SUBCUW, OP_PKPX, OP_UPKHPX, OP_UPKLPX,
    OP_DST, OP_DSTST, OP_DSS
};

static const char *const op_name[] = {
    0, "vmuloub", "vmulouh", "vmulosb", "vmulosh", "vmuleub", "vmuleuh", "vmulesb", "vmulesh",
    "vsum4ubs", "vsum4shs", "vsum2sws", "vsum4sbs", "vsumsws",
    "vmhaddshs", "vmhraddshs", "vmladduhm", "vmsumubm", "vmsummbm", "vmsumuhm", "vmsumuhs", "vmsumshm", "vmsumshs",
    "mfvscr", "mtvscr", "vaddcuw", "vsubcuw", "vpkpx", "vupkhpx", "vupklpx",
    "dst", "dstst", "dss"
};

/* Masks of fields that must be zero (from the encoding figures). */
#define Z_A   (31u << 16)
#define Z_B   (31u << 11)
#define Z_D   (31u << 21)
#define Z_X   (3u << 23 | 1u)          /* X form: bits 7-8 and bit 31 */

static int decode(u32 w)
{
    u32 op = OPCD(w);
    if (op == 4) {
        if (w & 0x20) {                 /* VA form: XO 32 to 47 */
            switch (XO_VA(w)) {
            case 32: return OP_MHADDSHS;
            case 33: return OP_MHRADDSHS;
            case 34: return OP_MLADDUHM;
            case 36: return OP_MSUMUBM;
            case 37: return OP_MSUMMBM;
            case 38: return OP_MSUMUHM;
            case 39: return OP_MSUMUHS;
            case 40: return OP_MSUMSHM;
            case 41: return OP_MSUMSHS;
            }
            return OP_NONE;
        }
        switch (XO_VX(w)) {
        case 8:    return OP_MULOUB;
        case 72:   return OP_MULOUH;
        case 264:  return OP_MULOSB;
        case 328:  return OP_MULOSH;
        case 520:  return OP_MULEUB;
        case 584:  return OP_MULEUH;
        case 776:  return OP_MULESB;
        case 840:  return OP_MULESH;
        case 1544: return OP_SUM4UBS;
        case 1608: return OP_SUM4SHS;
        case 1672: return OP_SUM2SWS;
        case 1800: return OP_SUM4SBS;
        case 1928: return OP_SUMSWS;
        case 1540: return (w & (Z_A | Z_B)) ? OP_NONE : OP_MFVSCR;
        case 1604: return (w & (Z_D | Z_A)) ? OP_NONE : OP_MTVSCR;
        case 384:  return OP_ADDCUW;
        case 1408: return OP_SUBCUW;
        case 782:  return OP_PKPX;
        case 846:  return (w & Z_A) ? OP_NONE : OP_UPKHPX;
        case 974:  return (w & Z_A) ? OP_NONE : OP_UPKLPX;
        }
        return OP_NONE;
    }
    if (op == 31 && (w & Z_X) == 0) {
        switch (XO_X(w)) {
        case 342: return OP_DST;
        case 374: return OP_DSTST;
        case 822: return (w & (Z_A | Z_B)) ? OP_NONE : OP_DSS;
        }
    }
    return OP_NONE;
}

const char *av_emu_name(unsigned int insn)
{
    return op_name[decode(insn)];
}

int av_emu(unsigned int insn, struct av_vstate *s)
{
    int op = decode(insn);
    u32 a[4], b[4], c[4], d[4];
    u32 sat = 0;
    int i;

    if (op == OP_NONE)
        return AV_EMU_NOT_MINE;
    if (op >= OP_DST)
        return AV_EMU_DONE;     /* 6-9, 6-10, 6-12: a hint; no register changes */
    if (op == OP_MTVSCR) {      /* 6-24: VSCR <- (vB)96:127; the G5 keeps NJ and SAT only */
        s->vscr = s->vr[F_B(insn)][3] & (AV_VSCR_NJ | AV_VSCR_SAT);
        return AV_EMU_DONE;
    }
    for (i = 0; i < 4; i++) {
        a[i] = s->vr[F_A(insn)][i];
        b[i] = s->vr[F_B(insn)][i];
        c[i] = s->vr[F_C(insn)][i];
        d[i] = 0;
    }
    switch (op) {
    case OP_MULOUB:   mul_b(d, a, b, 1, 0); break;
    case OP_MULOSB:   mul_b(d, a, b, 1, 1); break;
    case OP_MULEUB:   mul_b(d, a, b, 0, 0); break;
    case OP_MULESB:   mul_b(d, a, b, 0, 1); break;
    case OP_MULOUH:   mul_h(d, a, b, 1, 0); break;
    case OP_MULOSH:   mul_h(d, a, b, 1, 1); break;
    case OP_MULEUH:   mul_h(d, a, b, 0, 0); break;
    case OP_MULESH:   mul_h(d, a, b, 0, 1); break;
    case OP_SUM4UBS:  sum4ubs(d, a, b, &sat); break;
    case OP_SUM4SBS:  sum4sbs(d, a, b, &sat); break;
    case OP_SUM4SHS:  sum4shs(d, a, b, &sat); break;
    case OP_SUM2SWS:  sum2sws(d, a, b, &sat); break;
    case OP_SUMSWS:   sumsws(d, a, b, &sat); break;
    case OP_MHADDSHS: mhadd(d, a, b, c, 0, &sat); break;
    case OP_MHRADDSHS: mhadd(d, a, b, c, 1, &sat); break;
    case OP_MLADDUHM: mladduhm(d, a, b, c); break;
    case OP_MSUMUBM:  msumb(d, a, b, c, 0); break;
    case OP_MSUMMBM:  msumb(d, a, b, c, 1); break;
    case OP_MSUMUHM:  msumuh(d, a, b, c, 0, &sat); break;
    case OP_MSUMUHS:  msumuh(d, a, b, c, 1, &sat); break;
    case OP_MSUMSHM:  msumsh(d, a, b, c, 0, &sat); break;
    case OP_MSUMSHS:  msumsh(d, a, b, c, 1, &sat); break;
    case OP_MFVSCR:   d[3] = s->vscr; break;   /* 6-23: vD <- 96 zeros || VSCR */
    case OP_ADDCUW:   addcuw(d, a, b); break;
    case OP_SUBCUW:   subcuw(d, a, b); break;
    case OP_PKPX:     pkpx(d, a, b); break;
    case OP_UPKHPX:   upkpx(d, b, 0); break;
    case OP_UPKLPX:   upkpx(d, b, 1); break;
    }
    for (i = 0; i < 4; i++)
        s->vr[F_D(insn)][i] = d[i];
    if (sat)
        s->vscr |= AV_VSCR_SAT;    /* SAT is sticky: set, never cleared */
    return AV_EMU_DONE;
}
