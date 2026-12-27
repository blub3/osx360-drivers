/*
 * xenos_fragment.c: see xenos_fragment.h (roadmap G-04, first form).
 */
#include "xenos_fragment.h"
#include <string.h>

enum { kModes = 5, kBases = 4, kMaxWords = 16 * 3 };
static const uint32_t modes[kModes] = {XF_REPLACE, XF_MODULATE, XF_DECAL, XF_BLEND, XF_ADD};
static uint32_t gWords[kModes][kBases][2][kMaxWords];
static XenosShader gShader[kModes][kBases][2];
enum { kMaxWords2 = 3 * (3 + 2 + 3 + 3 + 1) };      /* three CF pairs, two fetches, two stages of at most 3, the export */
static uint32_t gWords2[kModes][kBases][kModes][kBases][kMaxWords2];
static XenosShader gShader2[kModes][kBases][kModes][kBases];

static int modeIndex(uint32_t mode) {
  int i;
  for (i = 0; i < kModes; i++) if (modes[i] == mode) return i;
  return -1;
}

static int unitKnown(uint32_t mode, XenosFragmentBase base) {
  return modeIndex(mode) >= 0 && (unsigned)base < kBases && !(mode == XF_DECAL && base >= XF_BASE_ALPHA);
}

/* COMBINE: a part's word is one xenos_fragment_combine_part makes. */
static int partKnown(uint32_t word, int alpha) {
  const uint32_t op = word & 7, args = op == 0 ? 1u : op == 4 ? 3u : 2u;
  uint32_t k;
  if (!(word & XF_COMBINE_VALID) || op > 5 || (word >> 3 & 3) > 2 || (word & 0x7ffe0000u)) return 0;
  for (k = 0; k < 3; k++) {
    const uint32_t a = word >> (5 + 4 * k) & 15;
    if (k >= args ? a != 0 : alpha && (a >> 2) < 2) return 0;
  }
  return 1;
}

int xenos_fragment_known(XenosFragmentKey key) {
  const int c0 = key.mode == XF_COMBINE, c1 = key.mode1 == XF_COMBINE;
  if (key.trilinear > 1) return 0;
  if (c0) {
    if ((unsigned)key.base >= kBases || key.trilinear || !partKnown(key.combine[0], 0) || !partKnown(key.combine[1], 1)) return 0;
  } else if (!unitKnown(key.mode, key.base) || key.combine[0] || key.combine[1]) {
    return 0;
  }
  if (key.mode1 == 0) return key.base1 == 0 && !key.combine1[0] && !key.combine1[1];
  /* r38: unit 0's ADD may leave [0, 1], and GL clamps between the units while the shader does not: not with a unit 1 (a
     COMBINE unit clamps its own result) */
  if (key.trilinear || (!c0 && key.mode == XF_ADD)) return 0;
  if (c1) return (unsigned)key.base1 < kBases && partKnown(key.combine1[0], 0) && partKnown(key.combine1[1], 1);
  return unitKnown(key.mode1, key.base1) && !key.combine1[0] && !key.combine1[1];
}

uint32_t xenos_fragment_combine_part(uint32_t function, const uint32_t source[3], const uint32_t operand[3], uint32_t scale, int alpha) {
  static const uint32_t functions[6] = {0x1e01, 0x2100, 0x0104, 0x8574, 0x8575, 0x84e7};
  uint32_t op, k, args, word;
  for (op = 0; op < 6 && functions[op] != function; op++) ;
  if (op == 6 || !(scale == 1 || scale == 2 || scale == 4)) return 0;
  args = op == 0 ? 1u : op == 4 ? 3u : 2u;
  word = XF_COMBINE_VALID | op | (scale >> 1) << 3;
  for (k = 0; k < args; k++) {
    const uint32_t src = source[k] == 0x1702 ? 0u : source[k] - 0x8575u, opd = operand[k] - 0x0300u;   /* CONSTANT 8576, PRIMARY 8577, PREVIOUS 8578 */
    if (src > 3 || (src == 0 && source[k] != 0x1702) || opd > 3 || (alpha && opd < 2)) return 0;
    word |= (src | opd << 2) << (5 + 4 * k);
  }
  return word;
}

