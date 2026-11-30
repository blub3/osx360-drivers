/*
 * xenos_staged_tests.c
 * libxenos: the batched tests blend, scissor, stencil, scissor with stencil, depth, and the two-pass tests
 * render to texture and bilinear (ChatGPT's
 * gpu-quad-batch-* at 32d83c4), on xenos_state. Two textured 16 x 16 quads on a 32 x 32 target; the
 * second is blended, clipped, masked or depth tested. Packet order and values follow
 * XenosController::submitQuad; the reference rules follow XenosController::stepQuad.
 *
 * Memory layout (XENOS_TEST_MEMORY): discard 0x0000, readback 0x1000, resolve rectangle 0x2000, quads
 * 0x3000 (256 bytes each, positions then UVs at +128), textures 0x5000 (one 4 KiB tiled 32 x 32 page
 * each).
 */

#include "xenos_staged_tests.h"
#include "xenos_vertex_tests.h"
#include "xenos_quad_tests.h"
#include "xenos_2d_catalog.h"
#include "xenos_state.h"
#include "xenos_shader.h"

enum { kRect = 0x2000, kRectUV = 0x2040, kQuads = 0x3000, kQuadStride = 256, kQuadUV = 128, kTextures = 0x5000 };
enum { kBlend = 0, kScissor, kStencil, kScissorStencil, kDepth, kRenderTexture, kBilinear, kMipmap, kTrilinear,
       kAniso };
enum { kMip = 0x8000, kStriped = 0x9000 };                 /* level 1 (tail of a 32 x 32 page), striped texture */
enum { kSample = 0x7000, kSampleTile = 0x7f4, kSampleSlot = 4 };       /* second pass: samples the first pass's picture */
static const uint32_t kSampleBackground = 0xff213447u;
enum { kTileColor = 0x7f0, kTileDepth = 0x7f8, kPitch = 160, kDepthClear = 0xffffff00u };
enum { kRefMaskReg = 0x210d, kDepthControlReg = 0x2200, kHiZReg = 0x2203, kDepthClearReg = 0x231d };
static const uint32_t kClearColor = 0xff4cb237u;

typedef struct { uint8_t left, top, right, bottom; } Rect;
typedef struct { int x0, y0, x1, y1, u0, v0, u1, v1; } Quad;

static const Quad kBack = { 2, 3, 18, 19, 0, 0, 16, 16 }, kFront = { 11, 9, 29, 29, 12, 2, 3, 12 };
static const Rect kFrontScissor = { 13, 11, 24, 23 };                  /* scissor test */
static const Rect kCombinedScissor = { 14, 12, 21, 22 };               /* scissor with stencil, depth */
static const Rect kMask[2] = { { 13, 11, 17, 17 }, { 16, 18, 24, 24 } };
enum { kSplitX = 16 };

/* The two-pass tests draw the depth test first (XenosController::quadUsesRenderTexture). */
static int usesDepth(int kind) { return kind >= kDepth; }    /* the later tests draw the depth test first */
static int usesSecondPass(int kind) { return kind == kRenderTexture || kind == kBilinear; }
static int usesMipPass(int kind) { return kind == kMipmap || kind == kTrilinear; }
static int usesScissor(int kind) { return kind == kScissor || kind == kScissorStencil || usesDepth(kind); }
static int usesStencil(int kind) { return kind == kStencil || kind == kScissorStencil || usesDepth(kind); }
static int usesBlend(int kind) { (void)kind; return 1; }
static Rect frontScissor(int kind) { return kind == kScissor ? kFrontScissor : kCombinedScissor; }

static uint32_t edram(uint32_t argb) {
  return (argb & 0xff00ff00u) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
}

static void makeTexels(uint32_t *rgb, uint32_t seed) {
  for (uint32_t i = 0; i < 768; i++) {
    seed = seed * 1664525u + 1013904223u;
    rgb[i] = seed >> 24;
  }
}

/* Texel of a layer: 16 x 16, repeated over the 32 x 32 page. */
static uint32_t texel(const uint32_t *rgb, int layer, int kind, uint32_t x, uint32_t y) {
  uint32_t u = x % 16, v = y % 16, alpha = 255;
  const uint32_t *p = rgb + 3 * (v * 16 + u);
  if (layer == 1 && usesBlend(kind)) alpha = ((u / 4) ^ (v / 4)) & 1 ? 192 : 64;
  return (alpha << 24) | (p[0] << 16) | (p[1] << 8) | p[2];
}

static void put(const XenosTestMemory *m, uint32_t offset, float value) {
  m->cpu[offset / 4] = xenos_float(value);
}

