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
 * and counted. The refusals are counted by reason and each one checked for its cause. Trilinear (2026-12-04): where GL blends two
 * levels, both are converted (texture constants 0 and 1) and G-04's trilinear REPLACE shader blends them with the triangle's
 * fraction; GL's texel is the blend of the two levels' samples (a blend of exactly one half after it is left out as well).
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
#include "texture-ref.h"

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
enum { S = 64, kGpu = 0x08210000, kVertex = 0x1000, kUV = 0x2000, kRect = 0x3000, kTexture = 0x10000, kTexture2 = 0x20000, kPicture = 0x30000,
       kCommand = 0x40000, kMaxWords = 1 << 15, kWords = (kCommand + kMaxWords * 4) / 4 };
static uint32_t gMemory[kWords];
static uint32_t (*gEdram)[kTilePixels];
static Model gModel;
static unsigned gTrilinear;
static unsigned gPixels, gOff1, gBoundary, gFrames, gReasons[XT_REASONS], gLevels[XT_MAX_LEVELS], gFilters[2], gClamps[3], gBases[XT_BASES];

static void putFloat(uint32_t offset, float v) { gMemory[offset / 4] = xenos_float(v); }


/* r46: xenos_texture_convert_blocks against xenos_texture_convert, every word of the level's tiled surface: the texels the same,
   the words outside the level 0 (xenos_texture_convert leaves them as they were: 0 here) */
