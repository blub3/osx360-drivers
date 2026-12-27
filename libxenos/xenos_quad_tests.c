/*
 * xenos_quad_tests.c
 * libxenos: the App submission tests (GPU plan step 2.2), after ChatGPT's gpu-user-quad, gpu-quad-upload,
 * gpu-quad-geometry, gpu-quad-rotate and gpu-quad-batch (32d83c4). Textured quads, opaque, point sampled.
 * The app programs' defaults apply to seed 1 (and 0); other seeds vary the texture, the position, the
 * UVs, the scale, the mirroring, the rotation and the order. The reference inverts each quad at the pixel
 * centre, as ChatGPT's app programs do, so it does not depend on how the geometry was packed.
 *
 * Memory layout (XENOS_TEST_MEMORY): discard 0x0000, readback 0x1000, resolve rectangle 0x2000, quads
 * 0x3000 (256 bytes each, positions then UVs at +128), textures 0x5000 and 0x6000 (tiled 32 x 32).
 */

#include "xenos_quad_tests.h"
#include "xenos_state.h"
#include "xenos_shader.h"

enum { kRect = 0x2000, kRectUV = 0x2040, kQuads = 0x3000, kQuadUV = 128, kTextures = 0x5000 };
enum { kTileColor = 0x7f0, kPitch = 160 };
enum { kAppQuad = 0, kAppUpload, kAppGeometry, kAppRotate, kAppBatch };
static const uint32_t kClearColor = 0xff4cb237u;

/* A quad: bottom-left, bottom-right, top-left, top-right. Positions in quarter pixels, UVs in texels. */
typedef struct { int x[4], y[4], u[4], v[4]; } Quad;
typedef struct { Quad quad; uint32_t rgb[256]; } Layer;
typedef struct { Layer layer[2]; int count; } Scene;

static uint32_t next(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

static uint32_t edram(uint32_t argb) {
  return (argb & 0xff00ff00u) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
}

/* ChatGPT's generateRGB: 768 bytes, row-major 16 x 16 RGB. */
static void makeTexels(uint32_t *rgb, uint32_t seed) {
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t value = 0xff000000u;
    for (int channel = 16; channel >= 0; channel -= 8) {
      seed = seed * 1664525u + 1013904223u;
      value |= (seed >> 24) << channel;
    }
    rgb[i] = value;
  }
}

/* ChatGPT's builtInTexel: texture 0 or 1. */
static void builtInTexels(uint32_t *rgb, uint32_t texture) {
  for (uint32_t y = 0; y < 16; y++)
    for (uint32_t x = 0; x < 16; x++) {
      uint32_t column = (x / 4) & 3, row = (y / 4) & 3;
      uint32_t red = 176 + 12 * column, green = 32 + 20 * row, blue = 24 + 8 * (column ^ row);
      rgb[y * 16 + x] = 0xff000000u | (green << 8) | (texture == 0 ? (red << 16) | blue : (blue << 16) | red);
    }
}

static Quad axisQuad(int x0, int y0, int x1, int y1, int u0, int v0, int u1, int v1) {
  const int xs[4] = { x0, x1, x0, x1 }, ys[4] = { y1, y1, y0, y0 }, us[4] = { u0, u1, u0, u1 }, vs[4] = { v1, v1, v0, v0 };
  Quad q;
  for (int i = 0; i < 4; i++) {
    q.x[i] = 4 * xs[i];
    q.y[i] = 4 * ys[i];
    q.u[i] = us[i];
    q.v[i] = vs[i];
  }
  return q;
}

/* ChatGPT's makeRotation: shape is the top-left corner and the two leg lengths, 45 degrees either way. */
static Quad rotatedQuad(int sx, int sy, int legU, int legV, int u0, int v0, int u1, int v1, int direction) {
  const int ox = 4 * sx + 1, oy = 4 * sy, ux = 4 * legU, uy = direction * ux, vy = 4 * legV, vx = -direction * vy;
  Quad q = { { ox + vx, ox + ux + vx, ox, ox + ux }, { oy + vy, oy + uy + vy, oy, oy + uy },
             { u0, u1, u0, u1 }, { v1, v1, v0, v0 } };
  return q;
}

