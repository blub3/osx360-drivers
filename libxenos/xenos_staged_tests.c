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
#include "xenos_state.h"
#include "xenos_shader.h"

enum { kRect = 0x2000, kRectUV = 0x2040, kQuads = 0x3000, kQuadStride = 256, kQuadUV = 128, kTextures = 0x5000 };
enum { kBlend = 0, kScissor, kStencil, kScissorStencil, kDepth, kRenderTexture, kBilinear };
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
static int usesDepth(int kind) { return kind >= kDepth; }
static int usesSecondPass(int kind) { return kind >= kRenderTexture; }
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
  for (uint32_t layer = 0; layer < 2; layer++) {
    makeTexels(rgb, layer == 0 ? seed : seed ^ 0x9e3779b9u);
    for (uint32_t y = 0; y < 32; y++)
      for (uint32_t x = 0; x < 32; x++)
        m->cpu[(kTextures + layer * 0x1000) / 4 + xenos_tile_word(x, y)] = texel(rgb, layer, kind, x, y);
  }
}

/* A tiled 32 x 32, 32-bit texture, point sampled (XenosController::setGpuTexture). */
static void tiledTexture(XenosCmd *cmd, uint32_t address, uint32_t filter) {
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  xenos_put(cmd, (1U << 31) | (1U << 22));
  xenos_put(cmd, address | 6);
  xenos_put(cmd, (31U << 13) | 31U);
  xenos_put(cmd, (1 << 1) | (2 << 4) | (3 << 7) | (filter << 19) | (filter << 21));
  xenos_put(cmd, 0);
  xenos_put(cmd, 0x00000200);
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
static void secondPass(const XenosTestMemory *m, XenosCmd *cmd, int kind) {
  uint32_t quad = m->gpu + kQuads + kSampleSlot * kQuadStride;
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
  xenos_vertices(cmd, quad, 48, quad + kQuadUV, 32);
  tiledTexture(cmd, m->gpu + XENOS_TEST_READBACK, kind == kBilinear ? XENOS_FILTER_BILINEAR : XENOS_FILTER_POINT);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 0);
  resolveRect(m, cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, m->gpu + kSample, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_flush_resolve(cmd, m->gpu + kSample);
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
};
const uint32_t xenos_staged_test_count = sizeof(xenos_staged_tests) / sizeof(xenos_staged_tests[0]);