static unsigned gBlockLevels, gBlockTexels;
static void blocksSame(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *pixels) {
  const uint32_t pitch = xenos_texture_pitch(l->width), bytes = xenos_texture_bytes(l->width, l->height);
  uint32_t *a = calloc(1, bytes), *b = malloc(bytes), differ = 0, first = 0, texels;
  memset(b, 0x5A, bytes);
  xenos_texture_convert(l, base, pixels, a, pitch);
  texels = xenos_texture_convert_blocks(l, base, pixels, b, pitch);
  for (uint32_t i = 0; i < bytes / 4; i++)
    if (a[i] != b[i]) { if (!differ) first = i; differ++; }
  expect(differ == 0, "r46: blocks and texel by texel the same", differ, first);
  expect(texels == l->width * l->height, "r46: texels converted by blocks", texels, l->width * l->height);
  gBlockLevels++;
  gBlockTexels += texels;
  free(a);
  free(b);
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
    blocksSame(&copy, (XenosTextureBase)base, pictures[choice.level]);
  }
  if (choice.fraction > 0) {                   /* trilinear: the next level as texture constant 1 */
    const XenosTextureLevel *l = &info.level[choice.level2];
    XenosTextureLevel copy = *l;
    xenos_texture_convert(&copy, (XenosTextureBase)base, pictures[choice.level2], gMemory + kTexture2 / 4, xenos_texture_pitch(l->width));
    gTrilinear++;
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
  uint32_t fetch[12];
  const XenosFragmentKey key = {XF_REPLACE, XF_BASE_RGBA, choice.fraction > 0};
  const float env[4] = {0, 0, 0, 0};
  xenos_bands_plan(&plan, S, S, 0);
  xenos_cmd_init(&cmd, gMemory + kCommand / 4, kMaxWords);
  xenos_wait_idle(&cmd);
  xenos_sync_memory(&cmd, kGpu + kVertex, 0x2000, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(&cmd, kGpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  if (!xenos_fragment_load_shaders(&cmd, key)) return "load";
  xenos_fragment_constants(&cmd, env, choice.fraction);
  xenos_reg(&cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_state_default(&state, S, S);
  xenos_state_emit(&cmd, &state);
  xenos_band_begin(&cmd, &plan, 0);
  xenos_texture_fetch(kGpu + kTexture, info.level[choice.level].width, info.level[choice.level].height, &choice, fetch);
  xenos_texture_fetch(kGpu + kTexture2, info.level[choice.level2].width, info.level[choice.level2].height, &choice, fetch + 6);
  xenos_type3(&cmd, XENOS_OP_SET_CONSTANT, choice.fraction > 0 ? 13 : 7);
  xenos_put(&cmd, 0x00010000);
  for (int i = 0; i < (choice.fraction > 0 ? 12 : 6); i++) xenos_put(&cmd, fetch[i]);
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
        uint32_t want = 0;
        double texelD[4];
        referenceTexel(&t, levels, q, unitBias, sv[0], tv[0], sv[1] - sv[0], sv[2] - sv[0], tv[1] - tv[0], tv[2] - tv[0], texelD, &edge);
        for (int k = 0; k < 4; k++) want |= (uint32_t)floor(texelD[k] + 0.5) << (k == 3 ? 24 : 16 - 8 * k);
        {
          /* exactly one half after the blend: either way */
          for (int k = 0; k < 4; k++) if (fabs(texelD[k] - floor(texelD[k]) - 0.5) < 1e-4) edge = 1;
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

/* Perspective (xenos_texture_choose_w, 2026-12-04): where it promises magnification everywhere, GL's exact rho at random points
   of the triangle (s = S/Q, ds/dx = (S_x - s Q_x) / Q, in texels) must not exceed 1; with all 1/w equal to 1 it must answer as
   xenos_texture_choose; a non-mipmapped filter equal for both cases is taken whatever lambda is. */
static void partPerspective(void) {
  unsigned promised = 0, refused = 0, same = 0, points = 0, closest = 0;
  double worst = -1e30;
  for (uint32_t n = 0; n < 20000; n++) {
    XenosTextureInfo t;
    XenosTextureChoice c, c1;
    float x[3], y[3], s[3], tc[3], rw[3];
    const float ones[3] = {1, 1, 1};
    memset(&t, 0, sizeof t);
    t.internal = 0x1908; t.wrapS = t.wrapT = 0x2901; t.base = 0; t.maxLevel = 1000; t.minLod = -1000; t.maxLod = 1000;
    t.magFilter = 0x2601; t.minFilter = n % 4 ? 0x2600 : 0x2601;             /* NEAREST minification: lambda matters */
    t.level[0].width = t.level[0].row = 16u << rnd(4); t.level[0].height = 16u << rnd(4);
    t.level[0].format = 0x1908; t.level[0].type = 0x1401; t.level[0].picture = 1;
    for (int i = 0; i < 3; i++) {
      x[i] = (float)rnd(300 * 16) / 16; y[i] = (float)rnd(300 * 16) / 16;
      s[i] = (float)(unit() * 4 - 2) * (rnd(3) ? 0.2f : 1); tc[i] = (float)(unit() * 4 - 2) * (rnd(3) ? 0.2f : 1);
      rw[i] = (float)(0.05 + unit() * 1.95);
    }
    const double area = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
    if (fabs(area) < 50) continue;
    {
      const XenosTextureReason a = xenos_texture_choose_w(&t, 0, x, y, s, tc, ones, &c), b = xenos_texture_choose(&t, 0, x, y, s, tc, &c1);
      expect(a == b && (a != XT_OK || !memcmp(&c, &c1, sizeof c)), "choose_w with all 1/w as choose", (uint32_t)a, (uint32_t)b);
      same++;
    }
    const XenosTextureReason r = xenos_texture_choose_w(&t, 0, x, y, s, tc, rw, &c);
    if (r == XT_PERSPECTIVE) { refused++; expect(t.minFilter == 0x2600, "a perspective refusal with one filter", t.minFilter, 0); continue; }
    expect(r == XT_OK && c.level == 0 && c.filter == (t.minFilter == 0x2601 || c.lambda <= 0), "a perspective choice", (uint32_t)r, c.filter);
    if (t.minFilter == 0x2601) continue;
    promised++;
    {
      double S[3], T[3], gS[2], gT[2], gQ[2];
      for (int i = 0; i < 3; i++) { S[i] = (double)s[i] * rw[i]; T[i] = (double)tc[i] * rw[i]; }
      const double *v[3] = {S, T, NULL}, Q[3] = {rw[0], rw[1], rw[2]};
      double *g[3] = {gS, gT, gQ};
      v[2] = Q;
      for (int i = 0; i < 3; i++) {
        g[i][0] = ((v[i][1] - v[i][0]) * ((double)y[2] - y[0]) - (v[i][2] - v[i][0]) * ((double)y[1] - y[0])) / area;
        g[i][1] = (((double)x[1] - x[0]) * (v[i][2] - v[i][0]) - ((double)x[2] - x[0]) * (v[i][1] - v[i][0])) / area;
      }
      for (int k = 0; k < 200; k++) {
        double b0 = unit(), b1 = unit();
        if (b0 + b1 > 1) { b0 = 1 - b0; b1 = 1 - b1; }
        const double bb[3] = {b0, b1, 1 - b0 - b1};
        double q = 0, ss = 0, tt = 0;
        for (int i = 0; i < 3; i++) { q += bb[i] * Q[i]; ss += bb[i] * S[i]; tt += bb[i] * T[i]; }
        ss /= q; tt /= q;
        const double W = t.level[0].width, H = t.level[0].height;
        const double sx = (gS[0] - ss * gQ[0]) / q * W, tx = (gT[0] - tt * gQ[0]) / q * H;
        const double sy = (gS[1] - ss * gQ[1]) / q * W, ty = (gT[1] - tt * gQ[1]) / q * H;
        const double rho = fmax(sqrt(sx * sx + tx * tx), sqrt(sy * sy + ty * ty)), lambda = log2(rho);
        points++;
        if (lambda > worst) worst = lambda;
        if (lambda > -0.05) closest++;
        expect(lambda <= 1e-9, "magnification promised, exact lambda above 0 inside the triangle", n, (uint32_t)k);
      }
    }
  }
  printf("perspective choice: %u triangles also without w, %u promised magnification (%u points checked, %u within 0.05 of the limit, "
         "largest exact lambda %.4f), %u refused\n", same, promised, points, closest, worst, refused);
  expect(promised >= 2000 && refused >= 2000, "both answers often", promised, refused);
}

/* r46s: xenos_texture_memo_choose_w and _choose_chain against xenos_texture_choose_w and _choose_chain as the raster calls them
   (the chain when choose_w says XT_PERSPECTIVE), triangle by triangle: the same reason and the same choice with lambda set to 0
   in both (the raster zeroes it). 4,000 textures (every filter pair, mipmapped chains, LOD clamps around the switch, biases and
   unit biases, a few that the check refuses), 100 triangles each (all 1/w 1, perspective, a 1/w of 0 or below, no area, tiny
   and huge scales), own generator, so the rest of the test is unchanged. */
static uint32_t memoSeed = 46;
static uint32_t memoRnd(uint32_t n) { memoSeed = memoSeed * 1664525u + 1013904223u; return (memoSeed >> 8) % n; }
static double memoUnit(void) { return memoRnd(1u << 20) / (double)(1u << 20); }
static void partMemo(void) {
  static const uint32_t mins[6] = {0x2600, 0x2601, 0x2700, 0x2701, 0x2702, 0x2703}, mags[2] = {0x2600, 0x2601};
  unsigned compared = 0, perspective = 0, mag = 0, chain = 0, refusals = 0, differ = 0;
  for (uint32_t n = 0; n < 4000; n++) {
    XenosTextureInfo t;
    XenosTextureMemo m;
    const uint32_t w0 = 1u << memoRnd(9), h0 = 1u << memoRnd(9);
    const float unitBias = memoRnd(3) ? 0 : (float)(memoUnit() * 6 - 3);
    memset(&t, 0, sizeof t);
    t.internal = 0x1908; t.wrapS = t.wrapT = memoRnd(2) ? 0x2901 : 0x812f; t.base = 0; t.maxLevel = 1000;
    t.minLod = -1000; t.maxLod = 1000;
    if (memoRnd(4) == 0) { t.minLod = (float)(memoUnit() * 2 - 1); t.maxLod = t.minLod + (float)(memoUnit() * 2); }
    t.bias = memoRnd(2) ? 0 : (float)(memoUnit() * 8 - 4);
    t.magFilter = mags[memoRnd(2)]; t.minFilter = mins[memoRnd(6)];
    for (uint32_t k = 0; k < XT_MAX_LEVELS; k++) {
      const uint32_t w = w0 >> k ? w0 >> k : 1, h = h0 >> k ? h0 >> k : 1;
      t.level[k].width = t.level[k].row = w; t.level[k].height = h;
      t.level[k].format = 0x1908; t.level[k].type = 0x1401; t.level[k].picture = 1;
      if (w == 1 && h == 1) break;
    }
    if (memoRnd(50) == 0) t.level[0].picture = 0;                       /* the check refuses */
    xenos_texture_memo_start(&m, &t, unitBias);
    for (uint32_t k = 0; k < 100; k++) {
      float x[3], y[3], s[3], tc[3], rw[3];
      XenosTextureChoice a, b;
      XenosTextureReason ra, rb;
      const double scale = memoRnd(5) == 0 ? 1e-3 : memoRnd(5) == 0 ? 50 : 1;
      const uint32_t kind = memoRnd(20);
      for (int i = 0; i < 3; i++) {
        x[i] = (float)(memoUnit() * 400); y[i] = (float)(memoUnit() * 400);
        s[i] = (float)((memoUnit() * 4 - 2) * scale); tc[i] = (float)((memoUnit() * 4 - 2) * scale);
        rw[i] = kind == 0 ? 1.0f : (float)(0.02 + memoUnit() * 2);
      }
      if (kind == 1) rw[memoRnd(3)] = memoRnd(2) ? 0.0f : -0.5f;
      if (kind == 2) { x[2] = x[0]; y[2] = y[0]; }                      /* no area */
      memset(&a, 0x55, sizeof a); memset(&b, 0xaa, sizeof b);
      ra = xenos_texture_choose_w(&t, unitBias, x, y, s, tc, rw, &a);
      if (ra == XT_PERSPECTIVE) ra = xenos_texture_choose_chain(&t, unitBias, &a);
      rb = xenos_texture_memo_choose_w(&m, x, y, s, tc, rw, &b);
      if (rb == XT_PERSPECTIVE) { rb = xenos_texture_memo_choose_chain(&m, &b); chain++; }
      a.lambda = b.lambda = 0;
      compared++;
      perspective += kind != 0;
      mag += rb == XT_OK && !b.chain;
      refusals += rb != XT_OK;
      if (ra != rb || memcmp(&a, &b, sizeof a)) {
        if (differ++ < 5) printf("r46s memo differs: texture %u triangle %u reasons %d %d levels %u %u filters %u %u\n", n, k, (int)ra,
                                 (int)rb, a.level, b.level, a.filter, b.filter);
      }
    }
  }
  printf("r46s memo: %u triangles (%u with perspective), chain asked %u, a choice without chain %u, refusals %u, differ %u\n",
         compared, perspective, chain, mag, refusals, differ);
  expect(differ == 0, "r46s: the memo answers as choose_w and choose_chain", differ, 0);
  expect(chain >= 20000 && mag >= 20000 && refusals >= 5000, "r46s: every answer often", chain, mag);
}

int main(void) {
  gEdram = malloc(XENOS_EDRAM_TILES * sizeof *gEdram);
  partTexels();
  partReader();
  partPerspective();
  partMemo();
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
  printf("frames with two levels (trilinear) %u\n", gTrilinear);
  expect(gTrilinear >= 200, "trilinear drawn often", gTrilinear, 0);
  expect(gFilters[0] >= 300 && gFilters[1] >= 300 && gClamps[0] >= 300 && gClamps[1] >= 300 && gClamps[2] >= 300, "every filter and clamp mode drawn often", 0, 0);
  {
    unsigned deeper = 0;
    for (int k = 1; k < XT_MAX_LEVELS; k++) deeper += gLevels[k];
    expect(deeper >= 300, "levels other than 0 drawn often", deeper, 0);
  }
  {
    /* r46: every format, type and base, at sizes of whole, partial and single blocks, rows with padding, random bytes */
    static const uint32_t formats[6] = {0x1906, 0x1907, 0x1908, 0x1909, 0x190a, 0x80e1};
    static const uint32_t types[9] = {0x1401, 0x8033, 0x8034, 0x8035, 0x8363, 0x8364, 0x8365, 0x8366, 0x8367};
    static const uint32_t sizes[6][2] = {{1, 1}, {32, 32}, {33, 7}, {64, 96}, {5, 70}, {100, 33}};
    unsigned combos = 0, rng = 12345;
    for (int f = 0; f < 6; f++)
      for (int t = 0; t < 9; t++) {
        const uint32_t bytes = xenos_texture_pixel_bytes(formats[f], types[t]);
        if (bytes == 0) continue;
        for (int b = 0; b < XT_BASES; b++)
          for (int z = 0; z < 6; z++) {
            XenosTextureLevel l;
            memset(&l, 0, sizeof l);
            l.width = sizes[z][0]; l.height = sizes[z][1]; l.row = l.width + (z & 1) * 3; l.format = formats[f]; l.type = types[t];
            uint8_t *px = malloc(l.row * l.height * bytes);
            for (uint32_t i = 0; i < l.row * l.height * bytes; i++) { rng = rng * 1103515245u + 12345u; px[i] = (uint8_t)(rng >> 16); }
            blocksSame(&l, (XenosTextureBase)b, px);
            free(px);
            combos++;
          }
      }
    printf("r46 blocks: %u levels compared (%u texels), %u of them format, type, base and size combinations\n", gBlockLevels, gBlockTexels,
           combos);
  }
  printf("%s: %u checks, %u failures\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
