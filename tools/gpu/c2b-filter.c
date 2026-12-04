/*
 * c2b-filter.c: GPU plan step 4.3, C2 part c2b. How the Xenos GPU filters a stretched copy (the 2D path's scaled copies of
 * c2a), against the model (libxenos/xenos_sample.h) and against Apple's GLRendererFloat.
 *
 *   c2b-filter --gpu DIR        (the Xbox, XenosGPU running) every case drawn by the GPU through libxenos and by
 *                               GLRendererFloat, the model computed; the pictures written to DIR; a short summary
 *   c2b-filter --selftest DIR   (no GPU: the G5 or the Xbox) the same with the model in place of the GPU
 *   c2b-filter --analyse DIR    (anywhere, also this computer) the measurements and the verdict from DIR's pictures
 *   c2b-filter --analyse-selftest   the analysis on made-up pictures from known filters
 *
 * The cases: ramps between two texels (where the hardware puts texel centres and how fine its weights are), a 64 x 48
 * source scaled from 1/4 to 120 times in each direction (also fractions, a mirror), the menu bar's 16 x 20 over 1,920 pixels,
 * nearest samples exactly on texel edges, blended, faded and alpha-tested copies. Each copy is drawn over a background.
 *
 * The analysis, per the criteria in docs/gpu-driver-plan.md (c2b):
 *  - the GPU against GLRendererFloat, red, green and blue: nearest REPLACE exact, everything else at most 1 off, a faded
 *    blended copy 2 (the owner's limit); nearest samples within 1/64 texel of a texel edge left out (r3c's "off the edges");
 *  - the GPU against a family of filter models (texel centre at i + 1/2 or at i; the fraction of the sample position in
 *    whole steps of 1/2^N, cut or rounded; the colour cut or rounded; blended and faded from the 8-bit sample as the 2D path's
 *    reference does, or from the unrounded one, rounded once): the models that give the GPU's pixels exactly. A
 *    pixel whose result under that model changes when its sample moves by 1/65536 texel (in s or t, either way) may be any
 *    of those results (float rounding there picks a side; counted as "ambiguous"); nearest pixels likewise (the texel under
 *    the sample);
 *  - written down: where a ramp crosses half way (GL: at s = 1), the levels a ramp takes and the width of its steps, the
 *    side the GPU takes at exact texel edges with nearest filtering, the alpha byte (reported only).
 *
 * C3 part c3b: `--shader` before the mode draws the linear copies through the filter pixel shader (xenos_2d_shader_filter);
 * the case files then start with "c3b" and the analysis judges them by c3b's criteria in docs/gpu-driver-plan.md:
 *  - against GLRendererFloat: linear copies without blending at most 1 off, blended or faded ones 2, nearest as in c2b;
 *  - against four models of the shader (libxenos's xenos_2d_filtered: the colour rounded, blended unrounded; and the colour cut,
 *    and / or blended from the 8-bit colour): one of them within 1 of every linear pixel, and 1 off only where the value it
 *    rounds lies within 1/1000 of a half (a tie: the GPU's last float bits; the owner's rule after c3b's first run, which had
 *    wanted 99 % exact);
 *  - for a case beyond its GL limit, the shift of the sample position (in 1/64 texel, s and t apart) that makes xenos_2d_filtered
 *    fit the GPU best (as c2c found the nearest sample shifted when shrinking);
 *  - for alpha-tested cases, the pixels left as the background by the GPU and not by GL, and the other way round (reported).
 * A case number after DIR draws only that case (c3b's single drawing first).
 */
#include "xenos_2d.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef C2B_HOST
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include "xenos_client.h"
#endif

enum { P_RAMP_X, P_RAMP_Y, P_PREMULTIPLIED, P_OPAQUE };
enum { MAX_W = 1920, MAX_H = 1080, MAX_SRC = 64 * 48 };

typedef struct {
  const char *name;
  uint32_t W, H, pattern, w, h;
  float s0, t0, ds, dt;          /* s, t at the rectangle's left and top edges; per pixel to the right and down */
  int linear, mode, fade, alphaTest;
  int shader;                    /* c3b: linear copies through the filter shader */
} Case;

#define N_CASES 40
static Case cases[N_CASES];
static unsigned caseCount;

static void add(const char *name, uint32_t W, uint32_t H, uint32_t pattern, uint32_t w, uint32_t h, double s0, double t0,
                double ds, double dt, int linear, int mode, int fade, int alphaTest) {
  Case *c = &cases[caseCount++];
  c->name = name; c->W = W; c->H = H; c->pattern = pattern; c->w = w; c->h = h;
  c->s0 = (float)s0; c->t0 = (float)t0; c->ds = (float)ds; c->dt = (float)dt;
  c->linear = linear; c->mode = mode; c->fade = fade; c->alphaTest = alphaTest;
}

/* A 64 x 48 source scaled by (sx, sy), the rectangle at most 256 x 192, starting at (s0, t0). */
static void scaled(const char *name, double sx, double sy, double s0, double t0, int linear) {
  uint32_t w = (uint32_t)(64 * fabs(sx) + 0.5), h = (uint32_t)(48 * fabs(sy) + 0.5);
  if (w > 256) w = 256;
  if (h > 192) h = 192;
  if (w == 0) w = 1;
  if (h == 0) h = 1;
  add(name, 64, 48, P_PREMULTIPLIED, w, h, s0, t0, 1 / sx, 1 / sy, linear, XENOS_2D_REPLACE, 0, 0);
}