/* One quad: bottom-left, bottom-right, top-left, top-right, clip-space positions and UVs over 32. */
static void writeQuad(const XenosTestMemory *m, uint32_t slot, const Quad *q, int kind, int depthLayer) {
  uint32_t base = kQuads + slot * kQuadStride;
  const int xs[4] = { q->x0, q->x1, q->x0, q->x1 }, ys[4] = { q->y1, q->y1, q->y0, q->y0 };
  const int us[4] = { q->u0, q->u1, q->u0, q->u1 }, vs[4] = { q->v1, q->v1, q->v0, q->v0 };
  for (uint32_t i = 0; i < 4; i++) {
    float z = 0;
    if (usesDepth(kind) && depthLayer >= 0)
      z = ((depthLayer == 0 ? xs[i] : kSplitX) + 8) / 64.0f;    /* back: ramp over x; front: constant */
    put(m, base + 12 * i, (xs[i] - 16) / 16.0f);
    put(m, base + 12 * i + 4, (16 - ys[i]) / 16.0f);
    put(m, base + 12 * i + 8, z);
    put(m, base + kQuadUV + 8 * i, us[i] / 32.0f);
    put(m, base + kQuadUV + 8 * i + 4, vs[i] / 32.0f);
  }
}

/* A quad with UVs in quarter texels, normalized by the 32 x 32 base (packQuadSampleQuad). */
static void writeSampleQuad(const XenosTestMemory *m, uint32_t slot, const Quad *q, int uQuarter, int vQuarter,
                            int rightDown) {
  uint32_t base = kQuads + slot * kQuadStride;
  const int xs[4] = { q->x0, q->x1, q->x0, q->x1 }, ys[4] = { q->y1, q->y1, q->y0, q->y0 };
  const int us[4] = { q->u0, q->u1, q->u0, q->u1 }, vs[4] = { q->v1, q->v1, q->v0, q->v0 };
  for (uint32_t i = 0; i < 4; i++) {
    int y = ys[i] + (i & 1 ? rightDown : 0);
    put(m, base + 12 * i, (xs[i] - 16) / 16.0f);
    put(m, base + 12 * i + 4, (16 - y) / 16.0f);
    put(m, base + 12 * i + 8, 0);
    put(m, base + kQuadUV + 8 * i, (4 * us[i] + uQuarter) / 128.0f);
    put(m, base + kQuadUV + 8 * i + 4, (4 * vs[i] + vQuarter) / 128.0f);
  }
}

enum { kAnisoTop = 5, kAnisoWidth = 12, kAnisoHeight = 6, kAnisoSlope = 4, kAnisoU = 8 };
static const int kAnisoLeft[2] = { 2, 18 };
static const uint32_t kAnisoTag = 0xff0060a0u;
static const int kTrilinearX[3] = { 1, 11, 21 };

/* Slots from 4 on. Mip: the pass that builds level 1, then the level-1 and level-0 samples. Trilinear: the same
   pass, then three regions. Anisotropic: two tilted quads; the striped texture and its grey level 1. */
static void writeFilterQuads(const XenosTestMemory *m, int kind) {
  for (uint32_t i = 0; i < 1024; i++) m->cpu[kSample / 4 + i] = m->cpu[kMip / 4 + i] = 0xa5a5a5a5u;
  if (kind == kAniso) {
    for (uint32_t i = 0; i < 2; i++) {
      const Quad q = { kAnisoLeft[i], kAnisoTop, kAnisoLeft[i] + kAnisoWidth, kAnisoTop + kAnisoHeight, kAnisoU, 0,
                       kAnisoU + kAnisoWidth, 8 * kAnisoHeight };
      writeSampleQuad(m, 4 + i, &q, 0, 0, kAnisoWidth / kAnisoSlope);
    }
    for (uint32_t y = 0; y < 32; y++) {
      for (uint32_t x = 0; x < 32; x++) {
        uint32_t word = xenos_tile_word(x, y);
        m->cpu[kStriped / 4 + word] = kAnisoTag | ((x & 1 ? 240u : 16u) << 16);
        m->cpu[kMip / 4 + word] = x >= 16 && y < 16 ? kAnisoTag | (128u << 16) : 0xa5a5a5a5u;
      }
    }
    return;
  }
  const Quad buildMip = { 16, 0, 32, 16, 0, 0, 32, 32 };
  writeSampleQuad(m, 4, &buildMip, -1, -1, 0);
  if (kind == kMipmap) {
    const Quad level1 = { 1, 1, 17, 17, 32, 0, 0, 32 }, level0 = { 19, 19, 31, 31, 3, 4, 15, 16 };
    writeSampleQuad(m, 5, &level1, 1, 1, 0);
    writeSampleQuad(m, 6, &level0, 0, 0, 0);
  } else {
    for (uint32_t i = 0; i < 3; i++) {
      const Quad region = { kTrilinearX[i], 1, kTrilinearX[i] + 8, 17, 5, 6, 13, 22 };
      writeSampleQuad(m, 5 + i, &region, 1, 3, 0);
    }
  }
}

