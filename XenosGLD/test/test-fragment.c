/*
 * test-fragment: host test of XenosGLD's generated pixel shaders for GL's texture environment (xenos_fragment.c, roadmap G-04
 * first form; ALPHA and INTENSITY added with G-05). For each mode (REPLACE, MODULATE, DECAL, BLEND, ADD) and shader base (RGBA,
 * RGB, ALPHA, INTENSITY; DECAL only for the first two, as GL defines it), 500 seeds: a 32 x 32
 * quad drawn 1:1 from a random texture (alpha random also for RGB, which must ignore it), its colour an affine gradient (now and
 * then exactly 0 or 1, for ADD's clamping), a random environment colour; through XenosGPU's command check and the GPU model,
 * which runs the shader's microcode; every pixel against GL 1.5's tables 3.22 and 3.23 computed here in doubles, each channel
 * within 1 (G-04's acceptance: every mode within 1 of the model over 1,000 seeds). Then the shaders' shape and the base format
 * table. A result of the model is not proof for hardware; the vertex shader is not run by the model at all.
 *
 * Trilinear (G-05, 2026-12-04): each key also with the second fetch, 300 seeds: a second texture in texture constant 1 and a
 * random fraction (now and then 0, 1/2 or 1) in constant 1; GL's texel (1 - f) tau1 + f tau2 into the same tables.
 *
 * COMBINE (gpu-combine, 2026-12-27): one unit's GL_COMBINE environment as a fragment key: every pair of the six functions for
 * colour and alpha, 25 random choices each of sources, operands, scales and the texture's base (900 keys), and CoreGraphics'
 * set A on the four bases (40 frames); each frame drawn by the model and by the CPU path (xenos_cpu_draw, a rectangle texture
 * with NEAREST), every pixel within 1 a channel. Then the shaders' keeping and limit, and the two-unit shaders' validity:
 * the model does not run those here (not yet: a third vertex stream).
 *
 *   gcc -std=c99 -Wall -Wextra -O2 -I XenosGLD/src -I libxenos -I XenosGPU/src -I tools/gpu -o test-fragment XenosGLD/test/test-fragment.c \
 *     XenosGLD/src/xenos_fragment.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *     libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_fragment.h"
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
    if (gFailures < 25) printf("FAIL: %s (%u, %u)\n", what, a, b);
    gFailures++;
  }
}

#include "gpu-model.h"

/* COMBINE's reference is the CPU path itself (xenos_cpu_draw.c), taken in whole so that the build line stays as it is. */
#define clamp01 xcd_clamp01
#include "xenos_cpu_draw.c"
#undef clamp01

static uint32_t seedState;
static uint32_t rnd(uint32_t n) { seedState = seedState * 1664525u + 1013904223u; return (seedState >> 8) % n; }

enum { S = 32, kGpu = 0x08210000, kVertex = 0x1000, kUV = 0x2000, kRect = 0x3000, kTexture = 0x4000, kTexture2 = 0x6000, kPicture = 0x10000,
       kCommand = 0x20000, kMaxWords = 1 << 15, kWords = (kCommand + kMaxWords * 4) / 4 };
static uint32_t gMemory[kWords];
static uint32_t (*gEdram)[kTilePixels];
static Model gModel;
static unsigned gPixels, gOff1;

/* Where texel (x, y) of texture k lies: linear rows of 64 words for one level; tiled (pitch 32, one block), as G-05 makes its
   levels and as the model's GL sampling wants them, for the trilinear frames. */
static uint32_t texWord(uint32_t trilinear, uint32_t k, uint32_t x, uint32_t y) {
  return (k ? kTexture2 : kTexture) / 4 + (trilinear ? xenos_tile_word(x, y) : y * 64 + x);
}