static void makeCases(int shader) {
  int linear;
  unsigned i;
  caseCount = 0;
  for (linear = 1; linear >= 0; linear--) {
    add(linear ? "ramp-x linear" : "ramp-x nearest", 2, 1, P_RAMP_X, 1920, 2, 0, 0.5, 2.0 / 1920, 0, linear, XENOS_2D_REPLACE, 0, 0);
    add(linear ? "ramp-y linear" : "ramp-y nearest", 1, 2, P_RAMP_Y, 2, 1080, 0.5, 0, 0, 2.0 / 1080, linear, XENOS_2D_REPLACE, 0, 0);
    scaled(linear ? "1/4 x 1/4 linear" : "1/4 x 1/4 nearest", 0.25, 0.25, 0.3, 0.1, linear);
    scaled(linear ? "1/2 x 2 linear" : "1/2 x 2 nearest", 0.5, 2, 0.6, 0.35, linear);
    scaled(linear ? "0.9 x 1.1 linear" : "0.9 x 1.1 nearest", 0.9, 1.1, 0.15, 0.4, linear);
    scaled(linear ? "1:1 at fractions linear" : "1:1 at fractions nearest", 1, 1, 0.3, 0.7, linear);
    scaled(linear ? "1.5 x 0.75 linear" : "1.5 x 0.75 nearest", 1.5, 0.75, 0.2, 0.55, linear);
    scaled(linear ? "3 x 3 linear" : "3 x 3 nearest", 3, 3, 1.1, 2.3, linear);
    scaled(linear ? "7.5 x 4 linear" : "7.5 x 4 nearest", 7.5, 4, 3.3, 5.6, linear);
    scaled(linear ? "32 x 32 linear" : "32 x 32 nearest", 32, 32, 20.4, 17.7, linear);
    scaled(linear ? "120 x 120 linear" : "120 x 120 nearest", 120, 120, 30.2, 22.6, linear);
    scaled(linear ? "mirrored -2 x -1.5 linear" : "mirrored -2 x -1.5 nearest", -2, -1.5, 60.3, 44.2, linear);
    add(linear ? "menu bar linear" : "menu bar nearest", 16, 20, P_OPAQUE, 1920, 20, 0, 0, 16.0 / 1920, 1, linear, XENOS_2D_REPLACE, 0, 0);
    add(linear ? "menu bar blended linear" : "menu bar blended nearest", 16, 20, P_PREMULTIPLIED, 1920, 20, 0, 0, 16.0 / 1920, 1, linear,
        XENOS_2D_PREMULTIPLIED, 0, 0);
    add(linear ? "3 x 3 blended linear" : "3 x 3 blended nearest", 64, 48, P_PREMULTIPLIED, 192, 144, 1.1, 2.3, 1 / 3.0, 1 / 3.0, linear,
        XENOS_2D_PREMULTIPLIED, 0, 0);
  }
  add("fine-x linear", 2, 1, P_RAMP_X, 1920, 1, 0.9, 0.5, 0.2 / 1920, 0, 1, XENOS_2D_REPLACE, 0, 0);
  add("fine-y linear", 1, 2, P_RAMP_Y, 1, 1080, 0.5, 0.9, 0, 0.2 / 1080, 1, XENOS_2D_REPLACE, 0, 0);
  add("1.5 x 1.5 faded blended linear", 64, 48, P_PREMULTIPLIED, 96, 72, 0.4, 0.3, 1 / 1.5, 1 / 1.5, 1, XENOS_2D_PREMULTIPLIED, 100, 0);
  add("2 x 2 alpha-tested nearest", 64, 48, P_PREMULTIPLIED, 128, 96, 0.3, 0.3, 0.5, 0.5, 0, XENOS_2D_REPLACE, 0, 1);
  add("2 x 2 alpha-tested opaque linear", 64, 48, P_OPAQUE, 128, 96, 0.3, 0.3, 0.5, 0.5, 1, XENOS_2D_REPLACE, 0, 1);
  add("edges nearest (1/2 x 1/2 from 0)", 64, 48, P_OPAQUE, 32, 24, 0, 0, 2, 2, 0, XENOS_2D_REPLACE, 0, 0);
  /* c3b: the menu bar as the desktop draws it (linear, alpha test GREATER 0, premultiplied blending), another alpha-tested
     blended copy, and a copy shrinking by 2.75 (c2c's) */
  add("menu bar alpha-tested blended linear", 16, 20, P_PREMULTIPLIED, 1920, 20, 0, 0, 16.0 / 1920, 1, 1, XENOS_2D_PREMULTIPLIED, 0, 1);
  add("3 x 3 alpha-tested blended linear", 64, 48, P_PREMULTIPLIED, 192, 144, 1.1, 2.3, 1 / 3.0, 1 / 3.0, 1, XENOS_2D_PREMULTIPLIED, 0, 1);
  scaled("1/2.75 x 1/2 linear", 1 / 2.75, 0.5, 0.27, 0.6, 1);
  for (i = 0; i < caseCount; i++) cases[i].shader = shader;
}

static uint32_t seed32;
static uint32_t rnd(uint32_t limit) { seed32 = seed32 * 1664525u + 1013904223u; return (seed32 >> 8) % limit; }

/* The source texels (ARGB words, W x H) and the background. */
static void makePictures(unsigned index, const Case *c, uint32_t *src, uint32_t *before) {
  uint32_t i;
  seed32 = 0x0c2b0000u + index * 7919u;
  for (i = 0; i < c->W * c->H; i++) {
    if (c->pattern == P_RAMP_X || c->pattern == P_RAMP_Y) {
      src[i] = i == 0 ? 0xff0000c0u : 0xffff4040u;       /* red 0 to 255, green 0 to 64, blue 192 to 64 */
    } else if (c->pattern == P_OPAQUE) {
      src[i] = 0xff000000u | rnd(1u << 24);
    } else {
      const uint32_t a = rnd(8) == 0 ? 0 : rnd(3) ? 255 : rnd(256);
      src[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1);
    }
  }
  for (i = 0; i < c->w * c->h; i++) before[i] = 0xff000000u | rnd(1u << 24);
}

static void makeOp(const Case *c, Xenos2DOp *op) {
  memset(op, 0, sizeof *op);
  op->kind = XENOS_2D_COPY;
  op->mode = (Xenos2DMode)c->mode;
  op->rect.right = c->w;
  op->rect.bottom = c->h;
  op->fade = (uint32_t)c->fade;
  op->alphaTest = c->alphaTest;
  op->scaled = 1;
  op->linear = c->linear;
  op->s0 = c->s0; op->t0 = c->t0; op->ds = c->ds; op->dt = c->dt;
  op->src.width = c->W;
  op->src.height = c->H;
}

/* The model of c2a (xenos_2d_sample, then the 2D path's own blending); c3b's linear copies: the filter shader's
   (xenos_2d_filtered). */
static void model(const Case *c, const uint32_t *src, const uint32_t *before, uint32_t *out) {
  Xenos2DOp op;
  uint32_t x, y;
  makeOp(c, &op);
  for (y = 0; y < c->h; y++)
    for (x = 0; x < c->w; x++)
      out[y * c->w + x] = c->shader && c->linear ? xenos_2d_filtered(&op, src, c->W, x, y, before[y * c->w + x])
                                                 : xenos_2d_reference(&op, xenos_2d_sample(&op, src, c->W, x, y), before[y * c->w + x]);
}

/* c3b: the shader models. variant bit 0: the colour cut to 8 bits instead of rounded; bit 1: blended from the 8-bit colour (the
   2D path's integer blending) instead of unrounded. (shiftS, shiftT): the sample position moved, in texels. Variant 0 without a
   shift is xenos_2d_filtered. edge (may be NULL): per channel how far the value that is rounded (or cut) lies from where the
   result would change (a half, or a whole number when cut); 1 for a pixel the alpha test leaves. */
static uint32_t shaderPixel(const Case *c, const uint32_t *src, uint32_t x, uint32_t y, uint32_t before, unsigned variant,
                            double shiftS, double shiftT, double edge[4]) {
  const float s = (float)((double)c->s0 + ((double)x + 0.5) * (double)c->ds + shiftS);
  const float t = (float)((double)c->t0 + ((double)y + 0.5) * (double)c->dt + shiftT);
  float ch[4];
  uint32_t out = 0, k;
  xenos_2d_filter_texels(src, c->W, c->W, c->H, s, t, ch);
  if (c->fade)
    for (k = 0; k < 4; k++) {
      volatile float p = ch[k] * ((float)(255 - c->fade) / 255.0f);
      ch[k] = p;
    }
  if (edge) for (k = 0; k < 4; k++) edge[k] = 1;
  if (c->alphaTest && !(ch[3] > 0)) return before;
  for (k = 0; k < 4; k++) {
    double v = (double)ch[k] * 255, fraction;
    if (!(variant & 2) && c->mode != XENOS_2D_REPLACE) v += (255 - (double)ch[3] * 255) * (before >> (8 * k) & 255) / 255;
    v = v < 0 ? 0 : v > 255 ? 255 : v;
    fraction = v - floor(v);
    if (edge) edge[k] = variant & 1 ? (fraction < 1 - fraction ? fraction : 1 - fraction) : fabs(fraction - 0.5);
    out |= (uint32_t)(variant & 1 ? floor(v) : floor(v + 0.5)) << (8 * k);
  }
  if (variant & 2) {
    Xenos2DOp op;
    makeOp(c, &op);
    op.fade = 0;
    op.alphaTest = 0;
    out = xenos_2d_reference(&op, out, before);
  }
  return out;
}

/* ---- files: a text line, then source, background, GPU, GL and model pictures as big-endian words ---- */

static int putWords(FILE *f, const uint32_t *words, uint32_t count) {
  uint32_t i;
  for (i = 0; i < count; i++) {
    const unsigned char b[4] = { (unsigned char)(words[i] >> 24), (unsigned char)(words[i] >> 16), (unsigned char)(words[i] >> 8), (unsigned char)words[i] };
    if (fwrite(b, 1, 4, f) != 4) return 0;
  }
  return 1;
}