static void writeData(const XenosTestMemory *m, int kind, uint32_t seed) {
  static const float quad[] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 }, uv[] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  uint32_t rgb[768];
  for (uint32_t i = 0; i < 12; i++) put(m, kRect + 4 * i, quad[i]);
  for (uint32_t i = 0; i < 8; i++) put(m, kRectUV + 4 * i, uv[i]);
  writeQuad(m, 0, &kBack, kind, 0);
  writeQuad(m, 1, &kFront, kind, 1);
  for (uint32_t i = 0; i < 2; i++) {
    const Quad mask = { kMask[i].left, kMask[i].top, kMask[i].right, kMask[i].bottom, 0, 0, 16, 16 };
    writeQuad(m, 2 + i, &mask, kind, -1);
  }
  if (usesSecondPass(kind)) {
    /* 1 to 31, U mirrored; the bilinear test moves the UVs by quarter texels. */
    const Quad sample = { 1, 1, 31, 31, 31, 1, 1, 31 };
    uint32_t base = kQuads + kSampleSlot * kQuadStride;
    const int us[4] = { 31, 1, 31, 1 }, vs[4] = { 31, 31, 1, 1 };
    writeQuad(m, kSampleSlot, &sample, kBlend, -1);
    for (uint32_t i = 0; i < 4; i++) {
      put(m, base + kQuadUV + 8 * i, (4 * us[i] + (kind == kBilinear ? 1 : 0)) / 128.0f);
      put(m, base + kQuadUV + 8 * i + 4, (4 * vs[i] + (kind == kBilinear ? 3 : 0)) / 128.0f);
    }
    for (uint32_t i = 0; i < 1024; i++) m->cpu[kSample / 4 + i] = 0xa5a5a5a5u;
  }
  if (usesMipPass(kind) || kind == kAniso) writeFilterQuads(m, kind);
  for (uint32_t layer = 0; layer < 2; layer++) {
    makeTexels(rgb, layer == 0 ? seed : seed ^ 0x9e3779b9u);
    for (uint32_t y = 0; y < 32; y++)
      for (uint32_t x = 0; x < 32; x++)
        m->cpu[(kTextures + layer * 0x1000) / 4 + xenos_tile_word(x, y)] = texel(rgb, layer, kind, x, y);
  }
}

/* A tiled 32 x 32, 32-bit texture (XenosController::setGpuTexture): filters, level-1 page, LOD bias in 1/32,
   anisotropy (5 = 16 to 1). */
static void tiledTextureFull(XenosCmd *cmd, uint32_t address, uint32_t filter, uint32_t mip, uint32_t mipFilter,
                             uint32_t lodSteps, uint32_t aniso) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  xenos_put(cmd, (1U << 31) | (1U << 22));
  xenos_put(cmd, address | 6);
  xenos_put(cmd, (31U << 13) | 31U);
  xenos_put(cmd, (1 << 1) | (2 << 4) | (3 << 7) | (filter << 19) | (filter << 21) | (mipFilter << 23) | (aniso << 25));
  xenos_put(cmd, mip ? (1U << 6) | (lodSteps << 12) : 0);
  xenos_put(cmd, 0x00000200 | (mip ? mip | (1U << 11) : 0));
}

static void tiledTexture(XenosCmd *cmd, uint32_t address, uint32_t filter) {
  tiledTextureFull(cmd, address, filter, 0, XENOS_FILTER_POINT, 0, 0);
}

static void drawQuad(const XenosTestMemory *m, XenosCmd *cmd, uint32_t slot, uint32_t layer) {
  uint32_t quad = m->gpu + kQuads + slot * kQuadStride;
  xenos_vertices(cmd, quad, 48, quad + kQuadUV, 32);
  tiledTexture(cmd, m->gpu + kTextures + layer * 0x1000, XENOS_FILTER_POINT);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
}

static void resolveRect(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_vertices(cmd, m->gpu + kRect, 48, m->gpu + kRectUV, 32);
}

/* XenosController::drawQuadTexturePass: clear a second target, draw the first pass's picture on it, resolve. */
static void beginSample(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, kPitch);
  xenos_put(cmd, kSampleTile);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_type0(cmd, XENOS_REG_RB_COLOR_CLEAR, 2);
  xenos_put(cmd, edram(kSampleBackground));
  xenos_put(cmd, edram(kSampleBackground));
  xenos_resolve_target(cmd, m->gpu, 32, 32, XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR, XENOS_RESOLVE_FORMAT);
  resolveRect(m, cmd);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