/* GL's base of an internal format: 0 RGBA, 1 RGB, 2 ALPHA, 3 INTENSITY, 4 LUMINANCE, 5 LUMINANCE_ALPHA, -1 not taken. */
static int glBase(uint32_t f) {
  switch (f) {
    case 0x1908: case 0x8058: case 4: case 0x8055: case 0x8056: case 0x8057: case 0x8059: case 0x805a: case 0x805b: return 0;
    case 0x1907: case 0x8051: case 3: case 0x2a10: case 0x804f: case 0x8050: case 0x8052: case 0x8053: case 0x8054: return 1;
    case 0x1906: case 0x803b: case 0x803c: case 0x803d: case 0x803e: return 2;
    case 0x8049: case 0x804a: case 0x804b: case 0x804c: case 0x804d: return 3;
    case 0x1909: case 1: case 0x803f: case 0x8040: case 0x8041: case 0x8042: return 4;
    case 0x190a: case 2: case 0x8043: case 0x8044: case 0x8045: case 0x8046: case 0x8047: case 0x8048: return 5;
    default: return -1;
  }
}

int xenos_fragment_base(uint32_t f) {
  static const int shaderBase[6] = {XF_BASE_RGBA, XF_BASE_RGB, XF_BASE_ALPHA, XF_BASE_INTENSITY, XF_BASE_RGB, XF_BASE_RGBA};
  const int b = glBase(f);
  return b < 0 ? -1 : shaderBase[b];
}

int xenos_fragment_key(uint32_t mode, uint32_t internalFormat, XenosFragmentKey *out) {
  const int b = glBase(internalFormat);
  if (b < 0 || (mode == XF_DECAL && b > 1)) return 0;
  out->mode = mode;
  out->base = (XenosFragmentBase)xenos_fragment_base(internalFormat);
  out->trilinear = 0;
  out->mode1 = 0;
  out->base1 = XF_BASE_RGBA;
  out->combine[0] = out->combine[1] = out->combine1[0] = out->combine1[1] = 0;   /* COMBINE's key is not made here: not known */
  return xenos_fragment_known(*out);
}

/* The ALU instructions of one unit's environment into w (3 words each), the result in register out; returns how many. T the
   texel's register, F the incoming colour's, work a register for a partial result, C the environment colour's constant.
   One unit: T = r2, F = r0, out 3, work 4, C = c0. */
static uint32_t stage(uint32_t *w, int mode, XenosFragmentBase base, uint32_t t, uint32_t f, uint32_t out, uint32_t work, uint32_t c) {
  const uint32_t id = XENOS_XYZW, wwww = XENOS_SWIZZLE(3, 3, 3, 3);
  const XenosOperand F = xenos_operand_reg(f, id, 0), T = xenos_operand_reg(t, id, 0), C = xenos_operand_const(c, id);
  const XenosOperand notF = xenos_operand_reg(f, id, 1), At = xenos_operand_reg(t, wwww, 0), r4 = xenos_operand_reg(work, id, 0);
  const XenosOperand r0 = F;
  const uint32_t rgb = 0x7, alpha = 0x8, all = 0xF;
  uint32_t n = 0;
  const int rgbBase = base == XF_BASE_RGB;
  if (base == XF_BASE_ALPHA) {                          /* C = Cf; A = At (REPLACE) or Af At */
    xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, rgb, 0, F, F, r0);
    if (modes[mode] == XF_REPLACE) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, T, T, r0);
    else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, alpha, 0, F, T, r0);
    return n;
  }
  if (base == XF_BASE_INTENSITY) {                      /* every channel by the colour's formula, with I in all four */
    switch (modes[mode]) {
      case XF_REPLACE: xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, all, 0, T, T, r0); break;
      case XF_MODULATE: xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, all, 0, F, T, r0); break;
      case XF_BLEND:
        xenos_alu(w + 3 * n++, XENOS_ALU_ADD, work, all, 0, C, notF, r0);
        xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, out, all, 0, r4, T, F);
        break;
      default: xenos_alu(w + 3 * n++, XENOS_ALU_ADD, out, all, 0, F, T, r0); break;
    }
    return n;
  }
  switch (modes[mode]) {
    case XF_REPLACE:                                   /* C = Ct; A = At (RGBA) or Af (RGB) */
      xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, rgbBase ? rgb : all, 0, T, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, F, F, r0);
      break;
    case XF_MODULATE:                                  /* C = Cf Ct; A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, rgbBase ? rgb : all, 0, F, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, F, F, r0);
      break;
    case XF_DECAL:                                     /* C = Cf (1 - At) + Ct At = Cf + (Ct - Cf) At, or Ct (RGB); A = Af */
      if (rgbBase) {
        xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, rgb, 0, T, T, r0);
      } else {
        xenos_alu(w + 3 * n++, XENOS_ALU_ADD, work, rgb, 0, T, notF, r0);
        xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, out, rgb, 0, r4, At, F);
      }
      xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, F, F, r0);
      break;
    case XF_BLEND:                                     /* C = Cf (1 - Ct) + Cc Ct = Cf + (Cc - Cf) Ct; A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, work, rgb, 0, C, notF, r0);
      xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, out, rgb, 0, r4, T, F);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, F, F, r0);
      else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, alpha, 0, F, T, r0);
      break;
    default:                                           /* ADD: C = Cf + Ct (clamped by the export); A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, out, rgb, 0, F, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, alpha, 0, F, F, r0);
      else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, alpha, 0, F, T, r0);
      break;
  }
  return n;
}

/* Control flow in slots 0 and 1; the fetch in slot 2 (trilinear: the fetches in 2 and 3); the ALU instructions after them
   (trilinear: first the blend of the two texels); the export last. Every instruction waits for the ones before it
   (serialize), as the filter shader: slower, but no hazard to know. */