static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* GL's result for one pixel: f the fragment's colour, t the texel (0 to 1), c the environment colour. */
static void reference(uint32_t mode, XenosFragmentBase base, const double f[4], const double t[4], const double c[4], double out[4]) {
  const int rgb = base == XF_BASE_RGB;
  if (base == XF_BASE_ALPHA) {            /* table 3.22/3.23, ALPHA: C = Cf in every mode; A = At (REPLACE) or Af At */
    for (int k = 0; k < 3; k++) out[k] = f[k];
    out[3] = mode == XF_REPLACE ? t[3] : f[3] * t[3];
    return;
  }
  if (base == XF_BASE_INTENSITY) {        /* INTENSITY: It in place of Ct and At, and alpha by the colour's formula with Ac */
    const double i = t[0];
    for (int k = 0; k < 4; k++) {
      switch (mode) {
        case XF_REPLACE: out[k] = i; break;
        case XF_MODULATE: out[k] = f[k] * i; break;
        case XF_BLEND: out[k] = f[k] * (1 - i) + c[k] * i; break;
        default: out[k] = clamp01(f[k] + i); break;
      }
    }
    return;
  }
  for (int k = 0; k < 3; k++) {
    switch (mode) {
      case XF_REPLACE: out[k] = t[k]; break;
      case XF_MODULATE: out[k] = f[k] * t[k]; break;
      case XF_DECAL: out[k] = rgb ? t[k] : f[k] * (1 - t[3]) + t[k] * t[3]; break;
      case XF_BLEND: out[k] = f[k] * (1 - t[k]) + c[k] * t[k]; break;
      default: out[k] = clamp01(f[k] + t[k]); break;
    }
  }
  if (rgb || mode == XF_DECAL) out[3] = f[3];
  else out[3] = mode == XF_REPLACE ? t[3] : f[3] * t[3];
}

static void putFloat(uint32_t offset, float v) { gMemory[offset / 4] = xenos_float(v); }

