/*
 * xenos_vertex_tests.c
 * libxenos: tests that take position and colour from each vertex (GPU plan step 2.2), after ChatGPT's
 * gpu-color-triangle, gpu-depth-triangles and gpu-alpha-blend (32d83c4). Seeds 0 and 1 use ChatGPT's
 * values; other seeds vary the colours, the depths, the alpha and the order of the draws.
 *
 * Memory layout (XENOS_TEST_MEMORY): discard 0x0000, readback 0x1000, resolve rectangle 0x2000,
 * triangles 0x3000 (256 bytes each, 3 vertices of float4 position and float4 RGBA), control picture
 * 0x7000 (the second triangle drawn again without the feature).
 *
 * The shader pair is adapted from XSDK's tools/gen_triangle_shaders.py (commit
 * 9e6de98f6b5d737bce0fecd2864edae94bdd2637), as in ChatGPT's XenosColorTriangleShaders.hpp:
 *
 * MIT License
 *
 * Copyright (c) 2026 Mena
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "xenos_vertex_tests.h"
#include "xenos_state.h"
#include "xenos_shader.h"

enum { kRect = 0x2000, kRectUV = 0x2040, kTriangles = 0x3000, kTriangleStride = 256, kVertexBytes = 96, kControl = 0x7000 };
enum { kTileColor = 0x7f0, kTileDepth = 0x7f8, kPitch = 160, kDepthClear = 0xffffff00u };
enum { kDepthControlReg = 0x2200, kHiZReg = 0x2203, kDepthClearReg = 0x231d };
enum { kColor = 0, kDepthTriangles, kAlphaTriangles };
enum { kProgramVertexColor = 0x10010002 };     /* 2 VS registers, VS resource, PS export mode 2 */
static const uint32_t kClearColor = 0xff4cb237u;

static const uint32_t kVertexColorVS[21] = {
  0x30052003, 0x00001200, 0xc2000000, 0x00001005, 0x00001200, 0xc4000000, 0x00001006, 0x00002200, 0x00000000,
  0x01481000, 0x00262688, 0x00000008, 0x01482000, 0x00262688, 0x00000408, 0xc80f803e, 0x00000000, 0xc2010100,
  0xc80f8000, 0x00000000, 0xc2020200
};
static const uint32_t kVertexColorPS[6] = {
  0x00000000, 0x1001c400, 0x22000000, 0xc80f8000, 0x00000000, 0xc2000000
};
static const XenosShader vertexColorVS = { XENOS_SHADER_VERTEX, 21, kVertexColorVS };
static const XenosShader vertexColorPS = { XENOS_SHADER_PIXEL, 6, kVertexColorPS };

/* What a seed stands for. Colours are ARGB. */
typedef struct {
  uint32_t color[3];                 /* vertex colours (colour triangle), or near/opaque and far/translucent */
  uint32_t depthNear, depthFar;      /* in 1/256 */
  uint32_t farFirst;                 /* depth: the far triangle is drawn first */
  uint32_t alphaTop, alphaBottom;    /* translucent alpha as a fraction */
} Setup;

static uint32_t next(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

static Setup setupFor(uint32_t seed, int kind) {
  Setup s = { { 0xffff0000u, 0xff00ff00u, 0xff0000ffu }, 64, 192, 0, 1, 4 };
  if (kind != kColor) s.color[1] = 0xff0000ffu;          /* near (or opaque) red, far (or translucent) blue */
  if (seed <= 1) return s;
  for (int i = 0; i < 3; i++) s.color[i] = 0xff000000u | next(&seed);
  s.depthNear = 8 + next(&seed) % 112;
  s.depthFar = 136 + next(&seed) % 112;
  s.farFirst = next(&seed) & 1;
  s.alphaTop = 16 + next(&seed) % 224;
  s.alphaBottom = 255;
  return s;
}

static void putFloat(const XenosTestMemory *m, uint32_t offset, float value) {
  m->cpu[offset / 4] = xenos_float(value);
}

/* Corner-to-corner right triangle at (left, top) with legs of side pixels in a 32 x 32 viewport. */
static void writeTriangle(const XenosTestMemory *m, uint32_t slot, int corner, int side, float z, const uint32_t color[3],
                          float alpha) {
  const int xs[3] = { corner, corner + side, corner }, ys[3] = { corner, corner, corner + side };
  uint32_t at = kTriangles + slot * kTriangleStride;
  for (uint32_t i = 0; i < 3; i++, at += 32) {
    putFloat(m, at, (xs[i] - 16) / 16.0f);
    putFloat(m, at + 4, (16 - ys[i]) / 16.0f);
    putFloat(m, at + 8, z);
    putFloat(m, at + 12, 1.0f);
    putFloat(m, at + 16, ((color[i] >> 16) & 0xff) / 255.0f);
    putFloat(m, at + 20, ((color[i] >> 8) & 0xff) / 255.0f);
    putFloat(m, at + 24, (color[i] & 0xff) / 255.0f);
    putFloat(m, at + 28, alpha);
  }
}

static void writeData(const XenosTestMemory *m, int kind, const Setup *s) {
  static const float quad[] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 }, uv[] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  for (uint32_t i = 0; i < 12; i++) putFloat(m, kRect + 4 * i, quad[i]);
  for (uint32_t i = 0; i < 8; i++) putFloat(m, kRectUV + 4 * i, uv[i]);
  for (uint32_t i = 0; i < 1024; i++) m->cpu[kControl / 4 + i] = 0xa5a5a5a5u;
  if (kind == kColor) {
    writeTriangle(m, 0, 4, 24, 0, s->color, 1.0f);
    return;
  }
  const uint32_t first[3] = { s->color[0], s->color[0], s->color[0] };
  const uint32_t second[3] = { s->color[1], s->color[1], s->color[1] };
  writeTriangle(m, 0, 4, 20, kind == kDepthTriangles ? s->depthNear / 256.0f : 0, first, 1.0f);
  writeTriangle(m, 1, 8, 20, kind == kDepthTriangles ? s->depthFar / 256.0f : 0, second,
                kind == kAlphaTriangles ? (float)s->alphaTop / s->alphaBottom : 1.0f);
}