static void build(uint32_t *w, int mode, XenosFragmentBase base, int trilinear, uint32_t *count) {
  uint32_t alu[8 * 3], n = 0, fetches = trilinear ? 2u : 1u;
  const XenosOperand r3 = xenos_operand_reg(3, XENOS_XYZW, 0), r0 = xenos_operand_reg(0, XENOS_XYZW, 0);
  const XenosOperand r2 = xenos_operand_reg(2, XENOS_XYZW, 0), notR2 = xenos_operand_reg(2, XENOS_XYZW, 1);
  const XenosOperand f = xenos_operand_const(1, XENOS_SWIZZLE(0, 0, 0, 0));
  if (trilinear) {                                     /* r2 = r2 + f (r3 - r2): GL's (1 - f) tau1 + f tau2 */
    xenos_alu(alu + 3 * n++, XENOS_ALU_ADD, 3, 0xF, 0, r3, notR2, r0);
    xenos_alu(alu + 3 * n++, XENOS_ALU_MULADD, 2, 0xF, 0, r3, f, r2);
  }
  n += stage(alu + 3 * n, mode, base, 2, 0, 3, 4, 0);
  xenos_cf_pair(w, xenos_cf_exec(2, fetches, (1u << fetches) - 1, (1u << fetches) - 1, 0),
                xenos_cf_exec(2 + fetches, n, 0, (1u << n) - 1, 0));
  xenos_cf_pair(w + 3, xenos_cf_alloc(XENOS_ALLOC_COLORS), xenos_cf_exec(2 + fetches + n, 1, 0, 1, 1));
  xenos_tfetch(w + 6, 2, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
  if (trilinear) xenos_tfetch(w + 9, 3, 1, XENOS_SWIZZLE(0, 1, 0, 0), 1, 1);
  memcpy(w + 3 * (2 + fetches), alu, n * 3 * 4);
  xenos_alu(w + 3 * (2 + fetches + n), XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, r3, r3, r0);
  *count = (2 + fetches + n + 1) * 3;
}

/* r38, two units: control flow in slots 0 to 2 (the fetches; unit 0's stage; unit 1's stage; the colour allocation; the
   export), the fetches in 3 and 4 (r3 from r1 at slot 0, r4 from r2 at slot 1), unit 0's stage (T r3, F r0, into r5), unit
   1's (T r4, F r5, into r7; work r6 for both), the export of r7. Every instruction waits for the ones before it. */
static void build2(uint32_t *w, int mode, XenosFragmentBase base, int mode1, XenosFragmentBase base1, uint32_t *count) {
  uint32_t a0[3 * 3], a1[3 * 3], n0, n1;
  const XenosOperand r7 = xenos_operand_reg(7, XENOS_XYZW, 0), r0 = xenos_operand_reg(0, XENOS_XYZW, 0);
  n0 = stage(a0, mode, base, 3, 0, 5, 6, 0);
  n1 = stage(a1, mode1, base1, 4, 5, 7, 6, 2);
  xenos_cf_pair(w, xenos_cf_exec(3, 2, 3, 3, 0), xenos_cf_exec(5, n0, 0, (1u << n0) - 1, 0));
  xenos_cf_pair(w + 3, xenos_cf_exec(5 + n0, n1, 0, (1u << n1) - 1, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
  xenos_cf_pair(w + 6, xenos_cf_exec(5 + n0 + n1, 1, 0, 1, 1), xenos_cf_nop());
  xenos_tfetch(w + 9, 3, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
  xenos_tfetch(w + 12, 4, 2, XENOS_SWIZZLE(0, 1, 0, 0), 1, 1);
  memcpy(w + 15, a0, n0 * 3 * 4);
  memcpy(w + 15 + 3 * n0, a1, n1 * 3 * 4);
  xenos_alu(w + 15 + 3 * (n0 + n1), XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, r7, r7, r0);
  *count = 15 + 3 * (n0 + n1) + 3;
}

/* COMBINE (2026-12-27). A unit's two parts as ALU instructions, by what the encoder has (ADD, MUL, MAX, MULADD, a register
   operand's negation) and in the shapes the older shaders use: at most one constant operand in an instruction, only a
   register negated. Registers of a unit: T the texel, P the primary colour, V the previous unit's result, A0 to A2 for the
   arguments, A0 the result (the colour's part writes x, y, z of them, the alpha's part w). Constants: xenos_fragment.h.
   The texture as a source by its base (GL 1.5, table 3.21 with 3.24): RGB's alpha is 1 and ALPHA's colour 0, taken from the
   constants and not from the texel; INTENSITY's texel is (I, I, I, I) as xenos_texture makes it.
   GL clamps a unit's result to [0, 1]: where the function or the scale can leave it (ADD, ADD_SIGNED, SUBTRACT, a scale of
   2 or 4), by four instructions, 1 - max(1 - x, 0) and max(that, 0) (the encoder has no clamp bit and no MIN). */
typedef struct { uint32_t t, primary, previous, a[3], env, envNot; XenosFragmentBase base; } CombineRegs;
enum { kCOne = 3, kCZero = 4 };

static XenosOperand constOne(void) { return xenos_operand_const(kCOne, XENOS_SWIZZLE(0, 0, 0, 0)); }
static XenosOperand constZero(void) { return xenos_operand_const(kCZero, XENOS_XYZW); }

/* Argument k of a part as an operand: a constant, a source's register, or A[k] after 1 - x (one instruction). */
static XenosOperand argOperand(uint32_t *w, uint32_t *n, const CombineRegs *r, uint32_t arg, uint32_t k, int alpha) {
  const uint32_t src = arg & 3, opd = arg >> 2 & 3, mask = alpha ? 0x8u : 0x7u;
  const int useAlpha = opd >= 2, inverse = (int)(opd & 1);     /* 1 - the value */
  const uint32_t swizzle = alpha || !useAlpha ? (uint32_t)XENOS_XYZW : XENOS_SWIZZLE(3, 3, 3, 3);
  const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0);
  uint32_t reg;
  if (src == 1) return xenos_operand_const(inverse ? r->envNot : r->env, swizzle);
  if (src == 0 && r->base == XF_BASE_RGB && useAlpha) return inverse ? constZero() : constOne();
  if (src == 0 && r->base == XF_BASE_ALPHA && !useAlpha) return inverse ? constOne() : constZero();
  reg = src == 0 ? r->t : src == 2 ? r->primary : r->previous;
  if (!inverse) return xenos_operand_reg(reg, swizzle, 0);
  xenos_alu(w + 3 * (*n)++, XENOS_ALU_ADD, r->a[k], mask, 0, constOne(), xenos_operand_reg(reg, swizzle, 1), r0);
  return xenos_operand_reg(r->a[k], XENOS_XYZW, 0);
}

/* An operand as a register: a constant goes into A[k] by two instructions (P - P, then + the constant). */
static XenosOperand regOf(uint32_t *w, uint32_t *n, const CombineRegs *r, XenosOperand o, uint32_t k, uint32_t mask) {
  const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0);
  if (!o.constant) return o;
  xenos_alu(w + 3 * (*n)++, XENOS_ALU_ADD, r->a[k], mask, 0, xenos_operand_reg(r->primary, XENOS_XYZW, 0), xenos_operand_reg(r->primary, XENOS_XYZW, 1), r0);
  xenos_alu(w + 3 * (*n)++, XENOS_ALU_ADD, r->a[k], mask, 0, xenos_operand_reg(r->a[k], XENOS_XYZW, 0), o, r0);
  return xenos_operand_reg(r->a[k], XENOS_XYZW, 0);
}

/* One part into A0 (its mask); returns the instructions, *clamp whether its result can leave [0, 1]. */
static uint32_t combinePart(uint32_t *w, const CombineRegs *r, uint32_t word, int alpha, int *clamp) {
  const uint32_t op = word & 7, shift = word >> 3 & 3, args = op == 0 ? 1u : op == 4 ? 3u : 2u, mask = alpha ? 0x8u : 0x7u, out = r->a[0];
  const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0), result = xenos_operand_reg(out, XENOS_XYZW, 0);
  XenosOperand o[3], a, b;
  uint32_t n = 0, k;
  for (k = 0; k < args; k++) o[k] = argOperand(w, &n, r, word >> (5 + 4 * k) & 15, k, alpha);
  switch (op) {
    case 0:                                            /* REPLACE: Arg0 */
      a = regOf(w, &n, r, o[0], 0, mask);
      if (a.index != out) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, out, mask, 0, a, a, r0);
      break;
    case 1: case 2: case 3:                            /* MODULATE, ADD, ADD_SIGNED: Arg0 Arg1, Arg0 + Arg1 (- 1/2) */
      a = o[0]; b = o[1];
      if (a.constant && b.constant) a = regOf(w, &n, r, a, 0, mask);
      if (a.constant) { const XenosOperand t = a; a = b; b = t; }
      xenos_alu(w + 3 * n++, op == 1 ? XENOS_ALU_MUL : XENOS_ALU_ADD, out, mask, 0, a, b, r0);
      if (op == 3) xenos_alu(w + 3 * n++, XENOS_ALU_ADD, out, mask, 0, result, xenos_operand_const(kCOne, XENOS_SWIZZLE(1, 1, 1, 1)), r0);
      break;
    case 5:                                            /* SUBTRACT: Arg0 - Arg1 */
      b = regOf(w, &n, r, o[1], 1, mask);
      b.negate = 1;
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, out, mask, 0, o[0], b, r0);
      break;
    default:                                           /* INTERPOLATE: Arg0 Arg2 + Arg1 (1 - Arg2) = Arg1 + (Arg0 - Arg1) Arg2 */
      b = regOf(w, &n, r, o[1], 1, mask);
      a = b;
      a.negate = 1;
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, out, mask, 0, o[0], a, r0);
      xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, out, mask, 0, result, o[2], b);
      break;
  }
  if (shift) xenos_alu(w + 3 * n++, XENOS_ALU_MUL, out, mask, 0, result, xenos_operand_const(kCOne, shift == 1 ? XENOS_SWIZZLE(2, 2, 2, 2) : XENOS_SWIZZLE(3, 3, 3, 3)), r0);
  *clamp = op == 2 || op == 3 || op == 5 || shift != 0;
  return n;
}