static const char *frame(XenosFragmentKey key, uint32_t seed) {
  double a[4], bx[4], by[4], env[4], fraction = 0;
  float envf[4];
  seedState = seed * 2654435761u + key.mode * 7 + key.base + key.trilinear * 1000003u;
  memset(gMemory, 0, sizeof gMemory);
  for (int k = 0; k < 4; k++) {
    const uint32_t kind = rnd(6);
    if (kind == 0) { a[k] = 0; bx[k] = by[k] = 0; }
    else if (kind == 1) { a[k] = 1; bx[k] = by[k] = 0; }
    else { a[k] = 0.2 + rnd(601) / 1000.0; bx[k] = ((double)rnd(601) - 300) / 1000 / S; by[k] = ((double)rnd(601) - 300) / 1000 / S; }
    env[k] = rnd(256) / 255.0;
    envf[k] = (float)env[k];
  }
  /* The texture: 32 x 32 ARGB in rows of 64 (256 bytes, as the model wants a linear texture); trilinear: a second one. */
  for (uint32_t k = 0; k <= key.trilinear; k++)
    for (uint32_t y = 0; y < S; y++)
      for (uint32_t x = 0; x < S; x++) {
        uint32_t texel = rnd(65536) << 16 | rnd(65536);
        if (key.base == XF_BASE_INTENSITY) texel = (texel & 255) * 0x01010101u;   /* (I, I, I, I), as xenos_texture makes it */
        gMemory[texWord(key.trilinear, k, x, y)] = texel;   /* ALPHA keeps random colour channels, which it must ignore */
      }
  if (key.trilinear) {
    const uint32_t kind = rnd(8);
    fraction = kind == 0 ? 0 : kind == 1 ? 1 : kind == 2 ? 0.5 : rnd(1u << 20) / (double)(1u << 20);
  }
  /* Six vertices (two triangles), clip coordinates of a 32 x 32 viewport, colours of the gradient, coordinates 0 to 1. */
  {
    const float xs[6] = {0, S, 0, S, S, 0}, ys[6] = {0, 0, S, 0, S, S};
    for (int i = 0; i < 6; i++) {
      const uint32_t at = kVertex + 32 * i;
      putFloat(at, 2 * xs[i] / S - 1); putFloat(at + 4, 1 - 2 * ys[i] / S); putFloat(at + 8, 0); putFloat(at + 12, 1);
      for (int k = 0; k < 4; k++) putFloat(at + 16 + 4 * k, (float)(a[k] + bx[k] * xs[i] + by[k] * ys[i]));
      putFloat(kUV + 8 * i, xs[i] / S); putFloat(kUV + 8 * i + 4, ys[i] / S);
    }
  }
  {
    static const float quad[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0}, uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++) putFloat(kRect + 4 * i, quad[i]);
    for (int i = 0; i < 8; i++) putFloat(kRect + 0x40 + 4 * i, uv[i]);
  }
  XenosBands plan;
  XenosState state;
  XenosCmd cmd;
  xenos_bands_plan(&plan, S, S, 0);
  xenos_cmd_init(&cmd, gMemory + kCommand / 4, kMaxWords);
  xenos_wait_idle(&cmd);
  xenos_sync_memory(&cmd, kGpu + kVertex, 0x2000, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(&cmd, kGpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  if (!key.trilinear && !xenos_fragment_load(&cmd, key, envf)) return "load";
  if (key.trilinear) {
    if (!xenos_fragment_load_shaders(&cmd, key)) return "load";
    xenos_fragment_constants(&cmd, envf, (float)fraction);
  }
  xenos_reg(&cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_state_default(&state, S, S);
  xenos_state_emit(&cmd, &state);
  xenos_band_begin(&cmd, &plan, 0);
  /* Texture fetch constant 0 (and 1): 8888, linear with pitch 64 (trilinear: tiled, pitch 32), clamped to the last texel in x and y, point sampled, swizzle
     Y Z W X. */
  xenos_type3(&cmd, XENOS_OP_SET_CONSTANT, 1 + 6 * (1 + key.trilinear));
  xenos_put(&cmd, 0x00010000);
  for (uint32_t k = 0; k <= key.trilinear; k++) {
    xenos_put(&cmd, key.trilinear ? 1u << 31 | (32u >> 5) << 22 | 2u << 10 | 2u << 13 : (64u >> 5) << 22 | 2u << 10 | 2u << 13);
    xenos_put(&cmd, (kGpu + (k ? kTexture2 : kTexture)) | 6);
    xenos_put(&cmd, (S - 1u) << 13 | (S - 1u));
    xenos_put(&cmd, 1u << 1 | 2u << 4 | 3u << 7 | 0u << 10);
    xenos_put(&cmd, 0);
    xenos_put(&cmd, 0x00000200);
  }
  xenos_vertices(&cmd, kGpu + kVertex, 6 * 32, kGpu + kUV, 6 * 8);
  xenos_draw(&cmd, XENOS_PRIM_TRILIST, 6);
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
  gModel.glTextures = (int)key.trilinear;          /* the model takes a fetch's own constant only so */
  runModel(&gModel, gMemory + kCommand / 4, cmd.count);
  if (gModel.error) return gModel.error;
  if (gModel.textures != 2) return "not two textured triangles";
  for (uint32_t y = 0; y < S; y++)
    for (uint32_t x = 0; x < S; x++) {
      const uint32_t texel = gMemory[texWord(key.trilinear, 0, x, y)], got = gMemory[kPicture / 4 + xenos_band_word(&plan, x, y)];
      const uint32_t texel2 = key.trilinear ? gMemory[texWord(1, 1, x, y)] : texel;
      double f[4], t[4], out[4];
      for (int k = 0; k < 4; k++) {                 /* GL 2.0 3.8.8: (1 - f) tau1 + f tau2 */
        const unsigned shift = k == 3 ? 24 : 16 - 8 * k;
        t[k] = ((1 - fraction) * (texel >> shift & 255) + fraction * (texel2 >> shift & 255)) / 255.0;
      }
      for (int k = 0; k < 4; k++) f[k] = a[k] + bx[k] * (x + 0.5) + by[k] * (y + 0.5);
      reference(key.mode, key.base, f, t, env, out);
      gPixels++;
      for (int k = 0; k < 4; k++) {
        const unsigned shift = k == 3 ? 24 : 16 - 8 * k;
        const int want = (int)floor(clamp01(out[k]) * 255 + 0.5), have = (int)(got >> shift & 255);
        if (abs(want - have) > 1) {
          printf("  mode 0x%x base %d trilinear %u seed %u pixel %u,%u channel %d: model %d, GL %d\n", key.mode, key.base, key.trilinear, seed, x, y, k, have, want);
          return "pixel";
        }
        if (want != have) gOff1++;
      }
    }
  return NULL;
}

/* COMBINE: one unit, [0] the colour's part and [1] the alpha's, in GL's names. */
typedef struct { uint32_t function[2], source[2][3], operand[2][3], scale[2]; } CombineCase;
static unsigned gCombinePixels, gCombineOff1;

static const char *combineFrame(const CombineCase *c, XenosFragmentBase base, uint32_t seed) {
  static uint32_t cpuPicture[S * S];
  static uint8_t alphaBytes[S * 64];
  double a[4], bx[4], by[4], env[4];
  float envf[4];
  XenosFragmentKey key;
  memset(&key, 0, sizeof key);
  key.mode = XF_COMBINE;
  key.base = base;
  key.combine[0] = xenos_fragment_combine_part(c->function[0], c->source[0], c->operand[0], c->scale[0], 0);
  key.combine[1] = xenos_fragment_combine_part(c->function[1], c->source[1], c->operand[1], c->scale[1], 1);
  if (!key.combine[0] || !key.combine[1] || !xenos_fragment_known(key)) return "key";
  seedState = seed * 2654435761u + key.combine[0] * 7 + key.combine[1] * 13 + (uint32_t)base;
  memset(gMemory, 0, sizeof gMemory);
  for (int k = 0; k < 4; k++) {                         /* the colour stays in [0, 1], as GL clamps it before the environment */
    const uint32_t kind = rnd(6);
    if (kind == 0) { a[k] = 0; bx[k] = by[k] = 0; }
    else if (kind == 1) { a[k] = 1; bx[k] = by[k] = 0; }
    else { a[k] = 0.3 + rnd(401) / 1000.0; bx[k] = ((double)rnd(301) - 150) / 1000 / S; by[k] = ((double)rnd(301) - 150) / 1000 / S; }
    env[k] = rnd(256) / 255.0;
    envf[k] = (float)env[k];
  }
  for (uint32_t y = 0; y < S; y++)
    for (uint32_t x = 0; x < S; x++) {
      uint32_t texel = rnd(65536) << 16 | rnd(65536);
      if (base == XF_BASE_INTENSITY) texel = (texel & 255) * 0x01010101u;
      gMemory[texWord(0, 0, x, y)] = texel;             /* RGB keeps a random alpha and ALPHA random colours: both must be ignored */
      alphaBytes[y * 64 + x] = (uint8_t)(texel >> 24);
    }
  {
    const float xs[6] = {0, S, 0, S, S, 0}, ys[6] = {0, 0, S, 0, S, S};
    for (int i = 0; i < 6; i++) {
      const uint32_t at = kVertex + 32 * i;
      putFloat(at, 2 * xs[i] / S - 1); putFloat(at + 4, 1 - 2 * ys[i] / S); putFloat(at + 8, 0); putFloat(at + 12, 1);
      for (int k = 0; k < 4; k++) putFloat(at + 16 + 4 * k, (float)(a[k] + bx[k] * xs[i] + by[k] * ys[i]));
      putFloat(kUV + 8 * i, xs[i] / S); putFloat(kUV + 8 * i + 4, ys[i] / S);
    }
  }
  {
    static const float quad[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0}, uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++) putFloat(kRect + 4 * i, quad[i]);
    for (int i = 0; i < 8; i++) putFloat(kRect + 0x40 + 4 * i, uv[i]);
  }
  XenosBands plan;
  XenosState state;
  XenosCmd cmd;
  xenos_bands_plan(&plan, S, S, 0);
  xenos_cmd_init(&cmd, gMemory + kCommand / 4, kMaxWords);
  xenos_wait_idle(&cmd);
  xenos_sync_memory(&cmd, kGpu + kVertex, 0x2000, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(&cmd, kGpu + kRect, 4096, XENOS_COHER_VERTEX_CACHE);
  if (!xenos_fragment_load_shaders(&cmd, key)) return "load";
  xenos_fragment_constants_combine(&cmd, envf, NULL);
  xenos_reg(&cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_state_default(&state, S, S);
  xenos_state_emit(&cmd, &state);
  xenos_band_begin(&cmd, &plan, 0);
  xenos_type3(&cmd, XENOS_OP_SET_CONSTANT, 1 + 6);      /* texture fetch constant 0, as frame()'s */
  xenos_put(&cmd, 0x00010000);
  xenos_put(&cmd, (64u >> 5) << 22 | 2u << 10 | 2u << 13);
  xenos_put(&cmd, (kGpu + kTexture) | 6);
  xenos_put(&cmd, (S - 1u) << 13 | (S - 1u));
  xenos_put(&cmd, 1u << 1 | 2u << 4 | 3u << 7 | 0u << 10);
  xenos_put(&cmd, 0);
  xenos_put(&cmd, 0x00000200);
  xenos_vertices(&cmd, kGpu + kVertex, 6 * 32, kGpu + kUV, 6 * 8);
  xenos_draw(&cmd, XENOS_PRIM_TRILIST, 6);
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
  runModel(&gModel, gMemory + kCommand / 4, cmd.count);
  if (gModel.error) return gModel.error;
  if (gModel.textures != 2) return "not two textured triangles";
  {                                                    /* the same quad by the CPU path: a rectangle texture, coordinates in texels */
    static const double cx[4] = {0, S, S, 0}, cy[4] = {0, 0, S, S};
    XenosCpuState st;
    XenosCpuVertex v[4];
    XenosCpuUnit *n = &st.unit[0];
    const XenosCpuTarget target = {cpuPicture, S, S};
    memset(&st, 0, sizeof st);
    memset(v, 0, sizeof v);
    memset(cpuPicture, 0, sizeof cpuPicture);
    n->enabled = 1;
    n->texture.pixels = base == XF_BASE_ALPHA ? (const void *)alphaBytes : (const void *)(gMemory + kTexture / 4);
    n->texture.width = n->texture.height = S;
    n->texture.row = 64;
    n->texture.magFilter = n->texture.minFilter = XCD_NEAREST;
    n->texture.wrapS = n->texture.wrapT = XCD_CLAMP_TO_EDGE;
    n->texture.format = base == XF_BASE_ALPHA ? XCD_TEX_ALPHA : base == XF_BASE_RGB ? XCD_TEX_RGB : XCD_TEX_RGBA;
    n->mode = XCD_COMBINE;
    n->combineRGB = c->function[0]; n->combineAlpha = c->function[1];
    for (int k = 0; k < 3; k++) {
      n->sourceRGB[k] = c->source[0][k]; n->sourceAlpha[k] = c->source[1][k];
      n->operandRGB[k] = c->operand[0][k]; n->operandAlpha[k] = c->operand[1][k];
    }
    n->scaleRGB = c->scale[0]; n->scaleAlpha = c->scale[1];
    for (int k = 0; k < 4; k++) n->constant[k] = env[k];
    st.colorMask = 15;
    for (int i = 0; i < 4; i++) {
      v[i].x = cx[i]; v[i].y = S - cy[i];
      for (int k = 0; k < 4; k++) v[i].color[k] = a[k] + bx[k] * cx[i] + by[k] * cy[i];
      v[i].st[0][0] = cx[i]; v[i].st[0][1] = cy[i];
    }
    if (xenos_cpu_check(&st, 4) != XCD_OK) return "the CPU path refuses the case";
    if (xenos_cpu_draw(&target, &st, v, 4, 0) != S * S) return "the CPU path did not draw every pixel";
  }
  for (uint32_t y = 0; y < S; y++)
    for (uint32_t x = 0; x < S; x++) {
      const uint32_t got = gMemory[kPicture / 4 + xenos_band_word(&plan, x, y)], cpu = cpuPicture[y * S + x];
      gCombinePixels++;
      for (int k = 0; k < 4; k++) {
        const unsigned shift = k == 3 ? 24 : 16 - 8 * k;
        const int want = (int)(cpu >> shift & 255), have = (int)(got >> shift & 255);
        if (abs(want - have) > 1) {
          printf("  combine 0x%08x 0x%08x base %d seed %u pixel %u,%u channel %d: model %d, CPU path %d\n", key.combine[0], key.combine[1], (int)base, seed, x, y, k, have, want);
          return "pixel";
        }
        if (want != have) gCombineOff1++;
      }
    }
  return NULL;
}

static void combineTests(void) {
  static const uint32_t functions[6] = {0x1e01, 0x2100, 0x0104, 0x8574, 0x8575, 0x84e7};
  static const uint32_t sources[4] = {0x1702, 0x8576, 0x8577, 0x8578}, scales[4] = {1, 1, 2, 4};
  /* CoreGraphics' set A (xenos_compose.c): colour PREVIOUS x TEXTURE, alpha PREVIOUS x TEXTURE, scales 1 */
  static const CombineCase setA = {{0x2100, 0x2100}, {{0x8578, 0x1702, 0x8576}, {0x8578, 0x1702, 0x8576}}, {{0x0300, 0x0300, 0x0302}, {0x0302, 0x0302, 0x0302}}, {1, 1}};
  unsigned frames = 0, bad = 0;
  uint32_t pick = 12345;
  for (int f0 = 0; f0 < 6; f0++)
    for (int f1 = 0; f1 < 6; f1++)
      for (uint32_t rep = 0; rep < 25; rep++) {
        CombineCase c;
        XenosFragmentBase base;
        const char *problem;
        c.function[0] = functions[f0]; c.function[1] = functions[f1];
        for (int part = 0; part < 2; part++) {
          for (int k = 0; k < 3; k++) {
            pick = pick * 1664525u + 1013904223u; c.source[part][k] = sources[pick >> 12 & 3];
            pick = pick * 1664525u + 1013904223u; c.operand[part][k] = 0x0300 + (part ? 2 + (pick >> 12 & 1) : pick >> 12 & 3);
          }
          pick = pick * 1664525u + 1013904223u; c.scale[part] = scales[pick >> 12 & 3];
        }
        pick = pick * 1664525u + 1013904223u; base = (XenosFragmentBase)(pick >> 12 & 3);
        xenos_fragment_combine_reset();
        problem = combineFrame(&c, base, rep + 1);
        if (problem && bad++ < 5) printf("  combine functions 0x%x 0x%x base %d rep %u: %s\n", c.function[0], c.function[1], (int)base, rep, problem);
        expect(problem == NULL, "a COMBINE frame against the CPU path", (uint32_t)(f0 * 6 + f1), rep);
        frames++;
      }
  for (int b = 0; b < 4; b++)
    for (uint32_t seed = 1; seed <= 10; seed++) {
      const char *problem;
      xenos_fragment_combine_reset();
      problem = combineFrame(&setA, (XenosFragmentBase)b, seed);
      if (problem && bad++ < 5) printf("  combine set A base %d seed %u: %s\n", b, seed, problem);
      expect(problem == NULL, "CoreGraphics' set A against the CPU path", (uint32_t)b, seed);
      frames++;
    }
  /* The key and the keeping. */
  {
    const uint32_t src[3] = {0x1702, 0x8578, 0x8576}, opd[3] = {0x0300, 0x0301, 0x0302}, opdA[3] = {0x0302, 0x0303, 0x0302}, crossbar[3] = {0x84c1, 0x8578, 0x8576};
    XenosFragmentKey key, two;
    const XenosShader *s;
    memset(&key, 0, sizeof key);
    key.mode = XF_COMBINE;
    key.combine[0] = xenos_fragment_combine_part(0x8575, src, opd, 2, 0);
    key.combine[1] = xenos_fragment_combine_part(0x2100, src, opdA, 1, 1);
    expect(key.combine[0] == (XF_COMBINE_VALID | 4u | 1u << 3 | (0u | 0u << 2) << 5 | (3u | 1u << 2) << 9 | (1u | 2u << 2) << 13) &&
           key.combine[1] == (XF_COMBINE_VALID | 1u | (0u | 2u << 2) << 5 | (3u | 3u << 2) << 9), "the parts' words", key.combine[0], key.combine[1]);
    expect(xenos_fragment_combine_part(0x8575, src, opd, 1, 1) == 0 && xenos_fragment_combine_part(0x2100, crossbar, opd, 1, 0) == 0 &&
           xenos_fragment_combine_part(0x2100, src, opd, 3, 0) == 0 && xenos_fragment_combine_part(0x86ae, src, opd, 1, 0) == 0 &&
           xenos_fragment_combine_part(0x2101, src, opd, 1, 0) == 0, "not taken: a colour operand in alpha, TEXTUREn, a scale of 3, DOT3, DECAL", 0, 0);
    xenos_fragment_combine_reset();
    s = xenos_fragment_shader(key);
    expect(xenos_fragment_known(key) && s && s->kind == XENOS_SHADER_PIXEL && xenos_shader_valid(s) && s == xenos_fragment_shader(key), "a valid COMBINE shader, kept", 0, 0);
    {
      XenosFragmentKey tri = key, half = key, bare = key;
      tri.trilinear = 1;
      half.combine[1] = 0;
      bare.mode = XF_MODULATE;
      expect(!xenos_fragment_known(tri) && !xenos_fragment_known(half) && !xenos_fragment_known(bare) && !xenos_fragment_shader(half),
             "not made: COMBINE with trilinear, without a part's word, and a part's word on another mode", 0, 0);
    }
    /* two units: COMBINE over MODULATE, MODULATE over COMBINE, both; valid and different (the model does not run them here) */
    two = key; two.mode1 = XF_MODULATE; two.base1 = XF_BASE_RGB;
    {
      XenosFragmentKey b = key, both = key;
      const XenosShader *sa = xenos_fragment_shader(two), *sb, *sc;
      b.mode = XF_MODULATE; b.combine[0] = b.combine[1] = 0; b.mode1 = XF_COMBINE; b.combine1[0] = key.combine[0]; b.combine1[1] = key.combine[1];
      both.mode1 = XF_COMBINE; both.base1 = XF_BASE_ALPHA; both.combine1[0] = key.combine[0]; both.combine1[1] = key.combine[1];
      sb = xenos_fragment_shader(b);
      sc = xenos_fragment_shader(both);
      expect(sa && sb && sc && xenos_shader_valid(sa) && xenos_shader_valid(sb) && xenos_shader_valid(sc) && sa != sb && sb != sc && sa != s &&
             sa == xenos_fragment_shader(two) && sc == xenos_fragment_shader(both), "two units with COMBINE: valid shaders, kept", 0, 0);
      b.mode = XF_ADD;
      expect(!xenos_fragment_known(b), "unit 0's ADD still not under a unit 1", 0, 0);
    }
    /* the limit: XF_COMBINE_SHADERS kept, the next NULL, all there again after the reset */
    xenos_fragment_combine_reset();
    {
      unsigned made = 0, refused = 0;
      for (uint32_t i = 0; i < XF_COMBINE_SHADERS + 3; i++) {
        XenosFragmentKey k = key;
        const uint32_t s3[3] = {sources[i & 3], sources[i >> 2 & 3], sources[i >> 4 & 3]};
        k.combine[0] = xenos_fragment_combine_part(0x8575, s3, opd, 1u << (i >> 6), 0);
        if (xenos_fragment_shader(k)) made++; else refused++;
      }
      expect(made == XF_COMBINE_SHADERS && refused == 3, "the limit of kept COMBINE shaders", made, refused);
      xenos_fragment_combine_reset();
      expect(xenos_fragment_shader(key) != NULL, "after the reset", 0, 0);
    }
  }
  printf("COMBINE frames %u (one unit, against the CPU path), pixels %u, channels 1 off %u\n", frames, gCombinePixels, gCombineOff1);
}

int main(void) {
  static const uint32_t modes[5] = {XF_REPLACE, XF_MODULATE, XF_DECAL, XF_BLEND, XF_ADD};
  gEdram = malloc(XENOS_EDRAM_TILES * sizeof *gEdram);
  /* The shaders: valid for XenosGPU's check, built once, different for each key, the vertex shader as its parts. */
  for (int m = 0; m < 5; m++)
    for (int b = 0; b < 4; b++) {
      const XenosFragmentKey key = {modes[m], (XenosFragmentBase)b, 0};
      const XenosShader *s = xenos_fragment_shader(key);
      if (modes[m] == XF_DECAL && b >= 2) { expect(s == NULL && !xenos_fragment_known(key), "DECAL of ALPHA or INTENSITY not made", (uint32_t)m, (uint32_t)b); continue; }
      expect(s && s->kind == XENOS_SHADER_PIXEL && xenos_shader_valid(s) && s == xenos_fragment_shader(key), "a valid shader, kept", (uint32_t)m, (uint32_t)b);
      for (int m2 = 0; m2 < 5; m2++)
        for (int b2 = 0; b2 < 4; b2++) {
          const XenosFragmentKey other = {modes[m2], (XenosFragmentBase)b2, 0};
          const XenosShader *o = xenos_fragment_shader(other);
          /* Equal where GL makes the results equal: RGB's REPLACE and DECAL; INTENSITY's REPLACE and MODULATE and RGBA's (texel
             (I, I, I, I)); ALPHA's MODULATE, BLEND and ADD (all Cf, Af At). */
          const int rgbPair = b == 1 && b2 == 1 && ((modes[m] == XF_REPLACE && modes[m2] == XF_DECAL) || (modes[m2] == XF_REPLACE && modes[m] == XF_DECAL));
          const int intensityPair = m == m2 && (modes[m] == XF_REPLACE || modes[m] == XF_MODULATE) && ((b == 3 && b2 == 0) || (b == 0 && b2 == 3));
          const int alphaPair = b == 2 && b2 == 2 && modes[m] != XF_REPLACE && modes[m2] != XF_REPLACE;
          if (o == NULL || (m == m2 && b == b2)) continue;
          expect(o->count != s->count || memcmp(o->words, s->words, s->count * 4) != 0 || rgbPair || intensityPair || alphaPair,
                 "shaders differ (but where GL makes them equal)", (uint32_t)(m * 4 + b), (uint32_t)(m2 * 4 + b2));
          if (intensityPair || alphaPair)
            expect(o->count == s->count && memcmp(o->words, s->words, s->count * 4) == 0, "shaders GL makes equal are equal", (uint32_t)(m * 4 + b), (uint32_t)(m2 * 4 + b2));
        }
    }
  /* Trilinear: valid, kept, the single one's with one fetch and two ALU instructions more; its second fetch from slot 1. */
  for (int m = 0; m < 5; m++)
    for (int b = 0; b < 4; b++) {
      const XenosFragmentKey one = {modes[m], (XenosFragmentBase)b, 0}, two = {modes[m], (XenosFragmentBase)b, 1};
      const XenosShader *s1 = xenos_fragment_shader(one), *s2 = xenos_fragment_shader(two);
      if (s1 == NULL) { expect(s2 == NULL, "no trilinear shader where the single one is not made", (uint32_t)m, (uint32_t)b); continue; }
      expect(s2 && s2 != s1 && xenos_shader_valid(s2) && s2 == xenos_fragment_shader(two) && s2->count == s1->count + 9,
             "a valid trilinear shader, kept, one fetch and two ALU instructions longer", (uint32_t)m, (uint32_t)b);
      expect(s2 && (s2->words[6] >> 20 & 0x1F) == 0 && (s2->words[9] >> 20 & 0x1F) == 1 && (s2->words[9] >> 12 & 0x3F) == 3,
             "its fetches: slot 0 into r2, slot 1 into r3", (uint32_t)m, (uint32_t)b);
    }
  {
    const XenosFragmentKey bad3 = {XF_MODULATE, XF_BASE_RGBA, 2};
    expect(!xenos_fragment_known(bad3) && !xenos_fragment_shader(bad3), "no third kind of fetch", 0, 0);
  }
  expect(xenos_shader_valid(xenos_fragment_vertex_shader()) && xenos_fragment_vertex_shader()->count == 27, "the vertex shader", 0, 0);
  {
    const uint32_t *v = xenos_fragment_vertex_shader()->words;
    expect(v[9] == 0x01481000 && v[12] == 0x01482000 && v[14] == 0x00000408, "its position and colour fetches as the vertex-colour shader's", v[9], v[12]);
    expect(v[15] == 0x0B483000 && v[16] == 0x00253B48 && v[17] == 0x00000002, "its coordinate fetch as the display shader's, into r3", v[15], v[16]);
  }
  {
    const XenosFragmentKey bad = {0x8570, XF_BASE_RGBA, 0}, bad2 = {XF_MODULATE, (XenosFragmentBase)4, 0};
    XenosFragmentKey k;
    expect(!xenos_fragment_known(bad) && !xenos_fragment_shader(bad) && !xenos_fragment_known(bad2), "COMBINE and unknown bases are not made", 0, 0);
    expect(xenos_fragment_key(XF_DECAL, 0x8058, &k) && k.base == XF_BASE_RGBA && xenos_fragment_key(XF_DECAL, 0x8051, &k) && k.base == XF_BASE_RGB &&
           !xenos_fragment_key(XF_DECAL, 0x8040, &k) && !xenos_fragment_key(XF_DECAL, 0x8045, &k) && !xenos_fragment_key(XF_DECAL, 0x803c, &k) &&
           !xenos_fragment_key(XF_DECAL, 0x804b, &k) && xenos_fragment_key(XF_BLEND, 0x8045, &k) && k.base == XF_BASE_RGBA && k.mode == XF_BLEND &&
           !xenos_fragment_key(0x8570, 0x8058, &k) && !xenos_fragment_key(XF_REPLACE, 0x8c40, &k), "keys: DECAL only for RGB and RGBA", 0, 0);
  }
  expect(xenos_fragment_base(0x8058) == XF_BASE_RGBA && xenos_fragment_base(0x1908) == XF_BASE_RGBA && xenos_fragment_base(0x8051) == XF_BASE_RGB &&
         xenos_fragment_base(0x1907) == XF_BASE_RGB && xenos_fragment_base(0x1906) == XF_BASE_ALPHA && xenos_fragment_base(0x1909) == XF_BASE_RGB &&
         xenos_fragment_base(0x190a) == XF_BASE_RGBA && xenos_fragment_base(0x804b) == XF_BASE_INTENSITY && xenos_fragment_base(0x8c40) == -1,
         "base formats (LUMINANCE as RGB, LUMINANCE_ALPHA as RGBA)", 0, 0);
  for (uint32_t tri = 0; tri <= 1; tri++)
  for (int m = 0; m < 5; m++)
    for (int b = 0; b < 4; b++) {
      const XenosFragmentKey key = {modes[m], (XenosFragmentBase)b, tri};
      if (modes[m] == XF_DECAL && b >= 2) continue;
      unsigned bad = 0;
      for (uint32_t seed = 1; seed <= (tri ? 300u : 500u); seed++) {
        const char *problem = frame(key, seed);
        if (problem && bad++ < 3) printf("  mode 0x%x base %d seed %u: %s\n", key.mode, b, seed, problem);
        expect(problem == NULL, "a frame", key.mode, seed);
      }
    }
  printf("frames 14400 (9,000 one level, 5,400 trilinear), pixels %u, channels 1 off %u\n", gPixels, gOff1);
  combineTests();
  printf("test-fragment: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
