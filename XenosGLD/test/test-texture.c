/*
 * test-texture: host test of XenosGLD's 2D textures (xenos_texture.c, roadmap G-05 first form), against the GPU model.
 *
 * Part 1, the texels: every format and type taken, every base, random pixels, against a decoder written here again field by
 * field from GL 1.5's tables 3.5, 3.8 to 3.13 and 3.15 (not from the module's generic one). Part 2, the reader and the check on
 * containers made as GLEngine lays them out (run g05r). Part 3, 3,000 frames: a random texture (size 1 to 64, format, base,
 * levels, base and maximum level, LOD limits and bias, wrap modes, filters) and one triangle with random texture coordinates
 * (from 1/8 to 16 texels per pixel), the level and filter chosen by xenos_texture_choose, that level converted and drawn through
 * XenosGPU's command check and the GPU model with G-04's REPLACE shader; every pixel well inside the triangle against GL 2.0's
 * section 3.8.8 computed here per pixel (lambda from the coordinates of the neighbouring pixels, level, wrap, nearest or
 * linear), each channel within 1. Pixels where GL's choice sits on a boundary (a level threshold within 1e-6, a texel edge
 * within 1e-6 plus four steps of a 32-bit float at that coordinate: the model, as the GPU, interpolates in floats) are left out
 * and counted. The refusals are counted by reason and each one checked for its cause.
 *
 * A result of the model is not proof for hardware; the model samples by GL's rule, the hardware's bilinear filter has 6-bit
 * weights (c2b).
 *
 *   gcc -std=c99 -Wall -Wextra -O2 -I XenosGLD/src -I libxenos -I XenosGPU/src -I tools/gpu -o test-texture XenosGLD/test/test-texture.c \
 *     XenosGLD/src/xenos_texture.c XenosGLD/src/xenos_fragment.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c libxenos/xenos_cmd.c \
 *     libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_texture.h"
#include "xenos_fragment.h"
#include "xenos_gld_state.h"
#include "xenos_bands.h"
#include "xenos_band_tests.h"
#include "xenos_edram.h"
#include "xenos_state.h"
#include "xenos_vertex_tests.h"
#include "XenosCommandCheck.h"

static unsigned gChecks, gFailures;
static void expect(int ok, const char *what, uint32_t a, uint32_t b) {
  gChecks++;
  if (!ok) {
    if (gFailures < 25) printf("FAIL: %s (0x%x, 0x%x)\n", what, a, b);
    gFailures++;
  }
}

#include "gpu-model.h"

static uint32_t seedState;
static uint32_t rnd(uint32_t n) { seedState = seedState * 1664525u + 1013904223u; return (seedState >> 8) % n; }
static double unit(void) { return rnd(1u << 20) / (double)(1u << 20); }

/* ---- Part 1: the texels, decoded again here. ---- */
typedef struct { uint32_t format, type, bytes; } Source;
static const Source kSources[] = {
  {0x1906, 0x1401, 1}, {0x1909, 0x1401, 1}, {0x190a, 0x1401, 2}, {0x1907, 0x1401, 3}, {0x1908, 0x1401, 4}, {0x80e1, 0x1401, 4},
  {0x1907, 0x8363, 2}, {0x1907, 0x8364, 2}, {0x1908, 0x8033, 2}, {0x1908, 0x8034, 2}, {0x1908, 0x8035, 4}, {0x1908, 0x8365, 2},
  {0x1908, 0x8366, 2}, {0x1908, 0x8367, 4}, {0x80e1, 0x8033, 2}, {0x80e1, 0x8034, 2}, {0x80e1, 0x8035, 4}, {0x80e1, 0x8365, 2},
  {0x80e1, 0x8366, 2}, {0x80e1, 0x8367, 4}};
enum { kSourceCount = sizeof kSources / sizeof kSources[0] };
static const uint32_t kInternal[XT_BASES] = {0x803c, 0x8040, 0x8045, 0x804b, 0x8051, 0x8058};   /* one internal format per base */

static uint32_t to8(uint32_t v, uint32_t max) { return (uint32_t)floor(v * 255.0 / max + 0.5); }