static uint32_t combineStage(uint32_t *w, const CombineRegs *r, const uint32_t words[2]) {
  const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0), A0 = xenos_operand_reg(r->a[0], XENOS_XYZW, 0);
  const XenosOperand A1 = xenos_operand_reg(r->a[1], XENOS_XYZW, 0), notA0 = xenos_operand_reg(r->a[0], XENOS_XYZW, 1), notA1 = xenos_operand_reg(r->a[1], XENOS_XYZW, 1);
  int clampRGB, clampAlpha;
  uint32_t n = combinePart(w, r, words[0], 0, &clampRGB), mask;
  n += combinePart(w + 3 * n, r, words[1], 1, &clampAlpha);
  mask = (clampRGB ? 0x7u : 0) | (clampAlpha ? 0x8u : 0);
  if (mask) {
    xenos_alu(w + 3 * n++, XENOS_ALU_ADD, r->a[1], mask, 0, constOne(), notA0, r0);
    xenos_alu(w + 3 * n++, XENOS_ALU_MAX, r->a[1], mask, 0, A1, constZero(), r0);
    xenos_alu(w + 3 * n++, XENOS_ALU_ADD, r->a[0], mask, 0, constOne(), notA1, r0);
    xenos_alu(w + 3 * n++, XENOS_ALU_MAX, r->a[0], mask, 0, A0, constZero(), r0);
  }
  return n;
}