static void drawSample(const XenosTestMemory *m, XenosCmd *cmd, uint32_t slot, uint32_t texture, uint32_t filter,
                       uint32_t mip, uint32_t mipFilter, uint32_t lodSteps, uint32_t aniso) {
  uint32_t quad = m->gpu + kQuads + slot * kQuadStride;
  xenos_vertices(cmd, quad, 48, quad + kQuadUV, 32);
  tiledTextureFull(cmd, m->gpu + texture, filter, mip ? m->gpu + mip : 0, mipFilter, lodSteps, aniso);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
}

static void endSample(const XenosTestMemory *m, XenosCmd *cmd, uint32_t target) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 0);
  resolveRect(m, cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, m->gpu + target, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_flush_resolve(cmd, m->gpu + target);
}

static void secondPass(const XenosTestMemory *m, XenosCmd *cmd, int kind) {
  beginSample(m, cmd);
  drawSample(m, cmd, kSampleSlot, XENOS_TEST_READBACK, kind == kBilinear ? XENOS_FILTER_BILINEAR : XENOS_FILTER_POINT, 0,
             XENOS_FILTER_POINT, 0, 0);
  endSample(m, cmd, kSample);
}

/* Level 1 is drawn from the first pass's picture into the tail of the mip page, then both levels are sampled. */
static void mipPass(const XenosTestMemory *m, XenosCmd *cmd, int kind) {
  static const uint32_t lod[3] = { 0, 16, 32 };
  beginSample(m, cmd);
  drawSample(m, cmd, 4, XENOS_TEST_READBACK, XENOS_FILTER_POINT, 0, XENOS_FILTER_POINT, 0, 0);
  endSample(m, cmd, kMip);
  beginSample(m, cmd);
  if (kind == kMipmap) {
    for (uint32_t i = 0; i < 2; i++)
      drawSample(m, cmd, 5 + i, XENOS_TEST_READBACK, XENOS_FILTER_POINT, kMip, XENOS_FILTER_POINT, 0, 0);
  } else {
    for (uint32_t i = 0; i < 3; i++)
      drawSample(m, cmd, 5 + i, XENOS_TEST_READBACK, XENOS_FILTER_BILINEAR, kMip, XENOS_FILTER_BILINEAR, lod[i], 0);
  }
  endSample(m, cmd, kSample);
}

static void anisoPass(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_sync_memory(cmd, m->gpu + kMip, 0x2000, xenos_texture_sync_actions);
  beginSample(m, cmd);
  for (uint32_t i = 0; i < 2; i++)
    drawSample(m, cmd, 4 + i, kStriped, XENOS_FILTER_BILINEAR, kMip, XENOS_FILTER_BILINEAR, 0, i == 0 ? 0 : 5);
  endSample(m, cmd, kSample);
}