/* R, G, B, A (0 to 255) of a pixel, by GL's tables for each type. */
static void decode(const Source *src, const uint8_t *p, uint32_t c[4]) {
  const uint32_t h = (uint32_t)p[0] << 8 | p[1], w = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
  uint32_t f[4] = {0, 0, 0, 0};          /* the fields in the format's order */
  c[0] = c[1] = c[2] = 0; c[3] = 255;
  switch (src->type) {
    case 0x1401: f[0] = p[0]; f[1] = p[1]; f[2] = p[2]; f[3] = p[3]; break;
    case 0x8363: f[0] = to8(h >> 11, 31); f[1] = to8(h >> 5 & 63, 63); f[2] = to8(h & 31, 31); break;          /* 5_6_5 */
    case 0x8364: f[0] = to8(h & 31, 31); f[1] = to8(h >> 5 & 63, 63); f[2] = to8(h >> 11, 31); break;          /* 5_6_5_REV */
    case 0x8033: f[0] = (h >> 12) * 17; f[1] = (h >> 8 & 15) * 17; f[2] = (h >> 4 & 15) * 17; f[3] = (h & 15) * 17; break;
    case 0x8365: f[0] = (h & 15) * 17; f[1] = (h >> 4 & 15) * 17; f[2] = (h >> 8 & 15) * 17; f[3] = (h >> 12) * 17; break;
    case 0x8034: f[0] = to8(h >> 11, 31); f[1] = to8(h >> 6 & 31, 31); f[2] = to8(h >> 1 & 31, 31); f[3] = (h & 1) * 255; break;
    case 0x8366: f[0] = to8(h & 31, 31); f[1] = to8(h >> 5 & 31, 31); f[2] = to8(h >> 10 & 31, 31); f[3] = (h >> 15) * 255; break;
    case 0x8035: f[0] = w >> 24; f[1] = w >> 16 & 255; f[2] = w >> 8 & 255; f[3] = w & 255; break;
    case 0x8367: f[0] = w & 255; f[1] = w >> 8 & 255; f[2] = w >> 16 & 255; f[3] = w >> 24; break;
  }
  switch (src->format) {
    case 0x1906: c[3] = f[0]; break;
    case 0x1909: c[0] = f[0]; break;
    case 0x190a: c[0] = f[0]; c[3] = f[1]; break;
    case 0x1907: c[0] = f[0]; c[1] = f[1]; c[2] = f[2]; break;
    case 0x1908: c[0] = f[0]; c[1] = f[1]; c[2] = f[2]; c[3] = f[3]; break;
    case 0x80e1: c[2] = f[0]; c[1] = f[1]; c[0] = f[2]; c[3] = f[3]; break;
  }
}

/* The texel (R, G, B, A) GL's texture holds for a base (table 3.15), packed ARGB. */
static uint32_t texel(const Source *src, int base, const uint8_t *p) {
  uint32_t c[4], r, g, b, a;
  decode(src, p, c);
  switch (base) {
    case XT_ALPHA: r = g = b = 0; a = c[3]; break;
    case XT_LUMINANCE: r = g = b = c[0]; a = 255; break;
    case XT_LUMINANCE_ALPHA: r = g = b = c[0]; a = c[3]; break;
    case XT_INTENSITY: r = g = b = a = c[0]; break;
    case XT_RGB: r = c[0]; g = c[1]; b = c[2]; a = 255; break;
    default: r = c[0]; g = c[1]; b = c[2]; a = c[3]; break;
  }
  return a << 24 | r << 16 | g << 8 | b;
}

static void partTexels(void) {
  seedState = 11;
  for (unsigned i = 0; i < kSourceCount; i++) {
    expect(xenos_texture_pixel_bytes(kSources[i].format, kSources[i].type) == kSources[i].bytes, "pixel bytes", kSources[i].format, kSources[i].type);
    for (int base = 0; base < XT_BASES; base++)
      for (int n = 0; n < 2000; n++) {
        uint8_t p[4];
        for (int k = 0; k < 4; k++) p[k] = (uint8_t)rnd(256);
        if (n < 4) memset(p, n == 0 ? 0 : n == 1 ? 0xFF : n == 2 ? 0x55 : 0xAA, 4);
        const uint32_t want = texel(&kSources[i], base, p), got = xenos_texture_texel(kSources[i].format, kSources[i].type, (XenosTextureBase)base, p);
        expect(want == got, "texel", want, got);
      }
  }
  expect(xenos_texture_pixel_bytes(0x1908, 0x1406) == 0, "float refused", 0, 0);
  expect(xenos_texture_pixel_bytes(0x1907, 0x8033) == 0, "RGB 4444 refused", 0, 0);
  expect(xenos_texture_pixel_bytes(0x1909, 0x8363) == 0, "LUMINANCE 565 refused", 0, 0);
  expect(xenos_texture_base(0x8058) == XT_RGBA && xenos_texture_base(0x804b) == XT_INTENSITY && xenos_texture_base(3) == XT_RGB &&
         xenos_texture_base(0x803c) == XT_ALPHA && xenos_texture_base(0x8045) == XT_LUMINANCE_ALPHA && xenos_texture_base(0x1909) == XT_LUMINANCE &&
         xenos_texture_base(0x8c40) == -1, "bases", 0, 0);
}

