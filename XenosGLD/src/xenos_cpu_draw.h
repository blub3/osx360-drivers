/*
 * xenos_cpu_draw.h
 * XenosGLD: the CPU path of "GPU alone" (GPU plan step 4.3, r3b): what CoreGraphics' compositor draws, by GL's rules, into
 * a picture of ARGB words. Triangles (a quad or polygon is a fan from its first vertex), pixel centres, attributes
 * interpolated without perspective, rectangle textures with nearest and linear filtering, three texture units with
 * GL_MODULATE, GL_REPLACE and GL_COMBINE, blending, alpha test, scissor, colour mask. Results are rounded once to 8 bits.
 * Pure C99 with doubles; nothing here knows GL's memory layout (xenos_gld_state.h does).
 */
#ifndef xenos_cpu_draw_h
#define xenos_cpu_draw_h
#include <stdint.h>

enum { XCD_UNITS = 3, XCD_MAX_VERTICES = 64 };
/* GL values, so that the decoder can copy them. */
enum {
  XCD_NEAREST = 0x2600, XCD_LINEAR = 0x2601, XCD_CLAMP = 0x2900, XCD_CLAMP_TO_EDGE = 0x812f, XCD_CLAMP_TO_BORDER = 0x812d,
  XCD_MODULATE = 0x2100, XCD_REPLACE = 0x1e01, XCD_COMBINE = 0x8570, XCD_ADD = 0x0104, XCD_ADD_SIGNED = 0x8574, XCD_INTERPOLATE = 0x8575,
  XCD_SUBTRACT = 0x84e7, XCD_TEXTURE = 0x1702, XCD_CONSTANT = 0x8576, XCD_PRIMARY = 0x8577, XCD_PREVIOUS = 0x8578, XCD_TEXTURE0 = 0x84c0,
  XCD_SRC_COLOR = 0x0300, XCD_ONE_MINUS_SRC_COLOR = 0x0301, XCD_SRC_ALPHA = 0x0302, XCD_ONE_MINUS_SRC_ALPHA = 0x0303,
  XCD_ZERO = 0, XCD_ONE = 1, XCD_NEVER = 0x200, XCD_LESS = 0x201, XCD_EQUAL = 0x202, XCD_LEQUAL = 0x203, XCD_GREATER = 0x204,
  XCD_NOTEQUAL = 0x205, XCD_GEQUAL = 0x206, XCD_ALWAYS = 0x207
};

typedef enum { XCD_TEX_RGBA, XCD_TEX_RGB, XCD_TEX_ALPHA } XenosCpuTextureFormat;

typedef struct {
  const void *pixels;                 /* ARGB words for RGBA and RGB, one byte per texel for ALPHA */
  uint32_t width, height, row;         /* row stride in texels, including padding */
  uint32_t magFilter, minFilter, wrapS, wrapT;
  XenosCpuTextureFormat format;
} XenosCpuTexture;

typedef struct {
  int enabled;                        /* a rectangle texture is on */
  XenosCpuTexture texture;
  uint32_t mode;                      /* MODULATE, REPLACE or COMBINE */
  uint32_t combineRGB, combineAlpha, sourceRGB[3], sourceAlpha[3], operandRGB[3], operandAlpha[3];
  double scaleRGB, scaleAlpha;
  double constant[4];                 /* r, g, b, a, 0 to 1 */
  double lodBias;
} XenosCpuUnit;

typedef struct {
  XenosCpuUnit unit[XCD_UNITS];
  int blend;
  uint32_t srcRGB, dstRGB, srcAlpha, dstAlpha;          /* ZERO, ONE, SRC_ALPHA, ONE_MINUS_SRC_ALPHA */
  int alphaTest;
  uint32_t alphaFunc;
  double alphaRef;
  int scissor;
  int32_t scissorX, scissorY, scissorW, scissorH;       /* window coordinates, y from the bottom */
  uint32_t colorMask;                                   /* 8 red, 4 green, 2 blue, 1 alpha */
  int flat;                                             /* GL_FLAT: the colour of `provoking` */
} XenosCpuState;

typedef struct {
  double x, y;                        /* window coordinates, y from the bottom of the picture */
  double color[4];
  double st[XCD_UNITS][2];
} XenosCpuVertex;

typedef struct { uint32_t *pixels; uint32_t width, height; } XenosCpuTarget;  /* rows of `width` words, the first at the top */

/* What a drawing needs that this path cannot do. 0: it can. */
typedef enum { XCD_OK = 0, XCD_COUNT, XCD_MODE, XCD_SOURCE, XCD_OPERAND, XCD_FACTOR, XCD_FILTER, XCD_WRAP, XCD_BAD_TEXTURE, XCD_FUNCTION, XCD_STATE, XCD_PROGRAM, XCD_REASONS } XenosCpuReason;
const char *xenos_cpu_name(XenosCpuReason reason);
XenosCpuReason xenos_cpu_check(const XenosCpuState *s, uint32_t count);
/* The kind of a drawing, for the log of what the compositor draws and the times (step 4.3, G3): no texture, one unit with
   nearest or linear filtering, two units, three units. */
typedef enum { XCK_FILL = 0, XCK_ONE_NEAREST, XCK_ONE_LINEAR, XCK_TWO, XCK_THREE, XCK_KINDS } XenosCpuKind;
XenosCpuKind xenos_cpu_kind(const XenosCpuState *s);
const char *xenos_cpu_kind_name(XenosCpuKind kind);
/* Draws a quad or polygon (count 3 to XCD_MAX_VERTICES, a fan from vertex 0). The colour of a flat polygon is that of
   vertex `provoking`. Returns the pixels written; draws nothing if xenos_cpu_check refuses. */
uint32_t xenos_cpu_draw(const XenosCpuTarget *target, const XenosCpuState *s, const XenosCpuVertex *v, uint32_t count, uint32_t provoking);
#endif
