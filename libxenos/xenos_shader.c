/*
 * xenos_shader.c
 * libxenos: shader binaries. Microcode from XenosGPU's display state (XenosGPU_Ring.cpp) and the
 * texture pixel shader of XenosController::setGpuTexturePixelShader.
 */

#include "xenos_shader.h"
#include "XenosCommandCheck.h"

static const uint32_t kDisplayVS[21] = {
  0x000D2003, 0x00001000, 0xC2000000, 0x00001005, 0x00001000, 0xC4000000, 0x00001006, 0x00002000, 0x00000000,
  0x0B482000, 0x00253B48, 0x00000002, 0x01481000, 0x40393A88, 0x00000003, 0x140F803E, 0x00000000, 0xE2010100,
  0x140F8000, 0x00000000, 0xE2020200
};
static const uint32_t kTexturePS[12] = {
  0x00031002, 0x00001000, 0xC4000000, 0x00001003, 0x00002000, 0x00000000, 0x10000001, 0x1FFFF688, 0x00000000,
  0x140F8000, 0x00000000, 0xE2000000
};
static const uint32_t kTextureExplicitPS[12] = {
  0x00031002, 0x00001000, 0xC4000000, 0x00001003, 0x00002000, 0x00000000, 0x10000001, 0x1FFFF688, 0x00004000,
  0x140F8000, 0x00000000, 0xE2000000
};

/* The same times pixel shader constant 0 (mulv instead of maxv, its second source a constant). */
static const uint32_t kFadedPS[12] = {
  0x00031002, 0x00001000, 0xC4000000, 0x00001003, 0x00002000, 0x00000000, 0x10000001, 0x1FFFF688, 0x00004000,
  0x140F8000, 0x00000000, 0xA1000000
};

const XenosShader xenos_shader_display_vs = { XENOS_SHADER_VERTEX, 21, kDisplayVS };
const XenosShader xenos_shader_texture_ps = { XENOS_SHADER_PIXEL, 12, kTexturePS };
const XenosShader xenos_shader_texture_explicit_ps = { XENOS_SHADER_PIXEL, 12, kTextureExplicitPS };
const XenosShader xenos_shader_faded_ps = { XENOS_SHADER_PIXEL, 12, kFadedPS };

/* C3: the encoder. Field layout (bits) as published for Xenos / Adreno 2xx:
   exec:   lo 0-11 address, 12-14 count, 16-27 two bits per instruction (fetch, serialize); hi 12-15 opcode (1 EXEC, 2 EXEC_END)
   alloc:  hi 9-10 buffer, 12-15 opcode 12
   ALU:    w0 0-5 vector dest, 15 export, 16-19 vector mask, 20-23 scalar mask, 26-31 scalar opcode;
           w1 0-7 / 8-15 / 16-23 swizzle of src3 / src2 / src1 (per component the offset to the component it takes), 24-26 negate
           src3 / src2 / src1; w2 0-7 / 8-15 / 16-23 register of src3 / src2 / src1, 24-28 vector opcode, 29-31 src3 / src2 / src1 is
           a register (else a constant)
   tfetch: w0 0-4 opcode 1, 5-10 src, 12-17 dest, 20-24 slot, 26-31 src swizzle (2 bits per component, the component itself);
           w1 0-11 dest swizzle (3 bits per component), 12-27 filters from the fetch constant (all ones), 28 computed LOD;
           w2 14-15 dimension
   vfetch: w0 0-4 opcode 0, 12-17 dest, 19 one, 20-24 constant / 3, 25-26 constant % 3, 27-29 prefetch; w1 0-11 dest swizzle,
           12-13 as XenosGPU's (signed, not normalised), 16-21 format, 30 mini; w2 0-7 stride */
XenosCf xenos_cf_exec(uint32_t address, uint32_t count, uint32_t fetches, uint32_t serialize, int end) {
  XenosCf cf;
  uint32_t sequence = 0, i;
  for (i = 0; i < count && i < 6; i++) sequence |= ((fetches >> i & 1) | (serialize >> i & 1) << 1) << (2 * i);
  cf.lo = (address & 0xFFF) | (count & 7) << 12 | sequence << 16;
  cf.hi = (end ? 2u : 1u) << 12;
  return cf;
}

XenosCf xenos_cf_alloc(uint32_t type) {
  XenosCf cf;
  cf.lo = 0;
  cf.hi = 12u << 12 | (type & 3) << 9;
  return cf;
}

XenosCf xenos_cf_nop(void) {
  XenosCf cf = { 0, 0 };
  return cf;
}