/* ---- Part 2: containers as GLEngine lays them out. ---- */
typedef struct {
  uint32_t width, height, levels, base, maxLevel, minFilter, magFilter, wrapS, wrapT, internal;
  const Source *source;
  int client;
  float minLod, maxLod, bias, border[4];
  uint8_t *picture[XT_MAX_LEVELS];
  uint32_t row[XT_MAX_LEVELS];
} Texture;

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v); }
static void putReal(uint8_t *p, float v) { uint32_t w; memcpy(&w, &v, 4); put32(p, w); }

/* The container; picture addresses are the index of the level plus one (the reader keeps them as words). */
static void container(const Texture *t, uint8_t c[0x800]) {
  memset(c, 0xEE, 0x800);
  put16(c + 0x44, t->wrapS); put16(c + 0x46, t->wrapT); put16(c + 0x4a, t->minFilter); put16(c + 0x4c, t->magFilter);
  for (int k = 0; k < 4; k++) putReal(c + 0x50 + 4 * k, t->border[k]);
  putReal(c + 0x64, t->minLod); putReal(c + 0x68, t->maxLod); putReal(c + 0x6c, t->bias);
  put16(c + 0x70, t->base); put16(c + 0x72, t->maxLevel); put16(c + 0x88, t->internal);
  for (uint32_t k = 0; k < XT_MAX_LEVELS; k++) {
    uint8_t *l = c + 0xd4 + 0x18 * k;
    memset(l, 0, 0x18);
    if (k >= t->levels) continue;
    put32(l, 1000 + k);
    put16(l + 4, t->width >> k ? t->width >> k : 1); put16(l + 6, t->height >> k ? t->height >> k : 1);
    put32(l + 8, (uint32_t)t->client);
    put16(l + 0xc, t->row[k]); put16(l + 0xe, t->height >> k ? t->height >> k : 1);
    put16(l + 0x10, t->source->format); put16(l + 0x12, t->source->type);
    put32(l + 0x14, k + 1);
  }
}

static void partReader(void) {
  static const uint32_t wraps[4] = {0x2901, 0x2900, 0x812f, 0x8370}, mins[6] = {0x2600, 0x2601, 0x2700, 0x2701, 0x2702, 0x2703};
  seedState = 22;
  for (int n = 0; n < 2000; n++) {
    Texture t;
    uint8_t c[0x800];
    XenosTextureInfo info;
    uint32_t top = 99, p = 0;
    memset(&t, 0, sizeof t);
    t.width = 1u << rnd(12); t.height = 1u << rnd(12);
    while ((t.width > t.height ? t.width : t.height) >> (p + 1)) p++;
    t.levels = rnd(2) ? p + 1 : 1;
    t.source = &kSources[rnd(kSourceCount)];
    t.internal = kInternal[rnd(XT_BASES)];
    t.client = (int)rnd(2);
    t.base = rnd(3) == 0 && t.levels > 1 ? 1 : 0;
    t.maxLevel = rnd(2) ? 1000 : rnd(p + 1);
    t.minFilter = mins[rnd(6)]; t.magFilter = 0x2600 + rnd(2);
    t.wrapS = wraps[rnd(4)]; t.wrapT = wraps[rnd(4)];
    t.minLod = (float)((int)rnd(9) - 4) / 2; t.maxLod = rnd(2) ? 1000 : (float)rnd(9); t.bias = (float)((int)rnd(9) - 4) / 4;
    for (int k = 0; k < 4; k++) t.border[k] = (float)rnd(256) / 255;
    for (uint32_t k = 0; k < t.levels; k++) t.row[k] = (t.width >> k ? t.width >> k : 1) + (rnd(4) == 0 ? rnd(3) : 0);
    container(&t, c);
    xenos_texture_read(c, &info);
    expect(info.wrapS == t.wrapS && info.wrapT == t.wrapT && info.minFilter == t.minFilter && info.magFilter == t.magFilter, "parameters", info.wrapS, info.minFilter);
    expect(info.base == t.base && info.maxLevel == t.maxLevel && info.internal == t.internal, "levels and internal format", info.base, info.maxLevel);
    expect(info.minLod == t.minLod && info.maxLod == t.maxLod && info.bias == t.bias && info.border[3] == t.border[3], "LOD and border", 0, 0);
    for (uint32_t k = 0; k < t.levels; k++)
      expect(info.level[k].width == (t.width >> k ? t.width >> k : 1) && info.level[k].row == t.row[k] && info.level[k].picture == k + 1 &&
             info.level[k].format == t.source->format && info.level[k].type == t.source->type && info.level[k].client == t.client &&
             info.level[k].revision == 1000 + k, "level record", k, info.level[k].width);
    {
      /* What the check must say, worked out here. */
      const int mip = t.minFilter >= 0x2700;
      const uint32_t bp = t.base ? (p ? p - 1 : 0) : p;
      const uint32_t q = mip ? (t.base + bp < t.maxLevel ? t.base + bp : t.maxLevel) : t.base;
      const uint32_t bw = t.width >> t.base ? t.width >> t.base : 1;
      XenosTextureReason want = XT_OK;
      if (t.minLod > t.maxLod) want = XT_LOD;
      else if (t.base >= t.levels) want = XT_LEVELS;
      else if (bw > XT_MAX_SIZE || (t.height >> t.base ? t.height >> t.base : 1) > XT_MAX_SIZE) want = XT_SIZE;
      else if (t.client && t.source->bytes == 3 && bw * 3 % 4) want = XT_FORMAT;
      else if (q >= t.levels) want = XT_LEVELS;
      else {
        for (uint32_t k = t.base + 1; k <= q; k++)
          if (t.client && t.source->bytes == 3 && (t.width >> k ? t.width >> k : 1) * 3 % 4) { want = XT_FORMAT; break; }
      }
      const XenosTextureReason got = xenos_texture_check(&info, &top);
      expect(got == want, "check", (uint32_t)want, (uint32_t)got);
      if (got == XT_OK) expect(top == q, "top level", q, top);
    }
  }
}