static int getWords(FILE *f, uint32_t *words, uint32_t count) {
  uint32_t i;
  for (i = 0; i < count; i++) {
    unsigned char b[4];
    if (fread(b, 1, 4, f) != 4) return 0;
    words[i] = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
  }
  return 1;
}

static int writeCase(const char *dir, unsigned index, const Case *c, const uint32_t *src, const uint32_t *before, const uint32_t *gpu,
                     const uint32_t *gl, const uint32_t *mine) {
  char path[512];
  FILE *f;
  int ok;
  snprintf(path, sizeof path, "%s/case%02u.bin", dir, index);
  f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "cannot write %s\n", path); return 0; }
  fprintf(f, "%s 1 %u %u %u %u %u %a %a %a %a %d %d %d %d %s\n", c->shader ? "c3b" : "c2b", c->W, c->H, c->pattern, c->w, c->h, (double)c->s0, (double)c->t0,
          (double)c->ds, (double)c->dt, c->linear, c->mode, c->fade, c->alphaTest, c->name);
  ok = putWords(f, src, c->W * c->H) && putWords(f, before, c->w * c->h) && putWords(f, gpu, c->w * c->h) && putWords(f, gl, c->w * c->h) &&
       putWords(f, mine, c->w * c->h);
  return fclose(f) == 0 && ok;
}

static char nameBuffer[N_CASES][64];
static int readCase(const char *dir, unsigned index, Case *c, uint32_t *src, uint32_t *before, uint32_t *gpu, uint32_t *gl, uint32_t *mine) {
  char path[512], line[256], tag[4], *p;
  double s0, t0, ds, dt;
  int used = 0;
  FILE *f;
  snprintf(path, sizeof path, "%s/case%02u.bin", dir, index);
  f = fopen(path, "rb");
  if (!f) return 0;
  if (!fgets(line, sizeof line, f) ||
      sscanf(line, "%3s 1 %u %u %u %u %u %la %la %la %la %d %d %d %d %n", tag, &c->W, &c->H, &c->pattern, &c->w, &c->h, &s0, &t0, &ds, &dt,
             &c->linear, &c->mode, &c->fade, &c->alphaTest, &used) != 14 || (strcmp(tag, "c2b") && strcmp(tag, "c3b")) ||
      c->W * c->H > MAX_SRC || c->w > MAX_W || c->h > MAX_H) {
    fclose(f); fprintf(stderr, "%s: not a c2b case\n", path); return -1;
  }
  c->s0 = (float)s0; c->t0 = (float)t0; c->ds = (float)ds; c->dt = (float)dt;
  c->shader = !strcmp(tag, "c3b");
  p = line + used;
  p[strcspn(p, "\n")] = 0;
  snprintf(nameBuffer[index], sizeof nameBuffer[index], "%s", p);
  c->name = nameBuffer[index];
  if (!getWords(f, src, c->W * c->H) || !getWords(f, before, c->w * c->h) || !getWords(f, gpu, c->w * c->h) || !getWords(f, gl, c->w * c->h) ||
      !getWords(f, mine, c->w * c->h)) {
    fclose(f); fprintf(stderr, "%s: short\n", path); return -1;
  }
  fclose(f);
  return 1;
}

/* ---- the analysis ---- */

typedef struct { double offset; int bits, weightRound, colorRound, blendExact; } Filter;
static Filter filters[200];
static unsigned filterCount;
static int matchedFilter[200];       /* after analyse(): the filters that give the GPU's pixels exactly */

static void makeFilters(void) {
  static const int bits[] = { 0, 4, 5, 6, 7, 8, 9, 10 };
  unsigned o, b, wr, cr, be;
  filterCount = 0;
  for (be = 0; be < 2; be++)
    for (o = 0; o < 2; o++)
      for (b = 0; b < sizeof bits / sizeof bits[0]; b++)
        for (wr = 0; wr < (bits[b] ? 2u : 1u); wr++)
          for (cr = 0; cr < 2; cr++) {
            Filter *f = &filters[filterCount++];
            f->offset = o ? 0.0 : 0.5; f->bits = bits[b]; f->weightRound = (int)wr; f->colorRound = (int)cr; f->blendExact = (int)be;
          }
}

static void describe(const Filter *f, char *text, size_t size) {
  if (f->bits) snprintf(text, size, "centre at i+%g, fraction in 1/2^%d %s, colour %s%s", f->offset, f->bits, f->weightRound ? "rounded" : "cut",
                        f->colorRound ? "rounded" : "cut", f->blendExact ? ", blended unrounded" : "");
  else snprintf(text, size, "centre at i+%g, exact fraction, colour %s%s", f->offset, f->colorRound ? "rounded" : "cut",
                f->blendExact ? ", blended unrounded" : "");
}

static int32_t clampIndex(double v, uint32_t size) {
  const double f = floor(v);
  return f < 0 ? 0 : f > (double)size - 1 ? (int32_t)size - 1 : (int32_t)f;
}

/* The fraction of u by the filter. */
static double fraction(const Filter *f, double u) {
  double a = u - floor(u);
  if (f->bits) {
    const double steps = ldexp(1.0, f->bits), scaledA = a * steps;
    a = (f->weightRound ? floor(scaledA + 0.5) : floor(scaledA)) / steps;
  }
  return a;
}

/* The filtered channels, unrounded (shift 0 blue ... 24 alpha in c[0..3]). */
static void filterChannels(const Filter *f, const uint32_t *src, uint32_t W, uint32_t H, double s, double t, double c[4]) {
  const double u = s - f->offset, v = t - f->offset;
  const double a = fraction(f, u), b = fraction(f, v);
  const int32_t i0 = clampIndex(u, W), j0 = clampIndex(v, H), i1 = clampIndex(floor(u) + 1, W), j1 = clampIndex(floor(v) + 1, H);
  const uint32_t c00 = src[j0 * W + i0], c10 = src[j0 * W + i1], c01 = src[j1 * W + i0], c11 = src[j1 * W + i1];
  unsigned k;
  for (k = 0; k < 4; k++) {
    const unsigned shift = 8 * k;
    c[k] = (1 - a) * (1 - b) * (c00 >> shift & 255) + a * (1 - b) * (c10 >> shift & 255) + (1 - a) * b * (c01 >> shift & 255) +
           a * b * (c11 >> shift & 255);
  }
}

static uint32_t roundColor(const Filter *f, double c) {
  if (c > 255) c = 255;
  return (uint32_t)(f->colorRound ? floor(c + 0.5) : floor(c + 1e-9));
}

static uint32_t filterAt(const Filter *f, const uint32_t *src, uint32_t W, uint32_t H, double s, double t) {
  double c[4];
  uint32_t out = 0, k;
  filterChannels(f, src, W, H, s, t, c);
  for (k = 0; k < 4; k++) out |= roundColor(f, c[k]) << (8 * k);
  return out;
}

/* The pixel the filter gives over `before`: the 8-bit sample through the 2D path's reference, or (blendExact) the unrounded
   sample faded and blended in doubles, rounded once. */
static uint32_t filterPixel(const Filter *f, const Xenos2DOp *op, const uint32_t *src, uint32_t W, uint32_t H, double s, double t,
                            uint32_t before) {
  double c[4], k, alpha;
  uint32_t out = 0, i;
  if (!f->blendExact) return xenos_2d_reference(op, filterAt(f, src, W, H, s, t), before);
  filterChannels(f, src, W, H, s, t, c);
  k = (255.0 - op->fade) / 255;
  alpha = c[3] * k;
  if (op->alphaTest && !(alpha > 0)) return before;
  for (i = 0; i < 4; i++) {
    double v = c[i] * k;
    if (op->mode == XENOS_2D_PREMULTIPLIED) v += (before >> (8 * i) & 255) * (255 - alpha) / 255;
    else if (op->mode == XENOS_2D_STRAIGHT) v = (i == 3 ? v : v * alpha / 255) + (before >> (8 * i) & 255) * (255 - alpha) / 255;
    out |= roundColor(f, v) << (8 * i);
  }
  return out;
}

