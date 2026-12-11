/*
 * xenos_state.c
 * libxenos: render state blocks. See xenos_state.h.
 */

#include "xenos_state.h"

enum {
  kRegColorMask = 0x2104, kRegStencilRefMask = 0x210d, kRegAlphaRef = 0x210e, kRegZScale = 0x2113, kRegZOffset = 0x2114,
  kRegDepthControl = 0x2200, kRegBlendControl = 0x2201, kRegColorControl = 0x2202, kRegClipControl = 0x2204,
  kRegVteControl = 0x2206, kAlphaTestEnable = 1 << 3
};

void xenos_state_default(XenosState *state, uint32_t width, uint32_t height) {
  XenosState s = { 0 };
  s.colorSrc = s.alphaSrc = XENOS_BLEND_ONE;
  s.depthFunc = XENOS_FUNC_LESS;
  s.stencilFunc = XENOS_FUNC_ALWAYS;
  s.stencilReadMask = s.stencilWriteMask = 0xFF;
  s.colorMask = 0xF;
  s.scissorRight = (uint16_t)width;
  s.scissorBottom = (uint16_t)height;
  *state = s;
}

void xenos_state_source_over(XenosState *state) {
  state->blend = 1;
  state->colorSrc = XENOS_BLEND_SRC_ALPHA;
  state->colorDst = XENOS_BLEND_INV_SRC_ALPHA;
  state->alphaSrc = XENOS_BLEND_ONE;
  state->alphaDst = XENOS_BLEND_INV_SRC_ALPHA;
  state->colorOp = state->alphaOp = XENOS_OP_ADD;
}

uint32_t xenos_state_blend_control(const XenosState *s) {
  if (!s->blend) {
    return XENOS_BLEND_ONE | (XENOS_BLEND_ONE << 16);   /* source only */
  }
  return (uint32_t)s->colorSrc | ((uint32_t)s->colorOp << 5) | ((uint32_t)s->colorDst << 8) |
         ((uint32_t)s->alphaSrc << 16) | ((uint32_t)s->alphaOp << 21) | ((uint32_t)s->alphaDst << 24);
}

uint32_t xenos_state_color_control(const XenosState *s) {
  if (s->alphaTest == 2) return kAlphaTestEnable | (s->alphaFunc & 7u);    /* RB_COLORCONTROL: ALPHA_FUNC, ALPHA_TEST_ENABLE */
  return s->alphaTest ? kAlphaTestEnable | XENOS_FUNC_GREATER : XENOS_FUNC_ALWAYS;
}

uint32_t xenos_state_depth_control(const XenosState *s) {
  uint32_t value = 0;
  if (s->depthTest) value |= 2 | ((uint32_t)s->depthFunc << 4);
  if (s->depthTest && s->depthWrite) value |= 4;
  if (s->stencil) {
    /* The stencil test needs Z_ENABLE; without a depth test, let every depth pass (ChatGPT's stamp). */
    if (!s->depthTest) value |= 2 | (XENOS_FUNC_ALWAYS << 4);
    value |= 1 | ((uint32_t)s->stencilFunc << 8) | ((uint32_t)s->stencilFail << 11) |
             ((uint32_t)s->stencilPass << 14) | ((uint32_t)s->stencilDepthFail << 17);
  }
  return value;
}

uint32_t xenos_state_stencil_refmask(const XenosState *s) {
  return s->stencilRef | ((uint32_t)s->stencilReadMask << 8) | ((uint32_t)s->stencilWriteMask << 16);
}

uint32_t xenos_state_vte_control(const XenosState *s) {
  /* XenosGPU's display value (W0 format, X and Y scale and offset), plus the depth viewport. */
  return 0x40F | (s->directXClip ? 0x30 : 0);
}

static void emit(XenosCmd *cmd, const XenosState *s, const XenosState *p) {
  if (s->alphaTest == 1 && (p == 0 || p->alphaTest != 1)) xenos_reg(cmd, kRegAlphaRef, xenos_float(0.0f));
  if (s->alphaTest == 2 && (p == 0 || p->alphaTest != 2 || p->alphaRef != s->alphaRef)) xenos_reg(cmd, kRegAlphaRef, xenos_float(s->alphaRef));
  if (p == 0 || xenos_state_blend_control(s) != xenos_state_blend_control(p) ||
      xenos_state_color_control(s) != xenos_state_color_control(p)) {
    xenos_type0(cmd, kRegBlendControl, 2);
    xenos_put(cmd, xenos_state_blend_control(s));
    xenos_put(cmd, xenos_state_color_control(s));
  }
  if (p == 0 || xenos_state_depth_control(s) != xenos_state_depth_control(p))
    xenos_reg(cmd, kRegDepthControl, xenos_state_depth_control(s));
  if (p == 0 || xenos_state_stencil_refmask(s) != xenos_state_stencil_refmask(p))
    xenos_reg(cmd, kRegStencilRefMask, xenos_state_stencil_refmask(s));
  if (p == 0 || s->colorMask != p->colorMask) xenos_reg(cmd, kRegColorMask, s->colorMask);
  if (p == 0 || s->directXClip != p->directXClip) {
    xenos_reg(cmd, kRegClipControl, s->directXClip ? 1U << 19 : 0);
    xenos_reg(cmd, kRegVteControl, xenos_state_vte_control(s));
    xenos_type0(cmd, kRegZScale, 2);
    xenos_put(cmd, s->directXClip ? xenos_float(1.0f) : 0);
    xenos_put(cmd, 0);
  }
  if (p == 0 || s->scissorLeft != p->scissorLeft || s->scissorTop != p->scissorTop ||
      s->scissorRight != p->scissorRight || s->scissorBottom != p->scissorBottom) {
    xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 3);
    xenos_put(cmd, (4 << 16) | (XENOS_REG_WINDOW_SCISSOR_TL - 0x2000));
    /* Window offset off for a scissor away from the origin, as XenosController::setGpuWindowScissor. */
    xenos_put(cmd, s->scissorLeft | ((uint32_t)s->scissorTop << 16) |
                   (s->scissorLeft != 0 || s->scissorTop != 0 ? 1U << 31 : 0));
    xenos_put(cmd, s->scissorRight | ((uint32_t)s->scissorBottom << 16));
  }
}

void xenos_state_emit(XenosCmd *cmd, const XenosState *state) {
  emit(cmd, state, 0);
}

void xenos_state_emit_changes(XenosCmd *cmd, const XenosState *state, const XenosState *previous) {
  emit(cmd, state, previous);
}