/* ---- Part 3: frames through the model. ---- */
enum { S = 64, kGpu = 0x08210000, kVertex = 0x1000, kUV = 0x2000, kRect = 0x3000, kTexture = 0x10000, kPicture = 0x30000,
       kCommand = 0x40000, kMaxWords = 1 << 15, kWords = (kCommand + kMaxWords * 4) / 4 };
static uint32_t gMemory[kWords];
static uint32_t (*gEdram)[kTilePixels];
static Model gModel;
static unsigned gPixels, gOff1, gBoundary, gFrames, gReasons[XT_REASONS], gLevels[XT_MAX_LEVELS], gFilters[2], gClamps[3], gBases[XT_BASES];

static void putFloat(uint32_t offset, float v) { gMemory[offset / 4] = xenos_float(v); }

/* GL 2.0's wrap of a texel index (section 3.8.8). */
static int wrapIndex(int i, int size, uint32_t wrap) {
  if (wrap == 0x2901) return ((i % size) + size) % size;
  if (wrap == 0x8370) {
    const int m = ((i % (2 * size)) + 2 * size) % (2 * size) - size;
    return size - 1 - (m >= 0 ? m : -(1 + m));
  }
  return i < 0 ? 0 : i >= size ? size - 1 : i;      /* CLAMP_TO_EDGE (and CLAMP with nearest) */
}

typedef struct { int width, height; uint32_t *texels; uint32_t border; } Level;     /* ARGB by row; the border colour */

/* A texel of a level, or the border colour for GL_CLAMP's indices outside the image (GL 2.0 section 3.8.8, linear). */
static uint32_t texelOf(const Level *l, int i, int j, uint32_t wrapS, uint32_t wrapT) {
  if ((wrapS == 0x2900 && (i < 0 || i >= l->width)) || (wrapT == 0x2900 && (j < 0 || j >= l->height))) return l->border;
  return l->texels[wrapIndex(j, l->height, wrapT) * l->width + wrapIndex(i, l->width, wrapS)];
}

