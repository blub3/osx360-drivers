/*
 * xenos_2d.c
 * libxenos: 2D operations. See xenos_2d.h.
 */

#include "xenos_2d.h"
#include "xenos_sample.h"
#include "xenos_warp.h"
#include <math.h>
#include <stddef.h>
#include "xenos_2d_probe.h"
#include "xenos_shader.h"
#include "xenos_bands.h"
#include "xenos_edram.h"
#include "xenos_state.h"
#include "xenos_vertex_tests.h"

enum { kBlock = 32 };

static uint32_t roundUp(uint32_t value, uint32_t unit) {
  return (value + unit - 1) / unit * unit;
}

static uint32_t roundDown(uint32_t value, uint32_t unit) {
  return value / unit * unit;
}

uint32_t xenos_2d_surface_init(Xenos2DSurface *s, uint32_t gpu, uint32_t width, uint32_t height) {
  if (width == 0 || height == 0 || width > XENOS_BANDS_MAX_SIDE || height > XENOS_BANDS_MAX_SIDE) return 0;
  s->gpu = gpu;
  s->width = width;
  s->height = height;
  s->pitch = roundUp(width, kBlock);
  s->rows = roundUp(height, kBlock);
  s->format = XENOS_2D_TILED;
  return s->pitch * s->rows * 4;
}

uint32_t xenos_2d_pixel_bytes(Xenos2DFormat format) {
  return format == XENOS_2D_RGB565 || format == XENOS_2D_XRGB1555 ? 2 : 4;
}

static int tiledFormat(Xenos2DFormat format) {
  return format == XENOS_2D_TILED || format == XENOS_2D_SCANOUT;
}

uint32_t xenos_2d_linear_init(Xenos2DSurface *s, uint32_t gpu, uint32_t width, uint32_t height, uint32_t pitch, Xenos2DFormat format) {
  if (width == 0 || height == 0 || width > XENOS_BANDS_MAX_SIDE || height > XENOS_BANDS_MAX_SIDE) return 0;
  if (pitch < width || pitch * xenos_2d_pixel_bytes(format) % 256 || pitch > 511 * kBlock ||
      format < XENOS_2D_ARGB || format > XENOS_2D_XRGB1555) return 0;
  s->gpu = gpu;
  s->width = width;
  s->height = height;
  s->pitch = pitch;
  s->rows = height;
  s->format = format;
  return pitch * roundUp(height, kBlock) * xenos_2d_pixel_bytes(format);
}

static uint32_t widen(uint32_t v, uint32_t max) {
  return (v * 255 + max / 2) / max;
}

uint32_t xenos_2d_linear_pixel(const Xenos2DSurface *s, const uint32_t *words, uint32_t x, uint32_t y) {
  uint32_t at = y * s->pitch + x, v;
  if (s->format == XENOS_2D_ARGB) return words[at];
  if (s->format == XENOS_2D_BGRA) {
    v = words[at];
    return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24);
  }
  v = (at & 1 ? words[at / 2] : words[at / 2] >> 16) & 0xffff;
  if (s->format == XENOS_2D_RGB565)
    return 0xff000000u | widen(v >> 11, 31) << 16 | widen((v >> 5) & 63, 63) << 8 | widen(v & 31, 31);
  return 0xff000000u | widen((v >> 10) & 31, 31) << 16 | widen((v >> 5) & 31, 31) << 8 | widen(v & 31, 31);
}

uint32_t xenos_2d_word(const Xenos2DSurface *s, uint32_t x, uint32_t y) {
  return ((y / kBlock) * (s->pitch / kBlock) + x / kBlock) * 1024 + xenos_tile_word(x % kBlock, y % kBlock);
}

static int inside(const Xenos2DSurface *s, const Xenos2DRect *r) {
  return r->left < r->right && r->top < r->bottom && r->right <= s->width && r->bottom <= s->height;
}