/* A key with a COMBINE unit. One unit: the registers of build() (r1 the coordinates and, after the fetch, A2; r2 the texel;
   r3 A0; r4 A1), XF_PROGRAM. Two units: those of build2() (r3 and r4 the texels; unit 0: A0 r5, A1 r6, A2 r1; unit 1: A0 r7,
   A1 r6, A2 r2, V r5), XF_PROGRAM2; a unit of another mode by stage(). Control flow first, in pairs: the fetches, the ALU
   instructions six to an exec, the colour allocation, the export; every instruction waits for the ones before it. */
enum { kCombineSlots = 72, kCombineAlu = 56 };
typedef struct { XenosFragmentKey key; XenosShader shader; uint32_t words[3 * kCombineSlots]; } CombineEntry;
static CombineEntry gCombine[XF_COMBINE_SHADERS];
static uint32_t gCombineCount, gCombineNext;       /* kept so far; where the next one goes once all are in use (the oldest) */

static int buildCombine(uint32_t *w, XenosFragmentKey key, uint32_t *count) {
  uint32_t alu[3 * kCombineAlu], n = 0, result, i, execs, cfs, pairs, c = 0;
  const uint32_t fetches = key.mode1 ? 2u : 1u;
  const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0);
  XenosCf cf[16];
  if (!key.mode1) {
    const CombineRegs r = {2, 0, 0, {3, 4, 1}, 0, 5, key.base};
    n = combineStage(alu, &r, key.combine);
    result = 3;
  } else {
    const CombineRegs u0 = {3, 0, 0, {5, 6, 1}, 0, 5, key.base}, u1 = {4, 0, 5, {7, 6, 2}, 2, 6, key.base1};
    n = key.mode == XF_COMBINE ? combineStage(alu, &u0, key.combine) : stage(alu, modeIndex(key.mode), key.base, 3, 0, 5, 6, 0);
    n += key.mode1 == XF_COMBINE ? combineStage(alu + 3 * n, &u1, key.combine1) : stage(alu + 3 * n, modeIndex(key.mode1), key.base1, 4, 5, 7, 6, 2);
    result = 7;
  }
  execs = (n + 5) / 6;
  cfs = 1 + execs + 2;
  pairs = (cfs + 1) / 2;
  if (n > kCombineAlu || cfs > 16 || pairs + fetches + n + 1 > kCombineSlots) return 0;
  cf[c++] = xenos_cf_exec(pairs, fetches, (1u << fetches) - 1, (1u << fetches) - 1, 0);
  for (i = 0; i < execs; i++) {
    const uint32_t k = n - 6 * i < 6 ? n - 6 * i : 6;
    cf[c++] = xenos_cf_exec(pairs + fetches + 6 * i, k, 0, (1u << k) - 1, 0);
  }
  cf[c++] = xenos_cf_alloc(XENOS_ALLOC_COLORS);
  cf[c++] = xenos_cf_exec(pairs + fetches + n, 1, 0, 1, 1);
  if (c & 1) cf[c++] = xenos_cf_nop();
  for (i = 0; i < pairs; i++) xenos_cf_pair(w + 3 * i, cf[2 * i], cf[2 * i + 1]);
  if (!key.mode1) {
    xenos_tfetch(w + 3 * pairs, 2, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
  } else {
    xenos_tfetch(w + 3 * pairs, 3, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
    xenos_tfetch(w + 3 * pairs + 3, 4, 2, XENOS_SWIZZLE(0, 1, 0, 0), 1, 1);
  }
  memcpy(w + 3 * (pairs + fetches), alu, n * 3 * 4);
  xenos_alu(w + 3 * (pairs + fetches + n), XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, xenos_operand_reg(result, XENOS_XYZW, 0), xenos_operand_reg(result, XENOS_XYZW, 0), r0);
  *count = 3 * (pairs + fetches + n + 1);
  return 1;
}

static int keyEqual(const XenosFragmentKey *a, const XenosFragmentKey *b) {
  return a->mode == b->mode && a->base == b->base && a->trilinear == b->trilinear && a->mode1 == b->mode1 && a->base1 == b->base1 &&
         a->combine[0] == b->combine[0] && a->combine[1] == b->combine[1] && a->combine1[0] == b->combine1[0] && a->combine1[1] == b->combine1[1];
}

static const XenosShader *combineShader(XenosFragmentKey key) {
  uint32_t i, count;
  CombineEntry *e;
  for (i = 0; i < gCombineCount; i++) if (keyEqual(&gCombine[i].key, &key)) return &gCombine[i].shader;
  /* all in use: the oldest goes (the raster asks for a shader and loads it at once, and over a process's life it can ask for
     any number of keys) */
  e = &gCombine[gCombineCount < XF_COMBINE_SHADERS ? gCombineCount : gCombineNext];
  if (!buildCombine(e->words, key, &count)) {
    if (gCombineCount == XF_COMBINE_SHADERS) memset(&e->key, 0, sizeof e->key);   /* its words are spoilt: no key finds it */
    return 0;
  }
  e->key = key;
  e->shader.kind = XENOS_SHADER_PIXEL;
  e->shader.count = count;
  e->shader.words = e->words;
  if (gCombineCount < XF_COMBINE_SHADERS) gCombineCount++;
  else gCombineNext = (gCombineNext + 1) % XF_COMBINE_SHADERS;
  return &e->shader;
}

void xenos_fragment_combine_reset(void) { gCombineCount = gCombineNext = 0; }

void xenos_fragment_constants_combine(XenosCmd *cmd, const float environment[4], const float environment1[4]) {
  static const float fixed[4] = {1.0f, -0.5f, 2.0f, 4.0f};
  uint32_t i;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * 16);
  xenos_put(cmd, XF_CONSTANT_BASE * 4);
  for (i = 0; i < 4 * 16; i++) {
    float v = 0.0f;
    if (i < 4) v = environment[i];
    else if (i >= 8 && i < 12) v = environment1 ? environment1[i - 8] : 0.0f;
    else if (i >= 12 && i < 16) v = fixed[i - 12];
    else if (i >= 20 && i < 24) v = 1.0f - environment[i - 20];
    else if (i >= 24 && i < 28) v = environment1 ? 1.0f - environment1[i - 24] : 1.0f;
    xenos_put(cmd, xenos_float(v));
  }
}