void xenos_cf_pair(uint32_t *words, XenosCf first, XenosCf second) {
  words[0] = first.lo;
  words[1] = (first.hi & 0xFFFF) | second.lo << 16;
  words[2] = second.lo >> 16 | second.hi << 16;
}

XenosOperand xenos_operand_reg(uint32_t index, uint32_t swizzle, int negate) {
  XenosOperand o;
  o.constant = 0; o.index = index; o.swizzle = swizzle; o.negate = negate != 0;
  return o;
}

XenosOperand xenos_operand_const(uint32_t index, uint32_t swizzle) {
  XenosOperand o;
  o.constant = 1; o.index = index; o.swizzle = swizzle; o.negate = 0;
  return o;
}

/* ALU swizzles are relative: per component the offset (mod 4) from itself to the component it takes. */
static uint32_t relativeSwizzle(uint32_t swizzle) {
  uint32_t out = 0, i;
  for (i = 0; i < 4; i++) out |= (((swizzle >> (2 * i)) - i) & 3) << (2 * i);
  return out;
}

void xenos_alu(uint32_t *words, uint32_t op, uint32_t dest, uint32_t mask, int exportData, XenosOperand a, XenosOperand b, XenosOperand c) {
  const XenosOperand src[3] = { a, b, c };            /* src1, src2, src3 */
  uint32_t i;
  words[0] = (dest & 0x3F) | (exportData ? 1u << 15 : 0) | (mask & 0xF) << 16 | 5u << 26;
  words[1] = 0;
  words[2] = (op & 0x1F) << 24;
  for (i = 0; i < 3; i++) {
    const uint32_t shift = 16 - 8 * i;                /* src1 in the high byte, src3 in the low one */
    words[1] |= relativeSwizzle(src[i].swizzle) << shift | (src[i].negate ? 1u : 0u) << (26 - i);
    words[2] |= (src[i].index & 0xFF) << shift | (src[i].constant ? 0u : 1u) << (31 - i);
  }
}

void xenos_tfetch(uint32_t *words, uint32_t dest, uint32_t src, uint32_t srcSwizzle, uint32_t slot, int dimension2D) {
  words[0] = 1u | (src & 0x3F) << 5 | (dest & 0x3F) << 12 | (slot & 0x1F) << 20 | (srcSwizzle & 0x3F) << 26;
  words[1] = 0x688u | 0xFFFFu << 12 | 1u << 28;
  words[2] = dimension2D ? 1u << 14 : 0;
}

void xenos_vfetch(uint32_t *words, uint32_t dest, uint32_t constant, uint32_t dstSwizzle, uint32_t format, uint32_t stride,
                  uint32_t prefetch, int mini) {
  words[0] = (dest & 0x3F) << 12 | 1u << 19 | (constant / 3 & 0x1F) << 20 | (constant % 3) << 25 | (prefetch & 7) << 27;
  words[1] = (dstSwizzle & 0xFFF) | 3u << 12 | (format & 0x3F) << 16 | (mini ? 1u << 30 : 0);
  words[2] = stride & 0xFF;
}

/* The filter shaders: control flow in slots 0 to 2, then ALU 3 to 7, fetches 8 to 11, ALU 12 to 17, the export 18. Every
   instruction waits for the results before it (serialize), which costs time but needs no knowledge of the hardware's hazards. */
enum { kFilterWords = 19 * 3 };
static uint32_t gFilter[2][kFilterWords];
static XenosShader gFilterShader[2];

