/*
 * xenos_fragment.c: see xenos_fragment.h (roadmap G-04, first form).
 */
#include "xenos_fragment.h"
#include <string.h>

enum { kModes = 5, kBases = 4, kMaxWords = 16 * 3 };
static const uint32_t modes[kModes] = {XF_REPLACE, XF_MODULATE, XF_DECAL, XF_BLEND, XF_ADD};
static uint32_t gWords[kModes][kBases][2][kMaxWords];
static XenosShader gShader[kModes][kBases][2];

static int modeIndex(uint32_t mode) {
  int i;
  for (i = 0; i < kModes; i++) if (modes[i] == mode) return i;
  return -1;
}

int xenos_fragment_known(XenosFragmentKey key) {
  return modeIndex(key.mode) >= 0 && (unsigned)key.base < kBases && !(key.mode == XF_DECAL && key.base >= XF_BASE_ALPHA) && key.trilinear <= 1;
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
  return xenos_fragment_known(*out);
}

/* The ALU instructions of a key into w (3 words each), the result in r3; returns how many. T = r2 (texel), F = r0 (colour),
   C = c0 (environment colour). */
static uint32_t body(uint32_t *w, int mode, XenosFragmentBase base) {
  const uint32_t id = XENOS_XYZW, wwww = XENOS_SWIZZLE(3, 3, 3, 3);
  const XenosOperand F = xenos_operand_reg(0, id, 0), T = xenos_operand_reg(2, id, 0), C = xenos_operand_const(0, id);
  const XenosOperand notF = xenos_operand_reg(0, id, 1), At = xenos_operand_reg(2, wwww, 0), r4 = xenos_operand_reg(4, id, 0);
  const XenosOperand r0 = F;
  const uint32_t rgb = 0x7, alpha = 0x8, all = 0xF;
  uint32_t n = 0;
  const int rgbBase = base == XF_BASE_RGB;
  if (base == XF_BASE_ALPHA) {                          /* C = Cf; A = At (REPLACE) or Af At */
    xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, rgb, 0, F, F, r0);
    if (modes[mode] == XF_REPLACE) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, T, T, r0);
    else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, 3, alpha, 0, F, T, r0);
    return n;
  }
  if (base == XF_BASE_INTENSITY) {                      /* every channel by the colour's formula, with I in all four */
    switch (modes[mode]) {
      case XF_REPLACE: xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, all, 0, T, T, r0); break;
      case XF_MODULATE: xenos_alu(w + 3 * n++, XENOS_ALU_MUL, 3, all, 0, F, T, r0); break;
      case XF_BLEND:
        xenos_alu(w + 3 * n++, XENOS_ALU_ADD, 4, all, 0, C, notF, r0);
        xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, 3, all, 0, r4, T, F);
        break;
      default: xenos_alu(w + 3 * n++, XENOS_ALU_ADD, 3, all, 0, F, T, r0); break;
    }
    return n;
  }
  switch (modes[mode]) {
    case XF_REPLACE:                                   /* C = Ct; A = At (RGBA) or Af (RGB) */
      xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, rgbBase ? rgb : all, 0, T, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, F, F, r0);
      break;
    case XF_MODULATE:                                  /* C = Cf Ct; A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_MUL, 3, rgbBase ? rgb : all, 0, F, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, F, F, r0);
      break;
    case XF_DECAL:                                     /* C = Cf (1 - At) + Ct At = Cf + (Ct - Cf) At, or Ct (RGB); A = Af */
      if (rgbBase) {
        xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, rgb, 0, T, T, r0);
      } else {
        xenos_alu(w + 3 * n++, XENOS_ALU_ADD, 4, rgb, 0, T, notF, r0);
        xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, 3, rgb, 0, r4, At, F);
      }
      xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, F, F, r0);
      break;
    case XF_BLEND:                                     /* C = Cf (1 - Ct) + Cc Ct = Cf + (Cc - Cf) Ct; A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, 4, rgb, 0, C, notF, r0);
      xenos_alu(w + 3 * n++, XENOS_ALU_MULADD, 3, rgb, 0, r4, T, F);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, F, F, r0);
      else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, 3, alpha, 0, F, T, r0);
      break;
    default:                                           /* ADD: C = Cf + Ct (clamped by the export); A = Af At or Af */
      xenos_alu(w + 3 * n++, XENOS_ALU_ADD, 3, rgb, 0, F, T, r0);
      if (rgbBase) xenos_alu(w + 3 * n++, XENOS_ALU_MAX, 3, alpha, 0, F, F, r0);
      else xenos_alu(w + 3 * n++, XENOS_ALU_MUL, 3, alpha, 0, F, T, r0);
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
  n += body(alu + 3 * n, mode, base);
  xenos_cf_pair(w, xenos_cf_exec(2, fetches, (1u << fetches) - 1, (1u << fetches) - 1, 0),
                xenos_cf_exec(2 + fetches, n, 0, (1u << n) - 1, 0));
  xenos_cf_pair(w + 3, xenos_cf_alloc(XENOS_ALLOC_COLORS), xenos_cf_exec(2 + fetches + n, 1, 0, 1, 1));
  xenos_tfetch(w + 6, 2, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
  if (trilinear) xenos_tfetch(w + 9, 3, 1, XENOS_SWIZZLE(0, 1, 0, 0), 1, 1);
  memcpy(w + 3 * (2 + fetches), alu, n * 3 * 4);
  xenos_alu(w + 3 * (2 + fetches + n), XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, r3, r3, r0);
  *count = (2 + fetches + n + 1) * 3;
}

const XenosShader *xenos_fragment_shader(XenosFragmentKey key) {
  const int m = modeIndex(key.mode);
  if (!xenos_fragment_known(key)) return 0;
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

int xenos_fragment_load_shaders(XenosCmd *cmd, XenosFragmentKey key) {
  const XenosShader *ps = xenos_fragment_shader(key);
  if (!ps) return 0;
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000300);
  if (!xenos_shader_load(cmd, ps) || !xenos_shader_load(cmd, xenos_fragment_vertex_shader())) return 0;
  xenos_shader_program(cmd, XF_PROGRAM);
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
  xenos_fragment_constants(cmd, environment, 0.0f);
  return 1;
}