const XenosShader *xenos_fragment_shader(XenosFragmentKey key) {
  const int m = modeIndex(key.mode);
  if (!xenos_fragment_known(key)) return 0;
  if (key.mode == XF_COMBINE || key.mode1 == XF_COMBINE) return combineShader(key);
  if (key.mode1) {
    const int m1 = modeIndex(key.mode1);
    XenosShader *s2 = &gShader2[m][key.base][m1][key.base1];
    if (s2->words == 0) {
      uint32_t count;
      build2(gWords2[m][key.base][m1][key.base1], m, key.base, m1, key.base1, &count);
      s2->kind = XENOS_SHADER_PIXEL;
      s2->count = count;
      s2->words = gWords2[m][key.base][m1][key.base1];
    }
    return s2;
  }
  XenosShader *s = &gShader[m][key.base][key.trilinear];
  if (s->words == 0) {
    uint32_t count;
    build(gWords[m][key.base][key.trilinear], m, key.base, (int)key.trilinear, &count);
    s->kind = XENOS_SHADER_PIXEL;
    s->count = count;
    s->words = gWords[m][key.base][key.trilinear];
  }
  return s;
}

/* The vertex shader: control flow in slots 0 to 2 (as the display shader's), fetches in 3 to 5, the position export in 6,
   the two interpolators in 7 and 8. The fetch words: position and colour as libxenos' vertex-colour shader (constant 60,
   FMT_32_32_32_32_FLOAT, stride 8, the colour at offset 4), the coordinates as the display shader (constant 61, FMT_32_32_FLOAT,
   stride 2, (s, t, 1, 1)). */
