/*
 * xenos_gld_state.c: see xenos_gld_state.h.
 */
#include "xenos_gld_state.h"
#include <string.h>

static float real(const uint8_t *p) {
  const uint32_t word = xgs32(p);
  float value;
  memcpy(&value, &word, 4);
  return value;
}

void xenos_gld_read_vertex(const uint8_t *v, XenosGLDVertex *out) {
  unsigned i;
  out->x = real(v + XGS_V_WINDOW);
  out->y = real(v + XGS_V_WINDOW + 4);
  out->w = real(v + XGS_V_WINDOW + 12);
  for (i = 0; i < 4; i++) out->color[i] = real(v + XGS_V_COLOR + 4 * i);
  out->s = real(v + XGS_V_TEX0);
  out->t = real(v + XGS_V_TEX0 + 4);
}

void xenos_gld_read_state(const uint8_t *s, XenosGLDState *out) {
  unsigned i;
  out->scissorX = xgs32(s + XGS_S_SCISSOR_X);
  out->scissorY = xgs32(s + XGS_S_SCISSOR_Y);
  out->scissorW = xgs32(s + XGS_S_SCISSOR_W);
  out->scissorH = xgs32(s + XGS_S_SCISSOR_H);
  out->scissorOn = s[XGS_S_SCISSOR_ON];
  out->blendOn = s[XGS_S_BLEND_ON];
  out->srcRGB = xgs16(s + XGS_S_BLEND_SRC_RGB);
  out->dstRGB = xgs16(s + XGS_S_BLEND_DST_RGB);
  out->srcA = xgs16(s + XGS_S_BLEND_SRC_A);
  out->dstA = xgs16(s + XGS_S_BLEND_DST_A);
  out->colorMask = (s[XGS_S_COLOR_MASK] ? 8u : 0) | (s[XGS_S_COLOR_MASK + 1] ? 4u : 0) | (s[XGS_S_COLOR_MASK + 2] ? 2u : 0) | (s[XGS_S_COLOR_MASK + 3] ? 1u : 0);
  out->alphaTest = s[XGS_S_ALPHA_TEST];
  out->alphaFunc = xgs16(s + XGS_S_ALPHA_FUNC);
  out->alphaRef = real(s + XGS_S_ALPHA_REF);
  out->envAlpha = real(s + XGS_S_ENV_ALPHA);
  out->depthTest = s[XGS_S_DEPTH_TEST];
  out->stencilTest = s[XGS_S_STENCIL_TEST];
  out->logicOp = s[XGS_S_LOGIC_OP];
  out->fog = s[XGS_S_FOG];
  out->shade = xgs16(s + XGS_S_SHADE);
  out->polygonFront = xgs16(s + XGS_S_POLYGON_FRONT);
  out->polygonBack = xgs16(s + XGS_S_POLYGON_BACK);
  for (i = 0; i < 3; i++) out->targets[i] = xgs32(s + XGS_S_TARGETS + i * XGS_S_UNIT);
  for (i = 0; i < XGS_S_ENV_WORDS; i++) out->env[i] = xgs32(s + XGS_S_ENV + 4 * i);
}

void xenos_gld_read_texture(const uint8_t *c, XenosGLDTexture *out) {
  out->name = xgs32(c + XGS_T_NAME);
  out->internal = xgs16(c + XGS_T_INTERNAL);
  out->revision = xgs32(c + XGS_T_REVISION);
  out->width = xgs16(c + XGS_T_WIDTH);
  out->height = xgs16(c + XGS_T_HEIGHT);
  out->row = xgs16(c + XGS_T_ROW);
  out->format = xgs16(c + XGS_T_FORMAT);
  out->type = xgs16(c + XGS_T_TYPE);
  out->picture = xgs32(c + XGS_T_PICTURE);
  out->minFilter = xgs16(c + XGS_T_MIN);
  out->magFilter = xgs16(c + XGS_T_MAG);
  out->wrapS = xgs16(c + XGS_T_WRAP_S);        /* r3a */
  out->wrapT = xgs16(c + XGS_T_WRAP_T);
}
