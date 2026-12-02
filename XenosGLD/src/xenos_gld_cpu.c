/*
 * xenos_gld_cpu.c: see xenos_gld_cpu.h.
 */
#include "xenos_gld_cpu.h"
#include <string.h>

enum { kAlpha = 0x1906, kUnsignedByte = 0x1401, kRGB8 = 0x8051, kRGBA8 = 0x8058, kBGRA = 0x80e1, k8888Rev = 0x8367 };

static double real(const uint8_t *p) {
  const uint32_t word = xgs32(p);
  float value;
  memcpy(&value, &word, 4);
  return (double)value;
}

void xenos_gld_read_cpu_vertex(const uint8_t *v, XenosCpuVertex *out) {
  static const uint32_t tex[XCD_UNITS] = {XGS_V_TEX0, XGC_V_TEX1, XGC_V_TEX2};
  int k, u;
  memset(out, 0, sizeof *out);
  out->x = real(v + XGS_V_WINDOW);
  out->y = real(v + XGS_V_WINDOW + 4);
  for (k = 0; k < 4; k++) out->color[k] = real(v + XGS_V_COLOR + 4 * k);
  for (u = 0; u < XCD_UNITS; u++) {
    out->st[u][0] = real(v + tex[u]);
    out->st[u][1] = real(v + tex[u] + 4);
  }
}

XenosCpuReason xenos_gld_read_cpu(const uint8_t *s, const uint8_t *const containers[XCD_UNITS], XenosCpuState *out) {
  XenosGLDState g;
  XenosCpuReason reason = XCD_OK;
  int u, k;
  memset(out, 0, sizeof *out);
  xenos_gld_read_state(s, &g);
  for (u = 0; u < XCD_UNITS; u++) {
    XenosCpuUnit *n = &out->unit[u];
    const uint8_t *e = s + XGS_S_ENV + u * XGS_S_UNIT;
    const uint32_t target = xgs32(s + XGS_S_TARGETS + u * XGS_S_UNIT);
    n->mode = xgs16(e);
    n->combineRGB = xgs16(e + 4); n->combineAlpha = xgs16(e + 6);
    n->sourceRGB[0] = xgs16(e + 8); n->sourceRGB[1] = xgs16(e + 10); n->sourceRGB[2] = xgs16(e + 12);
    n->sourceAlpha[0] = xgs16(e + 14); n->sourceAlpha[1] = xgs16(e + 16); n->sourceAlpha[2] = xgs16(e + 18);
    n->operandRGB[0] = xgs16(e + 20); n->operandRGB[1] = xgs16(e + 22); n->operandRGB[2] = xgs16(e + 24);
    n->operandAlpha[0] = xgs16(e + 26); n->operandAlpha[1] = xgs16(e + 28); n->operandAlpha[2] = xgs16(e + 30);
    n->scaleRGB = real(e + 32); n->scaleAlpha = real(e + 36);
    for (k = 0; k < 4; k++) n->constant[k] = real(s + XGC_UNIT_COLOR + u * XGS_S_UNIT + 4 * k);
    n->lodBias = real(s + XGC_UNIT_LOD + u * XGS_S_UNIT);
    if (target == 0) continue;
    if (target != XGS_TARGET_RECTANGLE || !containers[u]) { if (reason == XCD_OK) reason = XCD_BAD_TEXTURE; continue; }
    {
      const uint8_t *c = containers[u];
      XenosGLDTexture t;
      xenos_gld_read_texture(c, &t);
      n->enabled = 1;
      n->texture.pixels = (const void *)(uintptr_t)t.picture;
      n->texture.width = t.width;
      n->texture.height = t.height;
      n->texture.row = t.row;
      n->texture.wrapS = xgs16(c + XGC_T_WRAP_S);
      n->texture.wrapT = xgs16(c + XGC_T_WRAP_T);
      n->texture.minFilter = xgs16(c + XGC_T_MIN);
      n->texture.magFilter = xgs16(c + XGC_T_MAG);
      if (t.internal == kAlpha && t.format == kAlpha && t.type == kUnsignedByte)
        n->texture.format = XCD_TEX_ALPHA;
      else if ((t.internal == kRGB8 || t.internal == kRGBA8) && t.format == kBGRA && t.type == k8888Rev)
        n->texture.format = t.internal == kRGB8 ? XCD_TEX_RGB : XCD_TEX_RGBA;
      else if (reason == XCD_OK)
        reason = XCD_BAD_TEXTURE;
    }
  }
  out->blend = g.blendOn != 0;
  out->srcRGB = g.srcRGB; out->dstRGB = g.dstRGB; out->srcAlpha = g.srcA; out->dstAlpha = g.dstA;
  out->alphaTest = g.alphaTest != 0;
  out->alphaFunc = xgs16(s + XGC_ALPHA_FUNC);
  out->alphaRef = real(s + XGC_ALPHA_REF);
  out->scissor = g.scissorOn != 0;
  out->scissorX = (int32_t)g.scissorX; out->scissorY = (int32_t)g.scissorY; out->scissorW = (int32_t)g.scissorW; out->scissorH = (int32_t)g.scissorH;
  out->colorMask = g.colorMask;
  out->flat = g.shade == 0x1d00;
  if ((g.depthTest || g.stencilTest || g.logicOp || g.fog || g.polygonFront != 0x1b02 || g.polygonBack != 0x1b02) && reason == XCD_OK) reason = XCD_STATE;
  if (s[XGC_FRAGMENT_PROGRAM] & XGC_FRAGMENT_PROGRAM_ON) reason = XCD_PROGRAM;
  return reason;
}
