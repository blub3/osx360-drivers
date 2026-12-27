/*
 * xenos_formats.c
 * libxenos: probing pixel formats. See xenos_formats.h.
 *
 * Memory (bytes): 0x1000 resolve rectangle, 0x2000 quad (positions, UVs at 64), 0x8000 commands, 0x10000 texture
 * (256 KiB), 0x60000 resolved picture (256 KiB, tiled 32-bit).
 */

#include "xenos_formats.h"
#include "xenos_state.h"
#include "xenos_vertex_tests.h"

enum { kRect = 0x1000, kQuad = 0x2000, kTexture = 0x10000, kDest = 0x60000, kPitch = 256 };

uint32_t xenos_probe_value(uint32_t kind, uint32_t order, uint32_t i) {
  if (kind == XENOS_PROBE_8888) {
    uint32_t v = (i + 1) * 2654435761u + order * 40503u;
    v ^= v >> 15;
    v *= 0x9e3779b1u;
    return v ^ (v >> 13);
  }
  if (order == 0) return i & 0xffff;
  return (i * 0x6487u + order * 4099u) & 0xffff;        /* an odd multiplier: every value once */
}

void xenos_probe_write(const XenosProbeMemory *m, uint32_t kind, uint32_t order) {
  if (kind == XENOS_PROBE_8888) {
    for (uint32_t i = 0; i < XENOS_PROBE_PIXELS; i++) m->cpu[kTexture / 4 + i] = xenos_probe_value(kind, order, i);
    return;
  }
  for (uint32_t i = 0; i < XENOS_PROBE_PIXELS; i += 2)
    m->cpu[kTexture / 4 + i / 2] = (xenos_probe_value(kind, order, i) << 16) | xenos_probe_value(kind, order, i + 1);
}

uint32_t xenos_probe_result_word(uint32_t i) {
  uint32_t x = i % XENOS_PROBE_SIDE, y = i / XENOS_PROBE_SIDE;
  return kDest / 4 + ((y / 32) * (kPitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, y % 32);
}

static uint32_t widen(uint32_t v, uint32_t bits, int version) {
  uint32_t max = (1u << bits) - 1;
  if (version == 0) return (v * 255 + max / 2) / max;
  return bits == 5 ? (v << 3) | (v >> 2) : (v << 2) | (v >> 4);
}

uint32_t xenos_probe_convert(uint32_t kind, uint32_t value, int version) {
  if (kind == XENOS_PROBE_8888) return value;
  if (kind == XENOS_PROBE_565)
    return 0xff000000u | (widen((value >> 11) & 31, 5, version) << 16) | (widen((value >> 5) & 63, 6, version) << 8) |
           widen(value & 31, 5, version);
  return 0xff000000u | (widen((value >> 10) & 31, 5, version) << 16) | (widen((value >> 5) & 31, 5, version) << 8) |
         widen(value & 31, 5, version);
}

static void putFloat(const XenosProbeMemory *m, uint32_t at, float value) {
  m->cpu[at / 4] = xenos_float(value);
}

uint32_t xenos_probe_build(const XenosProbeMemory *m, uint32_t kind, uint32_t endian, const uint32_t swizzle[4], XenosCmd *cmd) {
  static const float quad[12] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 };
  static const float uvs[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  const uint32_t format = kind == XENOS_PROBE_8888 ? 6 : kind == XENOS_PROBE_565 ? 4 : 3;
  XenosState base;
  for (uint32_t i = 0; i < 12; i++) {
    putFloat(m, kRect + 4 * i, quad[i]);
    putFloat(m, kQuad + 4 * i, quad[i]);
  }
  for (uint32_t i = 0; i < 8; i++) {
    putFloat(m, kRect + 64 + 4 * i, uvs[i]);
    putFloat(m, kQuad + 64 + 4 * i, uvs[i]);
  }
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, m->gpu + kRect, 0x2000, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, m->gpu + kTexture, XENOS_PROBE_PIXELS * 4, xenos_texture_sync_actions);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, 320);                                   /* 4 EDRAM tiles of 80 */
  xenos_put(cmd, 0);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_viewport(cmd, XENOS_PROBE_SIDE, XENOS_PROBE_SIDE);
  xenos_scissors(cmd, XENOS_PROBE_SIDE, XENOS_PROBE_SIDE);
  xenos_state_default(&base, XENOS_PROBE_SIDE, XENOS_PROBE_SIDE);
  xenos_state_emit(cmd, &base);
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  /* A linear point sampled texture. */
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  xenos_put(cmd, (XENOS_PROBE_SIDE >> 5) << 22);
  xenos_put(cmd, (m->gpu + kTexture) | format | (endian << 6));
  xenos_put(cmd, ((XENOS_PROBE_SIDE - 1) << 13) | (XENOS_PROBE_SIDE - 1));
  xenos_put(cmd, (swizzle[0] << 1) | (swizzle[1] << 4) | (swizzle[2] << 7) | (swizzle[3] << 10));
  xenos_put(cmd, 0);
  xenos_put(cmd, 0x00000200);
  xenos_vertices(cmd, m->gpu + kQuad, 48, m->gpu + kQuad + 64, 32);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
  xenos_display_shaders(cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_vertices(cmd, m->gpu + kRect, 48, m->gpu + kRect + 64, 32);
  xenos_resolve_target(cmd, m->gpu + kDest, kPitch, XENOS_PROBE_SIDE, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, m->gpu + kDest, XENOS_PROBE_PIXELS * 4, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
  return cmd->overflow ? 0 : cmd->count;
}