static uint32_t build(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int kind) {
  const int stencil = usesStencil(kind), depth = usesDepth(kind);
  XenosState base, state;
  Rect scissor = frontScissor(kind);
  writeData(m, kind, seed);
  xenos_state_default(&base, 32, 32);
  /* Clear, with the depth and stencil buffer when one is used (kClearTile, kStencilTile). */
  xenos_wait_idle(cmd);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, stencil ? 3 : 2);
  xenos_put(cmd, kPitch | (stencil ? kPitch << 18 : 0));
  xenos_put(cmd, kTileColor);
  if (stencil) {
    xenos_put(cmd, kTileDepth);
    xenos_reg(cmd, kHiZReg, 0);
    xenos_reg(cmd, kRefMaskReg, 0xFFu << 16);
    xenos_reg(cmd, kDepthControlReg, 0x8777);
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
  xenos_resolve_target(cmd, m->gpu, 32, 32, XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR | (stencil ? 1U << 9 : 0),
                       XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);

  xenos_sync_memory(cmd, m->gpu + kQuads, kTextures + 2 * 0x1000 - kQuads, xenos_texture_sync_actions);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);

  /* Layer 0: opaque; with depth, its ramp is written. */
  state = base;
  if (depth) {
    state.directXClip = 1;
    state.depthTest = state.depthWrite = 1;
  }
  xenos_state_emit(cmd, &state);
  drawQuad(m, cmd, 0, 0);
  if (stencil) {
    /* Stamp the mask rectangles into stencil, colour off. */
    XenosState stamp = base;
    stamp.directXClip = state.directXClip;
    stamp.colorMask = 0;
    stamp.stencil = 1;
    stamp.stencilFunc = XENOS_FUNC_ALWAYS;
    stamp.stencilPass = XENOS_STENCIL_REPLACE;
    stamp.stencilRef = 1;
    xenos_state_emit_changes(cmd, &stamp, &state);
    drawQuad(m, cmd, 2, 0);
    drawQuad(m, cmd, 3, 0);
    state = stamp;
    state.colorMask = 0xF;
    state.stencilFunc = XENOS_FUNC_EQUAL;
    state.stencilPass = XENOS_STENCIL_KEEP;
    state.stencilWriteMask = 0;
    if (depth) state.depthTest = 1;
    XenosState previous = stamp;
    xenos_state_source_over(&state);
    if (usesScissor(kind)) {
      state.scissorLeft = scissor.left; state.scissorTop = scissor.top;
      state.scissorRight = scissor.right; state.scissorBottom = scissor.bottom;
    }
    xenos_state_emit_changes(cmd, &state, &previous);
  } else {
    XenosState previous = state;
    xenos_state_source_over(&state);
    if (usesScissor(kind)) {
      state.scissorLeft = scissor.left; state.scissorTop = scissor.top;
      state.scissorRight = scissor.right; state.scissorBottom = scissor.bottom;
    }
    xenos_state_emit_changes(cmd, &state, &previous);
  }
  drawQuad(m, cmd, 1, 1);

  /* Back to the base state (full scissor), then resolve. */
  xenos_state_emit_changes(cmd, &base, &state);
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 0);
  resolveRect(m, cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, m->gpu + XENOS_TEST_READBACK, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
  if (usesSecondPass(kind)) secondPass(m, cmd, kind);
  if (usesMipPass(kind)) mipPass(m, cmd, kind);
  if (kind == kAniso) anisoPass(m, cmd);
  return cmd->overflow ? 0 : cmd->count;
}

/* ---- Reference (XenosController::stepQuad) ---- */

static int sampleAt(const Quad *q, int x, int y, uint32_t *u, uint32_t *v) {
  if (x < q->x0 || x >= q->x1 || y < q->y0 || y >= q->y1) return 0;
  int scaleX = (q->x1 - q->x0) / (q->u1 > q->u0 ? q->u1 - q->u0 : q->u0 - q->u1);
  int scaleY = (q->y1 - q->y0) / (q->v1 > q->v0 ? q->v1 - q->v0 : q->v0 - q->v1);
  int du = (x - q->x0) / scaleX, dv = (y - q->y0) / scaleY;
  *u = q->u0 < q->u1 ? q->u0 + du : q->u0 - 1 - du;
  *v = q->v0 < q->v1 ? q->v0 + dv : q->v0 - 1 - dv;
  return 1;
}

static int inRect(const Rect *r, int x, int y) {
  return x >= r->left && x < r->right && y >= r->top && y < r->bottom;
}

static uint32_t sourceOver(uint32_t source, uint32_t destination) {
  uint32_t alpha = source >> 24, result = 0xff000000u;
  for (unsigned shift = 0; shift < 24; shift += 8) {
    uint32_t s = (source >> shift) & 0xff, d = (destination >> shift) & 0xff;
    result |= ((alpha * s + (255 - alpha) * d + 127) / 255) << shift;
  }
  return result;
}

static uint32_t maxDelta(uint32_t a, uint32_t b) {
  uint32_t most = 0;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t x = (a >> shift) & 0xff, y = (b >> shift) & 0xff, d = x > y ? x - y : y - x;
    if (d > most) most = d;
  }
  return most;
}

/* The expected colour of a pixel; translucent pixels have a tolerance of 1 per channel. */
static uint32_t reference(const uint32_t *back, const uint32_t *front, int kind, int x, int y, int *translucent) {
  uint32_t u, v, u1, v1;
  int first = sampleAt(&kBack, x, y, &u, &v), second;
  uint32_t expected = first ? texel(back, 0, kind, u, v) : kClearColor;
  Rect scissor = frontScissor(kind);
  *translucent = 0;
  second = sampleAt(&kFront, x, y, &u1, &v1);
  if (second && usesScissor(kind) && !inRect(&scissor, x, y)) second = 0;
  if (second && usesStencil(kind) && !inRect(&kMask[0], x, y) && !inRect(&kMask[1], x, y)) second = 0;
  if (second && usesDepth(kind) && first && x < kSplitX) second = 0;   /* opaque pixel nearer */
  if (second) {
    uint32_t source = texel(front, 1, kind, u1, v1), alpha = source >> 24;
    expected = sourceOver(source, expected);
    *translucent = alpha > 0 && alpha < 255;
  }
  return expected;
}

