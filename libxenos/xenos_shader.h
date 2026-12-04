/*
 * xenos_shader.h
 * libxenos: shader binaries (GPU plan step 2.1).
 */

#ifndef xenos_shader_h
#define xenos_shader_h

#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { XENOS_SHADER_VERTEX = 0, XENOS_SHADER_PIXEL = 1 };

typedef struct {
  uint32_t kind, count;              /* XENOS_SHADER_*, microcode words */
  const uint32_t *words;
} XenosShader;

/* XenosGPU's display shaders (position and one UV pair; texture fetch slot 0). */
extern const XenosShader xenos_shader_display_vs, xenos_shader_texture_ps, xenos_shader_texture_explicit_ps;
extern const XenosShader xenos_shader_faded_ps;            /* the explicit one times pixel shader constant 0 */
/* SQ_PROGRAM_CNTL for the display pair. */
enum { XENOS_PROGRAM_DISPLAY = 0x10030002 };

/* C3 (GPU plan step 4.3): a small encoder for shader microcode, just the forms the 2D path needs. Written from the published
   descriptions of the Xenos / Adreno 2xx instruction words (Xenia's ucode.h, Mesa's a2xx headers; read for the field layout,
   no code copied). Checked by rebuilding the four shaders above word for word (test-2d). */

/* Control flow: 48-bit instructions, two in each three words. */
typedef struct { uint32_t lo, hi; } XenosCf;
enum { XENOS_ALLOC_POSITION = 1, XENOS_ALLOC_COLORS = 2 };     /* colours in a pixel shader, interpolators in a vertex shader */
/* An exec clause of count (1 to 6) instructions from slot address (3 words each, counted from the shader's start); bit i of
   fetches marks instruction i a fetch, bit i of serialize makes it wait for the results before it; end: the last clause. */
XenosCf xenos_cf_exec(uint32_t address, uint32_t count, uint32_t fetches, uint32_t serialize, int end);
XenosCf xenos_cf_alloc(uint32_t type);
XenosCf xenos_cf_nop(void);
void xenos_cf_pair(uint32_t *words, XenosCf first, XenosCf second);

/* A swizzle: for each of x, y, z, w the component (0 x to 3 w) it takes. */
#define XENOS_SWIZZLE(x, y, z, w) ((uint32_t)(x) | (uint32_t)(y) << 2 | (uint32_t)(z) << 4 | (uint32_t)(w) << 6)
enum { XENOS_XYZW = 0xE4 };
typedef struct { uint32_t constant, index, swizzle, negate; } XenosOperand;
XenosOperand xenos_operand_reg(uint32_t index, uint32_t swizzle, int negate);
XenosOperand xenos_operand_const(uint32_t index, uint32_t swizzle);       /* counted from the shader's constant base */
enum { XENOS_ALU_ADD = 0, XENOS_ALU_MUL = 1, XENOS_ALU_MAX = 2, XENOS_ALU_FRAC = 8, XENOS_ALU_MULADD = 11 };
enum { XENOS_EXPORT_COLOR = 0, XENOS_EXPORT_POSITION = 62 };
/* A vector operation into the components of dest in mask (bit 0 x): ADD a + b, MUL a * b, MAX, FRAC of a, MULADD a * b + c; with
   exportData dest is an export (XENOS_EXPORT_*). The scalar half does nothing (MAXs into no component, as in XenosGPU's
   shaders). Operands not used: r0. */
void xenos_alu(uint32_t *words, uint32_t op, uint32_t dest, uint32_t mask, int exportData, XenosOperand a, XenosOperand b, XenosOperand c);
/* A texture fetch from fetch slot `slot` at the components of src that srcSwizzle names for x and y (z, w ignored) into dest
   (xyzw), with the fetch constant's filters and the computed LOD; dimension2D 0 is what XenosGPU's plain texture shader has. */
void xenos_tfetch(uint32_t *words, uint32_t dest, uint32_t src, uint32_t srcSwizzle, uint32_t slot, int dimension2D);
/* A vertex fetch from vertex fetch constant `constant` (0 to 95) into dest; dstSwizzle 3 bits per component (0 to 3 a component
   of the data, 4 zero, 5 one); format the data format; stride in words; mini: a fetch that reuses the previous one's data. */
void xenos_vfetch(uint32_t *words, uint32_t dest, uint32_t constant, uint32_t dstSwizzle, uint32_t format, uint32_t stride,
                  uint32_t prefetch, int mini);

/* C3: the filter pixel shaders, GL's bilinear filter computed in the shader from four point fetches (texture slot 0, which must
   point sample and clamp). Input r0.xy: the sample position in texels (s, t). Pixel shader constants, from the base:
   c0 = -1/2, c1 = (1/2, 1/2, 3/2, 3/2), c2 = (1/width, 1/height, 1/width, 1/height), c3 = the fade factor (faded only).
     x = (s, t) - 1/2; f = frac(x); i = x - f; fetch (i + 1/2) / size and (i + 3/2) / size in each direction: c00, c10, c01, c11;
     top = c00 + (c10 - c00) * f.x; bottom = c01 + (c11 - c01) * f.x; colour = top + (bottom - top) * f.y [* c3].
   Built with the encoder on first use; registers r0 to r6. */
const XenosShader *xenos_shader_filter_ps(int faded);
enum { XENOS_PROGRAM_FILTER = 0x10030602 };          /* XENOS_PROGRAM_DISPLAY with 7 pixel shader registers */

/* 1 if the microcode passes XenosGPU's shader check (no memory export, loops, calls or jumps). */
int xenos_shader_valid(const XenosShader *shader);
/* IM_LOAD_IMMEDIATE; returns 0 without writing if the shader is not valid. */
int xenos_shader_load(XenosCmd *cmd, const XenosShader *shader);
void xenos_shader_program(XenosCmd *cmd, uint32_t programControl);      /* SQ_PROGRAM_CNTL */

#ifdef __cplusplus
}
#endif

#endif