/* Rows of blocks a chunk may span (the full width from x = 0 to the right edge, colour only). */
static uint32_t chunkRows(const Xenos2DOp *op) {
  uint32_t across = roundUp(roundUp(op->rect.right, XENOS_RESOLVE_ALIGN), XENOS_EDRAM_TILE_WIDTH) / XENOS_EDRAM_TILE_WIDTH;
  return roundDown(XENOS_EDRAM_TILES / across * XENOS_EDRAM_TILE_HEIGHT, kBlock);
}

/* r12: a warp is drawn kWarpRows rows at a time, each row as at most two rectangles one pixel high (one per triangle), six
   vertices each: kWarpSegments fit into the chunk's scratch (UVs at kWarpUVs, 48 bytes a segment; positions at kWarpPositions,
   72 bytes a segment; the load quad at 0 and the resolve rectangle at kWarpResolve). r19: 16 rows in 4 KiB (was 3 in 1 KiB);
   16 rows lie within two blocks of kBlock rows, which the chunk's area (chunkRows at least 2 * kBlock) holds. */
enum { kWarpRows = 16, kWarpSegments = 2 * kWarpRows, kWarpResolve = 96, kWarpUVs = 192, kWarpPositions = 1792 };
typedef char kWarpScratchFits[(kWarpUVs + 48 * kWarpSegments <= kWarpPositions &&
                               kWarpPositions + 72 * kWarpSegments <= XENOS_2D_SCRATCH_CHUNK && kWarpRows <= kBlock) ? 1 : -1];

/* The rows [top, bottom) of the rectangle in chunk n, from the top. */
static void chunkSpan(const Xenos2DOp *op, uint32_t n, uint32_t *top, uint32_t *bottom) {
  uint32_t rows = chunkRows(op), first = roundDown(op->rect.top, kBlock) + n * rows;
  if (op->warp) {
    *top = op->rect.top + n * kWarpRows;
    *bottom = *top + kWarpRows < op->rect.bottom ? *top + kWarpRows : op->rect.bottom;
    return;
  }
  *top = first > op->rect.top ? first : op->rect.top;
  *bottom = first + rows < op->rect.bottom ? first + rows : op->rect.bottom;
}

int xenos_2d_allow_fade = 0;
int xenos_2d_shader_filter = 0;

/* C3: the copy is filtered by the filter shader. */
static int shaderFiltered(const Xenos2DOp *op) {
  return op->kind == XENOS_2D_COPY && op->scaled && op->linear && xenos_2d_shader_filter;
}

uint32_t xenos_2d_chunks(const Xenos2DOp *op) {
  uint32_t count;
  if (op->alphaTest && (op->fade || (op->kind == XENOS_2D_COPY && xenos_2d_pixel_bytes(op->src.format) != 4))) return 0;
  if (shaderFiltered(op) && op->mode == XENOS_2D_STRAIGHT) return 0;
  if (op->fade && (!xenos_2d_allow_fade || op->kind != XENOS_2D_COPY || op->mode == XENOS_2D_STRAIGHT || op->fade > 255)) return 0;
  if (!tiledFormat(op->dst.format) || op->dst.pitch % kBlock || !inside(&op->dst, &op->rect)) return 0;
  if (op->kind == XENOS_2D_COPY) {
    const Xenos2DRect source = { op->srcX, op->srcY, op->srcX + (op->rect.right - op->rect.left),
                                 op->srcY + (op->rect.bottom - op->rect.top) };
    if ((unsigned)op->src.format > XENOS_2D_SCANOUT || op->src.pitch % kBlock) return 0;
    if (op->scaled) {                    /* C2: the samples are clamped to src; its size and the mapping must be sane */
      if (op->src.width == 0 || op->src.height == 0 || op->src.width > op->src.pitch || (op->alphaTest && op->fade) ||
          !(op->ds > -65536 && op->ds < 65536 && op->dt > -65536 && op->dt < 65536 && op->s0 > -65536 && op->s0 < 65536 && op->t0 > -65536 && op->t0 < 65536))
        return 0;
    } else if (!inside(&op->src, &source)) {
      return 0;
    }
    /* A 16-bit source has no alpha of its own. */
    if (xenos_2d_pixel_bytes(op->src.format) == 2 && op->mode != XENOS_2D_REPLACE) return 0;
  }
  if (chunkRows(op) == 0) return 0;
  if (op->warp) {                        /* r12: through the filter shader only; three rows may straddle two blocks of rows */
    if (!shaderFiltered(op) || op->warpHeight == 0 || chunkRows(op) < 2 * kBlock) return 0;
    for (unsigned i = 0; i < 4; i++)
      if (!(fabsf(op->wx[i]) < 65536 && fabsf(op->wy[i]) < 65536 && fabsf(op->ws[i]) < 65536 && fabsf(op->wt[i]) < 65536)) return 0;
    count = (op->rect.bottom - op->rect.top + kWarpRows - 1) / kWarpRows;
    return count <= XENOS_2D_MAX_CHUNKS ? count : 0;
  }
  count = roundUp(op->rect.bottom - roundDown(op->rect.top, kBlock), chunkRows(op)) / chunkRows(op);
  return count <= XENOS_2D_MAX_CHUNKS ? count : 0;
}