/* The pixel by the filter (filter NULL: nearest) at (s, t) and with (s, t) moved by 1/65536 texel each way: out[0] is the
   pixel itself; returns how many of the five differ from it. */
static const double kNudge[5][2] = { { 0, 0 }, { -1.0 / 65536, 0 }, { 1.0 / 65536, 0 }, { 0, -1.0 / 65536 }, { 0, 1.0 / 65536 } };
static unsigned pixels(const Filter *f, const Xenos2DOp *op, const uint32_t *src, uint32_t W, uint32_t H, double s, double t, uint32_t before,
                       uint32_t out[5]) {
  unsigned k, other = 0;
  for (k = 0; k < 5; k++) {
    const double a = s + kNudge[k][0], b = t + kNudge[k][1];
    out[k] = f ? filterPixel(f, op, src, W, H, a, b, before) : xenos_2d_reference(op, src[clampIndex(b, H) * W + clampIndex(a, W)], before);
    other += out[k] != out[0];
  }
  return other;
}

static unsigned rgbDifference(uint32_t a, uint32_t b) {
  unsigned worst = 0, shift;
  for (shift = 0; shift < 24; shift += 8) {
    const int d = (int)(a >> shift & 255) - (int)(b >> shift & 255);
    if ((unsigned)abs(d) > worst) worst = (unsigned)abs(d);
  }
  return worst;
}

/* The pixel the GPU gave is one of the five (within tolerance). */
static int oneOf(uint32_t hw, const uint32_t out[5], unsigned tolerance) {
  unsigned k;
  for (k = 0; k < 5; k++) if (rgbDifference(hw, out[k]) <= tolerance) return 1;
  return 0;
}

static double sampleS(const Case *c, uint32_t x) { return (double)c->s0 + ((double)x + 0.5) * (double)c->ds; }
static double sampleT(const Case *c, uint32_t y) { return (double)c->t0 + ((double)y + 0.5) * (double)c->dt; }
static double edgeDistance(double s) { return fabs(s - floor(s + 0.5)); }

static uint32_t src_[MAX_SRC], before_[MAX_W * MAX_H], gpu_[MAX_W * MAX_H], gl_[MAX_W * MAX_H], mine_[MAX_W * MAX_H];

typedef struct {
  unsigned long linearPixels, nearestPixels, glCompared, glBeyond, glLeftOut, modelWrong, nearestWrong, nearestLeftOut, alphaDiffers;
  unsigned long filterWrong[200], filterLeftOut[200];
  unsigned glWorst, edge[5], edgeTotal, cases;    /* edge: right/below, left/below, right/above, left/above, neither */
  unsigned shaderCases;                            /* c3b */
  unsigned long shaderPixels, shaderExact[4], shaderBeyond1[4], shaderTies[4], shaderNotTies[4], keptOnlyGPU, keptOnlyGL;
} Totals;
static int bestShift[N_CASES][2];
static const double kTie = 1.0 / 1000;             /* c3b (b), the owner's choice after the first run: ties within 1/1000 of a half */
static int shaderMatch = 4;                        /* c3b: after analyse(), the first shader model that matches (4: none) */                  /* c3b: per case beyond GL, the best shift of s and t in 1/64 texel (else 0) */

/* The limit against GLRendererFloat (red, green and blue) of a case. */
static unsigned glLimit(const Case *c) {
  if (c->fade && c->mode != XENOS_2D_REPLACE) return 2;
  if (c->shader && c->linear && c->mode != XENOS_2D_REPLACE) return 2;     /* c3b: a blended scaled layer */
  if (!c->linear && c->mode == XENOS_2D_REPLACE) return 0;
  return 1;
}

static int isEdgeCase(const Case *c) { return strncmp(c->name, "edges", 5) == 0; }

/* c3b: the shift of s (axis 0) or t (axis 1) in 1/64 texel, -32 to 32, under which xenos_2d_filtered gives most of the case's
   pixels exactly. */
static int fitShift(const Case *c, int axis) {
  int k, best = 0;
  unsigned long bestCount = 0;
  for (k = -32; k <= 32; k++) {
    unsigned long count = 0;
    uint32_t x, y;
    for (y = 0; y < c->h; y++)
      for (x = 0; x < c->w; x++)
        count += rgbDifference(gpu_[y * c->w + x], shaderPixel(c, src_, x, y, before_[y * c->w + x], 0, axis ? 0 : k / 64.0, axis ? k / 64.0 : 0, NULL)) == 0;
    if (count > bestCount || (count == bestCount && abs(k) < abs(best))) { bestCount = count; best = k; }
  }
  return best;
}

static void analyseCase(unsigned index, const Case *c, Totals *t, int verbose) {
  Xenos2DOp op;
  uint32_t x, y, k;
  unsigned long wrong = 0, beyond = 0, compared = 0, leftOut = 0, modelWrong = 0;
  unsigned worst = 0, worstModel = 0;
  makeOp(c, &op);
  t->cases++;
  for (y = 0; y < c->h; y++)
    for (x = 0; x < c->w; x++) {
      const uint32_t i = y * c->w + x, hw = gpu_[i];
      const double s = sampleS(c, x), tt = sampleT(c, y);
      const int nearEdge = !c->linear && (edgeDistance(s) < 1.0 / 64 || edgeDistance(tt) < 1.0 / 64);
      unsigned d;
      if ((hw >> 24) != (gl_[i] >> 24)) t->alphaDiffers++;
      /* against GLRendererFloat */
      if (nearEdge) { leftOut++; t->glLeftOut++; }
      else {
        d = rgbDifference(hw, gl_[i]);
        compared++; t->glCompared++;
        if (d > worst) worst = d;
        if (d > glLimit(c)) { beyond++; t->glBeyond++; }
      }
      /* against c2a's model */
      d = rgbDifference(hw, mine_[i]);
      if (d) modelWrong++;
      if (d > worstModel) worstModel = d;
      if (c->shader && c->linear) {      /* c3b: the shader models */
        unsigned v;
        t->shaderPixels++;
        for (v = 0; v < 4; v++) {
          double edge[4];
          const uint32_t want = shaderPixel(c, src_, x, y, before_[i], v, 0, 0, edge);
          const unsigned e = rgbDifference(hw, want);
          t->shaderExact[v] += e == 0;
          t->shaderBeyond1[v] += e > 1;
          if (e == 1) {                    /* the owner's rule after c3b's first run: 1 off only at a tie (within 1/1000) */
            unsigned k2, tie = 1;
            for (k2 = 0; k2 < 3; k2++)
              if ((hw >> (8 * k2) & 255) != (want >> (8 * k2) & 255) && !(edge[k2] < kTie)) tie = 0;
            if (tie) t->shaderTies[v]++; else t->shaderNotTies[v]++;
          }
        }
        if (c->alphaTest) {
          t->keptOnlyGPU += hw == before_[i] && gl_[i] != before_[i];
          t->keptOnlyGL += hw != before_[i] && gl_[i] == before_[i];
        }
        continue;
      }
      if (isEdgeCase(c)) {               /* exact texel edges: which texel the GPU took (floor(s) or the one before; t the same) */
        unsigned side;
        t->edgeTotal++;
        for (side = 0; side < 4; side++) {
          const int32_t ix = clampIndex(s - (side & 1), c->W), iy = clampIndex(tt - (side >> 1), c->H);
          if (rgbDifference(hw, xenos_2d_reference(&op, src_[iy * c->W + ix], before_[i])) == 0) break;
        }
        t->edge[side]++;
        continue;
      }
      if (!c->linear) {                  /* nearest: the texel under the sample (or one within 1/65536 texel) */
        uint32_t out[5];
        t->nearestPixels++;
        if (pixels(NULL, &op, src_, c->W, c->H, s, tt, before_[i], out)) t->nearestLeftOut++;
        /* c3b: a blended nearest copy within 1 (c2b found the blend's rounding 1 off c2a's model; the texel was right) */
        if (!oneOf(hw, out, c->shader && c->mode != XENOS_2D_REPLACE ? 1u : 0u)) { t->nearestWrong++; wrong++; }
        continue;
      }
      t->linearPixels++;
      for (k = 0; k < filterCount; k++) {
        uint32_t out[5];
        if (pixels(&filters[k], &op, src_, c->W, c->H, s, tt, before_[i], out)) t->filterLeftOut[k]++;
        if (!oneOf(hw, out, 0)) t->filterWrong[k]++;
      }
    }
  t->modelWrong += modelWrong;
  if (worst > t->glWorst) t->glWorst = worst;
  bestShift[index][0] = bestShift[index][1] = 0;
  if (c->shader && c->linear) {
    t->shaderCases++;
    if (beyond) {
      bestShift[index][0] = fitShift(c, 0);
      bestShift[index][1] = fitShift(c, 1);
      if (verbose) printf("  %-34s beyond GL: xenos_2d_filtered fits best with s shifted by %d/64 texel, t by %d/64\n", c->name,
                          bestShift[index][0], bestShift[index][1]);
    }
  }
  if (verbose)
    printf("  %-34s %4u x %-4u against GL: worst %u (limit %u), %lu beyond, %lu left out; %s: %lu pixels differ (worst %u)%s\n",
           c->name, c->w, c->h, worst, glLimit(c), beyond, leftOut, c->shader && c->linear ? "xenos_2d_filtered" : "c2a's model", modelWrong, worstModel,
           !c->linear && !isEdgeCase(c) ? (wrong ? ", nearest texel WRONG" : ", nearest texel right") : "");
}