static uint32_t gVertex[27];
static XenosShader gVertexShader;
const XenosShader *xenos_fragment_vertex_shader(void) {
  if (gVertexShader.words == 0) {
    const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0), r1 = xenos_operand_reg(1, XENOS_XYZW, 0);
    const XenosOperand r2 = xenos_operand_reg(2, XENOS_XYZW, 0), r3 = xenos_operand_reg(3, XENOS_XYZW, 0);
    uint32_t *w = gVertex;
    xenos_cf_pair(w, xenos_cf_exec(3, 3, 7, 7, 0), xenos_cf_alloc(XENOS_ALLOC_POSITION));
    xenos_cf_pair(w + 3, xenos_cf_exec(6, 1, 0, 0, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
    xenos_cf_pair(w + 6, xenos_cf_exec(7, 2, 0, 0, 1), xenos_cf_nop());
    w[9] = 0x01481000; w[10] = 0x00262688; w[11] = 0x00000008;       /* r1 = position (vertex-colour shader's first fetch) */
    w[12] = 0x01482000; w[13] = 0x00262688; w[14] = 0x00000408;      /* r2 = colour (its second, offset 4) */
    xenos_vfetch(w + 15, 3, 61, 0xB48, 37, 2, 1, 0);                  /* r3 = (s, t, 1, 1) (the display shader's) */
    xenos_alu(w + 18, XENOS_ALU_MAX, XENOS_EXPORT_POSITION, 0xF, 1, r1, r1, r0);
    xenos_alu(w + 21, XENOS_ALU_MAX, 0, 0xF, 1, r2, r2, r0);          /* interpolator 0: colour */
    xenos_alu(w + 24, XENOS_ALU_MAX, 1, 0xF, 1, r3, r3, r0);          /* interpolator 1: coordinates */
    gVertexShader.kind = XENOS_SHADER_VERTEX;
    gVertexShader.count = 27;
    gVertexShader.words = gVertex;
  }
  return &gVertexShader;
}

/* r38: the vertex shader of two units: as the one-unit shader, a fourth fetch (constant 62, (s1, t1, 1, 1)) into r4 and a third
   interpolator. Control flow in slots 0 to 2, fetches in 3 to 6, the position export in 7, the interpolators in 8 to 10. */
static uint32_t gVertex2[33];
static XenosShader gVertexShader2;
const XenosShader *xenos_fragment_vertex_shader2(void) {
  if (gVertexShader2.words == 0) {
    const XenosOperand r0 = xenos_operand_reg(0, XENOS_XYZW, 0), r1 = xenos_operand_reg(1, XENOS_XYZW, 0);
    const XenosOperand r2 = xenos_operand_reg(2, XENOS_XYZW, 0), r3 = xenos_operand_reg(3, XENOS_XYZW, 0);
    const XenosOperand r4 = xenos_operand_reg(4, XENOS_XYZW, 0);
    uint32_t *w = gVertex2;
    xenos_cf_pair(w, xenos_cf_exec(3, 4, 15, 15, 0), xenos_cf_alloc(XENOS_ALLOC_POSITION));
    xenos_cf_pair(w + 3, xenos_cf_exec(7, 1, 0, 0, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
    xenos_cf_pair(w + 6, xenos_cf_exec(8, 3, 0, 0, 1), xenos_cf_nop());
    w[9] = 0x01481000; w[10] = 0x00262688; w[11] = 0x00000008;       /* r1 = position, as the one-unit shader */
    w[12] = 0x01482000; w[13] = 0x00262688; w[14] = 0x00000408;      /* r2 = colour */
    xenos_vfetch(w + 15, 3, 61, 0xB48, 37, 2, 1, 0);                  /* r3 = (s0, t0, 1, 1) */
    xenos_vfetch(w + 18, 4, 62, 0xB48, 37, 2, 1, 0);                  /* r4 = (s1, t1, 1, 1) */
    xenos_alu(w + 21, XENOS_ALU_MAX, XENOS_EXPORT_POSITION, 0xF, 1, r1, r1, r0);
    xenos_alu(w + 24, XENOS_ALU_MAX, 0, 0xF, 1, r2, r2, r0);          /* interpolator 0: colour */
    xenos_alu(w + 27, XENOS_ALU_MAX, 1, 0xF, 1, r3, r3, r0);          /* interpolator 1: unit 0's coordinates */
    xenos_alu(w + 30, XENOS_ALU_MAX, 2, 0xF, 1, r4, r4, r0);          /* interpolator 2: unit 1's */
    gVertexShader2.kind = XENOS_SHADER_VERTEX;
    gVertexShader2.count = 33;
    gVertexShader2.words = gVertex2;
  }
  return &gVertexShader2;
}

void xenos_fragment_constants2(XenosCmd *cmd, const float environment[4], const float environment1[4]) {
  uint32_t i;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * 16);
  xenos_put(cmd, XF_CONSTANT_BASE * 4);
  for (i = 0; i < 4 * 16; i++) xenos_put(cmd, xenos_float(i < 4 ? environment[i] : i >= 8 && i < 12 ? environment1[i - 8] : 0.0f));
}

int xenos_fragment_load_shaders(XenosCmd *cmd, XenosFragmentKey key) {
  const XenosShader *ps = xenos_fragment_shader(key);
  if (!ps) return 0;
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000300);
  if (!xenos_shader_load(cmd, ps) || !xenos_shader_load(cmd, key.mode1 ? xenos_fragment_vertex_shader2() : xenos_fragment_vertex_shader()))
    return 0;
  xenos_shader_program(cmd, key.mode1 ? XF_PROGRAM2 : XF_PROGRAM);
  xenos_const(cmd, 0x2308, 0x000FF100);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);   /* as every proven shader load after INVALIDATE_STATE (the vertex-colour
                                                       shaders, the 2D path): G-03 loads these in the middle of a band */
  return 1;
}

/* A whole group of 16 from 256, the way the 2D path's constants work on the Xbox (probe2d 7 and 9). */
void xenos_fragment_constants(XenosCmd *cmd, const float environment[4], float fraction) {
  uint32_t i;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * 16);
  xenos_put(cmd, XF_CONSTANT_BASE * 4);
  for (i = 0; i < 4 * 16; i++) xenos_put(cmd, xenos_float(i < 4 ? environment[i] : i < 8 ? fraction : 0.0f));
}

int xenos_fragment_load(XenosCmd *cmd, XenosFragmentKey key, const float environment[4]) {
  if (!xenos_fragment_load_shaders(cmd, key)) return 0;
  if (key.mode == XF_COMBINE) xenos_fragment_constants_combine(cmd, environment, 0);   /* one unit's COMBINE: its own constants */
  else xenos_fragment_constants(cmd, environment, 0.0f);
  return 1;
}