static uint32_t powerOfTwo(uint32_t v) {
  uint32_t p = 1;
  while (p < v) p <<= 1;
  return p;
}

static void putFloat(const Xenos2DScratch *scratch, uint32_t at, float value) {
  scratch->cpu[at / 4] = xenos_float(value);
}

/* Segment n of a warp's chunk: pixels [left, right) of row y of triangle tri, as two triangles of six vertices, the UVs (in
   src's texels, for the filter shader) from the triangle's planes at the rectangle's corners. */
static void putWarpSegment(const Xenos2DScratch *scratch, uint32_t at, uint32_t n, const Xenos2DOp *op, uint32_t tri,
                           uint32_t left, uint32_t right, uint32_t y, uint32_t base, float viewWidth, float viewHeight) {
  const uint32_t xs[6] = { left, right, left, right, right, left }, ys[6] = { y, y, y + 1, y, y + 1, y + 1 };
  WarpTriangle w;
  double ps[3], pt[3];
  warpTriangle(op, tri, &w);
  warpPlanes(op, tri, &w, ps, pt);
  for (uint32_t i = 0; i < 6; i++) {
    const uint32_t v = 6 * n + i;
    const double gx = warpX(op, (double)xs[i]), gy = warpY(op, (double)ys[i]);
    putFloat(scratch, at + kWarpPositions + 12 * v, 2.0f * (float)xs[i] / viewWidth - 1.0f);
    putFloat(scratch, at + kWarpPositions + 12 * v + 4, 1.0f - 2.0f * (float)(ys[i] - base) / viewHeight);
    putFloat(scratch, at + kWarpPositions + 12 * v + 8, 0);
    putFloat(scratch, at + kWarpUVs + 8 * v, (float)(ps[0] * gx + ps[1] * gy + ps[2] - (double)op->warpS));
    putFloat(scratch, at + kWarpUVs + 8 * v + 4, (float)(pt[0] * gx + pt[1] * gy + pt[2] - (double)op->warpT));
  }
}

/* A quad: triangle strip of four, positions (clip space, 12 bytes each) at 0 and UVs (8 bytes each) at 64. */
static void putQuad(const Xenos2DScratch *scratch, uint32_t at, float left, float top, float right, float bottom,
                    float viewWidth, float viewHeight, float u0, float v0, float u1, float v1) {
  const float xs[4] = { left, right, left, right }, ys[4] = { bottom, bottom, top, top };
  const float us[4] = { u0, u1, u0, u1 }, vs[4] = { v1, v1, v0, v0 };
  for (uint32_t i = 0; i < 4; i++) {
    putFloat(scratch, at + 12 * i, 2.0f * xs[i] / viewWidth - 1.0f);
    putFloat(scratch, at + 12 * i + 4, 1.0f - 2.0f * ys[i] / viewHeight);
    putFloat(scratch, at + 12 * i + 8, 0);
    putFloat(scratch, at + 64 + 8 * i, us[i]);
    putFloat(scratch, at + 64 + 8 * i + 4, vs[i]);
  }
}