static uint32_t edram(uint32_t argb) {
  return (argb & 0xff00ff00u) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
}

static void resolveRect(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_vertices(cmd, m->gpu + kRect, 48, m->gpu + kRectUV, 32);
}

/* ChatGPT's setGpuColorTriangleShaders. */
static void vertexColorShaders(XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000300);
  xenos_shader_load(cmd, &vertexColorPS);
  xenos_shader_load(cmd, &vertexColorVS);
  xenos_shader_program(cmd, kProgramVertexColor);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

static void displayShaders(XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000300);
  xenos_shader_load(cmd, &xenos_shader_display_vs);
  xenos_shader_program(cmd, XENOS_PROGRAM_DISPLAY);
  xenos_shader_load(cmd, &xenos_shader_texture_ps);
}

static void drawTriangle(const XenosTestMemory *m, XenosCmd *cmd, uint32_t slot) {
  xenos_vertices(cmd, m->gpu + kTriangles + slot * kTriangleStride, kVertexBytes, m->gpu + kRectUV, 32);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 3);
  xenos_wait_idle(cmd);
}

/* The resolve leaves the eDRAM contents as they are. */
static void resolveTo(const XenosTestMemory *m, XenosCmd *cmd, uint32_t target) {
  xenos_sync_memory(cmd, m->gpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  resolveRect(m, cmd);
  displayShaders(cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, m->gpu + target, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
}

static uint32_t build(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int kind) {
  const int depth = kind == kDepthTriangles;
  const Setup s = setupFor(seed, kind);
  XenosState base, state;
  writeData(m, kind, &s);
  xenos_state_default(&base, 32, 32);
  xenos_wait_idle(cmd);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, depth ? 3 : 2);
  xenos_put(cmd, kPitch | (depth ? kPitch << 18 : 0));
  xenos_put(cmd, kTileColor);
  if (depth) {
    xenos_put(cmd, kTileDepth);
    xenos_reg(cmd, kHiZReg, 0);
    xenos_reg(cmd, kDepthControlReg, 0x8777);            /* pass always while clearing */
    xenos_reg(cmd, kDepthClearReg, kDepthClear);
  }
  xenos_viewport(cmd, 32, 32);
  xenos_scissors(cmd, 32, 32);
  resolveRect(m, cmd);
  xenos_sync_memory(cmd, m->gpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_type0(cmd, XENOS_REG_RB_COLOR_CLEAR, 2);
  xenos_put(cmd, edram(kClearColor));
  xenos_put(cmd, edram(kClearColor));
  xenos_resolve_target(cmd, m->gpu, 32, 32, XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR | (depth ? 1U << 9 : 0),
                       XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);

  xenos_sync_memory(cmd, m->gpu + kTriangles, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  vertexColorShaders(cmd);
  state = base;
  if (depth) {
    state.directXClip = 1;
    state.depthTest = state.depthWrite = 1;
  }
  xenos_state_emit(cmd, &state);
  if (kind == kColor) {
    drawTriangle(m, cmd, 0);
  } else if (depth) {
    drawTriangle(m, cmd, s.farFirst ? 1 : 0);
    drawTriangle(m, cmd, s.farFirst ? 0 : 1);
  } else {
    drawTriangle(m, cmd, 0);
    XenosState over = state;
    xenos_state_source_over(&over);
    xenos_state_emit_changes(cmd, &over, &state);
    drawTriangle(m, cmd, 1);
    state = over;
  }
  /* Back to the base state, then the picture. The base keeps the depth clip range off. */
  xenos_state_emit_changes(cmd, &base, &state);
  resolveTo(m, cmd, XENOS_TEST_READBACK);
  if (kind != kColor) {
    /* Control: the second triangle again, without depth test or blending, over what is in eDRAM. */
    xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
    vertexColorShaders(cmd);
    if (depth) {
      XenosState flat = base;
      flat.directXClip = 1;
      xenos_state_emit_changes(cmd, &flat, &base);
      drawTriangle(m, cmd, 1);
      xenos_state_emit_changes(cmd, &base, &flat);
    } else {
      drawTriangle(m, cmd, 1);
    }
    resolveTo(m, cmd, kControl);
  }
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
  if (kind != kColor) xenos_flush_resolve(cmd, m->gpu + kControl);
  return cmd->overflow ? 0 : cmd->count;
}

/* ---- Reference ---- */

static int covers(int x, int y, int corner, int side) {
  /* Samples at half-pixel centres; ties on the slanted edge stay uncovered (as the solid triangle). */
  return x >= corner && y >= corner && x + y + 1 < 2 * corner + side;
}

static uint32_t interpolated(const Setup *s, int x, int y) {
  /* Twice the distance of the pixel centre from the two legs; the three weights add up to 48. */
  uint32_t w1 = 2 * (uint32_t)(x - 4) + 1, w2 = 2 * (uint32_t)(y - 4) + 1, w0 = 48 - w1 - w2, result = 0xff000000u;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    uint32_t sum = w0 * ((s->color[0] >> shift) & 0xff) + w1 * ((s->color[1] >> shift) & 0xff) +
                   w2 * ((s->color[2] >> shift) & 0xff);
    result |= ((sum + 24) / 48) << shift;
  }
  return result;
}

static uint32_t over(const Setup *s, uint32_t destination) {
  uint32_t result = 0xff000000u;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    uint32_t a = (s->color[1] >> shift) & 0xff, d = (destination >> shift) & 0xff;
    result |= ((s->alphaTop * a + (s->alphaBottom - s->alphaTop) * d + s->alphaBottom / 2) / s->alphaBottom) << shift;
  }
  return result;
}

/* The expected colour and how far a channel may be off. */
static uint32_t reference(const Setup *s, int kind, int control, int x, int y, uint32_t *tolerance) {
  *tolerance = 0;
  if (kind == kColor) {
    if (!covers(x, y, 4, 24)) return kClearColor;
    *tolerance = 1;                                      /* ChatGPT: 2; 80 hardware seeds were at most 1 off */
    return interpolated(s, x, y);
  }
  int first = covers(x, y, 4, 20), second = covers(x, y, 8, 20);
  uint32_t under = first ? s->color[0] : kClearColor;
  if (!second) return under;
  if (kind == kDepthTriangles) return first && !control ? s->color[0] : s->color[1];
  *tolerance = 1;
  if (control) return ((s->alphaTop * 255 + s->alphaBottom / 2) / s->alphaBottom) << 24 | (s->color[1] & 0xffffffu);
  return over(s, under);
}

static uint32_t maxDelta(uint32_t a, uint32_t b) {
  uint32_t most = 0;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t x = (a >> shift) & 0xff, y = (b >> shift) & 0xff, d = x > y ? x - y : y - x;
    if (d > most) most = d;
  }
  return most;
}