static uint32_t bilinear(const uint32_t *taps, uint32_t u, uint32_t v) {
  const uint32_t weights[4] = { (64 - u) * (64 - v), u * (64 - v), (64 - u) * v, u * v };
  uint32_t color = 0;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t sum = 0;
    for (int i = 0; i < 4; i++) sum += ((taps[i] >> shift) & 0xff) * weights[i];
    color |= ((sum + 2048) / 4096) << shift;
  }
  return color;
}

/* The second pass against the first pass's observed picture (XenosController::verifyQuadTexturePass). The
   report then shows the second picture. */
static void verifySecond(const XenosTestMemory *m, XenosTestReport *r, int kind) {
  const volatile uint32_t *first = m->cpu + XENOS_TEST_READBACK / 4, *sample = m->cpu + kSample / 4;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      int inside = x >= 1 && x < 31 && y >= 1 && y < 31, sx = 31 - x, ok;
      uint32_t i = y * 32 + x, observed = sample[xenos_tile_word(x, y)];
      uint32_t expected = inside ? first[xenos_tile_word(sx, y)] : kSampleBackground;
      if (inside && kind == kBilinear) {
        const uint32_t taps[4] = { expected, first[xenos_tile_word(sx + 1, y)], first[xenos_tile_word(sx, y + 1)],
                                   first[xenos_tile_word(sx + 1, y + 1)] };
        /* Weights in 1/64 texel. Programmed: 16 and 48. The hardware uses exactly those in the lower-left of the
           quad's two triangles (below the diagonal) and one step less in the upper-right one. ChatGPT's test
           used 15 and 47 everywhere, with a tolerance of 3, which fails for about a tenth of the seeds. Found
           on 92 seeds, checked on 80 others: largest error 1. */
        int lowerLeft = y > x;
        expected = bilinear(taps, lowerLeft ? 16 : 15, lowerLeft ? 48 : 47);
        ok = maxDelta(observed, expected) <= 2;
      } else {
        ok = observed == expected;
      }
      r->image[i] = observed;
      r->reference[i] = expected;
      r->mask[i] = !ok ? XENOS_PIXEL_WRONG : observed != expected ? XENOS_PIXEL_EITHER : XENOS_PIXEL_OK;
      r->hash = (r->hash ^ observed) * 16777619u;
      if (!ok && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = observed;
        r->expected = expected;
      }
    }
  }
  r->pixels = 2 * XENOS_TEST_PIXELS;
}

/* One pixel of a later pass: the report then shows the last picture. */
static void judge(XenosTestReport *r, int x, int y, uint32_t observed, uint32_t expected, int ok) {
  uint32_t i = y * 32 + x;
  r->image[i] = observed;
  r->reference[i] = expected;
  r->mask[i] = !ok ? XENOS_PIXEL_WRONG : observed != expected ? XENOS_PIXEL_EITHER : XENOS_PIXEL_OK;
  r->hash = (r->hash ^ observed) * 16777619u;
  if (!ok && r->mismatches++ == 0) {
    r->firstX = x;
    r->firstY = y;
    r->observed = observed;
    r->expected = expected;
  }
}

/* Bilinear sample of a 64th-texel coordinate at the programmed weights (XenosController::
   trilinearBilinearSample, which used one 1/64 step less at level 0 and a tolerance of 5: off by up to 4 on
   this console, while the programmed weights are within 1 at both levels, 160 seeds). */
static uint32_t levelSample(const volatile uint32_t *image, uint32_t u, uint32_t v, uint32_t level, uint32_t tailX) {
  uint32_t x, y;
  u = (u >> level) - 32;
  v = (v >> level) - 32;
  x = tailX + (u >> 6);
  y = v >> 6;
  const uint32_t taps[4] = { image[xenos_tile_word(x, y)], image[xenos_tile_word(x + 1, y)],
                             image[xenos_tile_word(x, y + 1)], image[xenos_tile_word(x + 1, y + 1)] };
  return bilinear(taps, u & 63, v & 63);
}

static uint32_t midpoint(uint32_t a, uint32_t b) {
  uint32_t result = 0;
  for (unsigned shift = 0; shift < 32; shift += 8)
    result |= ((((a >> shift) & 0xff) + ((b >> shift) & 0xff) + 1) / 2) << shift;
  return result;
}

/* XenosController::verifyQuadMipmapPass and verifyQuadTrilinearSamples. The mip page is checked exactly; the
   report then shows the second picture. */