/* Two triangles with a colour in each vertex (32 bytes). */
static void putColorQuad(const Xenos2DScratch *scratch, uint32_t at, float left, float top, float right, float bottom,
                         float viewWidth, float viewHeight, uint32_t argb) {
  const float xs[6] = { left, right, left, right, right, left }, ys[6] = { top, top, bottom, top, bottom, bottom };
  for (uint32_t i = 0; i < 6; i++, at += 32) {
    putFloat(scratch, at, 2.0f * xs[i] / viewWidth - 1.0f);
    putFloat(scratch, at + 4, 1.0f - 2.0f * ys[i] / viewHeight);
    putFloat(scratch, at + 8, 0);
    putFloat(scratch, at + 12, 1.0f);
    for (uint32_t c = 0; c < 3; c++) putFloat(scratch, at + 16 + 4 * c, ((argb >> (16 - 8 * c)) & 0xff) / 255.0f);
    putFloat(scratch, at + 28, (argb >> 24) / 255.0f);
  }
}

/* A surface as a point sampled texture (XenosController::setGpuTexture), with its padding: the size is the
   pitch and the whole blocks, so that blocks at the edge keep what is in memory. */
static void texture(XenosCmd *cmd, const Xenos2DSurface *s, const Xenos2DOp *scaled, int pointOnly) {
  /* Format code, byte order and channel order of each format, as measured on the hardware (step 2.5 part 2). The rows of a
     linear source are not padded, but the pitch is a multiple of 32. */
  static const struct { uint32_t format, endian, swizzle; } layout[] = {
    { 6, 0, (1 << 1) | (2 << 4) | (3 << 7) | (0 << 10) }, { 6, 0, (1 << 1) | (2 << 4) | (3 << 7) | (0 << 10) },
    { 6, 0, (2 << 1) | (1 << 4) | (0 << 7) | (3 << 10) }, { 4, 1, (2 << 1) | (1 << 4) | (0 << 7) | (5 << 10) },
    { 3, 1, (2 << 1) | (1 << 4) | (0 << 7) | (5 << 10) },
    { 6, 2, (1 << 1) | (2 << 4) | (3 << 7) | (0 << 10) } };
  const uint32_t tiled = tiledFormat(s->format);
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(cmd, 0x00010000);
  if (scaled) {
    /* C2: the sampler sees just width x height and clamps to its last texel (clamp mode 2 in x and y); bilinear (1) or point
       filtering for magnification and minification */
    const uint32_t filter = scaled->linear && !pointOnly ? 1u : 0u;
    xenos_put(cmd, (tiled << 31) | ((s->pitch >> 5) << 22) | (2u << 10) | (2u << 13));
    xenos_put(cmd, s->gpu | layout[s->format].format | (layout[s->format].endian << 6));
    xenos_put(cmd, ((s->height - 1) << 13) | (s->width - 1));
    xenos_put(cmd, layout[s->format].swizzle | (filter << 19) | (filter << 21));
  } else {
    xenos_put(cmd, (tiled << 31) | ((s->pitch >> 5) << 22));
    xenos_put(cmd, s->gpu | layout[s->format].format | (layout[s->format].endian << 6));
    xenos_put(cmd, ((s->rows - 1) << 13) | (s->pitch - 1));
    xenos_put(cmd, layout[s->format].swizzle);
  }
  xenos_put(cmd, 0);
  xenos_put(cmd, 0x00000200);
}

static void texturePixelShader(XenosCmd *cmd) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_texture_pixel_shader(cmd, 1);
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

/* The texture times a constant. The way that works on the Xbox (xenos-test probe2d 7 and 9, 2026-12-01): SQ_PS_CONST
   0x000FF100 and a whole group of 16 constants from 256. One constant at 288 with XenosGPU's 0x000E0120 hung the GPU (probe 2). */
static void fadedPixelShader(XenosCmd *cmd, uint32_t fade) {
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_shader_load(cmd, &xenos_shader_faded_ps);
  xenos_const(cmd, 0x2308, 0x000FF100);
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * 16);
  xenos_put(cmd, 256 * 4);
  for (int i = 0; i < 4 * 16; i++) xenos_put(cmd, xenos_float((255 - fade) / 255.0f));
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