static int insideTarget(const Quad *q) {
  for (int i = 0; i < 4; i++)
    if (q->x[i] < 0 || q->y[i] < 0 || q->x[i] > 128 || q->y[i] > 128) return 0;
  return 1;
}

static Quad randomAxisQuad(uint32_t *state) {
  const int scaleX = 1 << (next(state) % 3), scaleY = 1 << (next(state) % 3);
  const int uSpan = 3 + (int)(next(state) % 6), vSpan = 3 + (int)(next(state) % 6);   /* at most 8 texels */
  int x0 = (int)(next(state) % (33u - (uint32_t)(uSpan * scaleX))), y0 = (int)(next(state) % (33u - (uint32_t)(vSpan * scaleY)));
  int u0 = (int)(next(state) % (17u - (uint32_t)uSpan)), v0 = (int)(next(state) % (17u - (uint32_t)vSpan));
  int u1 = u0 + uSpan, v1 = v0 + vSpan, flip = (int)(next(state) & 3);
  if (flip & 1) { int t = u0; u0 = u1; u1 = t; }
  if (flip & 2) { int t = v0; v0 = v1; v1 = t; }
  return axisQuad(x0, y0, x0 + uSpan * scaleX, y0 + vSpan * scaleY, u0, v0, u1, v1);
}

static Quad randomRotatedQuad(uint32_t *state) {
  for (int tries = 0; tries < 64; tries++) {
    const int scaleU = 1 << (next(state) % 3), scaleV = 1 << (next(state) % 3);
    const int uSpan = 3 + (int)(next(state) % 4), vSpan = 3 + (int)(next(state) % 4);
    const int legU = uSpan * scaleU, legV = vSpan * scaleV, direction = next(state) & 1 ? 1 : -1;
    if (legU + legV > 31) continue;
    const int u0 = (int)(next(state) % (17u - (uint32_t)uSpan)), v0 = (int)(next(state) % (17u - (uint32_t)vSpan));
    const int flip = (int)(next(state) & 3);
    const int ua = flip & 1 ? u0 + uSpan : u0, ub = flip & 1 ? u0 : u0 + uSpan;
    const int va = flip & 2 ? v0 + vSpan : v0, vb = flip & 2 ? v0 : v0 + vSpan;
    /* Start at the corner so that the whole shape can fit, then move at random. */
    const int minX = direction > 0 ? legV : 0, minY = direction > 0 ? 0 : legU;
    const int sx = minX + (int)(next(state) % (uint32_t)(32 - legU - legV)), sy = minY + (int)(next(state) % (uint32_t)(32 - legU - legV));
    Quad q = rotatedQuad(sx, sy, legU, legV, ua, va, ub, vb, direction);
    if (insideTarget(&q)) return q;
  }
  return rotatedQuad(14, 3, 12, 10, 14, 3, 2, 13, 1);
}