/* The main picture is the report's; the control picture replaces it only if it alone is wrong. */
static int verify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int kind) {
  const Setup s = setupFor(seed, kind);
  r->pixels = kind == kColor ? XENOS_TEST_PIXELS : 2 * XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (int control = 0; control <= (kind != kColor); control++) {
    const volatile uint32_t *pixels = m->cpu + (control ? kControl : XENOS_TEST_READBACK) / 4;
    uint32_t before = r->mismatches;
    int show = control == 0;
    for (int pass = 0; pass < 2; pass++) {               /* pass 1 fills the report, if it is wanted */
      if (pass == 1 && !show && (before != 0 || r->mismatches == before)) break;
      for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
          uint32_t i = y * 32 + x, tolerance;
          uint32_t expected = reference(&s, kind, control, x, y, &tolerance), observed = pixels[xenos_tile_word(x, y)];
          int ok = maxDelta(observed, expected) <= tolerance;
          if (pass == 1) {
            r->image[i] = observed;
            r->reference[i] = expected;
            r->mask[i] = ok ? (observed != expected ? XENOS_PIXEL_EITHER : XENOS_PIXEL_OK) : XENOS_PIXEL_WRONG;
            continue;
          }
          r->hash = (r->hash ^ observed) * 16777619u;
          if (!ok && r->mismatches++ == 0) {
            r->firstX = x;
            r->firstY = y;
            r->observed = observed;
            r->expected = expected;
          }
        }
      }
    }
  }
  return r->mismatches == 0;
}

#define VERTEX_TEST(id, kind) \
  uint32_t xenos_build_##id(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, kind); } \
  int xenos_verify_##id(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kind); }
VERTEX_TEST(VertexColor, kColor)
VERTEX_TEST(DepthTriangles, kDepthTriangles)
VERTEX_TEST(AlphaTriangles, kAlphaTriangles)