/* C3: the filter shader (xenos_shader.h) with its constants, uploaded the way the faded shader's are (a whole group of 16
   from 256); the program needs 7 pixel shader registers. */
static void filterPixelShader(XenosCmd *cmd, const Xenos2DOp *op) {
  const float W = 1.0f / (float)op->src.width, H = 1.0f / (float)op->src.height, f = (float)(255 - op->fade) / 255.0f;
  const float c[16] = { -0.5f, -0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 1.5f, 1.5f, W, H, W, H, f, f, f, f };
  xenos_type3(cmd, XENOS_OP_INVALIDATE_STATE, 1);
  xenos_put(cmd, 0x00000200);
  xenos_shader_load(cmd, xenos_shader_filter_ps(op->fade != 0));
  xenos_shader_program(cmd, XENOS_PROGRAM_FILTER);
  xenos_const(cmd, 0x2308, 0x000FF100);
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 4 * 16);
  xenos_put(cmd, 256 * 4);
  for (int i = 0; i < 4 * 16; i++) xenos_put(cmd, xenos_float(i < 16 ? c[i] : 0.0f));
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

/* Draws the quad at scratch offset at from the texture. */
static void drawTextured(XenosCmd *cmd, const Xenos2DScratch *scratch, uint32_t at) {
  xenos_vertices(cmd, scratch->gpu + at, 48, scratch->gpu + at + 64, 32);
  xenos_draw(cmd, XENOS_PRIM_TRISTRIP, 4);
  xenos_wait_idle(cmd);
}