static void makeScene(Scene *scene, uint32_t seed, int kind) {
  uint32_t state = seed ^ 0x5bd1e995u, mode = 0, reverse = 0;
  scene->count = kind == kAppBatch ? 2 : 1;
  if (kind == kAppQuad) {
    builtInTexels(scene->layer[0].rgb, seed <= 1 ? 0 : next(&state) & 1);
    scene->layer[0].quad = axisQuad(4, 4, 20, 20, 0, 0, 16, 16);
    return;
  }
  makeTexels(scene->layer[0].rgb, seed);
  if (kind == kAppUpload) {
    scene->layer[0].quad = axisQuad(4, 4, 20, 20, 0, 0, 16, 16);
  } else if (kind == kAppGeometry) {
    scene->layer[0].quad = seed <= 1 ? axisQuad(5, 7, 29, 19, 14, 2, 2, 14) : randomAxisQuad(&state);
  } else if (kind == kAppRotate) {
    scene->layer[0].quad = seed <= 1 ? rotatedQuad(14, 3, 12, 10, 14, 3, 2, 13, 1) : randomRotatedQuad(&state);
  } else {
    Scene made = { { { { { 0 }, { 0 }, { 0 }, { 0 } }, { 0 } }, { { { 0 }, { 0 }, { 0 }, { 0 } }, { 0 } } }, 2 };
    if (seed > 1) {
      mode = next(&state) % 3;
      reverse = next(&state) & 1;
    }
    made.layer[0].quad = axisQuad(2, 3, 18, 19, 0, 0, 16, 16);
    made.layer[1].quad = axisQuad(11, 9, 29, 29, 12, 2, 3, 12);
    if (mode == 1) {
      made.layer[0].quad = axisQuad(1, 2, 13, 14, 1, 0, 13, 12);
      made.layer[1].quad = axisQuad(18, 17, 30, 29, 13, 2, 1, 14);
    } else if (mode == 2) {
      made.layer[1].quad = rotatedQuad(14, 3, 12, 10, 14, 3, 2, 13, 1);
    }
    if (seed > 1 && mode != 1) {
      made.layer[0].quad = randomAxisQuad(&state);
      made.layer[1].quad = mode == 2 ? randomRotatedQuad(&state) : randomAxisQuad(&state);
    }
    makeTexels(made.layer[0].rgb, seed);
    makeTexels(made.layer[1].rgb, seed ^ 0x9e3779b9u);
    scene->layer[0] = made.layer[reverse ? 1 : 0];
    scene->layer[1] = made.layer[reverse ? 0 : 1];
  }
}

static void putFloat(const XenosTestMemory *m, uint32_t offset, float value) {
  m->cpu[offset / 4] = xenos_float(value);
}

static void writeData(const XenosTestMemory *m, const Scene *scene) {
  static const float quad[] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 }, uv[] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  for (uint32_t i = 0; i < 12; i++) putFloat(m, kRect + 4 * i, quad[i]);
  for (uint32_t i = 0; i < 8; i++) putFloat(m, kRectUV + 4 * i, uv[i]);
  for (int n = 0; n < scene->count; n++) {
    const Quad *q = &scene->layer[n].quad;
    uint32_t at = kQuads + 256 * (uint32_t)n;
    for (uint32_t i = 0; i < 4; i++) {
      putFloat(m, at + 12 * i, (q->x[i] - 64) / 64.0f);
      putFloat(m, at + 12 * i + 4, (64 - q->y[i]) / 64.0f);
      putFloat(m, at + 12 * i + 8, 0);
      putFloat(m, at + kQuadUV + 8 * i, q->u[i] / 32.0f);
      putFloat(m, at + kQuadUV + 8 * i + 4, q->v[i] / 32.0f);
    }
    /* The 16 x 16 texture repeats over the 32 x 32 page. */
    for (uint32_t y = 0; y < 32; y++)
      for (uint32_t x = 0; x < 32; x++)
        m->cpu[(kTextures + 0x1000 * (uint32_t)n) / 4 + xenos_tile_word(x, y)] = scene->layer[n].rgb[(y % 16) * 16 + x % 16];
  }
}

static void resolveRect(const XenosTestMemory *m, XenosCmd *cmd) {
  xenos_vertices(cmd, m->gpu + kRect, 48, m->gpu + kRectUV, 32);
}

static void texturePixelShader(XenosCmd *cmd, int explicit2D) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, explicit2D);
}

/* XenosController::setGpuTexture: tiled 32 x 32, point sampled. */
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

