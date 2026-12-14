/*
 * xenos_vertex_tests.c
 * libxenos: tests that take position and colour from each vertex (GPU plan step 2.2), after ChatGPT's
 * gpu-color-triangle, gpu-depth-triangles and gpu-alpha-blend (32d83c4), and the composition tests
 * gpu-render-texture and gpu-texture-composite. Seeds 0 and 1 use ChatGPT's values; other seeds vary the
 * colours, the depths, the alpha and the order of the draws. gpu-render-texture draws its first quad
 * indexed; index DMA is refused by the address check, so this one uses the same two triangles as six
 * vertices.
 *
 * Memory layout (XENOS_TEST_MEMORY): discard 0x0000, readback 0x1000, resolve rectangle 0x2000,
 * triangles 0x3000 (256 bytes each, 3 vertices of float4 position and float4 RGBA; the two-pass test uses
 * 0x3000 for the quad's six vertices), textured quads 0x3400 and 0x3500 (positions, UVs at +128), textures
 * 0x5000 and 0x6000 (tiled 32 x 32), second picture 0x7000 (the second draw again without the feature, or
 * the sampled picture, or the previous frame).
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
enum { kMaxVertexReg = 0x2100, kDepthControlReg = 0x2200, kHiZReg = 0x2203, kDepthClearReg = 0x231d };
enum { kColor = 0, kDepthTriangles, kAlphaTriangles, kTexturePass, kOverlap, kMoving, kIndexed };
enum { kQuads = 0x3400, kQuadUV = 128, kTextures = 0x5000, kSampleTile = 0x7f8 };
static const uint32_t kSampleBackground = 0xff213447u;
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
  uint32_t color[4];                 /* vertex colours (colour triangle: 3; quad: TL, TR, BL, BR), or near/opaque
                                        and far/translucent */
  uint32_t texture;                  /* overlapping textures: 0 = ChatGPT's, else the seed of the blocks */
  uint32_t depthNear, depthFar;      /* in 1/256 */
  uint32_t farFirst;                 /* depth: the far triangle is drawn first */
  uint32_t alphaTop, alphaBottom;    /* translucent alpha as a fraction */
  uint32_t frame;                    /* moving texture: 0 to 31 */
} Setup;