int xenos_2d_record(XenosCmd *cmd, const Xenos2DOp *op, uint32_t chunk, const Xenos2DScratch *scratch) {
  uint32_t total = xenos_2d_chunks(op), top, bottom, base, n = chunk;
  if (chunk >= total) return 0;
  /* Moving down within one surface: from the bottom, so that rows are read before they are overwritten. */
  if (op->kind == XENOS_2D_COPY && op->src.gpu == op->dst.gpu && op->rect.top > op->srcY) n = total - 1 - chunk;
  chunkSpan(op, n, &top, &bottom);
  base = roundDown(top, kBlock);
  uint32_t areaLeft = roundDown(op->rect.left, XENOS_RESOLVE_ALIGN), areaRight = roundUp(op->rect.right, XENOS_RESOLVE_ALIGN);
  uint32_t areaTop = roundDown(top, XENOS_RESOLVE_ALIGN), areaBottom = roundUp(bottom, XENOS_RESOLVE_ALIGN);
  uint32_t viewWidth = areaRight, viewHeight = roundUp(areaBottom - base, kBlock);
  uint32_t at = chunk * XENOS_2D_SCRATCH_CHUNK, edramPitch = roundUp(viewWidth, XENOS_EDRAM_TILE_WIDTH);
  float left = (float)op->rect.left, right = (float)op->rect.right, yTop = (float)(top - base), yBottom = (float)(bottom - base);
  /* The viewport (the clip space) a power of two wide and high, larger than the view if need be: then 2x/w - 1 is exact in
     float for every whole x, and so is the GPU's way back, which cuts down to 1/16 pixel (c3b's second run: 144 of 160 rows
     came out 1/16 short). The scissor stays the view. */
  uint32_t clipWidth = powerOfTwo(viewWidth), clipHeight = powerOfTwo(viewHeight);
  float w = (float)clipWidth, h = (float)clipHeight;
  int opaque = op->mode == XENOS_2D_REPLACE && !op->alphaTest;
  const int filtered = shaderFiltered(op);
  int load = !opaque || areaLeft != op->rect.left || areaRight != op->rect.right || areaTop != top || areaBottom != bottom;
  const uint32_t resolveAt = op->warp ? kWarpResolve : 384;
  uint32_t segments = 0;
  XenosState base2, state;

  /* Scratch: 0 load quad, 128 operation, 384 resolve rectangle (positions then UVs at 0x40). */
  if (load)
    putQuad(scratch, at, (float)areaLeft, (float)(areaTop - base), (float)areaRight, (float)(areaBottom - base), w, h,
            (float)areaLeft / op->dst.pitch, (float)areaTop / op->dst.rows, (float)areaRight / op->dst.pitch,
            (float)areaBottom / op->dst.rows);
  if (op->warp) {
    /* r12: the rect's pixels that are not the warp's keep what the destination has */
    load = 1;
    putQuad(scratch, at, (float)areaLeft, (float)(areaTop - base), (float)areaRight, (float)(areaBottom - base), w, h,
            (float)areaLeft / op->dst.pitch, (float)areaTop / op->dst.rows, (float)areaRight / op->dst.pitch,
            (float)areaBottom / op->dst.rows);
    for (uint32_t y = top; y < bottom; y++)
      for (uint32_t tri = 0; tri < 2; tri++) {
        uint32_t l, r;
        if (segments < kWarpSegments && xenos_warp_span(op, tri, y, &l, &r))
          putWarpSegment(scratch, at, segments++, op, tri, l, r, y, base, w, h);
      }
  } else if (op->kind == XENOS_2D_FILL) {
    putColorQuad(scratch, at + 128, left, yTop, right, yBottom, w, h, op->color);
  } else {
    float u0 = (float)op->srcX / op->src.pitch, u1 = (float)(op->srcX + op->rect.right - op->rect.left) / op->src.pitch;
    float v0 = (float)(op->srcY + top - op->rect.top) / op->src.rows;
    float v1 = (float)(op->srcY + bottom - op->rect.top) / op->src.rows;
    if (op->scaled) {                    /* C2: the mapping at the quad's edges, over the sampler's width x height */
      const float W = filtered ? 1.0f : (float)op->src.width, H = filtered ? 1.0f : (float)op->src.height;   /* C3: in texels */
      u0 = op->s0 / W;
      u1 = (op->s0 + op->ds * (float)(op->rect.right - op->rect.left)) / W;
      v0 = (op->t0 + op->dt * (float)(top - op->rect.top)) / H;
      v1 = (op->t0 + op->dt * (float)(bottom - op->rect.top)) / H;
    }
    putQuad(scratch, at + 128, left, yTop, right, yBottom, w, h, u0, v0, u1, v1);
  }
  {
    const float xs[3] = { (float)areaLeft, (float)areaRight, (float)areaLeft }, ys[3] = { (float)(areaBottom - base), (float)(areaBottom - base), (float)(areaTop - base) };
    for (uint32_t i = 0; i < 3; i++) {
      putFloat(scratch, at + resolveAt + 12 * i, 2.0f * xs[i] / w - 1.0f);
      putFloat(scratch, at + resolveAt + 12 * i + 4, 1.0f - 2.0f * ys[i] / h);
      putFloat(scratch, at + resolveAt + 12 * i + 8, 0);
    }
    for (uint32_t i = 0; i < 8; i++) putFloat(scratch, at + resolveAt + 0x40 + 4 * i, 0);
  }

  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, scratch->gpu + at, XENOS_2D_SCRATCH_CHUNK, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, op->dst.gpu, op->dst.pitch * op->dst.rows * 4, xenos_texture_sync_actions);
  if (op->kind == XENOS_2D_COPY)
    xenos_sync_memory(cmd, op->src.gpu, op->src.pitch * roundUp(op->src.rows, kBlock) * xenos_2d_pixel_bytes(op->src.format),
                      xenos_texture_sync_actions);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, edramPitch);
  xenos_put(cmd, 0);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_viewport(cmd, clipWidth, clipHeight);
  xenos_scissors(cmd, viewWidth, viewHeight);
  xenos_state_default(&base2, viewWidth, viewHeight);
  xenos_state_emit(cmd, &base2);
  /* The destination blocks, whole. */
  if (load) {
    texturePixelShader(cmd);
    texture(cmd, &op->dst, NULL, 0);
    drawTextured(cmd, scratch, at);
  }
  /* The operation, clipped to the rectangle. */
  state = base2;
  if (op->mode == XENOS_2D_STRAIGHT) {
    xenos_state_source_over(&state);
  } else if (op->mode == XENOS_2D_PREMULTIPLIED) {
    xenos_state_source_over(&state);
    state.colorSrc = XENOS_BLEND_ONE;
  }
  state.scissorLeft = (uint16_t)op->rect.left;
  state.scissorTop = (uint16_t)(top - base);
  state.scissorRight = (uint16_t)op->rect.right;
  state.scissorBottom = (uint16_t)(bottom - base);
  state.alphaTest = op->alphaTest != 0;
  xenos_state_emit_changes(cmd, &state, &base2);
  if (op->kind == XENOS_2D_FILL) {
    xenos_vertex_color_shaders(cmd);
    xenos_vertices(cmd, scratch->gpu + at + 128, 192, scratch->gpu + at + 384 + 0x40, 32);
    xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
    xenos_wait_idle(cmd);
  } else if (op->warp) {
    filterPixelShader(cmd, op);
    texture(cmd, &op->src, op, 1);
    if (segments) {
      xenos_vertices(cmd, scratch->gpu + at + kWarpPositions, 72 * segments, scratch->gpu + at + kWarpUVs, 48 * segments);
      xenos_draw(cmd, XENOS_PRIM_TRILIST, 6 * segments);
      xenos_wait_idle(cmd);
    }
    xenos_const(cmd, 0x2308, 0x000E0120);    /* as XenosGPU sets it */
  } else {
    if (xenos_2d_probe) xenos_2d_probe_shader(cmd, xenos_2d_probe);
    else if (filtered) filterPixelShader(cmd, op);
    else if (op->fade) fadedPixelShader(cmd, op->fade);
    else texturePixelShader(cmd);
    texture(cmd, &op->src, op->scaled ? op : NULL, filtered);
    drawTextured(cmd, scratch, at + 128);
    if (op->fade || filtered) xenos_const(cmd, 0x2308, 0x000E0120);    /* as XenosGPU sets it */
    if (xenos_2d_probe) xenos_2d_probe_end(cmd, xenos_2d_probe);
  }
  xenos_state_emit_changes(cmd, &base2, &state);
  /* Resolve the touched blocks into the surface. */
  xenos_display_shaders(cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_scissors(cmd, viewWidth, viewHeight);
  xenos_vertices(cmd, scratch->gpu + at + resolveAt, 36, scratch->gpu + at + resolveAt + 0x40, 32);
  xenos_resolve_target(cmd, op->dst.gpu + base * op->dst.pitch * 4, op->dst.pitch, viewHeight, XENOS_RESOLVE_CONVERT,
                       op->dst.format == XENOS_2D_SCANOUT ? XENOS_RESOLVE_SCANOUT_FORMAT : XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);                                     /* CACHE_FLUSH */
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, op->dst.gpu + base * op->dst.pitch * 4, viewHeight * op->dst.pitch * 4, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
  return 1;
}