/* GL's sample of a level at (u, v) in texels; *edge set when a choice lies within 1e-6 of a boundary. */
static uint32_t sampleLevel(const Level *l, double u, double v, int linear, uint32_t wrapS, uint32_t wrapT, int *edge) {
  if (!linear) {
    /* the model, as the GPU, hands the coordinates on as 32-bit floats: a boundary is one within four of their steps */
    if (fabs(u - floor(u + 0.5)) < 1e-6 + fabs(u) * 4.8e-7 || fabs(v - floor(v + 0.5)) < 1e-6 + fabs(v) * 4.8e-7) *edge = 1;
    return l->texels[wrapIndex((int)floor(v), l->height, wrapT) * l->width + wrapIndex((int)floor(u), l->width, wrapS)];
  }
  {
    /* GL_CLAMP clamps the coordinate to [0, 1] first; its indices outside the image take the border colour. */
    if (wrapS == 0x2900) u = u < 0 ? 0 : u > l->width ? l->width : u;
    if (wrapT == 0x2900) v = v < 0 ? 0 : v > l->height ? l->height : v;
    const double a = u - 0.5 - floor(u - 0.5), b = v - 0.5 - floor(v - 0.5);
    const int i0 = (int)floor(u - 0.5), j0 = (int)floor(v - 0.5);
    const uint32_t t00 = texelOf(l, i0, j0, wrapS, wrapT), t10 = texelOf(l, i0 + 1, j0, wrapS, wrapT);
    const uint32_t t01 = texelOf(l, i0, j0 + 1, wrapS, wrapT), t11 = texelOf(l, i0 + 1, j0 + 1, wrapS, wrapT);
    uint32_t out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
      const double c = (1 - a) * (1 - b) * (t00 >> shift & 255) + a * (1 - b) * (t10 >> shift & 255) + (1 - a) * b * (t01 >> shift & 255) + a * b * (t11 >> shift & 255);
      if (fabs(c - floor(c) - 0.5) < 1e-4) *edge = 1;            /* rounding of exactly one half: either way */
      out |= (uint32_t)floor(c + 0.5) << shift;
    }
    return out;
  }
}

/* GL's texel for one pixel; returns 0 if GL samples two levels (trilinear), *edge on a boundary. */
static int reference(const Texture *t, const Level *levels, uint32_t q, float unitBias, double s, double tc, double dsdx, double dsdy,
                     double dtdx, double dtdy, uint32_t *out, int *edge) {
  const double w = levels[t->base].width, h = levels[t->base].height;
  const double rho = fmax(hypot(dsdx * w, dtdx * h), hypot(dsdy * w, dtdy * h));
  double lambda = (rho > 0 ? log2(rho) : -1e30) + t->bias + unitBias;
  int level, linear;
  const int mipNearest = t->minFilter == 0x2700 || t->minFilter == 0x2701, mipLinear = t->minFilter == 0x2702 || t->minFilter == 0x2703;
  const double c = t->magFilter == 0x2601 && (t->minFilter == 0x2700 || t->minFilter == 0x2702) ? 0.5 : 0;
  lambda = lambda > t->maxLod ? t->maxLod : lambda < t->minLod ? t->minLod : lambda;
  if (fabs(lambda - c) < 1e-6) *edge = 1;
  if (lambda <= c) { level = (int)t->base; linear = t->magFilter == 0x2601; }
  else if (!mipNearest && !mipLinear) { level = (int)t->base; linear = t->minFilter == 0x2601; }
  else if (mipNearest) {
    if (fabs(lambda - 0.5) < 1e-6 || fabs(t->base + lambda + 0.5 - floor(t->base + lambda + 0.5)) < 1e-6) *edge = 1;
    level = lambda <= 0.5 ? (int)t->base : t->base + lambda <= q + 0.5 ? (int)ceil(t->base + lambda + 0.5) - 1 : (int)q;
    linear = t->minFilter == 0x2701;
  } else {
    if (t->base + lambda >= q) level = (int)q;
    else if (lambda == floor(lambda)) level = (int)(t->base + lambda);
    else return 0;
    linear = t->minFilter == 0x2703;
  }
  {
    const Level *l = &levels[level];
    *out = sampleLevel(l, s * l->width, tc * l->height, linear, t->wrapS, t->wrapT, edge);
  }
  return 1;
}