/* Where a ramp (red from 0 to 255 between texel 0 and texel 1) crosses half way, its levels and step widths. */
static void ramp(const Case *c) {
  const int alongX = c->pattern == P_RAMP_X;
  const uint32_t n = alongX ? c->w : c->h;
  uint32_t i, levels = 0, runs = 0, last = 1000, runStart = 0;
  double crossing = -1, runSum = 0, runMin = 1e9, runMax = 0;
  unsigned seen[256];
  memset(seen, 0, sizeof seen);
  for (i = 0; i < n; i++) {
    const uint32_t px = alongX ? gpu_[i] : gpu_[i * c->w], red = px >> 16 & 255;
    const double s = alongX ? sampleS(c, i) : sampleT(c, i);
    if (!seen[red]++) levels++;
    if (crossing < 0 && red >= 128) crossing = s;
    if (red != last) {
      if (last != 1000 && last != 0 && last != 255 && red != 0 && red != 255) {     /* a whole step inside the ramp */
        const double width = (i - runStart) * fabs(alongX ? (double)c->ds : (double)c->dt);
        runs++; runSum += width; if (width < runMin) runMin = width; if (width > runMax) runMax = width;
      }
      last = red; runStart = i;
    }
  }
  printf("  %-34s red reaches 128 at %s = %.5f (GL's rule: %.5f); %u levels; %u whole steps, width %.6f to %.6f texel, mean %.6f (1/255 = %.6f)\n",
         c->name, alongX ? "s" : "t", crossing, 0.5 + 127.5 / 255.0, levels, runs, runs ? runMin : 0, runs ? runMax : 0, runs ? runSum / runs : 0, 1 / 255.0);
}

static int analyse(const char *dir, int quiet) {
  static Totals t;
  unsigned i, k, matching = 0;
  int r;
  memset(&t, 0, sizeof t);
  makeFilters();
  if (!quiet) printf("c2b analysis of %s\n", dir);
  for (i = 0; i < N_CASES; i++) {
    Case c;
    r = readCase(dir, i, &c, src_, before_, gpu_, gl_, mine_);
    if (r == 0) continue;                  /* c3b's single drawing: one case only */
    if (r < 0) return 2;
    analyseCase(i, &c, &t, !quiet);
  }
  if (!t.cases) { fprintf(stderr, "no cases in %s\n", dir); return 2; }
  if (!quiet) {
    printf("ramps:\n");
    for (i = 0; i < N_CASES; i++) {
      Case c;
      if (readCase(dir, i, &c, src_, before_, gpu_, gl_, mine_) != 1) continue;
      if (c.linear && (c.pattern == P_RAMP_X || c.pattern == P_RAMP_Y)) ramp(&c);
    }
  }
  if (t.shaderCases) {                       /* c3b */
    static const char *names[4] = { "colour rounded, blended unrounded (xenos_2d_filtered)", "colour cut, blended unrounded",
                                     "colour rounded, blended from 8 bits", "colour cut, blended from 8 bits" };
    unsigned v, match = 4;
    for (v = 0; v < 4 && match == 4; v++)
      if (t.shaderPixels && t.shaderBeyond1[v] == 0 && t.shaderNotTies[v] == 0) match = v;
    if (!quiet) {
      printf("shader models against the GPU's %lu linear pixels (wanted: within 1 everywhere, 1 off only where the rounded value lies within"
             " 1/1000 of a half):\n", t.shaderPixels);
      for (v = 0; v < 4; v++)
        printf("  %-56s %lu exact (%.3f %%), %lu 1 off at a tie, %lu 1 off elsewhere, %lu more than 1 off%s\n", names[v], t.shaderExact[v],
               t.shaderPixels ? 100.0 * t.shaderExact[v] / t.shaderPixels : 0.0, t.shaderTies[v], t.shaderNotTies[v], t.shaderBeyond1[v],
               v == match ? "  MATCHES" : "");
      printf("alpha-tested: %lu pixels left as the background by the GPU and not by GL, %lu the other way round (reported only)\n",
             t.keptOnlyGPU, t.keptOnlyGL);
      printf("nearest: %lu pixels, %lu wrong, %lu ambiguous (another texel within 1/65536)\n", t.nearestPixels, t.nearestWrong, t.nearestLeftOut);
      printf("against GLRendererFloat (red, green, blue): %lu compared, %lu beyond their limit, worst %u, %lu nearest samples within 1/64 of an edge left out\n",
             t.glCompared, t.glBeyond, t.glWorst, t.glLeftOut);
      printf("the alpha byte differs from GL in %lu pixels (reported only)\n", t.alphaDiffers);
      printf("verdict (c3b): GL %s; a shader model %s; nearest %s: %s\n", t.glBeyond ? "BEYOND" : "within", match < 4 ? "matches" : "does NOT match",
             t.nearestWrong ? "WRONG" : "right", !t.glBeyond && match < 4 && !t.nearestWrong ? "AS EXPECTED" : "NOT AS EXPECTED");
    }
    shaderMatch = (int)match;
    return (t.glBeyond ? 1 : 0) | (match < 4 ? 0 : 2) | (t.nearestWrong ? 4 : 0);
  }
  if (!quiet) printf("filter models giving the GPU's linear pixels exactly (%lu linear pixels):\n", t.linearPixels);
  for (k = 0; k < filterCount; k++) {
    char text[128];
    const int counts = 1;
    matchedFilter[k] = t.filterWrong[k] == 0 && counts;
    if (matchedFilter[k]) matching++;
    describe(&filters[k], text, sizeof text);
    if (!quiet && (t.filterWrong[k] == 0 || t.filterWrong[k] * 1000 < t.linearPixels))
      printf("  %-62s %lu wrong, %lu ambiguous%s\n", text, t.filterWrong[k], t.filterLeftOut[k], t.filterWrong[k] == 0 && counts ? "  EXACT" : "");
  }
  if (!quiet && !matching) {                /* for diagnosis: the five closest models */
    unsigned best[5], n = 0, j, m;
    printf("closest models:\n");
    for (n = 0; n < 5 && n < filterCount; n++) {          /* the n-th smallest count of wrong pixels, not taken yet */
      unsigned pick = filterCount;
      for (k = 0; k < filterCount; k++) {
        int taken = 0;
        for (m = 0; m < n; m++) taken |= best[m] == k;
        if (!taken && (pick == filterCount || t.filterWrong[k] < t.filterWrong[pick])) pick = k;
      }
      best[n] = pick;
    }
    for (j = 0; j < n; j++) {
      char text[128];
      describe(&filters[best[j]], text, sizeof text);
      printf("  %-62s %lu wrong, %lu ambiguous\n", text, t.filterWrong[best[j]], t.filterLeftOut[best[j]]);
    }
  }
  if (!quiet) {
    printf("nearest: %lu pixels, %lu wrong, %lu ambiguous (another texel within 1/65536)\n", t.nearestPixels, t.nearestWrong, t.nearestLeftOut);
    printf("exact texel edges (nearest): %u samples; the texel at floor(s), floor(t): %u; before in s: %u; before in t: %u; before in both: %u;"
           " none of them: %u\n", t.edgeTotal, t.edge[0], t.edge[1], t.edge[2], t.edge[3], t.edge[4]);
    printf("against GLRendererFloat (red, green, blue): %lu compared, %lu beyond their limit, worst %u, %lu nearest samples within 1/64 of an edge left out\n",
           t.glCompared, t.glBeyond, t.glWorst, t.glLeftOut);
    printf("c2a's model: %lu pixels differ from the GPU; the alpha byte differs from GL in %lu pixels (reported only)\n", t.modelWrong, t.alphaDiffers);
    printf("verdict: GL %s; a filter model %s; nearest %s: %s\n", t.glBeyond ? "BEYOND" : "within", matching ? "matches exactly" : "does NOT match",
           t.nearestWrong ? "WRONG" : "right", !t.glBeyond && matching && !t.nearestWrong ? "AS EXPECTED" : "NOT AS EXPECTED");
  }
  return (t.glBeyond ? 1 : 0) | (matching ? 0 : 2) | (t.nearestWrong ? 4 : 0);   /* 0: as expected */
}