static uint32_t next(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

static Setup setupFor(uint32_t seed, int kind) {
  Setup s = { { 0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffff0000u }, 0, 64, 192, 0, 1, 4, 0 };
  if (kind == kMoving) {                                /* frame = seed % 32; every 32 frames other textures */
    s.frame = seed % 32;
    s.texture = seed / 32;
    return s;
  }
  if (kind == kDepthTriangles || kind == kAlphaTriangles) s.color[1] = 0xff0000ffu;   /* near (or opaque) red, far (or translucent) blue */
  if (seed <= 1) return s;
  s.texture = seed;
  for (int i = 0; i < 3; i++) s.color[i] = 0xff000000u | next(&seed);
  s.depthNear = 8 + next(&seed) % 112;
  s.depthFar = 136 + next(&seed) % 112;
  s.farFirst = next(&seed) & 1;
  s.alphaTop = 16 + next(&seed) % 224;
  s.alphaBottom = 255;
  s.color[3] = 0xff000000u | next(&seed);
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

static void putVertex(const XenosTestMemory *m, uint32_t at, int x, int y, uint32_t argb) {
  putFloat(m, at, (x - 16) / 16.0f);
  putFloat(m, at + 4, (16 - y) / 16.0f);
  putFloat(m, at + 8, 0);
  putFloat(m, at + 12, 1.0f);
  for (uint32_t i = 0; i < 3; i++) putFloat(m, at + 16 + 4 * i, ((argb >> (16 - 8 * i)) & 0xff) / 255.0f);
  putFloat(m, at + 28, 1.0f);
}

/* Textured quad: bottom-left, bottom-right, top-left, top-right, UVs over the 32 x 32 texture. */
static void writeQuad(const XenosTestMemory *m, uint32_t slot, int left, int top, int side, int u0, int v0, int u1, int v1) {
  const int xs[4] = { left, left + side, left, left + side }, ys[4] = { top + side, top + side, top, top };
  const int us[4] = { u0, u1, u0, u1 }, vs[4] = { v1, v1, v0, v0 };
  uint32_t at = kQuads + slot * 256;
  for (uint32_t i = 0; i < 4; i++) {
    putFloat(m, at + 12 * i, (xs[i] - 16) / 16.0f);
    putFloat(m, at + 12 * i + 4, (16 - ys[i]) / 16.0f);
    putFloat(m, at + 12 * i + 8, 0);
    putFloat(m, at + kQuadUV + 8 * i, us[i] / 32.0f);
    putFloat(m, at + kQuadUV + 8 * i + 4, vs[i] / 32.0f);
  }
}

/* A texel of a layer: blocks of 4 x 4. Seeds 0 and 1: ChatGPT's backTexel and frontTexel. */
static uint32_t layerTexel(const Setup *s, int front, uint32_t x, uint32_t y) {
  const uint32_t column = (x / 4) & 3, row = (y / 4) & 3, alpha = front ? (((column ^ row) & 1) ? 192 : 64) : 255;
  if (s->texture == 0) {
    if (!front) return 0xff000000u | ((176 + 12 * column) << 16) | ((32 + 20 * row) << 8) | (24 + 8 * (column ^ row));
    return (alpha << 24) | ((20 + 9 * row) << 16) | ((96 + 16 * column) << 8) | (160 + 18 * ((column + 2 * row) & 3));
  }
  uint32_t state = s->texture ^ (front ? 0x9e3779b9u : 0), value = 0;
  for (uint32_t i = 0; i <= 4 * row + column; i++) value = next(&state);
  return (alpha << 24) | (value & 0xffffffu);
}

enum { kMovingTop = 5, kMovingOffset = 6 };
enum { kIndices = 0x3200 };

/* Where each corner (TL, TR, BL, BR) sits in the vertex buffer: ChatGPT's order, or shuffled by the seed. */
static void vertexPlaces(const Setup *s, uint32_t place[4]) {
  static const uint32_t original[4] = { 1, 3, 2, 0 };    /* ChatGPT: vertex 0 BR, 1 TL, 2 BL, 3 TR */
  uint32_t state = s->texture * 2654435761u;
  for (uint32_t i = 0; i < 4; i++) place[i] = original[i];
  if (s->texture == 0) return;
  for (uint32_t i = 3; i > 0; i--) {
    uint32_t k = next(&state) % (i + 1), t = place[i];
    place[i] = place[k];
    place[k] = t;
  }
}

/* ChatGPT's movingLayerOrigins at a 32 x 32 target: 16 steps there and 16 back, one pixel per frame. */
static int movingTravel(uint32_t frame) {
  return frame <= 16 ? (int)frame : (int)(32 - frame);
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
  if (kind == kIndexed) {
    /* ChatGPT's vertex order: bottom-right, top-left, bottom-left, top-right; a seed shuffles it. */
    static const int xs[4] = { 4, 28, 4, 28 }, ys[4] = { 4, 4, 28, 28 };   /* TL, TR, BL, BR */
    uint32_t place[4], indices[6];
    static const uint32_t corner[6] = { 0, 1, 2, 1, 3, 2 };               /* TL, TR, BL and TR, BR, BL */
    vertexPlaces(s, place);
    for (uint32_t c = 0; c < 4; c++) putVertex(m, kTriangles + 32 * place[c], xs[c], ys[c], s->color[c]);
    for (uint32_t i = 0; i < 6; i++) indices[i] = place[corner[i]];
    /* Two 16-bit indices per big-endian word. */
    for (uint32_t i = 0; i < 3; i++) m->cpu[kIndices / 4 + i] = (indices[2 * i] << 16) | indices[2 * i + 1];
    return;
  }
  if (kind == kTexturePass) {
    /* The quad's two triangles: TL, TR, BL and TR, BR, BL. */
    const int xs[6] = { 4, 28, 4, 28, 28, 4 }, ys[6] = { 4, 4, 28, 4, 28, 28 };
    const int corner[6] = { 0, 1, 2, 1, 3, 2 };
    for (uint32_t i = 0; i < 6; i++) putVertex(m, kTriangles + 32 * i, xs[i], ys[i], s->color[corner[i]]);
    writeQuad(m, 0, 4, 4, 24, 28, 4, 4, 28);             /* sampled 1:1, mirrored */
    return;
  }
  if (kind == kMoving) {
    /* Slots 0 and 1: the previous frame's layers, slots 2 and 3: the current frame's. */
    for (uint32_t n = 0; n < 2; n++) {
      uint32_t frame = n == 0 ? (s->frame + 31) % 32 : s->frame;
      int travel = movingTravel(frame);
      writeQuad(m, 2 * n, travel, kMovingTop, 16, 0, 0, 16, 16);
      writeQuad(m, 2 * n + 1, 16 - travel, kMovingTop + kMovingOffset, 16, 0, 0, 16, 16);
    }
  }
  if (kind == kOverlap) {
    writeQuad(m, 0, 4, 4, 16, 0, 0, 16, 16);
    writeQuad(m, 1, 12, 12, 16, 0, 0, 16, 16);
  }
  if (kind == kOverlap || kind == kMoving) {
    for (uint32_t layer = 0; layer < 2; layer++)
      for (uint32_t y = 0; y < 32; y++)
        for (uint32_t x = 0; x < 32; x++)
          m->cpu[(kTextures + layer * 0x1000) / 4 + xenos_tile_word(x, y)] = layerTexel(s, layer, x, y);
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
void xenos_vertex_color_shaders(XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000300);
  xenos_shader_load(cmd, &vertexColorPS);
  xenos_shader_load(cmd, &vertexColorVS);
  xenos_shader_program(cmd, kProgramVertexColor);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

void xenos_display_shaders(XenosCmd *cmd) {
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
  xenos_display_shaders(cmd);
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
  xenos_vertex_color_shaders(cmd);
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
    xenos_vertex_color_shaders(cmd);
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

/* A tiled 32 x 32, 32-bit texture, point sampled (XenosController::setGpuTexture). */
static void tiledTexture(XenosCmd *cmd, uint32_t address) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  xenos_put(cmd, (1U << 31) | (1U << 22));
  xenos_put(cmd, address | 6);
  xenos_put(cmd, (31U << 13) | 31U);
  xenos_put(cmd, (1 << 1) | (2 << 4) | (3 << 7));
  xenos_put(cmd, 0);
  xenos_put(cmd, 0x00000200);
}

static void drawTexturedQuad(const XenosTestMemory *m, XenosCmd *cmd, uint32_t slot, uint32_t texture) {
  uint32_t quad = m->gpu + kQuads + slot * 256;
  xenos_vertices(cmd, quad, 48, quad + kQuadUV, 32);
  tiledTexture(cmd, m->gpu + texture);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
}

/* Clears one of the 32 x 32 targets to an ARGB colour. */
static void clearTo(const XenosTestMemory *m, XenosCmd *cmd, uint32_t tile, uint32_t argb) {
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, kPitch);
  xenos_put(cmd, tile);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_type0(cmd, XENOS_REG_RB_COLOR_CLEAR, 2);
  xenos_put(cmd, edram(argb));
  xenos_put(cmd, edram(argb));
  xenos_resolve_target(cmd, m->gpu, 32, 32, XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR, XENOS_RESOLVE_FORMAT);
  resolveRect(m, cmd);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
}

static void texturePixelShader(XenosCmd *cmd, int explicit2D) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, explicit2D);
}

/* Start of both composition tests: full viewport, scissor and state. */
static void startComposition(const XenosTestMemory *m, XenosCmd *cmd, XenosState *base) {
  xenos_state_default(base, 32, 32);
  xenos_wait_idle(cmd);
  xenos_viewport(cmd, 32, 32);
  xenos_scissors(cmd, 32, 32);
  xenos_sync_memory(cmd, m->gpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
}

/* XenosController::runRenderTextureTest: draw the quad, resolve it as a texture, draw that mirrored on a
   second target. */
static uint32_t buildTexturePass(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd) {
  const Setup s = setupFor(seed, kTexturePass);
  XenosState base;
  writeData(m, kTexturePass, &s);
  startComposition(m, cmd, &base);
  clearTo(m, cmd, kTileColor, kClearColor);
  xenos_sync_memory(cmd, m->gpu + kTriangles, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_vertex_color_shaders(cmd);
  xenos_state_emit(cmd, &base);
  xenos_vertices(cmd, m->gpu + kTriangles, 192, m->gpu + kRectUV, 32);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
  xenos_wait_idle(cmd);
  resolveTo(m, cmd, XENOS_TEST_READBACK);
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);

  clearTo(m, cmd, kSampleTile, kSampleBackground);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  texturePixelShader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  drawTexturedQuad(m, cmd, 0, XENOS_TEST_READBACK);
  resolveTo(m, cmd, kControl);
  xenos_flush_resolve(cmd, m->gpu + kControl);
  return cmd->overflow ? 0 : cmd->count;
}

/* XenosController::runTextureCompositeTest: two overlapping textured layers, the second see-through. */
static uint32_t buildOverlap(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd) {
  const Setup s = setupFor(seed, kOverlap);
  XenosState base, over;
  writeData(m, kOverlap, &s);
  startComposition(m, cmd, &base);
  clearTo(m, cmd, kTileColor, kClearColor);
  xenos_sync_memory(cmd, m->gpu + kTriangles, kTextures + 0x2000 - kTriangles, xenos_texture_sync_actions);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  texturePixelShader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  xenos_state_emit(cmd, &base);
  drawTexturedQuad(m, cmd, 0, kTextures);
  over = base;
  xenos_state_source_over(&over);
  xenos_state_emit_changes(cmd, &over, &base);
  drawTexturedQuad(m, cmd, 1, kTextures + 0x1000);
  xenos_state_emit_changes(cmd, &base, &over);
  resolveTo(m, cmd, XENOS_TEST_READBACK);
  /* Control: the front layer again, without blending. */
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  texturePixelShader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  drawTexturedQuad(m, cmd, 1, kTextures + 0x1000);
  resolveTo(m, cmd, kControl);
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
  xenos_flush_resolve(cmd, m->gpu + kControl);
  return cmd->overflow ? 0 : cmd->count;
}

/* XenosController::submitMovingComposite, on a test target instead of the screen: the previous frame and the
   current one, each cleared, the back layer opaque and the front layer blended over it. */
static uint32_t buildMoving(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd) {
  const Setup s = setupFor(seed, kMoving);
  XenosState base, over;
  writeData(m, kMoving, &s);
  startComposition(m, cmd, &base);
  over = base;
  xenos_state_source_over(&over);
  xenos_sync_memory(cmd, m->gpu + kTriangles, kTextures + 0x2000 - kTriangles, xenos_texture_sync_actions);
  for (uint32_t n = 0; n < 2; n++) {
    clearTo(m, cmd, kTileColor, kClearColor);
    xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
    texturePixelShader(cmd, 1);
    xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
    if (n == 0) xenos_state_emit(cmd, &base);
    drawTexturedQuad(m, cmd, 2 * n, kTextures);
    xenos_state_emit_changes(cmd, &over, &base);
    drawTexturedQuad(m, cmd, 2 * n + 1, kTextures + 0x1000);
    xenos_state_emit_changes(cmd, &base, &over);
    resolveTo(m, cmd, n == 0 ? kControl : XENOS_TEST_READBACK);
  }
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
  xenos_flush_resolve(cmd, m->gpu + kControl);
  return cmd->overflow ? 0 : cmd->count;
}

/* XenosController's indexed quad (gpu-indexed-quad): four vertices, six 16-bit indices through index DMA. */
static uint32_t buildIndexed(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd) {
  const Setup s = setupFor(seed, kIndexed);
  XenosState base;
  writeData(m, kIndexed, &s);
  startComposition(m, cmd, &base);
  clearTo(m, cmd, kTileColor, kClearColor);
  xenos_sync_memory(cmd, m->gpu + kTriangles, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_vertex_color_shaders(cmd);
  xenos_state_emit(cmd, &base);
  xenos_vertices(cmd, m->gpu + kTriangles, 128, m->gpu + kRectUV, 32);
  xenos_reg(cmd, kMaxVertexReg, 3);                      /* VGT_MAX_VTX_INDX: the last vertex */
  xenos_draw_indexed(cmd, XENOS_PRIM_TRILIST, 6, m->gpu + kIndices);
  xenos_wait_idle(cmd);
  xenos_reg(cmd, kMaxVertexReg, 0xffffffff);             /* XenosGPU's display value */
  resolveTo(m, cmd, XENOS_TEST_READBACK);
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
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

/* The quad as two triangles: TL, TR, BL and TR, BR, BL (ChatGPT's expectedQuadColor). */
static uint32_t quadColor(const Setup *s, int x, int y) {
  if (x < 4 || x >= 28 || y < 4 || y >= 28) return kClearColor;
  uint32_t x2 = 2 * (uint32_t)(x - 4) + 1, y2 = 2 * (uint32_t)(y - 4) + 1, result = 0xff000000u;
  int upper = x2 + y2 <= 48;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    uint32_t c[4];
    for (int i = 0; i < 4; i++) c[i] = (s->color[i] >> shift) & 0xff;
    uint32_t sum = upper ? (48 - x2 - y2) * c[0] + x2 * c[1] + y2 * c[2]
                         : (x2 + y2 - 48) * c[3] + (48 - y2) * c[1] + (48 - x2) * c[2];
    result |= ((sum + 24) / 48) << shift;
  }
  return result;
}

static uint32_t sourceOver(uint32_t source, uint32_t destination) {
  uint32_t alpha = source >> 24, result = 0xff000000u;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    uint32_t a = (source >> shift) & 0xff, d = (destination >> shift) & 0xff;
    result |= ((alpha * a + (255 - alpha) * d + 127) / 255) << shift;
  }
  return result;
}

static int onLayer(int x, int y, int origin) {
  return x >= origin && x < origin + 16 && y >= origin && y < origin + 16;
}

/* The expected colour and how far a channel may be off. */
static uint32_t reference(const Setup *s, int kind, int control, int x, int y, uint32_t *tolerance) {
  *tolerance = 0;
  if (kind == kTexturePass) {                            /* 0: the source, 1: sampled, mirrored */
    uint32_t color = control ? quadColor(s, 31 - x, y) : quadColor(s, x, y);
    if (x < 4 || x >= 28 || y < 4 || y >= 28) return control ? kSampleBackground : kClearColor;
    *tolerance = 1;                                      /* ChatGPT: 2; 80 hardware seeds were at most 1 off.
                                                            Sampled pixels also equal the source */
    return color;
  }
  if (kind == kIndexed) {
    *tolerance = x >= 4 && x < 28 && y >= 4 && y < 28 ? 1 : 0;   /* ChatGPT: 2; 80 hardware seeds were at most 1 off */
    return quadColor(s, x, y);
  }
  if (kind == kMoving) {                                 /* 0: the current frame, 1: the previous one */
    int travel = movingTravel(control ? (s->frame + 31) % 32 : s->frame);
    int bx = travel, by = kMovingTop, fx = 16 - travel, fy = kMovingTop + kMovingOffset;
    uint32_t under = x >= bx && x < bx + 16 && y >= by && y < by + 16 ? layerTexel(s, 0, x - bx, y - by) : kClearColor;
    if (x < fx || x >= fx + 16 || y < fy || y >= fy + 16) return under;
    *tolerance = 1;
    return sourceOver(layerTexel(s, 1, x - fx, y - fy), under);
  }
  if (kind == kOverlap) {
    int back = onLayer(x, y, 4), front = onLayer(x, y, 12);
    uint32_t under = back ? layerTexel(s, 0, x - 4, y - 4) : kClearColor;
    if (!front) return under;
    uint32_t source = layerTexel(s, 1, x - 12, y - 12);
    if (control) return source;
    *tolerance = 1;
    return sourceOver(source, under);
  }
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

/* Picture 0 is the one at the readback, picture 1 the one at 0x7000. The report shows the first wrong one,
   else the test's main picture (the sampled one for the two-pass test, else picture 0). */
static int verify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int kind) {
  const Setup s = setupFor(seed, kind);
  const volatile uint32_t *source = m->cpu + XENOS_TEST_READBACK / 4, *second = m->cpu + kControl / 4;
  const int pictures = kind == kColor || kind == kIndexed ? 1 : 2;
  int shown = kind == kTexturePass ? 1 : 0, wrong = -1;
  r->pixels = pictures * XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (int pass = 0; pass < 2; pass++) {                 /* pass 1 fills the report's picture */
    if (pass == 1 && wrong >= 0) shown = wrong;
    for (int p = 0; p < pictures; p++) {
      const volatile uint32_t *pixels = p ? second : source;
      uint32_t before = r->mismatches;
      if (pass == 1 && p != shown) continue;
      for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
          uint32_t i = y * 32 + x, tolerance;
          uint32_t expected = reference(&s, kind, p, x, y, &tolerance), observed = pixels[xenos_tile_word(x, y)];
          int ok = maxDelta(observed, expected) <= tolerance;
          /* The second target shows exactly the texels of the first, mirrored. */
          if (kind == kTexturePass && p && x >= 4 && x < 28 && y >= 4 && y < 28)
            ok = ok && observed == source[xenos_tile_word(31 - x, y)];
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
      if (pass == 0 && wrong < 0 && r->mismatches != before) wrong = p;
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
uint32_t xenos_build_TexturePass(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return buildTexturePass(m, s, c); }
int xenos_verify_TexturePass(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kTexturePass); }
uint32_t xenos_build_Overlap(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return buildOverlap(m, s, c); }
int xenos_verify_Overlap(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kOverlap); }
uint32_t xenos_build_Moving(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return buildMoving(m, s, c); }
int xenos_verify_Moving(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kMoving); }
uint32_t xenos_build_Indexed(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return buildIndexed(m, s, c); }
int xenos_verify_Indexed(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kIndexed); }