static void verifyMip(const XenosTestMemory *m, XenosTestReport *r, int kind) {
  const volatile uint32_t *base = m->cpu + XENOS_TEST_READBACK / 4, *mip = m->cpu + kMip / 4, *sample = m->cpu + kSample / 4;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      int inTail = x >= 16 && y < 16;
      uint32_t expected = inTail ? base[xenos_tile_word(2 * (x - 16), 2 * y)] : kSampleBackground;
      uint32_t observed = mip[xenos_tile_word(x, y)];
      if (observed != expected) judge(r, x, y, observed, expected, 0);
    }
  }
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      uint32_t observed = sample[xenos_tile_word(x, y)], expected = kSampleBackground;
      int ok;
      if (kind == kMipmap) {
        if (x >= 1 && x < 17 && y >= 1 && y < 17)
          expected = mip[xenos_tile_word(16 + (15 - (x - 1)), y - 1)];
        else if (x >= 19 && x < 31 && y >= 19 && y < 31)
          expected = base[xenos_tile_word(x - 19 + 3, y - 19 + 4)];
        ok = observed == expected;
      } else {
        int region = y >= 1 && y < 17 ? (x >= 1 && x < 9 ? 0 : x >= 11 && x < 19 ? 1 : x >= 21 && x < 29 ? 2 : -1) : -1;
        if (region < 0) {
          ok = observed == expected;
        } else {
          uint32_t u = (5 + x - kTrilinearX[region]) * 64 + 48, v = (6 + y - 1) * 64 + 80;
          int px = x - kTrilinearX[region];
          uint32_t observed0 = sample[xenos_tile_word(kTrilinearX[0] + px, y)];
          uint32_t observed1 = sample[xenos_tile_word(kTrilinearX[2] + px, y)];
          expected = region == 0 ? levelSample(base, u, v, 0, 0) : region == 2 ? levelSample(mip, u, v, 1, 16)
                                                                            : midpoint(observed0, observed1);
          ok = maxDelta(observed, expected) <= 2;
        }
      }
      judge(r, x, y, observed, expected, ok);
    }
  }
  r->pixels = 3 * XENOS_TEST_PIXELS;
}

static int anisoCovers(int x, int y, int left) {
  int along;
  if (x < left || x >= left + kAnisoWidth) return 0;
  along = kAnisoSlope * (2 * (y - kAnisoTop) + 1) - (2 * (x - left) + 1);
  return along > 0 && along < 2 * kAnisoSlope * kAnisoHeight;
}

/* XenosController::verifyQuadAnisotropicPass: without anisotropy the tilted quad is grey; with 16 to 1 the
   stripes stay apart. */
static void verifyAniso(const XenosTestMemory *m, XenosTestReport *r) {
  const volatile uint32_t *sample = m->cpu + kSample / 4;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      uint32_t observed = sample[xenos_tile_word(x, y)], expected = kSampleBackground;
      int ok = observed == expected;
      if (anisoCovers(x, y, kAnisoLeft[0])) {
        expected = kAnisoTag | (128u << 16);
        ok = maxDelta(observed, expected) <= 2;
      } else if (anisoCovers(x, y, kAnisoLeft[1])) {
        int light = (kAnisoU + x - kAnisoLeft[1]) & 1;
        uint32_t red = (observed >> 16) & 0xff;
        expected = kAnisoTag | ((light ? 240u : 16u) << 16);
        ok = maxDelta(observed & 0xff00ffffu, kAnisoTag) <= 2 && (light ? red >= 160 : red <= 96);
      }
      judge(r, x, y, observed, expected, ok);
    }
  }
  r->pixels = 2 * XENOS_TEST_PIXELS;
}

static int verify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int kind) {
  uint32_t back[768], front[768];
  makeTexels(back, seed);
  makeTexels(front, seed ^ 0x9e3779b9u);
  r->pixels = XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      int translucent;
      uint32_t i = y * 32 + x, expected = reference(back, front, kind, x, y, &translucent);
      uint32_t observed = m->cpu[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)];
      int ok = translucent ? maxDelta(observed, expected) <= 1 : observed == expected;
      r->image[i] = observed;
      r->reference[i] = expected;
      r->mask[i] = ok ? (translucent && observed != expected ? XENOS_PIXEL_EITHER : XENOS_PIXEL_OK) : XENOS_PIXEL_WRONG;
      r->hash = (r->hash ^ observed) * 16777619u;
      if (!ok && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = observed;
        r->expected = expected;
      }
    }
  }
  if (usesSecondPass(kind)) verifySecond(m, r, kind);
  if (usesMipPass(kind)) verifyMip(m, r, kind);
  if (kind == kAniso) verifyAniso(m, r);
  return r->mismatches == 0;
}

#define STAGED(id, kind) \
  uint32_t xenos_build_##id(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, kind); } \
  int xenos_verify_##id(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kind); }
