/*
 * xenos_state.h
 * libxenos: render state blocks (GPU plan step 2.1). Register encodings follow XenonCoreGraphics'
 * XenosController (32d83c4), whose blend, depth and stencil tests ran on hardware; these helpers
 * themselves have not run on hardware yet (step 2.2).
 */

#ifndef xenos_state_h
#define xenos_state_h

#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
  XENOS_BLEND_ZERO = 0, XENOS_BLEND_ONE = 1, XENOS_BLEND_SRC_COLOR = 4, XENOS_BLEND_INV_SRC_COLOR = 5,
  XENOS_BLEND_SRC_ALPHA = 6, XENOS_BLEND_INV_SRC_ALPHA = 7, XENOS_BLEND_DST_COLOR = 8,
  XENOS_BLEND_INV_DST_COLOR = 9, XENOS_BLEND_DST_ALPHA = 10, XENOS_BLEND_INV_DST_ALPHA = 11
};
enum { XENOS_OP_ADD = 0, XENOS_OP_SUBTRACT = 1, XENOS_OP_MIN = 2, XENOS_OP_MAX = 3, XENOS_OP_REV_SUBTRACT = 4 };
enum {
  XENOS_FUNC_NEVER = 0, XENOS_FUNC_LESS = 1, XENOS_FUNC_EQUAL = 2, XENOS_FUNC_LEQUAL = 3,
  XENOS_FUNC_GREATER = 4, XENOS_FUNC_NOTEQUAL = 5, XENOS_FUNC_GEQUAL = 6, XENOS_FUNC_ALWAYS = 7
};
enum {
  XENOS_STENCIL_KEEP = 0, XENOS_STENCIL_ZERO = 1, XENOS_STENCIL_REPLACE = 2, XENOS_STENCIL_INCR_CLAMP = 3,
  XENOS_STENCIL_DECR_CLAMP = 4, XENOS_STENCIL_INVERT = 5, XENOS_STENCIL_INCR_WRAP = 6, XENOS_STENCIL_DECR_WRAP = 7
};

typedef struct {
  uint8_t blend;                     /* 0: source replaces destination */
  uint8_t colorSrc, colorDst, colorOp, alphaSrc, alphaDst, alphaOp;   /* XENOS_BLEND_*, XENOS_OP_* */
  uint8_t depthTest, depthWrite, depthFunc;                            /* XENOS_FUNC_* */
  uint8_t stencil, stencilFunc, stencilFail, stencilDepthFail, stencilPass;   /* XENOS_STENCIL_* */
  uint8_t stencilRef, stencilReadMask, stencilWriteMask;
  uint8_t colorMask;                 /* bits 0 to 3: R, G, B, A */
  uint8_t directXClip;               /* 1: depth clip range 0 to 1 (else -1 to 1), with depth viewport */
  uint16_t scissorLeft, scissorTop, scissorRight, scissorBottom;       /* right and bottom exclusive */
  uint8_t alphaTest;                 /* 1: GREATER with reference zero; 2: alphaFunc with alphaRef (G-03, work-ahead) */
  uint8_t alphaFunc;                 /* XENOS_FUNC_*, with alphaTest 2 */
  float alphaRef;                    /* with alphaTest 2: compared with the shader's alpha as floats */
} XenosState;

/* Opaque, no depth or stencil, all colour channels, scissor 0 to width by height. */
void xenos_state_default(XenosState *state, uint32_t width, uint32_t height);
/* Straight-alpha source-over, as ChatGPT's blend test. */
void xenos_state_source_over(XenosState *state);

/* Register values. */
uint32_t xenos_state_blend_control(const XenosState *state);
uint32_t xenos_state_color_control(const XenosState *state);
uint32_t xenos_state_depth_control(const XenosState *state);
uint32_t xenos_state_stencil_refmask(const XenosState *state);
uint32_t xenos_state_vte_control(const XenosState *state);

/* Writes every register of the block, or only those that differ from previous. */
void xenos_state_emit(XenosCmd *cmd, const XenosState *state);
void xenos_state_emit_changes(XenosCmd *cmd, const XenosState *state, const XenosState *previous);

#ifdef __cplusplus
}
#endif

#endif