uint32_t xenos_2d_sample(const Xenos2DOp *op, const uint32_t *texels, uint32_t row, uint32_t x, uint32_t y) {
  if (op->warp) {                        /* r12: 0 where the warp has no pixel */
    double ws, wt;
    return xenos_warp_covers(op, x, y, &ws, &wt) ? xenos_sample(texels, row, op->src.width, op->src.height, 1, ws, wt) : 0;
  }
  const double s = (double)op->s0 + ((double)x + 0.5 - (double)op->rect.left) * (double)op->ds;
  const double t = (double)op->t0 + ((double)y + 0.5 - (double)op->rect.top) * (double)op->dt;
  return xenos_sample(texels, row, op->src.width, op->src.height, op->linear, s, t);
}

/* Products and sums one at a time, each rounded to a float (no fused multiply-add on the G5 either). */
static float product(float a, float b) {
  volatile float p = a * b;
  return p;
}

void xenos_2d_filter_texels(const uint32_t *texels, uint32_t row, uint32_t width, uint32_t height, float s, float t, float out[4]) {
  /* as the filter shader: x = (s, t) - 1/2, f = frac(x), i = x - f, centres (i + 1/2) / size and (i + 3/2) / size; the sampler
     takes the texel under each (clamped to the edge) */
  const float x = s - 0.5f, y = t - 0.5f, fx = x - floorf(x), fy = y - floorf(y), ix = x - fx, iy = y - fy;
  const float u0 = product(ix + 0.5f, 1.0f / (float)width), u1 = product(ix + 1.5f, 1.0f / (float)width);
  const float v0 = product(iy + 0.5f, 1.0f / (float)height), v1 = product(iy + 1.5f, 1.0f / (float)height);
  const int32_t i0 = xenos_sample_index((double)u0 * width, width), i1 = xenos_sample_index((double)u1 * width, width);
  const int32_t j0 = xenos_sample_index((double)v0 * height, height), j1 = xenos_sample_index((double)v1 * height, height);
  const uint32_t c00 = texels[(uint32_t)j0 * row + (uint32_t)i0], c10 = texels[(uint32_t)j0 * row + (uint32_t)i1];
  const uint32_t c01 = texels[(uint32_t)j1 * row + (uint32_t)i0], c11 = texels[(uint32_t)j1 * row + (uint32_t)i1];
  for (unsigned k = 0; k < 4; k++) {
    const float a = (float)(c00 >> (8 * k) & 255) / 255.0f, b = (float)(c10 >> (8 * k) & 255) / 255.0f;
    const float c = (float)(c01 >> (8 * k) & 255) / 255.0f, d = (float)(c11 >> (8 * k) & 255) / 255.0f;
    const float top = product(b - a, fx) + a, bottom = product(d - c, fx) + c;
    out[k] = product(bottom - top, fy) + top;
  }
}