/* ---- drawing: GLRendererFloat ---- */

#ifndef C2B_HOST
static CGLContextObj floatContext(void) {
  CGLPixelFormatAttribute list[] = { kCGLPFAOffScreen, kCGLPFAColorSize, 32, kCGLPFAAlphaSize, 8, kCGLPFARendererID, (CGLPixelFormatAttribute)0x20400, 0 };
  CGLPixelFormatObj format = NULL;
  CGLContextObj c = NULL;
  long count = 0;
  if (CGLChoosePixelFormat(list, &format, &count) || !format || CGLCreateContext(format, NULL, &c)) return NULL;
  CGLDestroyPixelFormat(format);
  return c;
}

/* As cpu-probe: the picture's rows from the top, a quad with s, t at its edges, the texture rectangle clamped to the edge. */
static int glDraw(CGLContextObj context, const Case *c, const uint32_t *src, const uint32_t *before, uint32_t *out) {
  static const float xs[4] = { 0, 1, 1, 0 }, ys[4] = { 0, 0, 1, 1 };
  const GLfloat k = (255 - c->fade) / 255.0f;
  GLuint name = 0;
  int i;
  memcpy(out, before, (size_t)c->w * c->h * 4);
  CGLSetCurrentContext(context);
  if (CGLSetOffScreen(context, (GLsizei)c->w, (GLsizei)c->h, (GLint)(c->w * 4), out)) return 0;
  glViewport(0, 0, (GLsizei)c->w, (GLsizei)c->h);
  glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, c->w, c->h, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glLoadIdentity();
  glDisable(GL_DITHER);
  glGenTextures(1, &name);
  glEnable(GL_TEXTURE_RECTANGLE_EXT);
  glBindTexture(GL_TEXTURE_RECTANGLE_EXT, name);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MIN_FILTER, c->linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_RECTANGLE_EXT, GL_TEXTURE_MAG_FILTER, c->linear ? GL_LINEAR : GL_NEAREST);
  glTexImage2D(GL_TEXTURE_RECTANGLE_EXT, 0, GL_RGBA8, (GLsizei)c->W, (GLsizei)c->H, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, src);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  if (c->mode == XENOS_2D_PREMULTIPLIED) { glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
  if (c->alphaTest) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0); } else glDisable(GL_ALPHA_TEST);
  glColor4f(k, k, k, k);
  glBegin(GL_QUADS);
  for (i = 0; i < 4; i++) {
    glTexCoord2f(c->s0 + xs[i] * c->ds * (float)c->w, c->t0 + ys[i] * c->dt * (float)c->h);
    glVertex2f(xs[i] * (float)c->w, ys[i] * (float)c->h);
  }
  glEnd();
  glFinish();
  glDeleteTextures(1, &name);
  return glGetError() == GL_NO_ERROR;
}

/* ---- drawing: the GPU through libxenos (as g4-readback: one chunk per submission, each waited for) ---- */

enum { CommandBytes = 0x10000 };
static XenosClient client;
static XenosBuffer work, target;
static uint32_t workBytes, targetBytes;

static int submit(const Xenos2DOp *op) {
  const Xenos2DScratch scratch = { work.gpu + CommandBytes, work.cpu + CommandBytes / 4 };
  uint32_t i, chunks = xenos_2d_chunks(op);
  if (!chunks) { fprintf(stderr, "no chunks for the operation\n"); return 0; }
  for (i = 0; i < chunks; i++) {
    XenosCmd cmd;
    uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    kern_return_t result;
    xenos_cmd_init(&cmd, (uint32_t *)work.cpu, CommandBytes / 4);
    if (!xenos_2d_record(&cmd, op, i, &scratch) || cmd.overflow || cmd.count > 4096) { fprintf(stderr, "record failed\n"); return 0; }
    result = xenos_submit(&client, &work, 0, cmd.count, &sequence, &reason, &word);
    if (result != KERN_SUCCESS) { fprintf(stderr, "submission refused: 0x%08x (reason %u, word %u)\n", result, reason, word); return 0; }
    result = xenos_wait(&client, sequence, 1000, &completed, &elapsed);
    if (result != KERN_SUCCESS) { fprintf(stderr, "fence %u failed: 0x%08x (completed %u)\n", sequence, result, completed); return 0; }
  }
  return 1;
}

