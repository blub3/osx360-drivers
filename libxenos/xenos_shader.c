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