uint32_t xenos_2d_filtered(const Xenos2DOp *op, const uint32_t *texels, uint32_t row, uint32_t x, uint32_t y, uint32_t destination) {
  float s = (float)((double)op->s0 + ((double)x + 0.5 - (double)op->rect.left) * (double)op->ds);
  float t = (float)((double)op->t0 + ((double)y + 0.5 - (double)op->rect.top) * (double)op->dt);
  float c[4];
  uint32_t result = 0;
  if (op->warp) {                        /* r12: the destination where the warp has no pixel */
    double ws, wt;
    if (!xenos_warp_covers(op, x, y, &ws, &wt)) return destination;
    s = (float)ws;
    t = (float)wt;
  }
  xenos_2d_filter_texels(texels, row, op->src.width, op->src.height, s, t, c);
  if (op->fade)
    for (unsigned k = 0; k < 4; k++) c[k] = product(c[k], (float)(255 - op->fade) / 255.0f);
  if (op->alphaTest && !(c[3] > 0)) return destination;
  for (unsigned k = 0; k < 4; k++) {
    double value = (double)c[k] * 255;
    if (op->mode != XENOS_2D_REPLACE) value += (255 - (double)c[3] * 255) * (destination >> (8 * k) & 255) / 255;
    result |= (uint32_t)(fmax(fmin(value, 255), 0) + 0.5) << (8 * k);
  }
  return result;
}

uint32_t xenos_2d_reference(const Xenos2DOp *op, uint32_t source, uint32_t destination) {
  uint32_t s = op->kind == XENOS_2D_FILL ? op->color : source, alpha = s >> 24, result;
  if (op->alphaTest && alpha == 0) return destination;
  if (op->fade) {                                        /* source and alpha times c / 255, one rounding at the end */
    const uint32_t c = 255 - op->fade;
    result = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
      uint32_t a = (s >> shift) & 0xff, d = (destination >> shift) & 0xff, value = (a * c + 127) / 255;
      if (op->mode != XENOS_2D_REPLACE) value = (a * c * 255 + (255 * 255 - c * alpha) * d + 255 * 255 / 2) / (255 * 255);
      result |= (value > 255 ? 255 : value) << shift;
    }
    return result;
  }
  if (op->mode == XENOS_2D_REPLACE) return s;
  result = 0;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    uint32_t a = (s >> shift) & 0xff, d = (destination >> shift) & 0xff, value;
    if (shift == 24 || op->mode == XENOS_2D_PREMULTIPLIED)
      value = a + ((255 - alpha) * d + 127) / 255;
    else
      value = (alpha * a + (255 - alpha) * d + 127) / 255;
    result |= (value > 255 ? 255 : value) << shift;
  }
  return result;
}