STAGED(Blend, kBlend)
STAGED(Scissor, kScissor)
STAGED(Stencil, kStencil)
STAGED(ScissorStencil, kScissorStencil)
STAGED(Depth, kDepth)
STAGED(RenderTexture, kRenderTexture)
STAGED(Bilinear, kBilinear)
STAGED(Mipmap, kMipmap)
STAGED(Trilinear, kTrilinear)
STAGED(Aniso, kAniso)

const XenosTest xenos_staged_tests[] = {
  { "blend", "Batched rendering", "Blending, batched", "gpu-quad-batch-blend", xenos_build_Blend, xenos_verify_Blend },
  { "quadscissor", "Batched rendering", "Scissor", "gpu-quad-batch-scissor", xenos_build_Scissor, xenos_verify_Scissor },
  { "stencil", "Batched rendering", "Stencil", "gpu-quad-batch-stencil", xenos_build_Stencil, xenos_verify_Stencil },
  { "scissorstencil", "Batched rendering", "Scissor and stencil", "gpu-quad-batch-scissor-stencil", xenos_build_ScissorStencil,
    xenos_verify_ScissorStencil },
  { "depth", "Batched rendering", "Depth with clipping", "gpu-quad-batch-depth", xenos_build_Depth, xenos_verify_Depth },
  { "rendertexture", "Batched rendering", "Two-pass render to texture", "gpu-quad-batch-render-texture",
    xenos_build_RenderTexture, xenos_verify_RenderTexture },
  { "bilinear", "Filtering", "Bilinear", "gpu-quad-batch-bilinear", xenos_build_Bilinear, xenos_verify_Bilinear },
  { "mipmap", "Filtering", "Mip levels 0 and 1", "gpu-quad-batch-mipmap", xenos_build_Mipmap, xenos_verify_Mipmap },
  { "trilinear", "Filtering", "Trilinear", "gpu-quad-batch-trilinear", xenos_build_Trilinear, xenos_verify_Trilinear },
  { "anisotropic", "Filtering", "Anisotropic", "gpu-quad-batch-anisotropic", xenos_build_Aniso, xenos_verify_Aniso },
  /* xenos_vertex_tests.c */
  { "vertexcolor", "3D basics", "Vertex-colour triangle", "gpu-color-triangle", xenos_build_VertexColor,
    xenos_verify_VertexColor },
  { "depthtriangles", "Composition", "Depth", "gpu-depth-triangles", xenos_build_DepthTriangles,
    xenos_verify_DepthTriangles },
  { "alphatriangles", "Composition", "Alpha blending", "gpu-alpha-blend", xenos_build_AlphaTriangles,
    xenos_verify_AlphaTriangles },
  { "texturepass", "Composition", "Render to texture", "gpu-render-texture", xenos_build_TexturePass,
    xenos_verify_TexturePass },
  { "overlap", "Composition", "Overlapping textures", "gpu-texture-composite", xenos_build_Overlap, xenos_verify_Overlap },
  /* xenos_quad_tests.c */
  { "appquad", "App submission", "Textured quad", "gpu-user-quad", xenos_build_AppQuad, xenos_verify_AppQuad },
  { "appupload", "App submission", "Texture upload", "gpu-quad-upload", xenos_build_AppUpload, xenos_verify_AppUpload },
  { "appgeometry", "App submission", "Vertex and UV upload", "gpu-quad-geometry", xenos_build_AppGeometry,
    xenos_verify_AppGeometry },
  { "approtate", "App submission", "Rotation", "gpu-quad-rotate", xenos_build_AppRotate, xenos_verify_AppRotate },
  { "appbatch", "App submission", "Two quads in one submission", "gpu-quad-batch", xenos_build_AppBatch,
    xenos_verify_AppBatch },
  { "moving", "Presentation", "Moving texture", "gpu-moving-composite", xenos_build_Moving, xenos_verify_Moving },
  /* Needs XenosGPU with checked index buffers (b4ce3dfc or later). */
  { "indexedquad", "Composition", "Indexed quad", "gpu-indexed-quad", xenos_build_Indexed, xenos_verify_Indexed },
  /* 2D tests, not run on hardware as tests yet (the operations have: xenos-test 2d). */
  { "copy", "2D", "Copy", "gpu-fb-blit-surface", xenos_build_Copy2D, xenos_verify_Copy2D },
  { "scroll", "2D", "Overlapping copy (scroll)", "gpu-window-batched-overlap", xenos_build_Scroll2D, xenos_verify_Scroll2D },
};
const uint32_t xenos_staged_test_count = sizeof(xenos_staged_tests) / sizeof(xenos_staged_tests[0]);