static const char *frame(uint32_t seed) {
  static const uint32_t wraps[4] = {0x2901, 0x2900, 0x812f, 0x8370}, mins[6] = {0x2600, 0x2601, 0x2700, 0x2701, 0x2702, 0x2703};
  static uint8_t pictures[XT_MAX_LEVELS][64 * 64 * 4 + 64];
  static uint32_t texels[XT_MAX_LEVELS][64 * 64];
  Texture t;
  Level levels[XT_MAX_LEVELS];
  XenosTextureInfo info;
  XenosTextureChoice choice;
  uint8_t c[0x800];
  uint32_t p = 0, q = 0, base;
  float x[3], y[3], s[3], tc[3], unitBias;
  seedState = seed * 2654435761u + 5;
  memset(&t, 0, sizeof t);
  t.width = 1u << rnd(7); t.height = 1u << rnd(7);
  while ((t.width > t.height ? t.width : t.height) >> (p + 1)) p++;
  t.minFilter = mins[rnd(6)]; t.magFilter = 0x2600 + rnd(2);
  t.levels = t.minFilter >= 0x2700 || rnd(2) ? p + 1 : 1;
  t.source = &kSources[rnd(kSourceCount)];
  base = rnd(XT_BASES);
  t.internal = kInternal[base];
  t.client = (int)rnd(3) == 0;
  t.base = t.levels > 1 && rnd(3) == 0 ? 1 : 0;
  t.maxLevel = rnd(3) ? 1000 : t.base + rnd(p + 1);
  t.wrapS = wraps[rnd(4)]; t.wrapT = wraps[rnd(4)];
  t.minLod = rnd(4) ? -1000 : (float)((int)rnd(9) - 4) / 2;
  t.maxLod = rnd(4) ? 1000 : t.minLod + (float)rnd(9) / 2;
  t.bias = rnd(2) ? 0 : (float)((int)rnd(9) - 4) / 4;
  unitBias = rnd(3) ? 0 : (float)((int)rnd(5) - 2) / 4;
  for (int k = 0; k < 4; k++) t.border[k] = (float)rnd(256) / 255;
  for (uint32_t k = 0; k < t.levels; k++) {
    const uint32_t w = t.width >> k ? t.width >> k : 1, h = t.height >> k ? t.height >> k : 1;
    uint32_t row = w;
    if (t.client && t.source->bytes != 3) row = (w * t.source->bytes + 3) / 4 * 4 / t.source->bytes;   /* 4-byte alignment */
    if (t.client && t.source->bytes == 3 && w * 3 % 4) row = w;          /* (refused by the check) */
    t.row[k] = row;
    for (uint32_t i = 0; i < row * h * t.source->bytes; i++) pictures[k][i] = (uint8_t)rnd(256);
    for (uint32_t yy = 0; yy < h; yy++)
      for (uint32_t xx = 0; xx < w; xx++) texels[k][yy * w + xx] = texel(t.source, (int)base, pictures[k] + (yy * row + xx) * t.source->bytes);
    levels[k].width = (int)w; levels[k].height = (int)h; levels[k].texels = texels[k];
    levels[k].border = (uint32_t)floor(t.border[3] * 255 + 0.5) << 24 | (uint32_t)floor(t.border[0] * 255 + 0.5) << 16 |
                       (uint32_t)floor(t.border[1] * 255 + 0.5) << 8 | (uint32_t)floor(t.border[2] * 255 + 0.5);
  }
  container(&t, c);
  xenos_texture_read(c, &info);
  /* A triangle on the 1/16-pixel grid, at least 6 pixels high and wide, inside the 64 x 64 frame. */
  {
    double area;
    do {
      for (int i = 0; i < 3; i++) { x[i] = (float)rnd(S * 16 + 1) / 16; y[i] = (float)rnd(S * 16 + 1) / 16; }
      area = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
    } while (fabs(area) < 200);
  }
  {
    /* Coordinates: a random rotation and scale (1/8 to 16 texels of the base level per pixel, each axis), a random offset. */
    const double angle = unit() * 6.2832, kx = pow(2, unit() * 7 - 3), ky = rnd(2) ? kx : pow(2, unit() * 7 - 3);
    const double bw = t.width >> t.base ? t.width >> t.base : 1, bh = t.height >> t.base ? t.height >> t.base : 1;
    const double s0 = unit() * 4 - 2, t0 = unit() * 4 - 2;
    for (int i = 0; i < 3; i++) {
      s[i] = (float)(s0 + kx * (cos(angle) * x[i] - sin(angle) * y[i]) / bw);
      tc[i] = (float)(t0 + ky * (sin(angle) * x[i] + cos(angle) * y[i]) / bh);
    }
  }
  {
    const XenosTextureReason r = xenos_texture_choose(&info, unitBias, x, y, s, tc, &choice);
    gReasons[r]++;
    if (r != XT_OK) {
      /* Each refusal for its cause. */
      if (r == XT_BORDER) expect(t.wrapS == 0x2900 || t.wrapT == 0x2900, "a border refusal without GL_CLAMP", t.wrapS, t.wrapT);
      else if (r == XT_FORMAT) expect(t.client && t.source->bytes == 3, "a format refusal not for a padded client RGB picture", t.source->format, t.source->type);
      else if (r == XT_LEVELS) expect(t.base >= t.levels || (t.base == 1 && t.levels == 1), "a levels refusal of a complete texture", t.base, t.levels);
      else if (r == XT_LOD) expect(t.minLod > t.maxLod, "a LOD refusal", 0, 0);
      else if (r != XT_TRILINEAR) expect(0, "a refusal of another kind", (uint32_t)r, 0);
      return NULL;
    }
    xenos_texture_check(&info, &q);
  }
  gLevels[choice.level]++; gFilters[choice.filter]++; gClamps[choice.clampS]++; gBases[base]++;
  /* The chosen level into GPU memory, the batch: G-04's REPLACE shader for RGBA (the texel as it is), one triangle. */
  memset(gMemory, 0, sizeof gMemory);
  {
    const XenosTextureLevel *l = &info.level[choice.level];
    XenosTextureLevel copy = *l;
    xenos_texture_convert(&copy, (XenosTextureBase)base, pictures[choice.level], gMemory + kTexture / 4, xenos_texture_pitch(l->width));
  }
  for (int i = 0; i < 3; i++) {
    const uint32_t at = kVertex + 32 * i;
    putFloat(at, 2 * x[i] / S - 1); putFloat(at + 4, 1 - 2 * y[i] / S); putFloat(at + 8, 0); putFloat(at + 12, 1);
    for (int k = 0; k < 4; k++) putFloat(at + 16 + 4 * k, 0.5f);
    putFloat(kUV + 8 * i, s[i]); putFloat(kUV + 8 * i + 4, tc[i]);
  }
  {
    static const float quad[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0}, uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++) putFloat(kRect + 4 * i, quad[i]);
    for (int i = 0; i < 8; i++) putFloat(kRect + 0x40 + 4 * i, uv[i]);
  }
  XenosBands plan;
  XenosState state;
  XenosCmd cmd;
  uint32_t fetch[6];
  const XenosFragmentKey key = {XF_REPLACE, XF_BASE_RGBA};
  const float env[4] = {0, 0, 0, 0};
  xenos_bands_plan(&plan, S, S, 0);
  xenos_cmd_init(&cmd, gMemory + kCommand / 4, kMaxWords);
  xenos_wait_idle(&cmd);
  xenos_sync_memory(&cmd, kGpu + kVertex, 0x2000, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(&cmd, kGpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  if (!xenos_fragment_load(&cmd, key, env)) return "load";
  xenos_reg(&cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_state_default(&state, S, S);
  xenos_state_emit(&cmd, &state);
  xenos_band_begin(&cmd, &plan, 0);
  xenos_texture_fetch(kGpu + kTexture, info.level[choice.level].width, info.level[choice.level].height, &choice, fetch);
  xenos_type3(&cmd, XENOS_OP_SET_CONSTANT, 7);
  xenos_put(&cmd, 0x00010000);
  for (int i = 0; i < 6; i++) xenos_put(&cmd, fetch[i]);
  xenos_vertices(&cmd, kGpu + kVertex, 3 * 32, kGpu + kUV, 3 * 8);
  xenos_draw(&cmd, XENOS_PRIM_TRILIST, 3);
  xenos_wait_idle(&cmd);
  xenos_vertices(&cmd, kGpu + kRect, 48, kGpu + kRect + 0x40, 32);
  xenos_display_shaders(&cmd);
  xenos_band_resolve(&cmd, &plan, 0, kGpu + kPicture);
  xenos_type3(&cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(&cmd, 6);
  xenos_reg(&cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(&cmd, kGpu + kPicture, plan.destBytes, XENOS_COHER_RESOLVE);
  xenos_wait_idle(&cmd);
  if (cmd.overflow) return "overflow";
  {
    XenosCheckRegion region = {kGpu, sizeof gMemory};
    XenosCheckContext context = {1920, 1080, &region, 1, NULL};
    XenosCheckResult check;
    if (xenosCheckCommands(gMemory + kCommand / 4, cmd.count, &context, &check) != kXenosCheckOK) {
      printf("  check reason %d at word %u\n", (int)check.reason, (unsigned)check.word);
      return "command check";
    }
  }
  memset(&gModel, 0, sizeof gModel);
  memset(gEdram, 0xA5, XENOS_EDRAM_TILES * sizeof *gEdram);
  gModel.memory = gMemory;
  gModel.gpu = kGpu;
  gModel.words = kWords;
  gModel.edram = gEdram;
  gModel.colorAndUV = 1;
  gModel.glTextures = 1;
  runModel(&gModel, gMemory + kCommand / 4, cmd.count);
  if (gModel.error) return gModel.error;
  gFrames++;
  {
    /* The coordinates' plane over the window, for GL's per-pixel lambda (from the neighbouring pixels' coordinates). */
    const double area = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
    for (uint32_t py = 0; py < S; py++)
      for (uint32_t px = 0; px < S; px++) {
        const double cx = px + 0.5, cy = py + 0.5;
        double b[3], sv[3], tv[3];
        int inside = 1, edge = 0;
        for (int i = 0; i < 3; i++) {
          const int j = (i + 1) % 3, k = (i + 2) % 3;
          b[i] = (((double)x[j] - cx) * ((double)y[k] - cy) - ((double)x[k] - cx) * ((double)y[j] - cy)) / area;
          if (b[i] < 0.02) inside = 0;
        }
        if (!inside) continue;
        for (int d = 0; d < 3; d++) {           /* the pixel, its right and its lower neighbour */
          const double ox = cx + (d == 1), oy = cy + (d == 2);
          double bb[3];
          for (int i = 0; i < 3; i++) {
            const int j = (i + 1) % 3, k = (i + 2) % 3;
            bb[i] = (((double)x[j] - ox) * ((double)y[k] - oy) - ((double)x[k] - ox) * ((double)y[j] - oy)) / area;
          }
          sv[d] = bb[0] * s[0] + bb[1] * s[1] + bb[2] * s[2];
          tv[d] = bb[0] * tc[0] + bb[1] * tc[1] + bb[2] * tc[2];
        }
        uint32_t want;
        if (!reference(&t, levels, q, unitBias, sv[0], tv[0], sv[1] - sv[0], sv[2] - sv[0], tv[1] - tv[0], tv[2] - tv[0], &want, &edge)) {
          printf("  seed %u pixel %u,%u: GL samples two levels where the module took one\n", seed, px, py);
          return "trilinear";
        }
        if (edge) { gBoundary++; continue; }
        const uint32_t got = gMemory[kPicture / 4 + xenos_band_word(&plan, px, py)];
        gPixels++;
        for (unsigned shift = 0; shift < 32; shift += 8) {
          const int a = (int)(want >> shift & 255), h = (int)(got >> shift & 255);
          if (abs(a - h) > 1) {
            printf("  seed %u pixel %u,%u: model %08x, GL %08x (level %u filter %u clamp %u %u, lambda %.3f, base %u, %ux%u, %04x %04x)\n", seed,
                   px, py, got, want, choice.level, choice.filter, choice.clampS, choice.clampT, choice.lambda, base, t.width, t.height,
                   t.source->format, t.source->type);
            return "pixel";
          }
          if (a != h) gOff1++;
        }
      }
  }
  return NULL;
}

int main(void) {
  gEdram = malloc(XENOS_EDRAM_TILES * sizeof *gEdram);
  partTexels();
  partReader();
  for (uint32_t seed = 1; seed <= 3000; seed++) {
    const char *e = frame(seed);
    expect(e == NULL, e ? e : "", seed, 0);
  }
  printf("frames drawn %u; refused:", gFrames);
  for (int r = 1; r < XT_REASONS; r++) if (gReasons[r]) printf(" %s %u", xenos_texture_name((XenosTextureReason)r), gReasons[r]);
  printf("\nlevels chosen:");
  for (int k = 0; k < XT_MAX_LEVELS; k++) if (gLevels[k]) printf(" %d:%u", k, gLevels[k]);
  printf("; nearest %u, linear %u; clamp modes wrap %u, mirror %u, last texel %u; bases", gFilters[0], gFilters[1], gClamps[0], gClamps[1], gClamps[2]);
  for (int b = 0; b < XT_BASES; b++) printf(" %u", gBases[b]);
  printf("\npixels compared %u (channels 1 off: %u), left out on a boundary %u\n", gPixels, gOff1, gBoundary);
  expect(gFrames >= 1500, "at least 1,500 frames drawn", gFrames, 0);
  expect(gFilters[0] >= 300 && gFilters[1] >= 300 && gClamps[0] >= 300 && gClamps[1] >= 300 && gClamps[2] >= 300, "every filter and clamp mode drawn often", 0, 0);
  {
    unsigned deeper = 0;
    for (int k = 1; k < XT_MAX_LEVELS; k++) deeper += gLevels[k];
    expect(deeper >= 300, "levels other than 0 drawn often", deeper, 0);
  }
  printf("%s: %u checks, %u failures\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