static void buildFilter(uint32_t *w, int faded) {
  const uint32_t xyzw = XENOS_XYZW, xyxy = XENOS_SWIZZLE(0, 1, 0, 1), xxxx = XENOS_SWIZZLE(0, 0, 0, 0), yyyy = XENOS_SWIZZLE(1, 1, 1, 1);
  const XenosOperand r0 = xenos_operand_reg(0, xyzw, 0);
  xenos_cf_pair(w, xenos_cf_exec(3, 5, 0, 0x1F, 0), xenos_cf_exec(8, 4, 0xF, 0xF, 0));
  xenos_cf_pair(w + 3, xenos_cf_exec(12, 6, 0, 0x3F, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
  xenos_cf_pair(w + 6, xenos_cf_exec(18, 1, 0, 1, 1), xenos_cf_nop());
  /* r1 = (s, t, s, t) - 1/2; r2 = frac(r1); r1 = r1 - r2 (the texel below); r1 = (r1 + (1/2, 1/2, 3/2, 3/2)) / size */
  xenos_alu(w + 9, XENOS_ALU_ADD, 1, 0xF, 0, xenos_operand_reg(0, xyxy, 0), xenos_operand_const(0, xyzw), r0);
  xenos_alu(w + 12, XENOS_ALU_FRAC, 2, 0xF, 0, xenos_operand_reg(1, xyzw, 0), xenos_operand_reg(1, xyzw, 0), r0);
  xenos_alu(w + 15, XENOS_ALU_ADD, 1, 0xF, 0, xenos_operand_reg(1, xyzw, 0), xenos_operand_reg(2, xyzw, 1), r0);
  xenos_alu(w + 18, XENOS_ALU_ADD, 1, 0xF, 0, xenos_operand_reg(1, xyzw, 0), xenos_operand_const(1, xyzw), r0);
  xenos_alu(w + 21, XENOS_ALU_MUL, 1, 0xF, 0, xenos_operand_reg(1, xyzw, 0), xenos_operand_const(2, xyzw), r0);
  /* r3 = c00 (x, y), r4 = c10 (z, y), r5 = c01 (x, w), r6 = c11 (z, w) */
  xenos_tfetch(w + 24, 3, 1, XENOS_SWIZZLE(0, 1, 0, 0), 0, 1);
  xenos_tfetch(w + 27, 4, 1, XENOS_SWIZZLE(2, 1, 0, 0), 0, 1);
  xenos_tfetch(w + 30, 5, 1, XENOS_SWIZZLE(0, 3, 0, 0), 0, 1);
  xenos_tfetch(w + 33, 6, 1, XENOS_SWIZZLE(2, 3, 0, 0), 0, 1);
  /* r4 = c10 - c00; r6 = c11 - c01; r3 = top; r5 = bottom; r5 = bottom - top; r3 = top + (bottom - top) * f.y */
  xenos_alu(w + 36, XENOS_ALU_ADD, 4, 0xF, 0, xenos_operand_reg(4, xyzw, 0), xenos_operand_reg(3, xyzw, 1), r0);
  xenos_alu(w + 39, XENOS_ALU_ADD, 6, 0xF, 0, xenos_operand_reg(6, xyzw, 0), xenos_operand_reg(5, xyzw, 1), r0);
  xenos_alu(w + 42, XENOS_ALU_MULADD, 3, 0xF, 0, xenos_operand_reg(4, xyzw, 0), xenos_operand_reg(2, xxxx, 0), xenos_operand_reg(3, xyzw, 0));
  xenos_alu(w + 45, XENOS_ALU_MULADD, 5, 0xF, 0, xenos_operand_reg(6, xyzw, 0), xenos_operand_reg(2, xxxx, 0), xenos_operand_reg(5, xyzw, 0));
  xenos_alu(w + 48, XENOS_ALU_ADD, 5, 0xF, 0, xenos_operand_reg(5, xyzw, 0), xenos_operand_reg(3, xyzw, 1), r0);
  xenos_alu(w + 51, XENOS_ALU_MULADD, 3, 0xF, 0, xenos_operand_reg(5, xyzw, 0), xenos_operand_reg(2, yyyy, 0), xenos_operand_reg(3, xyzw, 0));
  /* oC0 = r3, or r3 * c3 */
  if (faded) xenos_alu(w + 54, XENOS_ALU_MUL, XENOS_EXPORT_COLOR, 0xF, 1, xenos_operand_reg(3, xyzw, 0), xenos_operand_const(3, xyzw), r0);
  else xenos_alu(w + 54, XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, xenos_operand_reg(3, xyzw, 0), xenos_operand_reg(3, xyzw, 0), r0);
}

const XenosShader *xenos_shader_filter_ps(int faded) {
  const int k = faded != 0;
  if (gFilterShader[k].words == 0) {
    buildFilter(gFilter[k], k);
    gFilterShader[k].kind = XENOS_SHADER_PIXEL;
    gFilterShader[k].count = kFilterWords;
    gFilterShader[k].words = gFilter[k];
  }
  return &gFilterShader[k];
}

int xenos_shader_valid(const XenosShader *shader) {
  return shader->kind <= XENOS_SHADER_PIXEL && shader->words != 0 && shader->count != 0 && shader->count <= 4096 &&
         xenosCheckShader(shader->words, shader->count) == kXenosCheckOK;
}

int xenos_shader_load(XenosCmd *cmd, const XenosShader *shader) {
  if (!xenos_shader_valid(shader)) return 0;
  xenos_type3(cmd, XENOS_OP_IM_LOAD_IMMEDIATE, 2 + shader->count);
  xenos_put(cmd, shader->kind);
  xenos_put(cmd, shader->count);
  for (uint32_t i = 0; i < shader->count; i++) xenos_put(cmd, shader->words[i]);
  return 1;
}

void xenos_shader_program(XenosCmd *cmd, uint32_t programControl) {
  xenos_const(cmd, 0x2180, programControl);
}