static uint32_t build(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int kind) {
  static Scene scene;
  XenosState base;
  makeScene(&scene, seed, kind);
  writeData(m, &scene);
  xenos_state_default(&base, 32, 32);
  xenos_wait_idle(cmd);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, kPitch);
  xenos_put(cmd, kTileColor);
  xenos_viewport(cmd, 32, 32);
  xenos_scissors(cmd, 32, 32);
  resolveRect(m, cmd);
  xenos_sync_memory(cmd, m->gpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_type0(cmd, XENOS_REG_RB_COLOR_CLEAR, 2);
  xenos_put(cmd, edram(kClearColor));
  xenos_put(cmd, edram(kClearColor));
  xenos_resolve_target(cmd, m->gpu, 32, 32, XENOS_RESOLVE_CONVERT | XENOS_RESOLVE_COLOR_CLEAR, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);

  xenos_sync_memory(cmd, m->gpu + kQuads, kTextures + 0x2000 - kQuads, xenos_texture_sync_actions);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  texturePixelShader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
  xenos_state_emit(cmd, &base);
  for (uint32_t n = 0; n < (uint32_t)scene.count; n++) {
    uint32_t at = m->gpu + kQuads + 256 * n;
    xenos_vertices(cmd, at, 48, at + kQuadUV, 32);
    tiledTexture(cmd, m->gpu + kTextures + 0x1000 * n);
    xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
    xenos_wait_idle(cmd);
  }
  texturePixelShader(cmd, 0);
  resolveRect(m, cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, m->gpu + XENOS_TEST_READBACK, 32, 32, XENOS_RESOLVE_CONVERT, XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_flush_resolve(cmd, m->gpu + XENOS_TEST_READBACK);
  return cmd->overflow ? 0 : cmd->count;
}

/* ---- Reference ---- */

/* The texel a quad shows at a pixel (the corners inverted at the pixel centre), or 0 if it is not covered. */
static int texelAt(const Quad *q, int x, int y, int *u, int *v) {
  const int tlx = q->x[2], tly = q->y[2];
  const int ux = q->x[3] - tlx, uy = q->y[3] - tly, vx = q->x[0] - tlx, vy = q->y[0] - tly;
  const int det = ux * vy - uy * vx, dx = 4 * x + 2 - tlx, dy = 4 * y + 2 - tly;
  const int a = dx * vy - dy * vx, b = ux * dy - uy * dx;
  if (a < 0 || b < 0 || a >= det || b >= det) return 0;
  *u = (q->u[2] * det + a * (q->u[3] - q->u[2])) / det;
  *v = (q->v[2] * det + b * (q->v[0] - q->v[2])) / det;
  return 1;
}

static uint32_t expectedAt(const Scene *scene, int x, int y) {
  uint32_t color = kClearColor;
  for (int n = 0; n < scene->count; n++) {
    int u, v;
    if (texelAt(&scene->layer[n].quad, x, y, &u, &v)) color = scene->layer[n].rgb[v * 16 + u];
  }
  return color;
}

static int verify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int kind) {
  static Scene scene;
  makeScene(&scene, seed, kind);
  r->pixels = XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
      uint32_t i = (uint32_t)(y * 32 + x), expected = expectedAt(&scene, x, y);
      uint32_t observed = m->cpu[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)];
      r->image[i] = observed;
      r->reference[i] = expected;
      r->mask[i] = observed == expected ? XENOS_PIXEL_OK : XENOS_PIXEL_WRONG;
      r->hash = (r->hash ^ observed) * 16777619u;
      if (observed != expected && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = observed;
        r->expected = expected;
      }
    }
  }
  return r->mismatches == 0;
}

#define QUAD_TEST(id, kind) \
  uint32_t xenos_build_##id(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, kind); } \
  int xenos_verify_##id(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, kind); }
QUAD_TEST(AppQuad, kAppQuad)
QUAD_TEST(AppUpload, kAppUpload)
QUAD_TEST(AppGeometry, kAppGeometry)
QUAD_TEST(AppRotate, kAppRotate)
QUAD_TEST(AppBatch, kAppBatch)