static int gpuDraw(const Case *c, const uint32_t *src, const uint32_t *before, uint32_t *out) {
  Xenos2DOp copy, op;
  Xenos2DSurface dst, background;
  const uint32_t srcAt = CommandBytes + XENOS_2D_SCRATCH, srcPitch = (c->W + 63) & ~63u;
  const uint32_t backAt = srcAt + ((srcPitch * c->H * 4 + 4095) & ~4095u), backPitch = (c->w + 63) & ~63u;
  volatile uint32_t *to;
  uint32_t x, y;
  if (backAt + backPitch * c->h * 4 > workBytes || xenos_2d_surface_init(&dst, target.gpu, c->w, c->h) > targetBytes) return 0;
  makeOp(c, &op);
  if (!xenos_2d_linear_init(&op.src, work.gpu + srcAt, c->W, c->H, srcPitch, XENOS_2D_ARGB) ||
      !xenos_2d_linear_init(&background, work.gpu + backAt, c->w, c->h, backPitch, XENOS_2D_ARGB)) return 0;
  op.dst = dst;
  to = work.cpu + srcAt / 4;
  for (y = 0; y < c->H; y++) for (x = 0; x < c->W; x++) to[y * srcPitch + x] = src[y * c->W + x];
  to = work.cpu + backAt / 4;
  for (y = 0; y < c->h; y++) for (x = 0; x < c->w; x++) to[y * backPitch + x] = before[y * c->w + x];
  memset(&copy, 0, sizeof copy);
  copy.kind = XENOS_2D_COPY; copy.mode = XENOS_2D_REPLACE; copy.dst = dst; copy.src = background;
  copy.rect.right = c->w; copy.rect.bottom = c->h;
  if (!submit(&copy) || !submit(&op)) return 0;
  for (y = 0; y < c->h; y++) for (x = 0; x < c->w; x++) out[y * c->w + x] = target.cpu[xenos_2d_word(&dst, x, y)];
  return 1;
}
#endif

/* ---- the runs ---- */

#ifndef C2B_HOST
static int run(const char *dir, int useGpu, int shader, int only) {
  CGLContextObj gl = floatContext();
  uint32_t lost = 0, frames = 0, completed = 0, heap = 0, freeBefore = 0, allocationsBefore = 0, largest = 0, available = 0, allocations = 0;
  unsigned i, glErrors = 0, failed = 0;
  int result = 1;
  if (!gl) { fprintf(stderr, "no GLRendererFloat context\n"); return 1; }
  makeCases(shader);
  xenos_2d_allow_fade = 1;
  xenos_2d_shader_filter = shader;
  if (useGpu) {
    Xenos2DSurface big;
    if (xenos_open(&client) != KERN_SUCCESS) { fprintf(stderr, "could not open XenosGPU\n"); return 1; }
    if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost ||
        xenos_heap(&client, &heap, &freeBefore, &allocationsBefore, &largest) != KERN_SUCCESS) {
      fprintf(stderr, "the GPU is not running or the heap cannot be read\n"); xenos_close(&client); return 1;
    }
    printf("before: GPU running, fence %u completed, heap %u KiB free, %u allocations\n", completed, freeBefore / 1024, allocationsBefore);
    targetBytes = xenos_2d_surface_init(&big, 0, MAX_W, MAX_H);
    workBytes = CommandBytes + XENOS_2D_SCRATCH + 0x10000 + ((MAX_W + 63) & ~63u) * MAX_H * 4;
    if (xenos_alloc(&client, workBytes, &work) != KERN_SUCCESS) { fprintf(stderr, "no work memory\n"); xenos_close(&client); return 1; }
    if (xenos_alloc_readback(&client, targetBytes, 0, &target) != KERN_SUCCESS) {
      fprintf(stderr, "no target memory\n"); xenos_free(&client, &work); xenos_close(&client); return 1;
    }
  }
  for (i = 0; i < caseCount; i++) {
    const Case *c = &cases[i];
    if (only >= 0 && i != (unsigned)only) continue;
    makePictures(i, c, src_, before_);
    model(c, src_, before_, mine_);
    if (!glDraw(gl, c, src_, before_, gl_)) { glErrors++; fprintf(stderr, "%s: GL error\n", c->name); }
    if (useGpu) {
      if (!gpuDraw(c, src_, before_, gpu_)) { fprintf(stderr, "%s: the GPU draw failed; stopping\n", c->name); failed = 1; break; }
    } else {
      memcpy(gpu_, mine_, (size_t)c->w * c->h * 4);
    }
    if (!writeCase(dir, i, c, src_, before_, gpu_, gl_, mine_)) { failed = 1; break; }
    {
      uint32_t k, worstGL = 0, differ = 0, worstModel = 0;
      for (k = 0; k < c->w * c->h; k++) {
        const unsigned d = rgbDifference(gpu_[k], gl_[k]), e = rgbDifference(gpu_[k], mine_[k]);
        if (d > worstGL) worstGL = d;
        if (e > worstModel) worstModel = e;
        differ += e != 0;
      }
      printf("%2u %-34s %4u x %-4u %s against GL worst %u (limit %u); against the model %u pixels differ, worst %u\n", i, c->name, c->w, c->h,
             useGpu ? "GPU" : "model", worstGL, glLimit(c), differ, worstModel);
    }
  }
  CGLSetCurrentContext(NULL);
  CGLDestroyContext(gl);
  if (useGpu) {
    if (xenos_free(&client, &target) != KERN_SUCCESS || xenos_free(&client, &work) != KERN_SUCCESS) { fprintf(stderr, "could not free\n"); failed = 1; }
    if (xenos_heap(&client, &heap, &available, &allocations, &largest) != KERN_SUCCESS || available != freeBefore || allocations != allocationsBefore ||
        xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) {
      fprintf(stderr, "the GPU or the heap did not return to its starting state\n"); failed = 1;
    } else {
      printf("after: GPU running, fence %u completed, heap %u KiB free, %u allocations\n", completed, available / 1024, allocations);
    }
    xenos_close(&client);
  }
  if (!failed && !glErrors) result = 0;
  printf("c2b-filter %s%s: %u cases written to %s, GL errors %u%s\n", shader ? "--shader " : "", useGpu ? "--gpu" : "--selftest",
         only >= 0 ? (failed ? 0u : 1u) : i, dir, glErrors, failed ? ", STOPPED" : "");
  return result;
}
#endif

/* The analysis on made-up pictures: a GPU that filters as a known model must be found exact by that model; one wrong pixel or
   a picture 2 off GL must be seen. */
static int analyseSelftest(const char *dir) {
  static const Filter exact = { 0.5, 0, 0, 1, 0 }, cut8 = { 0.5, 8, 0, 1, 0 }, unrounded = { 0.5, 0, 0, 1, 1 };
  unsigned i, failures = 0;
  char command[128];
  snprintf(command, sizeof command, "rm -rf %s && mkdir -p %s", dir, dir);
  if (system(command)) return 1;
  makeCases(0);
  makeFilters();
  for (int round = 0; round < 6; round++) {
    const Filter *truth = round == 1 ? &cut8 : round == 5 ? &unrounded : &exact;
    for (i = 0; i < caseCount; i++) {
      const Case *c = &cases[i];
      Xenos2DOp op;
      uint32_t x, y;
      makePictures(i, c, src_, before_);
      makeOp(c, &op);
      model(c, src_, before_, mine_);
      for (y = 0; y < c->h; y++)
        for (x = 0; x < c->w; x++) {
          const double s = sampleS(c, x), t = sampleT(c, y);
          gpu_[y * c->w + x] = c->linear ? filterPixel(truth, &op, src_, c->W, c->H, s, t, before_[y * c->w + x])
                                         : xenos_2d_reference(&op, src_[clampIndex(t, c->H) * c->W + clampIndex(s, c->W)], before_[y * c->w + x]);
        }
      memcpy(gl_, mine_, (size_t)c->w * c->h * 4);                    /* GL: the exact model */
      if (round == 2 && i == 3) gpu_[5] ^= 0x00010000u;               /* one linear pixel one off in red */
      if (round == 3 && i == 3) gl_[7] = (gl_[7] & 0xff00ffffu) | ((((gl_[7] >> 16 & 255) + 128) & 255) << 16);
      if (round == 4 && i == 21) gpu_[9] ^= 0x00800000u;              /* a nearest pixel far off */
      if (!writeCase(dir, i, c, src_, before_, gpu_, gl_, mine_)) return 1;
    }
    {
      /* 0: the exact GPU passes; 1: 8-bit cut fractions found (and GL 2 off is seen); 2: no model for one pixel 1 off; 3: GL 128
         off seen; 4: a wrong nearest pixel seen; 5: a GPU that blends the unrounded sample found */
      static const int want[6] = { 0, 1, 2, 1, 4, 0 };
      const int r = analyse(dir, round > 1 && round < 5);
      int found = 0;
      unsigned k;
      for (k = 0; k < filterCount; k++)
        found |= matchedFilter[k] && filters[k].offset == truth->offset && filters[k].bits == truth->bits &&
                 filters[k].weightRound == truth->weightRound && filters[k].colorRound == truth->colorRound;
      if ((round == 0 ? r != 0 : round == 1 ? r != 1 || !found : round == 5 ? (r & 6) || !found : !(r & want[round]))) {
        failures++;
        printf("FAIL analysis self-test round %d: %d, wanted %d%s\n", round, r, want[round], (round < 2 || round == 5) && !found ? ", the model not found" : "");
      }
    }
  }
  snprintf(command, sizeof command, "rm -rf %s", dir);
  if (system(command)) printf("could not remove %s\n", dir);
  printf("c2b-filter analysis selftest %s (an exact GPU passes; one with 8-bit cut fractions found and its 2 off GL seen; one that blends"
         " unrounded found; a linear pixel 1 off, GL 128 off and a wrong nearest pixel caught)\n", failures ? "FAIL" : "PASS");
  return failures != 0;
}

