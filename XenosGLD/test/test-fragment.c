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
  printf("test-fragment: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
