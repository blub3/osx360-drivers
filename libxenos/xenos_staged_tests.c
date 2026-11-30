/*
 * xenos_staged_tests.c
 * libxenos: the batched tests blend, scissor, stencil, scissor with stencil, and depth (ChatGPT's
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
enum { kBlend = 0, kScissor, kStencil, kScissorStencil, kDepth };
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

static int usesScissor(int kind) { return kind == kScissor || kind == kScissorStencil || kind == kDepth; }
static int usesStencil(int kind) { return kind == kStencil || kind == kScissorStencil || kind == kDepth; }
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
    if (kind == kDepth && depthLayer >= 0)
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
  for (uint32_t layer = 0; layer < 2; layer++) {
    makeTexels(rgb, layer == 0 ? seed : seed ^ 0x9e3779b9u);
    for (uint32_t y = 0; y < 32; y++)
      for (uint32_t x = 0; x < 32; x++)
        m->cpu[(kTextures + layer * 0x1000) / 4 + xenos_tile_word(x, y)] = texel(rgb, layer, kind, x, y);
  }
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

static void drawQuad(const XenosTestMemory *m, XenosCmd *cmd, uint32_t slot, uint32_t layer) {
  uint32_t quad = m->gpu + kQuads + slot * kQuadStride;
  xenos_vertices(cmd, quad, 48, quad + kQuadUV, 32);
  tiledTexture(cmd, m->gpu + kTextures + layer * 0x1000);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
}

static void resolveRect(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_vertices(cmd, m->gpu + kRect, 48, m->gpu + kRectUV, 32);
}

static uint32_t build(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int kind) {
  const int stencil = usesStencil(kind), depth = kind == kDepth;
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
  if (second && kind == kDepth && first && x < kSplitX) second = 0;   /* opaque pixel nearer */
  if (second) {
    uint32_t source = texel(front, 1, kind, u1, v1), alpha = source >> 24;
    expected = sourceOver(source, expected);
    *translucent = alpha > 0 && alpha < 255;
  }
  return expected;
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
  return r->mismatches == 0;
}

#define STAGED(id, kind) \
  static uint32_t build##id(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, kind); } \
  static int verify##id(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kind); }
STAGED(Blend, kBlend)
STAGED(Scissor, kScissor)
STAGED(Stencil, kStencil)
STAGED(ScissorStencil, kScissorStencil)
STAGED(Depth, kDepth)

const XenosTest xenos_staged_tests[] = {
  { "blend", "Batched rendering", "Blending, batched", "gpu-quad-batch-blend", buildBlend, verifyBlend },
  { "quadscissor", "Batched rendering", "Scissor", "gpu-quad-batch-scissor", buildScissor, verifyScissor },
  { "stencil", "Batched rendering", "Stencil", "gpu-quad-batch-stencil", buildStencil, verifyStencil },
  { "scissorstencil", "Batched rendering", "Scissor and stencil", "gpu-quad-batch-scissor-stencil", buildScissorStencil,
    verifyScissorStencil },
  { "depth", "Batched rendering", "Depth with clipping", "gpu-quad-batch-depth", buildDepth, verifyDepth },
};
const uint32_t xenos_staged_test_count = sizeof(xenos_staged_tests) / sizeof(xenos_staged_tests[0]);