/* c3b: the analysis on made-up pictures from the shader models: a GPU that computes as xenos_2d_filtered passes and its model is
   found (and the variant equals xenos_2d_filtered on every pixel); one that cuts the colour is found as such; one whose samples
   lie 8/64 texel further along s goes beyond GL and the shift is found; one linear pixel 2 off is seen. */
static int shaderSelftest(const char *dir) {
  unsigned i, failures = 0, notSame = 0;
  char command[128];
  snprintf(command, sizeof command, "rm -rf %s && mkdir -p %s", dir, dir);
  if (system(command)) return 1;
  makeCases(1);
  for (int round = 0; round < 7; round++) {
    int r;
    for (i = 0; i < N_CASES; i++) {                   /* remove the previous round's files */
      char path[512];
      snprintf(path, sizeof path, "%s/case%02u.bin", dir, i);
      remove(path);
    }
    for (i = 0; i < caseCount; i++) {
      const Case *c = &cases[i];
      Xenos2DOp op;
      uint32_t x, y;
      makePictures(i, c, src_, before_);
      makeOp(c, &op);
      model(c, src_, before_, mine_);
      {                                               /* GL: c2a's model (the 8-bit sample blended), as in the other self-test */
        Case old = *c;
        old.shader = 0;
        model(&old, src_, before_, gl_);
      }
      for (y = 0; y < c->h; y++)
        for (x = 0; x < c->w; x++) {
          const uint32_t k = y * c->w + x;
          if (!c->linear) {                           /* round 0: blended nearest pixels 1 off in red here and there (allowed) */
            gpu_[k] = mine_[k];
            if (round == 0 && c->mode != XENOS_2D_REPLACE && k % 7 == 0) gpu_[k] ^= 0x00010000u;   /* red one up or down */
            continue;
          }
          gpu_[k] = shaderPixel(c, src_, x, y, before_[k], round == 1 ? 1u : 0u, round == 2 ? 8 / 64.0 : 0, 0, NULL);
          if (round == 0) notSame += gpu_[k] != mine_[k];
        }
      if (round == 3 && i == 5) gpu_[40] ^= 0x00020000u;            /* "1:1 at fractions linear": one pixel 2 off in red */
      if (round == 4 && i == 20) gpu_[40] ^= 0x00010000u;           /* "1:1 at fractions nearest": one pixel 1 off */
      if ((round == 5 || round == 6) && i == 5) {                     /* "1:1 at fractions linear": one pixel 1 off at a tie (5) or not (6) */
        uint32_t k;
        for (k = 0; k < c->w * c->h; k++) {
          double edge[4];
          shaderPixel(c, src_, k % c->w, k / c->w, before_[k], 0, 0, 0, edge);
          if (round == 5 ? edge[2] < kTie : edge[2] > 0.1) break;
        }
        if (k == c->w * c->h) { printf("FAIL shader self-test: no pixel for round %d\n", round); failures++; k = 0; }
        if (round == 5) gpu_[k] += (gl_[k] >> 16 & 255) > (gpu_[k] >> 16 & 255) ? 0x00010000u : 0xFFFF0000u;   /* to the tie's other side */
        else gpu_[k] += (gpu_[k] >> 16 & 255) == 255 ? 0xFFFF0000u : 0x00010000u;      /* red one up (or down at 255) */
      }
      if (!writeCase(dir, i, c, src_, before_, gpu_, gl_, mine_)) return 1;
    }
    r = analyse(dir, 1);
    if ((round == 0 && (r != 0 || shaderMatch != 0)) || (round == 1 && (r != 0 || shaderMatch != 1)) ||
        (round == 2 && (!(r & 1) || bestShift[7][0] != 8 || bestShift[7][1] != 0)) || (round == 3 && !(r & 2)) ||
        (round == 4 && !(r & 4)) || (round == 5 && (r != 0 || shaderMatch != 0)) || (round == 6 && !(r & 2))) {
      failures++;
      printf("FAIL shader self-test round %d: %d, model %d, shift of case 7 %d %d\n", round, r, shaderMatch, bestShift[7][0], bestShift[7][1]);
    }
  }
  if (notSame) { failures++; printf("FAIL shader self-test: variant 0 differs from xenos_2d_filtered in %u pixels\n", notSame); }
  snprintf(command, sizeof command, "rm -rf %s", dir);
  if (system(command)) printf("could not remove %s\n", dir);
  printf("c2b-filter shader selftest %s (a GPU computing as xenos_2d_filtered passes, one cutting the colour is found as such, one"
         " sampling 8/64 texel further along s is caught and its shift found, one linear pixel 2 off caught; blended nearest pixels 1 off allowed, an unblended one 1 off caught; a linear pixel 1 off at a tie"
         " allowed, one 1 off elsewhere caught)\n", failures ? "FAIL" : "PASS");
  return failures != 0;
}

int main(int argc, char **argv) {
  int shader = 0;
  setvbuf(stdout, NULL, _IOLBF, 0);
  if ((argc == 2 || argc == 3) && !strcmp(argv[1], "--analyse-selftest")) {
    const char *dir = argc == 3 ? argv[2] : "/tmp/c2b-selftest";
    const int r = analyseSelftest(dir);
    return r | shaderSelftest(dir);
  }
  if (argc == 3 && !strcmp(argv[1], "--analyse")) return analyse(argv[2], 0);
  if (argc > 1 && !strcmp(argv[1], "--shader")) { shader = 1; argc--; argv++; }
#ifndef C2B_HOST
  if ((argc == 3 || argc == 4) && (!strcmp(argv[1], "--selftest") || !strcmp(argv[1], "--gpu"))) {
    const int only = argc == 4 ? atoi(argv[3]) : -1;
    makeCases(shader);
    if (argc == 4 && (only < 0 || (unsigned)only >= caseCount)) { fprintf(stderr, "no case %s\n", argv[3]); return 2; }
    return run(argv[2], !strcmp(argv[1], "--gpu"), shader, only);
  }
#endif
  (void)shader;
  fprintf(stderr, "usage: c2b-filter --analyse DIR | --analyse-selftest [DIR]"
#ifndef C2B_HOST
          " | [--shader] --selftest DIR [CASE] | [--shader] --gpu DIR [CASE]"
#endif
          "\n");
  return 2;
}
