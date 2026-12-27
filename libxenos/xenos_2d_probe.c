/*
 * xenos_2d_probe.c
 * libxenos: see xenos_2d_probe.h.
 */
#include "xenos_2d_probe.h"
#include "xenos_shader.h"

const Xenos2DProbe *xenos_2d_probe;

/* In the order of use: what is known to be harmless first. Probe 8 is the batch that hung on 2026-12-01; probe 2 hung, too. */
const Xenos2DProbe xenos_2d_probes[XENOS_2D_PROBES] = {
  { "SQ_PS_CONST as at the start",              0x000E0120, 0,   0,  0xE2000000, 1 },
  { "ALU constant 288 written, not read",       0,          288, 1,  0xE2000000, 1 },
  { "shader with a product, no constant",       0,          0,   0,  0xE1000000, 1 },
  { "SQ_PS_CONST 0x000FF100",                   0x000FF100, 0,   0,  0xE2000000, 1 },
  { "shader reads a constant, none written",    0,          0,   0,  0xA1000000, 0 },
  { "as 5, 16 constants from 288 written",      0,          288, 16, 0xA1000000, 1 },
  { "as 5, 0x000FF100 and 16 constants from 256", 0x000FF100, 256, 16, 0xA1000000, 1 },
  { "all three, as in the hang",                0x000E0120, 288, 1,  0xA1000000, 1 },
  { "0x000FF100 and 16 constants from 256, not read", 0x000FF100, 256, 16, 0xE2000000, 1 }
};

void xenos_2d_probe_shader(XenosCmd *cmd, const Xenos2DProbe *probe) {
  uint32_t words[12];
  XenosShader shader = { XENOS_SHADER_PIXEL, 12, words };
  for (int i = 0; i < 12; i++) words[i] = xenos_shader_texture_explicit_ps.words[i];
  words[11] = probe->lastWord;
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_shader_load(cmd, &shader);
  if (probe->psConst) xenos_const(cmd, 0x2308, probe->psConst);
  if (probe->count) {
    xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * probe->count);
    xenos_put(cmd, probe->constants * 4);
    for (uint32_t i = 0; i < 4 * probe->count; i++) xenos_put(cmd, xenos_float(XENOS_2D_PROBE_FACTOR / 255.0f));
  }
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

void xenos_2d_probe_end(XenosCmd *cmd, const Xenos2DProbe *probe) {
  if (probe->psConst) xenos_const(cmd, 0x2308, 0x000E0120);
}

uint32_t xenos_2d_probe_pixel(const Xenos2DProbe *probe, uint32_t source) {
  uint32_t result = 0;
  if (probe->lastWord == 0xE2000000) return source;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t s = (source >> shift) & 0xff;
    result |= ((s * (probe->lastWord == 0xE1000000 ? s : XENOS_2D_PROBE_FACTOR) + 127) / 255) << shift;
  }
  return result;
}
