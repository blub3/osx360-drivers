/*
 * test-raster: host test of XenosGLD's rasterization core (xenos_raster.c, roadmap G-03 first form). Random frames of
 * GLEngine-like drawings (triangles, strips, fans, quads, quad strips, polygons, polygons by pointers; smooth and flat; depth
 * with every function and mask; blending; scissor; polygon offset) go through xenos_raster, XenosGPU's command check and the
 * GPU model (tools/gpu/gpu-model.h); the model's picture is compared with a rasterizer written here from GL's rules (pixel
 * centres, the top-left rule the model uses, colour and depth interpolated across the window, GL's provoking vertices, GL's
 * polygon offset, GL's blending). Then every refusal by its reason. A result of the model is not proof for hardware.
 *
 * Frames with textures (G-05 joined to G-03, 2026-12-04, work-ahead): up to three of GLEngine's 2D textures per frame
 * (texture-ref.h: random formats, types, bases, sizes, levels, filters, wrap modes, LOD clamps and biases), half the drawings
 * textured with one of them in a random environment mode and colour; the reference adds GL's texel per pixel (GL's lambda from
 * the neighbouring pixels' coordinates) and GL's texture environment (tables 3.22, 3.23). Drawings xenos_raster refuses
 * (GL_CLAMP with linear filtering) leave their frame out, counted by reason. Trilinear filtering (2026-12-04): two levels blended
 * by G-04's shader, against GL's blend of the two levels' samples.
 *
 *   gcc -std=c99 -Wall -Wextra -O2 -I XenosGLD/src -I libxenos -I XenosGPU/src -I tools/gpu -o test-raster XenosGLD/test/test-raster.c \
 *     XenosGLD/src/xenos_raster.c XenosGLD/src/xenos_texture.c XenosGLD/src/xenos_fragment.c XenosGLD/src/xenos_gld_state.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *     libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_raster.h"
#include "xenos_texture_place.h"
#include "xenos_bands.h"
#include "xenos_edram.h"
#include "xenos_band_tests.h"
#include "XenosCommandCheck.h"

static unsigned gChecks, gFailures;
static int32_t gSlackLeast = 1 << 30, gSlackMost = -(1 << 30);   /* r46: C's count less the margin, less the band's built words */
static uint32_t gSlackBands;
static uint32_t gTooLong, gTooLongMost, gTooLongTaken, gFullest, gMultiBand, gMultiBatches;   /* r45 C: refusals, the most words
   one wanted, the drawings taken before them; the fullest strip, batches in more than one strip, the batches */
static int gPlace;                       /* r46: as the GLD's `cache N` (xenos_texture_place) */
static XenosTexturePlace gPlaceState;
static uint32_t gPlacedTextures, gPlaceFrames;
static int gUploadsOnce;                 /* r46: as the GLD's `uploads once`: a frame planned again does not write its textures and vertices again */
static uint32_t gUploadsKept;            /* r46: restarts that kept the first attempt's textures and vertices */
static uint32_t gMoreBands, gMostBands, gStillTooLong;   /* r45: frames planned again with more bands, the most, still too long */
static uint32_t gFewestOver = 0xFFFFFFFFu;   /* r44: the fewest batches before one that did not fit */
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
static double unit(void) { return rnd(1u << 20) / (double)(1u << 20); }

/* r46r: r41's band share as it was (a square root per derivative, log2 per point), the reference for r46r's squared bounds */
static int refBandAt(const double b[3], const double S[3], const double T[3], const float rw[3], double g[3][2], double w, double h,
                     int32_t bias, uint32_t switches, double band) {
  const double q = b[0] * rw[0] + b[1] * rw[1] + b[2] * rw[2];
  const double ss = (b[0] * S[0] + b[1] * S[1] + b[2] * S[2]) / q, tt = (b[0] * T[0] + b[1] * T[1] + b[2] * T[2]) / q;
  const double dsdx = (g[0][0] - ss * g[2][0]) / q, dsdy = (g[0][1] - ss * g[2][1]) / q;
  const double dtdx = (g[1][0] - tt * g[2][0]) / q, dtdy = (g[1][1] - tt * g[2][1]) / q;
  const double rho = fmax(sqrt(dsdx * w * dsdx * w + dtdx * h * dtdx * h), sqrt(dsdy * w * dsdy * w + dtdy * h * dtdy * h));
  const double lambda = (rho > 0 ? log2(rho) : -1e30) + bias / 32.0;
  uint32_t k;
  if (fabs(lambda) < band) return 1;
  for (k = 0; k < switches; k++)
    if (fabs(lambda - (k + 0.5)) < band) return 1;
  return 0;
}
static double refBandShare(const XenosTextureInfo *t, const XenosTextureChoice *c, const float x[3], const float y[3],
                           const float s[3], const float tc[3], const float rw[3], double band, double *area, uint32_t *points) {
  const double w = t->level[c->level].width, h = t->level[c->level].height;
  const double a = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
  const uint32_t switches = c->top - c->level;
  double S[3], T[3], Q[3], g[3][2], inside = 0;
  const double *v[3];
  int i, j, n;
  *area = fabs(a) / 2;
  *points = 0;
  if (a == 0) return 0;
  for (i = 0; i < 3; i++) { S[i] = (double)s[i] * rw[i]; T[i] = (double)tc[i] * rw[i]; Q[i] = rw[i]; }
  v[0] = S; v[1] = T; v[2] = Q;
  for (i = 0; i < 3; i++) {
    g[i][0] = ((v[i][1] - v[i][0]) * ((double)y[2] - y[0]) - (v[i][2] - v[i][0]) * ((double)y[1] - y[0])) / a;
    g[i][1] = (((double)x[1] - x[0]) * (v[i][2] - v[i][0]) - ((double)x[2] - x[0]) * (v[i][1] - v[i][0])) / a;
  }
  n = (int)ceil(sqrt(*area / 100));
  if (n < 2) n = 2;
  if (n > 8) n = 8;
  for (i = 0; i < n; i++)
    for (j = 0; i + j < n; j++) {
      const double up[3] = {(i + 1 / 3.0) / n, (j + 1 / 3.0) / n, (n - 1 - i - j + 1 / 3.0) / n};
      inside += refBandAt(up, S, T, rw, g, w, h, c->bias, switches, band);
      if (i + j < n - 1) {
        const double down[3] = {(i + 2 / 3.0) / n, (j + 2 / 3.0) / n, (n - 2 - i - j + 2 / 3.0) / n};
        inside += refBandAt(down, S, T, rw, g, w, h, c->bias, switches, band);
      }
    }
  *points = (uint32_t)(n * n);                       /* the share's denominator: one point is 1 / (n * n) */
  return inside / ((double)n * n);
}
#include "texture-ref.h"

/* r45: the hardware (and the model) interpolate the coordinates as 32-bit floats: at a coordinate of N texels a float keeps
   about N * 2^-23 of a texel, and the bilinear weights move by as much. Where moving s and t by a few such steps changes a
   texel's 8-bit value, the pixel is too close to call (seed 14001: u -5819, v 11262 texels, one step in an intensity texel). */
static unsigned gFloatEdges;
static int floatEdge(const Texture *t, const Level *levels, uint32_t q, float bias, double s, double tc, double dsx, double dsy,
                     double dtx, double dty, const double texel[4]) {
  const double u = fabs(s * t->width) + fabs(tc * t->height);
  if (u < 64) return 0;
  const double es = u * 0x1p-21 / t->width, et = u * 0x1p-21 / t->height;
  for (int k = 0; k < 4; k++) {
    double other[4];
    int e = 0;
    referenceTexel(t, levels, q, bias, s + (k & 1 ? es : -es), tc + (k & 2 ? et : -et), dsx, dsy, dtx, dty, other, &e);
    for (int c = 0; c < 4; c++)
      if (e || floor(other[c] + 0.5) != floor(texel[c] + 0.5)) { gFloatEdges++; return 1; }
  }
  return 0;
}

/* ---- GLEngine-like input ---- */

static void putBig(uint8_t *p, float f) {
  uint32_t w;
  memcpy(&w, &f, 4);
  p[0] = (uint8_t)(w >> 24); p[1] = (uint8_t)(w >> 16); p[2] = (uint8_t)(w >> 8); p[3] = (uint8_t)w;
}

typedef struct { float x, y, z, w, c[4], s, t, s1, t1; } In;   /* window x, y from the bottom left; s, t unit 0's coordinates; s1, t1 unit 1's (r38) */
static void vertexBytes(uint8_t *out, const In *v) {
  memset(out, 0, 256);
  putBig(out, v->x); putBig(out + 4, v->y); putBig(out + 8, v->z); putBig(out + 12, v->w);
  for (int i = 0; i < 4; i++) putBig(out + 0x30 + 4 * i, v->c[i]);
  putBig(out + 0x80, v->s); putBig(out + 0x84, v->t); putBig(out + 0x8c, 1);
  putBig(out + 0x90, v->s1); putBig(out + 0x94, v->t1); putBig(out + 0x9c, 1);   /* r38: unit 1 (g1a) */
}

/* ---- Textures (frames with textures only) ---- */

typedef struct {
  Texture t;
  Level levels[XT_MAX_LEVELS];
  uint8_t pictures[XT_MAX_LEVELS][64 * 64 * 4 + 64];
  uint32_t texels[XT_MAX_LEVELS][64 * 64];
  uint8_t container[0x800];
  uint32_t id, q;
  int base, usable;
} TexSlot;
static TexSlot gTex[3];
static int gCount;                           /* r46n: `count on`: C's limit raised, a frame over one submission skipped */
static unsigned gCountOver, gCountMost;
static uint32_t gPartWords = kXenosCheckMaxWords;   /* r46p (A2): one submission's words, as the GLD takes it from the kernel */
static int gMany;                            /* r45: the many-drawings phase (a game's frame: hundreds of drawings) */
static uint32_t gAliases;                    /* r45: texture ids per slot (0: one), each a texture of its own to the raster */
static uint32_t gTexCount;
static int gRectangles;                      /* the rectangle phase: GL_TEXTURE_RECTANGLE_EXT textures (run g05t) */
static unsigned gRectDrawings, gRectTaken, gRectOdd, gRectLinear, gRectClamp;
typedef struct { const TexSlot *tex; uint32_t mode; float env[4], unitBias; const TexSlot *tex1; uint32_t mode1; float env1[4], unitBias1; } TexUse;
static int gTwoUnits;                        /* r38: the two-unit phase */
static int gMipGpu;                          /* r39: the mip chain phase (xenos_raster_mip_gpu) */
static int gBorderPhase;                     /* r42: GL_CLAMP with linear filtering on the GPU (xenos_texture_border_gpu) */
static unsigned gBorderTaken, gBorderFetchFrames;   /* r42: drawings taken with GL_CLAMP and a linear filter; frames with one */

/* r42: GL's border colour as a texel of the base (GL 2.1 3.8.8: "to match the texture's internal format", table 3.15) */
static uint32_t borderOfBase(int base, const float b[4]) {
  const uint32_t r = (uint32_t)floor(b[0] * 255 + 0.5), g = (uint32_t)floor(b[1] * 255 + 0.5), bl = (uint32_t)floor(b[2] * 255 + 0.5),
                 a = (uint32_t)floor(b[3] * 255 + 0.5);
  switch (base) {
    case XT_ALPHA: return a << 24;
    case XT_LUMINANCE: return 0xFF000000u | r << 16 | r << 8 | r;
    case XT_LUMINANCE_ALPHA: return a << 24 | r << 16 | r << 8 | r;
    case XT_INTENSITY: return r << 24 | r << 16 | r << 8 | r;
    case XT_RGB: return 0xFF000000u | r << 16 | g << 8 | bl;
    default: return a << 24 | r << 16 | g << 8 | bl;
  }
}
static unsigned gChainFetches, gChainRefused[XT_REASONS], gChainTwoWays;
static unsigned gTwoDrawings, gTwoTaken, gTwoTrilinear, gTwoModes[5];
static uint32_t gSharedMode;                 /* a frame's mode and environment colour some drawings share (batches alike but */
static float gSharedEnv[4];                  /* for their texture) */

/* A random texture of GLEngine's (as test-texture.c's); risky: GL_CLAMP, which xenos_raster refuses with linear filtering, is
   taken only then. */
static void makeTexture(TexSlot *x, uint32_t index, int risky, int base) {
  static const uint32_t wraps[3] = {0x2901, 0x812f, 0x8370}, mins[6] = {0x2600, 0x2601, 0x2700, 0x2701, 0x2702, 0x2703};
  Texture *t = &x->t;
  XenosTextureInfo info;
  uint32_t p = 0;
  memset(t, 0, sizeof *t);
  if (gRectangles) {
    /* A rectangle (ARB_texture_rectangle, as gl-rect made them in run g05t): any size, one level, NEAREST or LINEAR, the clamp
       modes; GL's defaults for the rest (base 0, LOD limits wide, no bias) as GLEngine keeps them. CLAMP_TO_BORDER is not
       taken (xenos_texture_check: XT_WRAP), so it comes seldom. */
    static const uint32_t clamps[3] = {0x812f, 0x812f, 0x812d};
    t->rectangle = 1;
    t->width = 1 + rnd(64); t->height = 1 + rnd(64);
    t->minFilter = 0x2600 + rnd(2);
    t->magFilter = 0x2600 + rnd(2);
    t->levels = 1;
    t->source = &kSources[rnd(kSourceCount)];
    x->base = base >= 0 ? base : (int)rnd(XT_BASES);
    t->internal = kInternal[x->base];
    t->client = (int)rnd(3) == 0 && t->source->bytes != 3;
    t->maxLevel = 1000;
    t->wrapS = risky && rnd(3) == 0 ? 0x2900 : rnd(8) == 0 ? clamps[2] : clamps[rnd(2)];
    t->wrapT = risky && rnd(3) == 0 ? 0x2900 : rnd(8) == 0 ? clamps[2] : clamps[rnd(2)];
    t->minLod = -1000;
    t->maxLod = 1000;
  } else {
  t->width = 1u << rnd(7); t->height = 1u << rnd(7);
  while ((t->width > t->height ? t->width : t->height) >> (p + 1)) p++;
  t->minFilter = mins[rnd(6)];
  t->magFilter = 0x2600 + rnd(2);
  t->levels = t->minFilter >= 0x2700 || rnd(2) ? p + 1 : 1;
  t->source = &kSources[rnd(kSourceCount)];
  x->base = base >= 0 ? base : (int)rnd(XT_BASES);
  t->internal = kInternal[x->base];
  t->client = (int)rnd(3) == 0 && t->source->bytes != 3;
  t->base = t->levels > 1 && rnd(3) == 0 ? 1 : 0;
  t->maxLevel = rnd(3) ? 1000 : t->base + rnd(p + 1);
  t->wrapS = risky && rnd(3) == 0 ? 0x2900 : wraps[rnd(3)];
  t->wrapT = risky && rnd(3) == 0 ? 0x2900 : wraps[rnd(3)];
  t->minLod = rnd(4) ? -1000 : (float)((int)rnd(9) - 4) / 2;
  t->maxLod = rnd(4) ? 1000 : t->minLod + (float)rnd(9) / 2;
  t->bias = rnd(2) ? 0 : (float)((int)rnd(9) - 4) / 4;
  }
  for (int k = 0; k < 4; k++) t->border[k] = (float)rnd(256) / 255;
  if (gBorderPhase && rnd(4)) {                /* r42: mostly the borders the hardware has: 0, (0, 0, 0, 1), 1 */
    const uint32_t kind = rnd(3);
    for (int k = 0; k < 4; k++) t->border[k] = kind == 2 ? 1.0f : 0.0f;
    if (kind == 1) t->border[3] = 1.0f;
  }
  if (gMany) {                                 /* r45: a game's frame: textures the GPU takes (no GL_CLAMP, no level choice) */
    if (t->wrapS == 0x2900) t->wrapS = 0x812F;
    if (t->wrapT == 0x2900) t->wrapT = 0x812F;
    if (t->minFilter != 0x2600 && t->minFilter != 0x2601) t->minFilter = 0x2601;
    t->magFilter = t->minFilter;               /* no filter switch under perspective (XT_PERSPECTIVE) */
  }
  t->pictureBase = 0x10000 * (index + 1);
  x->id = 0x100000 * (index + 1);
  for (uint32_t k = 0; k < t->levels; k++) {
    const uint32_t w = t->width >> k ? t->width >> k : 1, h = t->height >> k ? t->height >> k : 1;
    const uint32_t row = t->client ? (w * t->source->bytes + 3) / 4 * 4 / t->source->bytes : w;   /* client: 4-byte rows */
    t->row[k] = row;
    t->picture[k] = x->pictures[k];
    for (uint32_t i = 0; i < row * h * t->source->bytes; i++) x->pictures[k][i] = (uint8_t)rnd(256);
    for (uint32_t yy = 0; yy < h; yy++)
      for (uint32_t xx = 0; xx < w; xx++) x->texels[k][yy * w + xx] = texel(t->source, x->base, x->pictures[k] + (yy * row + xx) * t->source->bytes);
    x->levels[k].width = (int)w; x->levels[k].height = (int)h; x->levels[k].texels = x->texels[k];
    x->levels[k].border = borderOfBase(x->base, t->border);   /* r42: converted as GL says (was the raw RGBA, never drawn) */
  }
  gRevisionBase += 100;                        /* r46: a texture made again never repeats a revision */
  container(t, x->container);
  xenos_texture_read(x->container, &info);
  x->usable = xenos_texture_check(&info, &x->q) == XT_OK;
}

/* r36: the background phase: frames without a colour clear start from a drawable's picture (ARGB bytes, rows of gBgRow
   bytes, its first row the top if gBgTop) at kBgAddress */
enum { kBgAddress = 0x7f000000u };
static int gBackground, gBgTop;
static int gLast;                          /* r46 (`background last`): the background read from a tiled copy of the drawable */
static uint32_t gLastOffset;
static unsigned gLastFrames;
enum { kLastBytes = 640 * 480 * 4 };
static uint8_t *gBgBytes;
static unsigned gBgFrames, gBgTop1, gBgNoClear, gLateClears, gLateDepth, gLateColor;

/* GLEngine's memory for xenos_raster_build: a container by its address, a level's picture by its address. */
static const uint8_t *textureMemory(void *context, uint32_t address) {
  (void)context;
  if (gBackground && address == kBgAddress) return gBgBytes;
  for (uint32_t i = 0; i < gTexCount; i++) {
    if (address == gTex[i].id) return gTex[i].container;
    if (gAliases && address > gTex[i].id && address < gTex[i].id + 0x100 * gAliases && (address - gTex[i].id) % 0x100 == 0)
      return gTex[i].container;                                   /* r45: an alias of this texture */
    if (address > gTex[i].t.pictureBase && address <= gTex[i].t.pictureBase + gTex[i].t.levels) return gTex[i].pictures[address - gTex[i].t.pictureBase - 1];
  }
  return NULL;
}

static void plainState(XenosGLDState *s, XenosGLDRaster *rs) {
  memset(s, 0, sizeof *s);
  memset(rs, 0, sizeof *rs);
  s->colorMask = 0xF;
  s->polygonFront = s->polygonBack = 0x1b02;
  s->shade = 0x1d01;
  s->srcRGB = s->srcA = 1;
  rs->depthFunc = 0x201;
  rs->depthMask = 1;
  rs->equationRGB = rs->equationAlpha = 0x8006;
  rs->depthFar = 1;
  /* S1: GL's stencil defaults (ALWAYS, reference 0, all mask bits, KEEP), the back set the same */
  rs->stencilFunc = rs->backStencilFunc = 0x207;
  rs->stencilFail = rs->stencilDepthFail = rs->stencilPass = 0x1e00;
  rs->backStencilFail = rs->backStencilDepthFail = rs->backStencilPass = 0x1e00;
  rs->stencilValueMask = rs->stencilWriteMask = 0xffffffffu;
}

/* ---- The reference: GL's rules ---- */

typedef struct { double x, y, z, s, t; float c[4]; double rw; double s1, t1; } Corner;   /* picture coordinates from the top left; rw 1/w */
static double gLastAlpha;                                  /* the fragment alpha texturedRef computed, unrounded */
static unsigned gTexPerspective, gTexPerspectiveRefused, gTexPerspectiveTaken, gTexFramesMostlyUnsure;
static unsigned gAlphaDrawings, gAlphaPixels, gAlphaKilled, gAlphaTies, gTexturedPixels, gTexelEdges, gPerspectiveDrawings, gPerspectivePixels, gPerspectiveHalves, gPerspectiveAffine;
static uint32_t *refColor;
static float *refDepth;
static uint8_t *refStencil;                                /* S1: GL's 8 stencil bits */
static int gStencil;                                       /* S1: the stencil phase (frames clear stencil, drawings test it) */
static unsigned gStencilFrames, gStencilDrawings, gStencilPixels, gStencilFailed, gStencilDepthFailed, gStencilChanged, gMaskDrawings;

/* S1: GL's stencil operation on 8 bits (GL 1.5 4.1.5; INCR_WRAP and DECR_WRAP from EXT_stencil_wrap), written from the spec */
static uint32_t stencilOpRef(uint32_t op, uint32_t old, uint32_t ref) {
  switch (op) {
    case 0x1e00: return old;
    case 0: return 0;
    case 0x1e01: return ref;
    case 0x1e02: return old == 255 ? 255 : old + 1;
    case 0x1e03: return old == 0 ? 0 : old - 1;
    case 0x150a: return ~old & 255;
    case 0x8507: return (old + 1) & 255;
    case 0x8508: return (old - 1) & 255;
    default: return old;
  }
}

static void stencilWrite(uint32_t at, uint32_t op, const XenosGLDRaster *rs, uint32_t ref) {
  const uint32_t old = refStencil[at], wm = rs->stencilWriteMask & 255, next = stencilOpRef(op, old, ref);
  refStencil[at] = (uint8_t)((old & ~wm) | (next & wm));
  if (refStencil[at] != old) gStencilChanged++;
}
static uint8_t *refUnsure;                                 /* a depth decision too close to call: not compared */

static int64_t snap16(double v) { return (int64_t)floor(v * 16 + 0.5); }

static uint32_t blendRef(uint32_t src, uint32_t dst, const XenosGLDState *s) {
  if (!s->blendOn) return src;
  uint32_t out = 0;
  const double as = (src >> 24) / 255.0;
  for (int k = 0; k < 4; k++) {
    const unsigned shift = k == 3 ? 24 : 16 - 8 * k;
    const double sc = (src >> shift & 255) / 255.0, dc = (dst >> shift & 255) / 255.0;
    const uint32_t sf = k == 3 ? s->srcA : s->srcRGB, df = k == 3 ? s->dstA : s->dstRGB;
    const double fs = sf == 0 ? 0 : sf == 1 ? 1 : as, fd = df == 0 ? 0 : df == 1 ? 1 : 1 - as;   /* the model's set */
    double v = sc * fs + dc * fd;
    if (v > 1) v = 1;
    out |= (uint32_t)floor(v * 255 + 0.5) << shift;
  }
  return out;
}

/* GL's colour of a textured fragment: the texel GL samples at the pixel (lambda from the pixel's right and lower neighbours'
   coordinates, all on the plane of the triangle), the texture environment; *edge when a choice is too close to call. */
static uint32_t texturedRef(const TexUse *use, const int64_t X[3], const int64_t Y[3], int64_t area, const Corner c[3], int64_t px,
                            int64_t py, const double f[4], int *edge) {
  double sv[3], tv[3], qv[3], tt[4], cc[4], out[4];
  uint32_t colour = 0;
  const int perspective = c[0].rw != 1 || c[1].rw != 1 || c[2].rw != 1;
  for (int d = 0; d < 3; d++) {
    const int64_t ox = px + 16 * (d == 1), oy = py + 16 * (d == 2);
    sv[d] = tv[d] = qv[d] = 0;
    for (int i = 0; i < 3; i++) {
      const int j = (i + 1) % 3, k = (i + 2) % 3;
      const double b = (double)((X[j] - ox) * (Y[k] - oy) - (X[k] - ox) * (Y[j] - oy)) / (double)area;
      sv[d] += b * c[i].s * (perspective ? c[i].rw : 1);
      tv[d] += b * c[i].t * (perspective ? c[i].rw : 1);
      qv[d] += b * c[i].rw;
    }
  }
  /* r39: s, t differences to the next pixel right and to the next row (as the model takes them; the row above or below in GL's
     window, as the frame keeps its rows): fd[0] the right, fd[1] the row below, fd[2] the row above, each (s, t) */
  double fd[3][2] = {{0, 0}, {0, 0}, {0, 0}};
  if (perspective && gMipGpu) {
    const double s0 = sv[0] / qv[0], t0 = tv[0] / qv[0];
    fd[0][0] = sv[1] / qv[1] - s0; fd[0][1] = tv[1] / qv[1] - t0;
    fd[2][0] = sv[2] / qv[2] - s0; fd[2][1] = tv[2] / qv[2] - t0;
    {
      double sb = 0, tb = 0, qb = 0;
      for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        const double b = (double)((X[j] - px) * (Y[k] - (py - 16)) - (X[k] - px) * (Y[j] - (py - 16))) / (double)area;
        sb += b * c[i].s * c[i].rw; tb += b * c[i].t * c[i].rw; qb += b * c[i].rw;
      }
      fd[1][0] = sb / qb - s0; fd[1][1] = tb / qb - t0;
    }
  }
  if (perspective) {
    /* GL 2.0 3.8.8 with perspective: s = S/Q at the pixel, and rho from the exact derivatives ds/dx = (S_x - s Q_x) / Q (the
       planes' differences over one pixel are their exact gradients); written as "the neighbours' values" for referenceTexel. */
    const double s0 = sv[0] / qv[0], t0 = tv[0] / qv[0];
    const double sx = (sv[1] - sv[0] - s0 * (qv[1] - qv[0])) / qv[0], sy = (sv[2] - sv[0] - s0 * (qv[2] - qv[0])) / qv[0];
    const double tx = (tv[1] - tv[0] - t0 * (qv[1] - qv[0])) / qv[0], ty = (tv[2] - tv[0] - t0 * (qv[2] - qv[0])) / qv[0];
    sv[0] = s0; tv[0] = t0;
    sv[1] = s0 + sx; sv[2] = s0 + sy; tv[1] = t0 + tx; tv[2] = t0 + ty;
  }
  {
    double texel[4];                        /* R, G, B, A, 0 to 255; trilinear: GL's blend of the two levels */
    referenceTexel(&use->tex->t, use->tex->levels, use->tex->q, use->unitBias, sv[0], tv[0], sv[1] - sv[0], sv[2] - sv[0], tv[1] - tv[0],
                   tv[2] - tv[0], texel, edge);
    if (gMipGpu && perspective && !*edge) {
      /* r39: GL allows rho by differences (3.8.8); where they and the exact derivatives give another texel, not compared */
      double other[4];
      int e2 = 0;
      for (int side = 1; side <= 2 && !e2; side++) {
        referenceTexel(&use->tex->t, use->tex->levels, use->tex->q, use->unitBias, sv[0], tv[0], fd[0][0], fd[side][0], fd[0][1],
                       fd[side][1], other, &e2);
        for (int k = 0; k < 4; k++) if (fabs(other[k] - texel[k]) > 0.5) e2 = 1;
      }
      if (e2) { *edge = 1; gChainTwoWays++; }
    }
    if (!*edge && floatEdge(&use->tex->t, use->tex->levels, use->tex->q, use->unitBias, sv[0], tv[0], sv[1] - sv[0], sv[2] - sv[0],
                            tv[1] - tv[0], tv[2] - tv[0], texel)) *edge = 1;
    for (int k = 0; k < 4; k++) tt[k] = texel[k] / 255.0;
  }
  for (int k = 0; k < 4; k++) cc[k] = use->env[k];
  environment(use->mode, use->tex->base, f, tt, cc, out);
  if (use->tex1) {                          /* r38: unit 1's environment over unit 0's result (GL 1.5 3.8.13), its own coordinates */
    double s1[3], t1[3], q1[3], f1[4];
    for (int d = 0; d < 3; d++) {
      const int64_t ox = px + 16 * (d == 1), oy = py + 16 * (d == 2);
      s1[d] = t1[d] = q1[d] = 0;
      for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        const double b = (double)((X[j] - ox) * (Y[k] - oy) - (X[k] - ox) * (Y[j] - oy)) / (double)area;
        s1[d] += b * c[i].s1 * (perspective ? c[i].rw : 1);
        t1[d] += b * c[i].t1 * (perspective ? c[i].rw : 1);
        q1[d] += b * c[i].rw;
      }
    }
    if (perspective) {
      const double s0 = s1[0] / q1[0], t0 = t1[0] / q1[0];
      const double sx = (s1[1] - s1[0] - s0 * (q1[1] - q1[0])) / q1[0], sy = (s1[2] - s1[0] - s0 * (q1[2] - q1[0])) / q1[0];
      const double tx = (t1[1] - t1[0] - t0 * (q1[1] - q1[0])) / q1[0], ty = (t1[2] - t1[0] - t0 * (q1[2] - q1[0])) / q1[0];
      s1[0] = s0; t1[0] = t0;
      s1[1] = s0 + sx; s1[2] = s0 + sy; t1[1] = t0 + tx; t1[2] = t0 + ty;
    }
    {
      double texel[4];
      int edge1 = 0;
      referenceTexel(&use->tex1->t, use->tex1->levels, use->tex1->q, use->unitBias1, s1[0], t1[0], s1[1] - s1[0], s1[2] - s1[0],
                     t1[1] - t1[0], t1[2] - t1[0], texel, &edge1);
      if (!edge1 && floatEdge(&use->tex1->t, use->tex1->levels, use->tex1->q, use->unitBias1, s1[0], t1[0], s1[1] - s1[0], s1[2] - s1[0],
                              t1[1] - t1[0], t1[2] - t1[0], texel)) edge1 = 1;
      if (edge1) *edge = 1;
      for (int k = 0; k < 4; k++) tt[k] = texel[k] / 255.0;
    }
    for (int k = 0; k < 4; k++) { f1[k] = clampUnit(out[k]); cc[k] = use->env1[k]; }
    environment(use->mode1, use->tex1->base, f1, tt, cc, out);
  }
  gLastAlpha = clampUnit(out[3]);
  for (int k = 0; k < 4; k++) colour |= (uint32_t)floor(clampUnit(out[k]) * 255.0 + 0.5) << (k == 3 ? 24 : 16 - 8 * k);
  return colour;
}

static void refTriangle(uint32_t width, uint32_t height, const Corner c[3], const XenosGLDState *s, const XenosGLDRaster *rs,
                        const TexUse *use) {
  int64_t X[3], Y[3];
  for (int i = 0; i < 3; i++) { X[i] = snap16(c[i].x); Y[i] = snap16(c[i].y); }
  const int64_t area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
  if (area == 0) return;
  uint32_t left = 0, top = 0, right = width, bottom = height;
  if (s->scissorOn) {
    int64_t x0 = (int32_t)s->scissorX, y0 = (int32_t)s->scissorY, x1 = x0 + s->scissorW, y1 = y0 + s->scissorH;
    int64_t t = (int64_t)height - y1, b = (int64_t)height - y0;
    left = x0 < 0 ? 0 : (uint32_t)(x0 > width ? width : x0);
    right = x1 < (int64_t)left ? left : (uint32_t)(x1 > width ? width : x1);
    top = t < 0 ? 0 : (uint32_t)(t > height ? height : t);
    bottom = b < (int64_t)top ? top : (uint32_t)(b > height ? height : b);
  }
  for (uint32_t y = top; y < bottom; y++)
    for (uint32_t x = left; x < right; x++) {
      const int64_t px = 16 * (int64_t)x + 8, py = 16 * (int64_t)y + 8;
      double w[3];
      int inside = 1;
      for (int i = 0; i < 3 && inside; i++) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        const int64_t e = (X[j] - px) * (Y[k] - py) - (X[k] - px) * (Y[j] - py);
        w[i] = (double)e / (double)area;
        if ((e > 0) == (area > 0) && e != 0) continue;
        if (e != 0) { inside = 0; break; }
        /* exactly on the edge from j to k: a top or a left edge only (the model's rule, y down) */
        const int64_t ex = area > 0 ? X[k] - X[j] : X[j] - X[k], ey = area > 0 ? Y[k] - Y[j] : Y[j] - Y[k];
        inside = (ey == 0 && ex > 0) || ey < 0;
      }
      if (!inside) continue;
      const uint32_t at = y * width + x;
      double fragmentAlpha = 0;
      int texelEdge = 0, colourTie = 0;
      uint32_t src = 0;
      if (use) {
        double f[4];
        int edge = 0;
        if (c[0].rw != 1 || c[1].rw != 1 || c[2].rw != 1) {          /* the colour perspective-correct, as for plain drawings */
          const double sum = w[0] * c[0].rw + w[1] * c[1].rw + w[2] * c[2].rw;
          for (int k = 0; k < 4; k++) f[k] = (w[0] * c[0].rw * c[0].c[k] + w[1] * c[1].rw * c[1].c[k] + w[2] * c[2].rw * c[2].c[k]) / sum;
        } else {
          for (int k = 0; k < 4; k++) f[k] = w[0] * c[0].c[k] + w[1] * c[1].c[k] + w[2] * c[2].c[k];
        }
        src = texturedRef(use, X, Y, area, c, px, py, f, &edge);
        gTexturedPixels++;
        texelEdge = edge;                   /* marked only if the fragment survives the alpha and depth tests */
      } else if (c[0].rw != 1 || c[1].rw != 1 || c[2].rw != 1) {
        /* GL 2.0 3.5.1: perspective-correct, the weights divided by each vertex's w (Tiger's renderer does it, g03p). */
        const double sum = w[0] * c[0].rw + w[1] * c[1].rw + w[2] * c[2].rw;
        int affineDiffers = 0;
        for (int k = 0; k < 4; k++) {
          const double v = (w[0] * c[0].rw * c[0].c[k] + w[1] * c[1].rw * c[1].c[k] + w[2] * c[2].rw * c[2].c[k]) / sum;
          const double affine = w[0] * c[0].c[k] + w[1] * c[1].c[k] + w[2] * c[2].c[k];
          if (fabs(v * 255.0 - floor(v * 255.0) - 0.5) < 1e-4) colourTie = 1;     /* a rounding tie */
          if ((uint32_t)(v * 255.0 + 0.5) != (uint32_t)(affine * 255.0 + 0.5)) affineDiffers = 1;
          src |= (uint32_t)(v * 255.0 + 0.5) << (k == 3 ? 24 : 16 - 8 * k);
          if (k == 3) fragmentAlpha = v;
        }
        gPerspectivePixels++;
        gPerspectiveAffine += (unsigned)affineDiffers;
      } else {
        for (int k = 0; k < 4; k++) {
          const double v = w[0] * c[0].c[k] + w[1] * c[1].c[k] + w[2] * c[2].c[k];
          src |= (uint32_t)(v * 255.0 + 0.5) << (k == 3 ? 24 : 16 - 8 * k);
          if (k == 3) fragmentAlpha = v;
        }
      }
      if (s->alphaTest) {
        /* GL's alpha test at the framebuffer's 8 bits (r3c, the CPU path's alphaPasses); a fragment alpha within 1e-3 of a
           rounding tie is too close to call (the GPU compares its float with a reference half a step away). */
        const double a = use ? gLastAlpha : fragmentAlpha;
        const int64_t a8 = (int64_t)floor(a * 255 + 0.5), r8 = (int64_t)floor(fmin(fmax(s->alphaRef, 0), 1) * 255 + 0.5);
        const uint32_t f = s->alphaFunc - 0x200;
        gAlphaPixels++;
        if (fabs(a * 255 - floor(a * 255) - 0.5) < 1e-3) { refUnsure[at] = 1; gAlphaTies++; }
        /* r42: a texel on a boundary (or a colour tie) can decide the test either way: the pixel is unsure even when GL's
           fragment fails it (seed 13215: an alpha-tested texel at a level switch, the model's other texel passed) */
        if (texelEdge || colourTie) refUnsure[at] = 1;
        const int pass = f == 7 || (f == 1 && a8 < r8) || (f == 2 && a8 == r8) || (f == 3 && a8 <= r8) || (f == 4 && a8 > r8) ||
                         (f == 5 && a8 != r8) || (f == 6 && a8 >= r8);
        if (!pass) { gAlphaKilled++; continue; }
      }
      /* S1: GL's stencil test after the alpha test, before the depth test (GL 1.5 4.1.5): (ref & mask) FUNC (stored & mask),
         the reference clamped to the 8 bits; its fail, depth-fail and pass operations through the write mask */
      const int32_t ref32 = (int32_t)rs->stencilRef;
      const uint32_t sref = ref32 < 0 ? 0 : ref32 > 255 ? 255 : (uint32_t)ref32;
      if (s->stencilTest) {
        const uint32_t vm = rs->stencilValueMask & 255, a = sref & vm, b = refStencil[at] & vm, f = rs->stencilFunc - 0x200;
        const int pass = f == 7 || (f == 1 && a < b) || (f == 2 && a == b) || (f == 3 && a <= b) || (f == 4 && a > b) ||
                         (f == 5 && a != b) || (f == 6 && a >= b);
        gStencilPixels++;
        if (!pass) { gStencilFailed++; stencilWrite(at, rs->stencilFail, rs, sref); continue; }
      }
      if (s->depthTest) {
        const float z = (float)(w[0] * c[0].z + w[1] * c[1].z + w[2] * c[2].z), stored = refDepth[at];
        const uint32_t f = rs->depthFunc - 0x200;
        if (fabsf(z - stored) < 2e-6f) refUnsure[at] = 1;     /* also its stencil, and everything later at this pixel */
        const int pass = f == 7 || (f == 1 && z < stored) || (f == 2 && z == stored) || (f == 3 && z <= stored) ||
                         (f == 4 && z > stored) || (f == 5 && z != stored) || (f == 6 && z >= stored);
        if (!pass) {
          if (s->stencilTest) { gStencilDepthFailed++; stencilWrite(at, rs->stencilDepthFail, rs, sref); }
          continue;
        }
        if (rs->depthMask) refDepth[at] = z;
      }
      if (s->stencilTest) stencilWrite(at, rs->stencilPass, rs, sref);
      if (texelEdge) { refUnsure[at] = 1; gTexelEdges++; }       /* the fragment survived the alpha and depth tests */
      if (colourTie) { refUnsure[at] = 1; gPerspectiveHalves++; }
      {
        /* S1: GL's colour mask (state bits R 8, G 4, B 2, A 1): the masked channels keep their value */
        const uint32_t keep = (s->colorMask & 8 ? 0 : 0x00ff0000u) | (s->colorMask & 4 ? 0 : 0x0000ff00u) |
                              (s->colorMask & 2 ? 0 : 0x000000ffu) | (s->colorMask & 1 ? 0 : 0xff000000u);
        refColor[at] = (blendRef(src, refColor[at], s) & ~keep) | (refColor[at] & keep);
      }
    }
}

/* GL's assembly, written from the spec's table (not from xenos_raster.c): the triangles of a primitive and the vertex whose
   colour a flat primitive takes. */
static uint32_t assemble(uint32_t slot, uint32_t n, uint32_t list[][3], uint32_t *prov) {
  uint32_t count = 0;
  if (slot == XR_SLOT_TRIANGLES) for (uint32_t i = 0; i + 2 < n; i += 3) { list[count][0] = i; list[count][1] = i + 1; list[count][2] = i + 2; prov[count++] = i + 2; }
  if (slot == XR_SLOT_STRIP) for (uint32_t i = 0; i + 2 < n; i++) { list[count][0] = i; list[count][1] = i + 1; list[count][2] = i + 2; prov[count++] = i + 2; }
  if (slot == XR_SLOT_FAN) for (uint32_t i = 1; i + 1 < n; i++) { list[count][0] = 0; list[count][1] = i; list[count][2] = i + 1; prov[count++] = i + 1; }
  if (slot == XR_SLOT_POLYGON || slot == XR_SLOT_POINTERS) for (uint32_t i = 1; i + 1 < n; i++) { list[count][0] = 0; list[count][1] = i; list[count][2] = i + 1; prov[count++] = 0; }
  if (slot == XR_SLOT_QUADS) for (uint32_t i = 0; i + 3 < n; i += 4) {
    list[count][0] = i; list[count][1] = i + 1; list[count][2] = i + 2; prov[count++] = i + 3;
    list[count][0] = i; list[count][1] = i + 2; list[count][2] = i + 3; prov[count++] = i + 3;
  }
  if (slot == XR_SLOT_QUAD_STRIP) for (uint32_t i = 0; i + 3 < n; i += 2) {
    list[count][0] = i; list[count][1] = i + 1; list[count][2] = i + 3; prov[count++] = i + 3;
    list[count][0] = i; list[count][1] = i + 3; list[count][2] = i + 2; prov[count++] = i + 3;
  }
  return count;
}

/* GL 1.5, 3.5.5: o = m * factor + r * units, m the larger depth slope of the triangle in window space. */
static double offsetOf(const In *a, const In *b, const In *d, const XenosGLDRaster *rs) {
  const double det = ((double)b->x - a->x) * ((double)d->y - a->y) - ((double)d->x - a->x) * ((double)b->y - a->y);
  if (!rs->offsetFill || det == 0) return 0;
  const double zx = (((double)b->z - a->z) * ((double)d->y - a->y) - ((double)d->z - a->z) * ((double)b->y - a->y)) / det;
  const double zy = (((double)b->x - a->x) * ((double)d->z - a->z) - ((double)d->x - a->x) * ((double)b->z - a->z)) / det;
  return rs->offsetFactor * fmax(fabs(zx), fabs(zy)) + rs->offsetUnits / 16777216.0;
}

static void refDraw(uint32_t width, uint32_t height, uint32_t slot, const In *v, uint32_t n, const XenosGLDState *s,
                    const XenosGLDRaster *rs, const TexUse *use) {
  const int flat = s->shade == 0x1d00;
  uint32_t list[3 * 64][3], prov[3 * 64], count = assemble(slot, n, list, prov);
  for (uint32_t t = 0; t < count; t++) {
    Corner c[3];
    double o;
    for (int k = 0; k < 3; k++) {
      const In *a = &v[list[t][k]];
      c[k].x = a->x; c[k].y = (double)height - a->y; c[k].z = a->z;
      c[k].s = a->s; c[k].t = a->t;                  /* the coordinates of each vertex, flat or smooth */
      c[k].s1 = a->s1; c[k].t1 = a->t1;
      c[k].rw = a->w;
      memcpy(c[k].c, flat ? v[prov[t]].c : a->c, sizeof c[k].c);
    }
    o = offsetOf(&v[list[t][0]], &v[list[t][1]], &v[list[t][2]], rs);
    for (int k = 0; k < 3; k++) c[k].z = (float)(c[k].z + o);
    refTriangle(width, height, c, s, rs, use);
  }
}

/* ---- One frame through xenos_raster, the check and the model ---- */

enum { kVertexOffset = 0x10000, kCommandOffset = 0x10000 + (XR_MAX_VERTICES + 64) * 40 + 0x3000, kMaxWords = 1 << 18, kTextureBytes = 1 << 22 };   /* r36: 4 MiB, a 640x480 picture besides */
static uint32_t *gMemory, gMemoryWords, gPictureOffset, gTextureOffset;
static int gTexturing;                     /* frames with textures */
static unsigned gTexFrames, gTexDrawings, gTexRefused[XT_REASONS], gTexBatches, gTexModes[5], gTexBases[XT_BASES], gTexFilters[2],
    gTexLevels[XT_MAX_LEVELS], gTexClamps[5], gTexMixed, gTexUnusable, gTexSplit, gTexBandTooLong, gTexWords, gTexTrilinear, gForcedSplit, gMostParts, gSplitPieces, gSplitMostWords;
static XenosRaster gRaster;
static Model gModel;
static uint32_t (*gEdram)[kTilePixels];
static uint8_t *gStencilMemory;               /* S1: the model's stencil bytes beside EDRAM */
static unsigned gFrames, gPixels, gUnsure, gTriangles, gTaken, gDepthFrames, gBands2, gOffsets;

typedef struct { uint32_t slot, n; In v[16]; XenosGLDState s; XenosGLDRaster rs; int textured; TexUse use; } Drawing;

static float colorValue(void) { return rnd(4) == 0 ? (float)rnd(256) / 255 : (float)rnd(100001) / 100000; }

static void randomDrawing(Drawing *d, uint32_t width, uint32_t height, int depthFrame) {
  static const uint32_t slots[7] = {XR_SLOT_TRIANGLES, XR_SLOT_STRIP, XR_SLOT_FAN, XR_SLOT_QUADS, XR_SLOT_QUAD_STRIP, XR_SLOT_POLYGON, XR_SLOT_POINTERS};
  static const uint32_t srcs[3] = {0, 1, 0x302}, dsts[3] = {0, 1, 0x303};
  plainState(&d->s, &d->rs);
  d->slot = slots[rnd(7)];
  d->n = d->slot == XR_SLOT_TRIANGLES ? 3 * (1 + rnd(4)) : d->slot == XR_SLOT_QUADS ? 4 * (1 + rnd(3)) :
         d->slot == XR_SLOT_QUAD_STRIP ? 4 + 2 * rnd(4) : 3 + rnd(6);
  const float cx = (float)rnd(width), cy = (float)rnd(height), size = (float)(4 + rnd(gMany ? 48 : width / 2 + 4)), z0 = (float)rnd(1001) / 1000;
  for (uint32_t i = 0; i < d->n; i++) {
    In *v = &d->v[i];
    float x = cx + ((float)rnd(2001) / 1000 - 1) * size, y = cy + ((float)rnd(2001) / 1000 - 1) * size;
    if (rnd(3) == 0) { x = floorf(x) + (float)rnd(16) / 16; y = floorf(y) + (float)rnd(16) / 16; }   /* sometimes on the grid */
    v->x = x < 0 ? 0 : x > (float)width ? (float)width : x;          /* GLEngine has clipped to the viewport */
    v->y = y < 0 ? 0 : y > (float)height ? (float)height : y;
    v->z = z0 + ((float)rnd(201) / 1000 - 0.1f);
    v->z = v->z < 0 ? 0 : v->z > 1 ? 1 : v->z;
    v->w = 1;
    for (int k = 0; k < 4; k++) v->c[k] = colorValue();
  }
  if (d->slot == XR_SLOT_POINTERS) d->s.shade = 0x1d01; else if (rnd(3) == 0) d->s.shade = 0x1d00;
  if (rnd(4) == 0) {                     /* GL's alpha test: the functions the GPU path takes, references on and off the 8-bit steps */
    static const uint32_t funcs[6] = {0x200, 0x201, 0x203, 0x204, 0x206, 0x207};
    d->s.alphaTest = 1;
    d->s.alphaFunc = funcs[rnd(6)];
    d->s.alphaRef = rnd(3) == 0 ? (float)rnd(256) / 255 : rnd(8) == 0 ? (float)rnd(2) * 1.5f - 0.25f : (float)rnd(100001) / 100000;
    gAlphaDrawings++;
  }
  if (rnd(3) == 0) {
    d->s.blendOn = 1;
    d->s.srcRGB = srcs[rnd(3)]; d->s.dstRGB = dsts[rnd(3)]; d->s.srcA = srcs[rnd(3)]; d->s.dstA = dsts[rnd(3)];
  }
  if (depthFrame && rnd(4) != 0) {
    d->s.depthTest = 1;
    d->rs.depthFunc = 0x200 + rnd(8);
    d->rs.depthMask = rnd(4) != 0;
  }
  if (rnd(4) == 0) {
    d->s.scissorOn = 1;
    d->s.scissorX = rnd(width); d->s.scissorY = rnd(height); d->s.scissorW = rnd(width); d->s.scissorH = rnd(height);
  }
  if (rnd(5) == 0) {
    d->rs.offsetFill = 1;
    d->rs.offsetFactor = ((float)rnd(9) - 4) / 2;
    d->rs.offsetUnits = ((float)rnd(2001) - 1000) * 200;
  }
  if (gStencil) {
    /* S1: the stencil test at most drawings, every function and operation, references off the 8 bits too, masks full, empty or
       random; the colour mask now and then (Chess: none, and no alpha) */
    static const uint32_t ops[8] = {0x1e00, 0, 0x1e01, 0x1e02, 0x1e03, 0x150a, 0x8507, 0x8508};
    if (rnd(4) != 0) {
      const uint32_t fail = ops[rnd(8)], zfail = ops[rnd(8)], pass = ops[rnd(8)];
      d->s.stencilTest = 1;
      d->rs.stencilFunc = d->rs.backStencilFunc = 0x200 + rnd(8);
      d->rs.stencilFail = d->rs.backStencilFail = fail;
      d->rs.stencilDepthFail = d->rs.backStencilDepthFail = zfail;
      d->rs.stencilPass = d->rs.backStencilPass = pass;
      d->rs.stencilRef = rnd(8) == 0 ? (uint32_t)((int32_t)rnd(3) * 300 - 300) : rnd(4);     /* mostly small: equal often */
      d->rs.stencilValueMask = rnd(3) ? 0xffffffffu : rnd(256);
      d->rs.stencilWriteMask = rnd(3) ? 0xffffffffu : rnd(2) ? 0 : rnd(256);
      gStencilDrawings++;
    }
    if (rnd(4) == 0) { d->s.colorMask = rnd(16); gMaskDrawings++; }
  }
  d->textured = 0;
  if (gTexturing && gTexCount && rnd(2)) {
    static const uint32_t modes[5] = {0x1e01, 0x2100, 0x2101, 0x0be2, 0x0104};
    const TexSlot *x = &gTex[rnd(gTexCount)];
    const int shared = gMany || rnd(3) == 0;   /* r45: a game's frame draws in few modes (sorted by its shaders) */
    uint32_t mode = shared ? gSharedMode : rnd(5);
    if (!x->usable) return;
    if (mode == 2 && x->base != XT_RGB && x->base != XT_RGBA) mode = 1;      /* DECAL: GL leaves it undefined for the others */
    d->use.tex1 = NULL;
    if (gTwoUnits && !gRectangles && rnd(4) != 0) {   /* r38: a second unit: another (or the same) texture, its own coordinates */
      const TexSlot *x1 = &gTex[rnd(gTexCount)];
      if (x1->usable) {
        uint32_t mode1 = rnd(5);
        if (mode == 4) mode = 1;                       /* unit 0's ADD is not taken with a unit 1 (GL clamps between them) */
        if (mode1 == 2 && x1->base != XT_RGB && x1->base != XT_RGBA) mode1 = 1;
        d->use.tex1 = x1;
        d->use.mode1 = modes[mode1];
        for (int k = 0; k < 4; k++) d->use.env1[k] = colorValue();
        d->use.unitBias1 = rnd(3) ? 0 : (float)((int)rnd(5) - 2) / 4;
        d->s.targets[1] = XGS_TARGET_2D;
        d->s.env1 = modes[mode1] << 16;
        gTwoDrawings++;
        gTwoModes[mode1]++;
        {
          const double angle = unit() * 6.2832, kx = pow(2, unit() * 7 - 3), ky = rnd(2) ? kx : pow(2, unit() * 7 - 3);
          const double bw = x1->t.width >> x1->t.base ? x1->t.width >> x1->t.base : 1, bh = x1->t.height >> x1->t.base ? x1->t.height >> x1->t.base : 1;
          const double s0 = unit() * 4 - 2, t0 = unit() * 4 - 2;
          for (uint32_t i = 0; i < d->n; i++) {
            In *v = &d->v[i];
            v->s1 = (float)(s0 + kx * (cos(angle) * v->x - sin(angle) * v->y) / bw);
            v->t1 = (float)(t0 + ky * (sin(angle) * v->x + cos(angle) * v->y) / bh);
          }
        }
      }
    }
    gTexModes[mode]++;
    d->textured = 1;
    d->use.tex = x;
    d->use.mode = modes[mode];
    for (int k = 0; k < 4; k++) d->use.env[k] = shared ? gSharedEnv[k] : colorValue();
    d->use.unitBias = rnd(3) ? 0 : (float)((int)rnd(5) - 2) / 4;
    d->s.targets[0] = gRectangles ? XGS_TARGET_RECTANGLE : XGS_TARGET_2D;
    d->s.env[0] = modes[mode] << 16;
    {
      /* Coordinates: mostly a rotation and scale over the window (1/8 to 16 texels of the base level per pixel, each axis) and an
         offset; sometimes each vertex its own. */
      const double angle = unit() * 6.2832, kx = pow(2, unit() * 7 - 3), ky = rnd(2) ? kx : pow(2, unit() * 7 - 3);
      const double bw = x->t.width >> x->t.base ? x->t.width >> x->t.base : 1, bh = x->t.height >> x->t.base ? x->t.height >> x->t.base : 1;
      const double s0 = unit() * 4 - 2, t0 = unit() * 4 - 2;
      const int own = rnd(4) == 0;
      const double us = gRectangles ? bw : 1, ut = gRectangles ? bh : 1;      /* a rectangle's coordinates: in texels */
      for (uint32_t i = 0; i < d->n; i++) {
        In *v = &d->v[i];
        if (own) { v->s = (float)((unit() * 4 - 2) * us); v->t = (float)((unit() * 4 - 2) * ut); continue; }
        v->s = (float)((s0 + kx * (cos(angle) * v->x - sin(angle) * v->y) / bw) * us);
        v->t = (float)((t0 + ky * (sin(angle) * v->x + cos(angle) * v->y) / bh) * ut);
      }
    }
  }
}

/* GL's clipping keeps z inside [0, 1]; an offset may leave it (refused by xenos_raster): such a drawing is made without it. */
static int offsetLeaves(const Drawing *d) {
  uint32_t list[3 * 64][3], prov[3 * 64], count = assemble(d->slot, d->n, list, prov);
  for (uint32_t t = 0; t < count; t++) {
    const double o = offsetOf(&d->v[list[t][0]], &d->v[list[t][1]], &d->v[list[t][2]], &d->rs);
    for (int k = 0; k < 3; k++) {
      const double z = d->v[list[t][k]].z + o;
      if (z < 0 || z > 1) return 1;
    }
  }
  return 0;
}

static const char *frame(uint32_t width, uint32_t height, uint32_t seed) {
  static Drawing drawings[480];                /* r45: up to 480 in the many-drawings phase (48 before) */
  static uint8_t bytes[16][256];
  const uint8_t *pointers[16];
  XenosGLDState s;
  XenosGLDRaster rs;
  if (getenv("XR_ONLY")) {                     /* r50f debugging: XR_ONLY=SEED or SEED:WIDTH, only that frame (the rest skipped) */
    const char *o = getenv("XR_ONLY"), *c = strchr(o, ':');
    if ((uint32_t)atoi(o) != seed || (c && (uint32_t)atoi(c + 1) != width)) return NULL;
  }
  seedState = seed * 2654435761u + 7;
  const int depthFrame = rnd(3) != 0;
  int borderFrame = 0;                         /* r42: a drawing with GL_CLAMP and a linear filter taken */
  const uint32_t count = gMany ? 300 + rnd(150) : 1 + rnd(seed % 5 == 0 ? 48 : 12);   /* r45: a game's frame in the many phase */
  gTexCount = 0;
  if (gTexturing) {
    const int risky = gBorderPhase ? rnd(4) != 0 : rnd(4) == 0, base = rnd(2) ? (int)rnd(XT_BASES) : -1;   /* r42: GL_CLAMP often */
    gTexCount = 1 + rnd(3);
    gSharedMode = rnd(5);
    for (int k = 0; k < 4; k++) gSharedEnv[k] = colorValue();
    for (uint32_t i = 0; i < gTexCount; i++) {
      makeTexture(&gTex[i], i, risky, base);
      if (!gTex[i].usable) gTexUnusable++;
    }
  }
  xenos_raster_begin(&gRaster, width, height);
  plainState(&s, &rs);
  rs.clearColor[0] = colorValue(); rs.clearColor[1] = colorValue(); rs.clearColor[2] = colorValue(); rs.clearColor[3] = colorValue();
  rs.clearDepth = depthFrame ? 1.0 - rnd(3) * 0.25 : 1.0;
  if (gStencil) {                                        /* S1: a stencil clear of its own first, as Chess does (queue 121) */
    rs.clearStencil = rnd(2) ? rnd(4) : rnd(256) | (rnd(2) ? 0xff00u : 0);   /* bits above the 8 are cut */
    if (xenos_raster_clear(&gRaster, XR_CLEAR_STENCIL, &s, &rs) != XR_OK) return "stencil clear refused";
    for (uint32_t i = 0; i < width * height; i++) refStencil[i] = (uint8_t)(rs.clearStencil & 255);
    gStencilFrames++;
  }
  if (gBackground) {                                     /* r36: the picture, then a depth clear alone (or none), as Quake 3 */
    const uint32_t rowBytes = width * 4 + 4 * rnd(3);
    gBgTop = (int)(seed & 1);
    for (uint32_t y = 0; y < height; y++)
      for (uint32_t x = 0; x < width; x++) {
        uint8_t *p = gBgBytes + (size_t)(gBgTop ? y : height - 1 - y) * rowBytes + x * 4;
        const uint32_t argb = rnd(256) << 24 | rnd(256) << 16 | rnd(256) << 8 | rnd(256);
        p[0] = (uint8_t)(argb >> 24); p[1] = (uint8_t)(argb >> 16); p[2] = (uint8_t)(argb >> 8); p[3] = (uint8_t)argb;
        refColor[y * width + x] = argb;
        refDepth[y * width + x] = (float)rs.clearDepth; refUnsure[y * width + x] = 0;
      }
    xenos_raster_picture(&gRaster, kBgAddress, rowBytes, gBgTop);
    if (depthFrame && xenos_raster_clear(&gRaster, XR_CLEAR_DEPTH, &s, &rs) != XR_OK) return "depth clear refused";
    if (!depthFrame) gBgNoClear++;
    gBgFrames++;
    gBgTop1 += (unsigned)gBgTop;
  } else {
  if (xenos_raster_clear(&gRaster, XR_CLEAR_COLOR | (depthFrame ? XR_CLEAR_DEPTH : 0), &s, &rs) != XR_OK) return "clear refused";
  const uint32_t clear = (uint32_t)floor(rs.clearColor[3] * 255.0f + 0.5f) << 24 | (uint32_t)floor(rs.clearColor[0] * 255.0f + 0.5f) << 16 |
                         (uint32_t)floor(rs.clearColor[1] * 255.0f + 0.5f) << 8 | (uint32_t)floor(rs.clearColor[2] * 255.0f + 0.5f);
  for (uint32_t i = 0; i < width * height; i++) { refColor[i] = clear; refDepth[i] = (float)rs.clearDepth; refUnsure[i] = 0; }
  }
  for (uint32_t i = 0; i < count; i++) {
    Drawing *d = &drawings[i];
    if (gBackground && rnd(5) == 0) {          /* r36: a clear after drawings or of a part: colour, depth or both, in a scissor */
      XenosGLDState cs;
      XenosGLDRaster crs;
      plainState(&cs, &crs);
      const uint32_t mask = depthFrame ? (rnd(3) == 0 ? XR_CLEAR_COLOR : rnd(2) ? XR_CLEAR_DEPTH : XR_CLEAR_COLOR | XR_CLEAR_DEPTH) : XR_CLEAR_COLOR;
      for (int k = 0; k < 4; k++) crs.clearColor[k] = colorValue();
      crs.clearDepth = rnd(4) * 0.25;
      cs.scissorOn = 1;
      cs.scissorX = rnd(width); cs.scissorY = rnd(height); cs.scissorW = 1 + rnd(width); cs.scissorH = 1 + rnd(height);
      if (xenos_raster_clear(&gRaster, mask, &cs, &crs) != XR_OK) return "late clear refused";
      const int64_t x0 = cs.scissorX, x1 = x0 + cs.scissorW > width ? width : x0 + cs.scissorW;
      const int64_t t = (int64_t)height - (cs.scissorY + cs.scissorH), top = t < 0 ? 0 : t, bottom = (int64_t)height - cs.scissorY;
      const uint32_t value = (uint32_t)floor(crs.clearColor[3] * 255.0f + 0.5f) << 24 | (uint32_t)floor(crs.clearColor[0] * 255.0f + 0.5f) << 16 |
                             (uint32_t)floor(crs.clearColor[1] * 255.0f + 0.5f) << 8 | (uint32_t)floor(crs.clearColor[2] * 255.0f + 0.5f);
      for (int64_t y = top; y < bottom; y++)
        for (int64_t x = x0; x < x1; x++) {
          if (mask & XR_CLEAR_COLOR) refColor[y * width + x] = value;
          if (mask & XR_CLEAR_DEPTH) { refDepth[y * width + x] = (float)crs.clearDepth; refUnsure[y * width + x] = 0; }
        }
      gLateClears++;
      gLateDepth += (mask & XR_CLEAR_DEPTH) != 0;
      gLateColor += (mask & XR_CLEAR_COLOR) != 0;
    }
    randomDrawing(d, width, height, depthFrame);
    if (d->textured ? rnd(8) == 0 : rnd(3) == 0) {   /* perspective: w 1/2 to 20 at most vertices (textured: 1/2 to 2, fewer: a
                                                        refused drawing sends its whole frame to Apple's renderer), 1 at some */
      for (uint32_t k = 0; k < d->n; k++)
        if (rnd(4) != 0) d->v[k].w = d->textured ? (float)(500 + rnd(1501)) / 1000 : (float)(50 + rnd(1951)) / 1000;
      if (d->textured) gTexPerspective++; else gPerspectiveDrawings++;
    }
    if (offsetLeaves(d)) d->rs.offsetFill = 0;
    if (d->rs.offsetFill && d->s.depthTest) gOffsets++;
    for (uint32_t k = 0; k < d->n; k++) { vertexBytes(bytes[k], &d->v[k]); pointers[k] = bytes[k]; }
    XenosRasterUnit tu;
    if (d->textured) {
      tu.id = d->use.tex->id + (gAliases ? 0x100 * rnd(gAliases) : 0);   /* r45: one of many ids with the same pictures */
      tu.container = d->use.tex->container;
      tu.unitBias = d->use.unitBias;
      memcpy(tu.envColor, d->use.env, sizeof tu.envColor);
      tu.container1 = NULL;
      if (d->use.tex1) {                                  /* r38 */
        tu.id1 = d->use.tex1->id;
        tu.container1 = d->use.tex1->container;
        tu.unitBias1 = d->use.unitBias1;
        memcpy(tu.envColor1, d->use.env1, sizeof tu.envColor1);
      }
      gTexDrawings++;
      if (gRectangles) {
        const Texture *t = &d->use.tex->t;
        gRectDrawings++;
        gRectOdd += (t->width & (t->width - 1)) || (t->height & (t->height - 1));
        gRectLinear += t->minFilter == 0x2601 || t->magFilter == 0x2601;
        gRectClamp += t->wrapS == 0x2900 || t->wrapT == 0x2900;
      }
    }
    XenosRasterReason why = xenos_raster_draw(&gRaster, d->slot, pointers, d->n, &d->s, &d->rs, d->textured ? &tu : NULL);
    if (why == XR_DEPTH_RANGE && d->rs.offsetFill) return "offset left the depth range";   /* rare; reported, not hidden */
    if (why == XR_TEXTURE && d->textured) {
      /* Refused for a reason G-05 names: the frame goes to Apple's renderer. Only GL_CLAMP with linear filtering. */
      const XenosTextureReason tr = gRaster.textureReason;
      const Texture *t = &d->use.tex->t;
      gTexRefused[tr]++;
      int perspective = 0;
      for (uint32_t k = 0; k < d->n; k++) perspective |= d->v[k].w != 1.0f;
      if (d->use.tex1 && tr == XT_TRILINEAR) { gTwoTrilinear++; return NULL; }   /* r38: no trilinear with two units */
      if (d->use.tex1 && tr == XT_BORDER) return NULL;                          /* unit 1's GL_CLAMP with linear filtering */
      if (gMipGpu && perspective && (tr == XT_TRILINEAR || tr == XT_FILTER || tr == XT_LOD || tr == XT_BORDER)) {
        gChainRefused[tr]++;                     /* r39: a chain refused for a reason xenos_texture_choose_chain names */
        return NULL;
      }
      if (tr == XT_BORDER) expect(t->wrapS == 0x2900 || t->wrapT == 0x2900, "a border refusal without GL_CLAMP", t->wrapS, t->wrapT);
      else if (tr == XT_PERSPECTIVE) { expect(perspective, "a perspective refusal without perspective", 0, 0); gTexPerspectiveRefused++; }
      else expect(0, "a texture refusal of another kind", (uint32_t)tr, 0);
      return NULL;
    }
    if (why == XR_TOO_LONG) {
      /* r45 C: as the glue's move (xenos_gld_app.c): the frame taken so far is built, Apple's renderer draws the rest */
      expect(gRaster.tooLongWanted > XR_PART_WORDS && gRaster.tooLongStrip < gRaster.strips, "r45 C: a refusal names its band",
             gRaster.tooLongWanted, gRaster.tooLongStrip);
      gTooLong++;
      gTooLongTaken += i;
      if (gRaster.tooLongWanted > gTooLongMost) gTooLongMost = gRaster.tooLongWanted;
      gRaster.reason = XR_OK;
      break;
    }
    if (why != XR_OK) { printf("  reason %s at %u\n", xenos_raster_name(why), i); return "drawing refused"; }
    if (d->textured) for (uint32_t k = 0; k < d->n; k++) if (d->v[k].w != 1.0f) { gTexPerspectiveTaken++; break; }
    if (d->textured && gRectangles) gRectTaken++;
    if (d->textured && d->use.tex1) gTwoTaken++;
    if (d->textured && gBorderPhase) {
      const Texture *t = &d->use.tex->t;
      if ((t->wrapS == 0x2900 || t->wrapT == 0x2900) && (t->magFilter == 0x2601 || t->minFilter == 0x2601 || t->minFilter == 0x2701 || t->minFilter == 0x2703)) {
        gBorderTaken++;
        borderFrame = 1;
      }
    }
    refDraw(width, height, d->slot, d->v, d->n, &d->s, &d->rs, d->textured ? &d->use : NULL);
  }
  if (xenos_raster_end(&gRaster) != XR_OK) return "frame refused";
  gTaken++;
  if (gCount) {                                          /* r46n: as the glue under `count on` */
    const uint32_t fullest = xenos_raster_fullest_strip(&gRaster);
    if (fullest > gCountMost) gCountMost = fullest;
    if (fullest > gPartWords) { gCountOver++; return NULL; }
  }
  {                                                      /* r45 C: the strips as counted */
    const uint32_t fullest = xenos_raster_fullest_strip(&gRaster);
    if (fullest > gFullest) gFullest = fullest;
    expect(fullest <= gPartWords, "r45 C: every strip fits a submission", fullest, gPartWords);   /* r46p: the part size */
    for (uint32_t k = 0; k < gRaster.strips; k++)   /* r46: the bound of a strip's own words holds at the frame's end */
      expect(xenos_raster_strip_count(&gRaster, k) <= gRaster.strip[k].words + gRaster.stripOwnMost[k], "r46: stripOwn within its bound",
             xenos_raster_strip_count(&gRaster, k), gRaster.strip[k].words + gRaster.stripOwnMost[k]);
    gMultiBand += gRaster.stripMembers - gRaster.batches;
    gMultiBatches += gRaster.batches;
  }
  gTriangles += gRaster.vertices / 3;
  if (depthFrame) gDepthFrames++;
  if (borderFrame) gBorderFetchFrames++;

  XenosBands plan;
  gRaster.bands = 0;
  xenos_raster_plan(&gRaster, &plan);                    /* r45: the frame's plan, as the build's */
  if (plan.bands > 1) gBands2++;
  memset(gMemory, 0, gMemoryWords * 4);
  XenosRasterMemory m = {0x08210000 + kVertexOffset, 0x08210000 + gPictureOffset, gMemory + kVertexOffset / 4, kCommandOffset - kVertexOffset,
                         0x08210000 + gTextureOffset, kTextureBytes, gMemory + gTextureOffset / 4, textureMemory, NULL, 0};
  if (gPlace && gRaster.textures) {
    /* r46 (`cache N`): the frame built once, which writes its textures into the kept area; then all memory but the texture
       area wiped and the frame placed again: every texture that may be kept is found, and the builds below convert only the
       others (the drawable's picture, client storage), so the pictures compared are drawn from the kept copies. */
    XenosCmd warm;
    uint32_t b0 = 0, keepable = 0, placed = 0;
    xtp_place(&gPlaceState, &gRaster, m.textureGpu, m.textureBytes);
    xenos_cmd_init(&warm, gMemory + kCommandOffset / 4, gPartWords);
    xenos_raster_build_part(&gRaster, &m, &warm, &b0);
    const int uploaded = (int)xenos_raster_build_uploaded;
    xtp_done(&gPlaceState, uploaded);
    memset(gMemory, 0, gTextureOffset);
    memset(gMemory + (gTextureOffset + kTextureBytes) / 4, 0, gMemoryWords * 4 - gTextureOffset - kTextureBytes);
    xtp_place(&gPlaceState, &gRaster, m.textureGpu, m.textureBytes);
    xtp_done(&gPlaceState, 1);
    for (uint32_t i = 0; i < gRaster.textures; i++) {
      const XenosRasterTexture *x = &gRaster.texture[i];
      int never = x->id == XR_BACKGROUND_ID || x->level.client;
      if (x->levelNumber & XR_CHAIN)
        for (uint32_t k = x->levelNumber & 0xFF; k <= x->top; k++) never |= x->chain[k].client;
      keepable += !never;
      placed += x->placed;
    }
    if (uploaded) expect(placed == keepable, "r46: every texture that may be kept found in the area", placed, keepable);
    gPlacedTextures += placed;
    gPlaceFrames++;
  }
  if (gLast && gRaster.background) {
    /* r46: the drawable's words laid out as a resolve writes the picture and the GLD's copy reads it back with rows top (the
       word of memory row y, pixel x at xenos_band_word's place), elsewhere in memory; the background read from there, and its
       place in the texture area spoilt, so the pictures compared show that the copy is the converted background word for word */
    const uint32_t pitch = xenos_texture_pitch(width);
    uint32_t *to = gMemory + gLastOffset / 4;
    memset(to, 0x5A, kLastBytes);
    for (uint32_t y = 0; y < height; y++)
      for (uint32_t x = 0; x < width; x++) {
        const uint8_t *p = gBgBytes + (size_t)y * gRaster.bgRowBytes + x * 4;
        to[((y / 32) * (pitch / 32) + x / 32) * 1024 + xenos_tile_word(x % 32, y % 32)] =
          (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
      }
    m.backgroundGpu = 0x08210000 + gLastOffset;
    for (uint32_t i = 0; i < gRaster.textures; i++)
      if (gRaster.texture[i].id == XR_BACKGROUND_ID)
        memset(gMemory + (gTextureOffset + gRaster.texture[i].offset) / 4, 0xC3, xenos_texture_bytes(width, height));
    gLastFrames++;
  }
  XenosCmd cmd;
  xenos_cmd_init(&cmd, gMemory + kCommandOffset / 4, gPartWords);   /* one submission, as the GLD's buffers */
  uint32_t words = xenos_raster_build(&gRaster, &m, &cmd);
  if (words == 0 && !(cmd.overflow && (gTexturing || gBackground))) return "build";
  /* Several submissions (xenos_raster_build_part): a frame longer than one, and every second frame of two bands or more cut
     on purpose, its first part given the least room it builds in (so it holds one band), the split tested on plain frames too. */
  int split = words == 0;
  uint32_t firstCapacity = gPartWords;
  if (split) gTexSplit++;
  if (xenos_raster_split_words) split = 1;        /* r50f (XR_SPLIT=N): every frame through the split build, each part as the GLD's */
  else if (!split && plan.bands > 1 && seed % 2 == 0) {
    /* The first part's room: halfway between the least that holds one band and the least that holds them all, so it holds
       fewer bands than all and the band that does not fit is cut off partway (both found by search with build_part). */
    uint32_t least[2];
    for (int all = 0; all < 2; all++) {
      uint32_t low = 1, high = words + 1;               /* high holds, low - 1 does not */
      while (low < high) {
        const uint32_t mid = (low + high) / 2;
        uint32_t b0 = 0;
        xenos_cmd_init(&cmd, gMemory + kCommandOffset / 4, mid);
        if (xenos_raster_build_part(&gRaster, &m, &cmd, &b0) && (!all || b0 == plan.bands)) high = mid; else low = mid + 1;
      }
      least[all] = low;
    }
    if (least[1] <= least[0] + 1) return "a band of no length";
    split = 1;
    firstCapacity = (least[0] + least[1] - 1) / 2;
    gForcedSplit++;
  }
  if (split) {
    /* What the first part writes: none of it left from the builds before. */
    memset(gMemory + kVertexOffset / 4, 0, kCommandOffset - kVertexOffset);
    if (!gPlace) memset(gMemory + gTextureOffset / 4, 0, kTextureBytes);   /* r46: the kept copies stay */
  }
  if (gTexturing && words > gTexWords) gTexWords = words;
  XenosCheckRegion region = {0x08210000, gMemoryWords * 4};
  XenosCheckContext context = {1920, 1080, &region, 1, NULL};
  XenosCheckResult check;
  memset(&gModel, 0, sizeof gModel);
  memset(gEdram, 0xA5, XENOS_EDRAM_TILES * sizeof *gEdram);
  gModel.memory = gMemory;
  gModel.gpu = 0x08210000;
  gModel.words = gMemoryWords;
  gModel.edram = gEdram;
  if (gStencil) { gModel.stencil = gStencilMemory; memset(gStencilMemory, 0xA5, XENOS_EDRAM_TILES * kTilePixels); }   /* S1 */
  gModel.exactPositions = 1;                 /* every vertex on the 1/16 grid exactly, as the hardware needs (c3b) */
  gModel.borderBlack = xenos_texture_border_black;                     /* r42 */
  gModel.colorAndUV = gModel.glTextures = gTexturing || gBackground;   /* G-04/G-05: colour and coordinates into the program, GL's sampling */
  if (gTexturing) {
    int textured = 0, plain = 0;
    for (uint32_t b = 0; b < gRaster.batches; b++) {
      const XenosRasterBatch *x = &gRaster.batch[b];
      if (!x->textured) { plain = 1; continue; }
      textured = 1;
      gTexBatches++;
      gTexFilters[x->choice.filter]++;
      gTexTrilinear += x->key.trilinear;
      {
        /* r50f: a chain's level number carries XR_CHAIN (0x100): the level alone counted. Before, the index ran past the
           12 counters and its increment landed elsewhere in the test's memory (on the G5 the low byte of a recorded vertex's
           x, found under XR_SPLIT, whose second build reads the vertices again) */
        const uint32_t level = gRaster.texture[x->texture].levelNumber & 0xFF;
        if (level < XT_MAX_LEVELS) gTexLevels[level]++;
      }
      gTexClamps[x->choice.clampS]++;
      gTexBases[gRaster.texture[x->texture].base]++;
    }
    gTexMixed += textured && plain;
  }
  uint32_t band = 0, parts = 0, resolves = 0, batchAt = 0, wasPiece = 0;
  while (band < plan.bands) {
    const uint32_t from = band, fromBatch = batchAt;
    if (split) {
      xenos_cmd_init(&cmd, gMemory + kCommandOffset / 4, parts ? gPartWords : firstCapacity);
      words = xenos_raster_split_words ? xenos_raster_build_split(&gRaster, &m, &cmd, &band, &batchAt)
                                       : xenos_raster_build_part(&gRaster, &m, &cmd, &band);
      if (words == 0 && cmd.overflow && (gTexturing || gBackground)) {    /* one band longer than a submission */
        gTexBandTooLong++;
        /* r44: the build says so, and names the first batch that did not fit */
        expect(xenos_raster_build_why == XR_BUILD_BAND_OVERFLOW && xenos_raster_build_batch <= gRaster.batches,
               "r44: a band too long is named (why, first batch)", xenos_raster_build_why, xenos_raster_build_batch);
        if (xenos_raster_build_batch < gFewestOver) gFewestOver = xenos_raster_build_batch;
        /* r45: as the GLD: the whole frame again with more, smaller bands, each building only the batches that reach it */
        if (xenos_raster_more_bands(&gRaster) && xenos_raster_plan(&gRaster, &plan)) {
          gMoreBands++;
          if (gUploadsOnce && (xenos_raster_build_uploaded || m.uploaded)) { m.uploaded = 1; gUploadsKept++; }   /* r46 */
          if (plan.bands > gMostBands) gMostBands = plan.bands;
          band = 0;
          batchAt = 0;
          wasPiece = 0;
          parts = 0;
          resolves = 0;
          firstCapacity = gPartWords;
          memset(gModel.owner, 0, sizeof gModel.owner);   /* the new plan places colour and depth anew in EDRAM */
          continue;
        }
        gStillTooLong++;
        return NULL;
      }
      if (words == 0 || (band <= from && !(band == from && batchAt > fromBatch))) return "build part";
      if (gTexturing && words > gTexWords) gTexWords = words;
    } else {
      band = plan.bands;
    }
    if (xenosCheckCommands(gMemory + kCommandOffset / 4, words, &context, &check) != kXenosCheckOK) {
      printf("  check reason %d at word %u (part %u)\n", (int)check.reason, (unsigned)check.word, parts);
      return "command check";
    }
    if (check.resolves != band - from) return "resolves";
    resolves += check.resolves;
    if (parts) {
      /* A later part inherits nothing but memory: the registers, texture constants and EDRAM as another client may leave them.
         r50f: after a piece of a split band the EDRAM (colour, depth, stencil) is kept, as rows 216 and 221 measured; the
         registers and fetch constants are not. */
      memset(gModel.regs, 0, sizeof gModel.regs);
      memset(gModel.fetch, 0, sizeof gModel.fetch);
      if (!wasPiece) {
        memset(gEdram, 0x5A, XENOS_EDRAM_TILES * sizeof *gEdram);
        if (gStencil) memset(gStencilMemory, 0x5A, XENOS_EDRAM_TILES * kTilePixels);
      }
    }
    if (split && xenos_raster_split_words && words > gSplitMostWords) gSplitMostWords = words;
    if (getenv("XR_DUMP")) {                   /* r50f debugging: each part's words, as numbers (the same on both byte orders) */
      printf("part %u words %u band %u batch %u\n", parts, words, band, batchAt);
      for (uint32_t k = 0; k < words; k++) printf("w %u %08x\n", k, gMemory[kCommandOffset / 4 + k]);
    }
    runModel(&gModel, gMemory + kCommandOffset / 4, words);
    if (gModel.error) return gModel.error;
    wasPiece = split && batchAt != 0;
    if (wasPiece) gSplitPieces++;
    parts++;
  }
  if (resolves != plan.bands) return "resolves";
  if (gRaster.strips == plan.bands && plan.bands == (height + 31) / 32)   /* r46: the finest plan built: C's counts against the words */
    for (uint32_t k = 0; k < plan.bands; k++) {
      const int32_t slack = (int32_t)xenos_raster_strip_count(&gRaster, k) - (int32_t)xenos_raster_strip_margin - (int32_t)xenos_raster_band_words[k];
      if (slack < gSlackLeast) gSlackLeast = slack;
      if (slack > gSlackMost) gSlackMost = slack;
      gSlackBands++;
    }
  for (uint32_t at = gPictureOffset / 4096; at < (gPictureOffset + plan.destBytes + 4095) / 4096 && at < sizeof gModel.dirty; at++)
    if (gModel.dirty[at]) return "the picture not made visible to the CPU";
  if (firstCapacity < gPartWords && parts != plan.bands) return "a part on purpose with more than one band";
  if (parts > gMostParts) gMostParts = parts;
  gChainFetches += gModel.chainFetches;
  gFrames++;
  gTexFrames += gTexturing;
  uint32_t wrong = 0, first = 0, unsureBefore = gUnsure;
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++) {
      const uint32_t at = y * width + x, got = gMemory[gPictureOffset / 4 + xenos_band_word(&plan, x, y)], want = refColor[at];
      gPixels++;
      if (refUnsure[at]) { gUnsure++; continue; }
      int bad = 0;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        const int a = (int)(got >> shift & 255), b = (int)(want >> shift & 255);
        if (abs(a - b) > 1) bad = 1;
      }
      if (bad && wrong++ == 0) first = at;
    }
  if (gTexturing && (gUnsure - unsureBefore) * 10 > width * height) gTexFramesMostlyUnsure++;
  if (wrong) {
    printf("  %ux%u seed %u: %u pixels wrong, first at %u,%u: model %08x reference %08x\n", width, height, seed, wrong, first % width,
           first / width, gMemory[gPictureOffset / 4 + xenos_band_word(&plan, first % width, first / width)], refColor[first]);
    return "picture";
  }
  return NULL;
}

/* ---- Refusals ---- */

static void reasons(void) {
  XenosGLDState s;
  XenosGLDRaster rs;
  uint8_t bytes[4][256];
  const uint8_t *p[4] = {bytes[0], bytes[1], bytes[2], bytes[3]};
  In v[4] = {{1, 1, 0.5f, 1, {1, 0, 0, 1}, 0, 0}, {50, 1, 0.5f, 1, {0, 1, 0, 1}, 0, 0}, {1, 40, 0.5f, 1, {0, 0, 1, 1}, 0, 0}, {50, 40, 0.5f, 1, {1, 1, 1, 1}, 0, 0}};
  for (int i = 0; i < 4; i++) vertexBytes(bytes[i], &v[i]);
#define CASE(name, change, slot, n, want)                                                    \
  do {                                                                                        \
    plainState(&s, &rs);                                                                      \
    xenos_raster_begin(&gRaster, 64, 64);                                                     \
    xenos_raster_clear(&gRaster, XR_CLEAR_COLOR | XR_CLEAR_DEPTH, &s, &rs);                   \
    change;                                                                                   \
    XenosRasterReason got = xenos_raster_draw(&gRaster, slot, p, n, &s, &rs, NULL);                 \
    expect(got == want && xenos_raster_end(&gRaster) == want, name, got, want);               \
  } while (0)
  CASE("plain is taken", (void)0, XR_SLOT_TRIANGLES, 3, XR_OK);
  CASE("lines refused", (void)0, 7, 2, XR_SLOT);
  CASE("points refused", (void)0, 6, 1, XR_SLOT);
  CASE("texture", s.targets[0] = 4, XR_SLOT_QUADS, 4, XR_TEXTURE);
  CASE("texture unit 2", s.targets[2] = 1, XR_SLOT_QUADS, 4, XR_TEXTURE);
  CASE("alpha test EQUAL", (s.alphaTest = 1, s.alphaFunc = 0x202), XR_SLOT_QUADS, 4, XR_ALPHA_TEST);
  CASE("alpha test NOTEQUAL", (s.alphaTest = 1, s.alphaFunc = 0x205), XR_SLOT_QUADS, 4, XR_ALPHA_TEST);
  CASE("alpha test unknown function", (s.alphaTest = 1, s.alphaFunc = 0x208), XR_SLOT_QUADS, 4, XR_ALPHA_TEST);
  CASE("alpha test GREATER", (s.alphaTest = 1, s.alphaFunc = 0x204, s.alphaRef = 0.5f), XR_SLOT_QUADS, 4, XR_OK);
  CASE("alpha test ALWAYS", (s.alphaTest = 1, s.alphaFunc = 0x207), XR_SLOT_QUADS, 4, XR_OK);
  CASE("fog", s.fog = 1, XR_SLOT_QUADS, 4, XR_FOG);
  CASE("logic op", s.logicOp = 1, XR_SLOT_QUADS, 4, XR_LOGIC_OP);
  CASE("stencil without a stencil clear", s.stencilTest = 1, XR_SLOT_QUADS, 4, XR_NO_CLEAR);
  CASE("polygon mode line", s.polygonFront = 0x1b01, XR_SLOT_QUADS, 4, XR_POLYGON_MODE);
  CASE("back polygon mode point", s.polygonBack = 0x1b00, XR_SLOT_QUADS, 4, XR_POLYGON_MODE);
  CASE("colour mask without alpha (S1)", s.colorMask = 0xE, XR_SLOT_QUADS, 4, XR_OK);
  CASE("no colour at all (S1)", s.colorMask = 0, XR_SLOT_QUADS, 4, XR_OK);
  {                                                  /* S1: the stencil's own refusals, after a stencil clear */
    static const struct { const char *name; int what; XenosRasterReason want; } cases[] = {
      {"stencil after its clear (S1)", 0, XR_OK}, {"an unknown stencil operation (S1)", 1, XR_STENCIL},
      {"an unknown stencil function (S1)", 2, XR_STENCIL}, {"two-sided stencil (S1)", 3, XR_STENCIL},
      {"a stencil clear through a partial write mask (S1)", 4, XR_CLEAR}};
    for (unsigned k = 0; k < sizeof cases / sizeof cases[0]; k++) {
      XenosRasterReason got;
      plainState(&s, &rs);
      xenos_raster_begin(&gRaster, 64, 64);
      if (cases[k].what == 4) rs.stencilWriteMask = 0x7f;
      got = xenos_raster_clear(&gRaster, XR_CLEAR_COLOR | XR_CLEAR_STENCIL, &s, &rs);
      if (got == XR_OK) {
        rs.stencilWriteMask = 0xffffffffu;
        s.stencilTest = 1;
        if (cases[k].what == 1) rs.stencilPass = rs.backStencilPass = 0x1234;
        if (cases[k].what == 2) rs.stencilFunc = rs.backStencilFunc = 0x208;
        if (cases[k].what == 3) rs.backStencilFail = 0x1e01;
        got = xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, NULL);
      }
      expect(got == cases[k].want && xenos_raster_end(&gRaster) == cases[k].want, cases[k].name, got, cases[k].want);
    }
  }
  CASE("constant colour factor", (s.blendOn = 1, s.srcRGB = 0x8001), XR_SLOT_QUADS, 4, XR_BLEND);
  CASE("saturate", (s.blendOn = 1, s.srcRGB = 0x308), XR_SLOT_QUADS, 4, XR_BLEND);
  CASE("unknown equation", (s.blendOn = 1, rs.equationAlpha = 0x1234), XR_SLOT_QUADS, 4, XR_BLEND);
  CASE("every GL factor the GPU has", (s.blendOn = 1, s.srcRGB = 0x306, s.dstRGB = 0x305, s.srcA = 0x301, s.dstA = 0x307, rs.equationRGB = 0x800b, rs.equationAlpha = 0x8008), XR_SLOT_QUADS, 4, XR_OK);
  CASE("flat polygon by pointers", s.shade = 0x1d00, XR_SLOT_POINTERS, 4, XR_SLOT);
  CASE("too few", (void)0, XR_SLOT_TRIANGLES, 2, XR_VERTICES);
  CASE("strip of 2", (void)0, XR_SLOT_STRIP, 2, XR_VERTICES);
  CASE("empty is fine", (void)0, XR_SLOT_TRIANGLES, 0, XR_OK);
  CASE("offset out of range", (rs.offsetFill = 1, rs.offsetUnits = 16777216.0f), XR_SLOT_TRIANGLES, 3, XR_DEPTH_RANGE);
  CASE("bad depth function", (s.depthTest = 1, rs.depthFunc = 0x208), XR_SLOT_TRIANGLES, 3, XR_DEPTH_RANGE);
  {                                     /* perspective: a coloured vertex with w other than 1 is taken; 1/w not above 0 is not */
    In q = v[1];
    q.w = 0.5f;
    vertexBytes(bytes[1], &q);
    CASE("perspective", (void)0, XR_SLOT_TRIANGLES, 3, XR_OK);
    q.w = 0;
    vertexBytes(bytes[1], &q);
    CASE("1/w of 0", (void)0, XR_SLOT_TRIANGLES, 3, XR_PERSPECTIVE);
    q.w = -0.5f;
    vertexBytes(bytes[1], &q);
    CASE("negative w", (void)0, XR_SLOT_TRIANGLES, 3, XR_PERSPECTIVE);
    vertexBytes(bytes[1], &v[1]);
  }
  /* Frames: no clear first; a clear after a drawing; a scissored clear; depth used without a depth clear; clears combined. */
  plainState(&s, &rs);
  xenos_raster_begin(&gRaster, 64, 64);
  expect(xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL) == XR_NO_CLEAR && gRaster.refusedAt == 1, "no clear first", gRaster.reason, 0);
  xenos_raster_begin(&gRaster, 64, 64);
  expect(xenos_raster_end(&gRaster) == XR_NO_CLEAR, "nothing at all", gRaster.reason, 0);
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL);
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs) == XR_CLEAR && gRaster.refusedAt == 3, "clear after a drawing", gRaster.reason, gRaster.refusedAt);
  xenos_raster_begin(&gRaster, 64, 64);
  s.scissorOn = 1; s.scissorX = 0; s.scissorY = 0; s.scissorW = 32; s.scissorH = 64;
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs) == XR_CLEAR, "scissored clear", gRaster.reason, 0);
  s.scissorW = 64;
  xenos_raster_begin(&gRaster, 64, 64);
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs) == XR_OK, "a scissor as large as the picture", gRaster.reason, 0);
  s.scissorOn = 0;
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  s.depthTest = 1;
  expect(xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL) == XR_NO_CLEAR, "depth without a depth clear", gRaster.reason, 0);
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_DEPTH, &s, &rs) == XR_OK && xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL) == XR_OK,
         "colour, then depth, then a depth-tested drawing", gRaster.reason, 0);
  rs.depthMask = 0;
  xenos_raster_begin(&gRaster, 64, 64);
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_COLOR | XR_CLEAR_DEPTH, &s, &rs) == XR_CLEAR, "depth clear with the depth mask off", gRaster.reason, 0);
  rs.depthMask = 1;
  s.depthTest = 0;
  xenos_raster_begin(&gRaster, 0, 64);
  expect(xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs) == XR_SIZE, "size 0", gRaster.reason, 0);
  /* Batches: the same state continues one, a change begins another. */
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL);
  xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, NULL);
  s.blendOn = 1;
  xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, NULL);
  expect(gRaster.batches == 2 && gRaster.batch[0].count == 9 && gRaster.batch[1].count == 6 && gRaster.vertices == 15, "batches", gRaster.batches, gRaster.vertices);
  /* Too many vertices. */
  xenos_raster_begin(&gRaster, 64, 64);
  s.blendOn = 0;
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  XenosRasterReason last = XR_OK;
  for (uint32_t i = 0; i <= XR_MAX_VERTICES / 6 && last == XR_OK; i++) last = xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, NULL);
  expect(last == XR_TOO_MANY, "too many vertices", last, gRaster.vertices);
  /* r31: the full frame's vertex memory fits the GPU memory the App GLD has for it, and a draw's 16-bit count holds it */
  expect(xenos_raster_vertex_bytes(&gRaster) <= XR_GPU_VERTEX_BYTES, "a full frame's vertices fit", xenos_raster_vertex_bytes(&gRaster),
         XR_GPU_VERTEX_BYTES);
  expect(XR_MAX_VERTICES <= 65535 && gRaster.vertices > XR_MAX_VERTICES - 6, "the limit reached", gRaster.vertices, XR_MAX_VERTICES);
  /* r31: a frame of Chess's size (queue 121's census: 571 quad strips of 9.1 vertices on average, 626 of 11.5): 571 strips of
     10 and 626 of 12, 32,484 triangle vertices, taken */
  {
    xenos_raster_begin(&gRaster, 64, 64);
    xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
    last = XR_OK;
    for (uint32_t i = 0; i < 1197 && last == XR_OK; i++) {
      static uint8_t strip[12][256];
      const uint8_t *q[12];
      const uint32_t n = i < 571 ? 10 : 12;
      for (uint32_t k = 0; k < n; k++) { memcpy(strip[k], p[k % 4 == 3 ? 2 : k % 4 == 2 ? 3 : k % 4], 256); q[k] = strip[k]; }
      last = xenos_raster_draw(&gRaster, XR_SLOT_QUAD_STRIP, q, n, &s, &rs, NULL);
    }
    expect(last == XR_OK && gRaster.vertices > 24576, "a frame of Chess's size is taken", last, gRaster.vertices);
  }
  /* Every reason has a name. */
  for (int i = 0; i < XR_REASONS; i++) expect(strcmp(xenos_raster_name((XenosRasterReason)i), "?") != 0, "a name", (uint32_t)i, 0);
#undef CASE
}

/* Flat shading and polygon offset of single drawings, against values worked out by hand. */
static void handChecks(void) {
  XenosGLDState s;
  XenosGLDRaster rs;
  uint8_t bytes[4][256];
  const uint8_t *p[4] = {bytes[0], bytes[1], bytes[2], bytes[3]};
  In v[4] = {{0, 0, 0.25f, 1, {1, 0, 0, 1}, 0, 0}, {64, 0, 0.5f, 1, {0, 1, 0, 1}, 0, 0}, {64, 32, 0.75f, 1, {0, 0, 1, 1}, 0, 0}, {0, 32, 0.5f, 1, {1, 1, 0, 1}, 0, 0}};
  for (int i = 0; i < 4; i++) vertexBytes(bytes[i], &v[i]);
  plainState(&s, &rs);
  s.shade = 0x1d00;
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, NULL);         /* flat quad: the fourth vertex's colour (yellow) */
  int yellow = gRaster.vertices == 6;
  for (uint32_t i = 0; i < gRaster.vertices; i++) yellow = yellow && gRaster.vertex[i].color[0] == 1 && gRaster.vertex[i].color[1] == 1 && gRaster.vertex[i].color[2] == 0;
  expect(yellow, "flat quad takes the fourth vertex", gRaster.vertices, 0);
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_POLYGON, p, 4, &s, &rs, NULL);       /* flat polygon: the first vertex's colour (red) */
  int red = gRaster.vertices == 6;
  for (uint32_t i = 0; i < gRaster.vertices; i++) red = red && gRaster.vertex[i].color[0] == 1 && gRaster.vertex[i].color[1] == 0;
  expect(red, "flat polygon takes the first vertex", gRaster.vertices, 0);
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL);     /* flat triangle: the third vertex (blue) */
  expect(gRaster.vertex[0].color[2] == 1 && gRaster.vertex[1].color[2] == 1 && gRaster.vertex[0].color[0] == 0, "flat triangle takes the third vertex", 0, 0);
  /* Offset: dz/dx = 0.25/64, dz/dy = 0.25/32 on the triangle (0,0), (64,0), (64,32); factor 2: + 2 * 0.25/32; units 4: + 4/2^24. */
  s.shade = 0x1d01;
  rs.offsetFill = 1; rs.offsetFactor = 2; rs.offsetUnits = 4;
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL);
  const double o = 2 * 0.25 / 32 + 4.0 / 16777216.0;
  expect(fabs(gRaster.vertex[0].z - (0.25 + o)) < 1e-7 && fabs(gRaster.vertex[2].z - (0.75 + o)) < 1e-7, "polygon offset", 0, 0);
  /* Positions: y flipped into picture rows, on the 1/16 grid. */
  expect(gRaster.vertex[0].y == 64 && gRaster.vertex[2].y == 32 && gRaster.vertex[1].x == 64, "picture coordinates", 0, 0);
  v[0].x = 10.03f; v[0].y = 20.97f;
  vertexBytes(bytes[0], &v[0]);
  rs.offsetFill = 0;
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, NULL);
  expect(gRaster.vertex[0].x == 10.0f && gRaster.vertex[0].y == 43.0f, "the 1/16 grid", 0, 0);
}

/* Two drawings alike but for their texture (same mode, colour, level, filter, clamps): two batches, one per texture. */
static void handTextures(void) {
  XenosGLDState s;
  XenosGLDRaster rs;
  uint8_t bytes[3][256];
  const uint8_t *p[3] = {bytes[0], bytes[1], bytes[2]};
  In v[3] = {{0, 0, 0.5f, 1, {1, 1, 1, 1}, 0, 0}, {32, 0, 0.5f, 1, {1, 1, 1, 1}, 1, 0}, {0, 32, 0.5f, 1, {1, 1, 1, 1}, 0, 1}};
  XenosRasterUnit u[2];
  seedState = 99;
  gTexCount = 2;
  for (uint32_t i = 0; i < 2; i++) {
    TexSlot *x = &gTex[i];
    XenosTextureInfo info;
    makeTexture(x, i, 0, XT_RGBA);
    x->t.wrapS = x->t.wrapT = 0x2901;
    x->t.minFilter = x->t.magFilter = 0x2600;
    x->t.base = 0;
    container(&x->t, x->container);
    xenos_texture_read(x->container, &info);
    x->usable = xenos_texture_check(&info, &x->q) == XT_OK;
    u[i].id = x->id; u[i].container = x->container; u[i].unitBias = 0;
    u[i].envColor[0] = u[i].envColor[1] = u[i].envColor[2] = u[i].envColor[3] = 0.5f;
  }
  for (int i = 0; i < 3; i++) vertexBytes(bytes[i], &v[i]);
  plainState(&s, &rs);
  s.targets[0] = XGS_TARGET_2D;
  s.env[0] = 0x2100u << 16;
  xenos_raster_begin(&gRaster, 64, 64);
  xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs);
  const XenosRasterReason a = xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, &u[0]);
  const XenosRasterReason b = xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, &u[1]);
  expect(gTex[0].usable && gTex[1].usable && a == XR_OK && b == XR_OK, "two textured drawings taken", (uint32_t)a, (uint32_t)b);
  expect(gRaster.batches == 2 && gRaster.batch[0].texture != gRaster.batch[1].texture, "one batch per texture", gRaster.batches, 0);
  expect(gRaster.batches == 2 && !memcmp(&gRaster.batch[0].choice, &gRaster.batch[1].choice, sizeof gRaster.batch[0].choice),
         "the two batches alike but for their texture", gRaster.batches, 0);
  {                                      /* a textured drawing with w other than 1: taken, or refused for its level only */
    In q = v[2];
    q.w = 0.5f;
    vertexBytes(bytes[2], &q);
    const XenosRasterReason c = xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, p, 3, &s, &rs, &u[0]);
    expect(c == XR_OK || (c == XR_TEXTURE && gRaster.textureReason == XT_PERSPECTIVE), "a textured perspective drawing taken or "
           "refused only for its level", (uint32_t)c, 0);
    vertexBytes(bytes[2], &v[2]);
  }
  gTexCount = 0;
}

/* ---- GL_COMBINE through the raster, against the CPU path (gpu-combine, 2026-12-27; a proposal) ----
   Frames of one to four quads, each with one or two of GLEngine's 2D textures (random formats, types and bases; NEAREST,
   CLAMP_TO_EDGE) and a random GL_COMBINE environment on unit 0, on unit 1 or on both (the other unit MODULATE or REPLACE),
   through xenos_raster, XenosGPU's command check and the GPU model, as frame() builds them (whole, or by XR_SPLIT's pieces).
   The reference is the CPU path itself (xenos_cpu_draw.c, taken in whole so that the build line stays as it is): the same
   quads with rectangle textures. A quad is as large as its larger texture (or twice), so every pixel's centre lies inside a
   texel of both, and its colour is the same plane on both triangles. A key whose shader is longer than the model's 96 words
   is not drawn (counted). */
#include "xenos_cpu_draw.h"
#define alphaPasses xcd_alphaPasses
#define factor xcd_factor
#define operand xcd_operand
#define plane xcd_plane
#define sample xcd_sample
#define texel xcd_texel
#define triangle xcd_triangle
#include "xenos_cpu_draw.c"
#undef alphaPasses
#undef factor
#undef operand
#undef plane
#undef sample
#undef texel
#undef triangle

typedef struct { uint32_t mode, function[2], source[2][3], operand[2][3], scale[2]; } CombineUnit;   /* GL's names; [0] colour, [1] alpha */
static unsigned gCombineFrames, gCombineDrawings, gCombineTwo, gCombinePixels, gCombineOff1, gCombineTooLong, gCombineKinds[3];
static unsigned gCombineParts, gCombinePieces, gCombineBatches;   /* submissions; those that end inside a band (XR_SPLIT); batches */

/* A unit's environment words 1 to 9 as GLEngine keeps them (xenos_gld_cpu.c reads the same). */
static void combineUnitWords(const CombineUnit *c, uint32_t w[9]) {
  w[0] = c->function[0] << 16 | c->function[1];
  w[1] = c->source[0][0] << 16 | c->source[0][1];
  w[2] = c->source[0][2] << 16 | c->source[1][0];
  w[3] = c->source[1][1] << 16 | c->source[1][2];
  w[4] = c->operand[0][0] << 16 | c->operand[0][1];
  w[5] = c->operand[0][2] << 16 | c->operand[1][0];
  w[6] = c->operand[1][1] << 16 | c->operand[1][2];
  w[7] = xenos_float((float)c->scale[0]);
  w[8] = xenos_float((float)c->scale[1]);
}

static void randomCombineUnit(CombineUnit *c, int combine) {
  static const uint32_t functions[6] = {0x1e01, 0x2100, 0x0104, 0x8574, 0x8575, 0x84e7}, sources[4] = {0x1702, 0x8576, 0x8577, 0x8578};
  static const uint32_t scales[4] = {1, 1, 2, 4};
  memset(c, 0, sizeof *c);
  c->mode = combine ? 0x8570u : rnd(2) ? 0x2100u : 0x1e01u;
  for (int part = 0; part < 2; part++) {
    c->function[part] = functions[rnd(6)];
    for (int k = 0; k < 3; k++) { c->source[part][k] = sources[rnd(4)]; c->operand[part][k] = 0x0300 + (part ? 2 + rnd(2) : rnd(4)); }
    c->scale[part] = scales[rnd(4)];
  }
}

/* The key's shader as the raster will ask for it (the base as it is, and RGB as RGBA for r45's shared program): its words. */
static uint32_t combineShaderWords(const CombineUnit c[2], int two, const TexSlot *x0, const TexSlot *x1) {
  uint32_t most = 0;
  for (int shared = 0; shared < 2; shared++) {
    XenosFragmentKey key;
    const XenosShader *sh;
    memset(&key, 0, sizeof key);
    key.mode = c[0].mode;
    key.base = (XenosFragmentBase)xenos_fragment_base(x0->t.internal);
    if (shared && key.base == XF_BASE_RGB) key.base = XF_BASE_RGBA;
    if (c[0].mode == 0x8570) {
      key.combine[0] = xenos_fragment_combine_part(c[0].function[0], c[0].source[0], c[0].operand[0], c[0].scale[0], 0);
      key.combine[1] = xenos_fragment_combine_part(c[0].function[1], c[0].source[1], c[0].operand[1], c[0].scale[1], 1);
    }
    if (two) {
      key.mode1 = c[1].mode;
      key.base1 = (XenosFragmentBase)xenos_fragment_base(x1->t.internal);
      if (shared && key.base1 == XF_BASE_RGB) key.base1 = XF_BASE_RGBA;
      if (c[1].mode == 0x8570) {
        key.combine1[0] = xenos_fragment_combine_part(c[1].function[0], c[1].source[0], c[1].operand[0], c[1].scale[0], 0);
        key.combine1[1] = xenos_fragment_combine_part(c[1].function[1], c[1].source[1], c[1].operand[1], c[1].scale[1], 1);
      }
    }
    sh = xenos_fragment_shader(key);
    if (!sh) return 0;
    if (sh->count > most) most = sh->count;
  }
  return most;
}

enum { kCombineSide = 128 };
static uint32_t gCombineCpu[kCombineSide * kCombineSide];
static uint8_t gCombineAlpha[3][64 * 64];

static void combineTextures(void) {
  gTexCount = 3;
  for (uint32_t i = 0; i < 3; i++) {
    TexSlot *x = &gTex[i];
    XenosTextureInfo info;
    do {
      makeTexture(x, i, 0, -1);
      x->t.wrapS = x->t.wrapT = 0x812f;
      x->t.minFilter = x->t.magFilter = 0x2600;
      x->t.base = 0;
      container(&x->t, x->container);
      xenos_texture_read(x->container, &info);
      x->usable = xenos_texture_check(&info, &x->q) == XT_OK;
    } while (!x->usable);
    for (uint32_t k = 0; k < x->t.width * x->t.height; k++) gCombineAlpha[i][k] = (uint8_t)(x->texels[0][k] >> 24);
  }
}

/* One quad with its lower left corner at (px, py), qw x qh pixels, through the raster (and, cpu not NULL, the CPU path). */
static XenosRasterReason combineQuad(const CombineUnit c[2], int two, uint32_t i0, uint32_t i1, uint32_t px, uint32_t py, uint32_t qw, uint32_t qh,
                                     const XenosCpuTarget *cpu, const char **problem) {
  static const float cx[4] = {0, 1, 1, 0}, cy[4] = {0, 0, 1, 1};
  const TexSlot *x[2] = {&gTex[i0], &gTex[i1]};
  const uint32_t index[2] = {i0, i1};
  XenosGLDState s;
  XenosGLDRaster rs;
  XenosRasterUnit tu;
  XenosCpuState cs;
  XenosCpuVertex cv[4];
  uint8_t bytes[4][256];
  const uint8_t *p[4] = {bytes[0], bytes[1], bytes[2], bytes[3]};
  float a[4], bx[4], by[4], env[2][4];
  XenosRasterReason why;
  for (int k = 0; k < 4; k++) {                         /* the colour: a plane over the quad, inside [0, 1] */
    const uint32_t kind = rnd(6);
    if (kind == 0) { a[k] = 0; bx[k] = by[k] = 0; }
    else if (kind == 1) { a[k] = 1; bx[k] = by[k] = 0; }
    else { a[k] = 0.3f + (float)rnd(401) / 1000; bx[k] = ((float)rnd(301) - 150) / 1000; by[k] = ((float)rnd(301) - 150) / 1000; }
    env[0][k] = (float)rnd(256) / 255;
    env[1][k] = (float)rnd(256) / 255;
  }
  plainState(&s, &rs);
  s.targets[0] = XGS_TARGET_2D;
  s.env[0] = c[0].mode << 16;
  combineUnitWords(&c[0], s.env + 1);
  if (two) {
    s.targets[1] = XGS_TARGET_2D;
    s.env1 = c[1].mode << 16;
    combineUnitWords(&c[1], rs.env1Words);
  }
  memset(&tu, 0, sizeof tu);
  tu.id = x[0]->id; tu.container = x[0]->container;
  memcpy(tu.envColor, env[0], sizeof tu.envColor);
  if (two) { tu.id1 = x[1]->id; tu.container1 = x[1]->container; memcpy(tu.envColor1, env[1], sizeof tu.envColor1); }
  memset(&cs, 0, sizeof cs);
  memset(cv, 0, sizeof cv);
  for (int i = 0; i < 4; i++) {
    In v;
    memset(&v, 0, sizeof v);
    v.x = (float)px + cx[i] * (float)qw; v.y = (float)py + cy[i] * (float)qh; v.z = 0.5f; v.w = 1;
    for (int k = 0; k < 4; k++) v.c[k] = a[k] + bx[k] * cx[i] + by[k] * cy[i];
    v.s = v.s1 = cx[i]; v.t = v.t1 = cy[i];
    vertexBytes(bytes[i], &v);
    cv[i].x = v.x; cv[i].y = v.y;
    for (int k = 0; k < 4; k++) cv[i].color[k] = v.c[k];
    for (int u = 0; u <= two; u++) { cv[i].st[u][0] = cx[i] * x[u]->t.width; cv[i].st[u][1] = cy[i] * x[u]->t.height; }
  }
  why = xenos_raster_draw(&gRaster, XR_SLOT_QUADS, p, 4, &s, &rs, &tu);
  if (why != XR_OK || cpu == NULL) return why;
  for (int u = 0; u <= two; u++) {
    XenosCpuUnit *n = &cs.unit[u];
    const int base = x[u]->base;
    n->enabled = 1;
    n->texture.pixels = base == XT_ALPHA ? (const void *)gCombineAlpha[index[u]] : (const void *)x[u]->texels[0];
    n->texture.width = x[u]->t.width; n->texture.height = x[u]->t.height; n->texture.row = x[u]->t.width;
    n->texture.magFilter = n->texture.minFilter = XCD_NEAREST;
    n->texture.wrapS = n->texture.wrapT = XCD_CLAMP_TO_EDGE;
    n->texture.format = base == XT_ALPHA ? XCD_TEX_ALPHA : base == XT_RGB || base == XT_LUMINANCE ? XCD_TEX_RGB : XCD_TEX_RGBA;
    n->mode = c[u].mode;
    n->combineRGB = c[u].function[0]; n->combineAlpha = c[u].function[1];
    for (int k = 0; k < 3; k++) {
      n->sourceRGB[k] = c[u].source[0][k]; n->sourceAlpha[k] = c[u].source[1][k];
      n->operandRGB[k] = c[u].operand[0][k]; n->operandAlpha[k] = c[u].operand[1][k];
    }
    n->scaleRGB = c[u].scale[0]; n->scaleAlpha = c[u].scale[1];
    for (int k = 0; k < 4; k++) n->constant[k] = env[u][k];
  }
  cs.colorMask = 15;
  if (xenos_cpu_check(&cs, 4) != XCD_OK) *problem = "the CPU path refuses the drawing";
  else if (xenos_cpu_draw(cpu, &cs, cv, 4, 0) != qw * qh) *problem = "the CPU path did not draw every pixel of the quad";
  return why;
}

/* The frame as built so far through the check and the model, as frame() does it: whole, or under XR_SPLIT by its pieces. */
static const char *combineBuildAndRun(XenosBands *plan) {
  XenosCmd cmd;
  uint32_t words = 0, band = 0, parts = 0, resolves = 0, batchAt = 0, wasPiece = 0;
  const int split = xenos_raster_split_words != 0;
  gRaster.bands = 0;
  xenos_raster_plan(&gRaster, plan);
  memset(gMemory, 0, gMemoryWords * 4);
  XenosRasterMemory m = {0x08210000 + kVertexOffset, 0x08210000 + gPictureOffset, gMemory + kVertexOffset / 4, kCommandOffset - kVertexOffset,
                         0x08210000 + gTextureOffset, kTextureBytes, gMemory + gTextureOffset / 4, textureMemory, NULL, 0};
  XenosCheckRegion region = {0x08210000, gMemoryWords * 4};
  XenosCheckContext context = {1920, 1080, &region, 1, NULL};
  XenosCheckResult check;
  if (!split) {
    xenos_cmd_init(&cmd, gMemory + kCommandOffset / 4, gPartWords);
    words = xenos_raster_build(&gRaster, &m, &cmd);
    if (words == 0) return "build";
  }
  memset(&gModel, 0, sizeof gModel);
  memset(gEdram, 0xA5, XENOS_EDRAM_TILES * sizeof *gEdram);
  gModel.memory = gMemory;
  gModel.gpu = 0x08210000;
  gModel.words = gMemoryWords;
  gModel.edram = gEdram;
  gModel.exactPositions = 1;
  gModel.borderBlack = xenos_texture_border_black;
  gModel.colorAndUV = gModel.glTextures = 1;
  while (band < plan->bands) {
    const uint32_t from = band, fromBatch = batchAt;
    if (split) {
      xenos_cmd_init(&cmd, gMemory + kCommandOffset / 4, gPartWords);
      words = xenos_raster_build_split(&gRaster, &m, &cmd, &band, &batchAt);
      if (words == 0 || (band <= from && !(band == from && batchAt > fromBatch))) return "build part";
    } else {
      band = plan->bands;
    }
    if (xenosCheckCommands(gMemory + kCommandOffset / 4, words, &context, &check) != kXenosCheckOK) {
      printf("  check reason %d at word %u (part %u)\n", (int)check.reason, (unsigned)check.word, parts);
      return "command check";
    }
    if (check.resolves != band - from) return "resolves";
    resolves += check.resolves;
    if (parts) {                                         /* as frame(): a later part inherits memory only; after a piece the EDRAM too */
      memset(gModel.regs, 0, sizeof gModel.regs);
      memset(gModel.fetch, 0, sizeof gModel.fetch);
      if (!wasPiece) memset(gEdram, 0x5A, XENOS_EDRAM_TILES * sizeof *gEdram);
    }
    runModel(&gModel, gMemory + kCommandOffset / 4, words);
    if (gModel.error) return gModel.error;
    wasPiece = split && batchAt != 0;
    if (wasPiece) gCombinePieces++;
    parts++;
  }
  gCombineParts += parts;
  gCombineBatches += gRaster.batches;
  if (resolves != plan->bands) return "resolves";
  for (uint32_t at = gPictureOffset / 4096; at < (gPictureOffset + plan->destBytes + 4095) / 4096 && at < sizeof gModel.dirty; at++)
    if (gModel.dirty[at]) return "the picture not made visible to the CPU";
  return NULL;
}

static const char *combineFrame(uint32_t width, uint32_t height, uint32_t seed) {
  XenosGLDState s;
  XenosGLDRaster rs;
  XenosBands plan;
  const XenosCpuTarget target = {gCombineCpu, width, height};
  const char *problem = NULL;
  uint32_t clear = 0;
  const uint32_t drawings = 1 + (seed % 4);
  seedState = seed * 2654435761u + 0xC0B1;
  combineTextures();
  plainState(&s, &rs);
  for (int k = 0; k < 4; k++) {                         /* a clear colour of 0s and 1s: the same word by any rounding */
    rs.clearColor[k] = (float)rnd(2);
    if (rs.clearColor[k] != 0) clear |= 255u << (k == 3 ? 24 : 16 - 8 * k);
  }
  xenos_raster_begin(&gRaster, width, height);
  if (xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs) != XR_OK) return "clear";
  for (uint32_t i = 0; i < width * height; i++) gCombineCpu[i] = clear;
  for (uint32_t d = 0; d < drawings; d++) {
    CombineUnit c[2];
    const int two = (int)rnd(2);
    uint32_t i0, i1, kind, qw, qh, px, py, tries = 0;
    XenosRasterReason why;
    for (;;) {                                           /* a key the model can run */
      uint32_t words;
      i0 = rnd(3); i1 = rnd(3);
      kind = two ? rnd(3) : 1;                           /* 0 both units COMBINE, 1 unit 0 only, 2 unit 1 only */
      randomCombineUnit(&c[0], kind != 2);
      randomCombineUnit(&c[1], two && kind != 1);
      words = combineShaderWords(c, two, &gTex[i0], &gTex[i1]);
      if (words == 0) return "a key xenos_fragment does not make";
      if (words <= 96) break;
      gCombineTooLong++;
      if (++tries > 100) return "no key short enough for the model";
    }
    qw = gTex[i0].t.width; qh = gTex[i0].t.height;
    if (two && gTex[i1].t.width > qw) qw = gTex[i1].t.width;
    if (two && gTex[i1].t.height > qh) qh = gTex[i1].t.height;
    if (rnd(2) && qw * 2 <= width) qw *= 2;
    if (rnd(2) && qh * 2 <= height) qh *= 2;
    px = rnd(width - qw + 1); py = rnd(height - qh + 1);
    why = combineQuad(c, two, i0, i1, px, py, qw, qh, &target, &problem);
    expect(why == XR_OK, "a COMBINE drawing taken by the raster", (uint32_t)why, (uint32_t)gRaster.textureReason);
    if (why != XR_OK) return "a drawing refused";
    if (problem) return problem;
    gCombineDrawings++;
    gCombineTwo += (unsigned)two;
    gCombineKinds[kind]++;
  }
  if ((problem = combineBuildAndRun(&plan)) != NULL) return problem;
  gCombineFrames++;
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++) {
      const uint32_t got = gMemory[gPictureOffset / 4 + xenos_band_word(&plan, x, y)], want = gCombineCpu[y * width + x];
      gCombinePixels++;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        const int g = (int)(got >> shift & 255), w = (int)(want >> shift & 255);
        if (abs(g - w) > 1) {
          printf("  COMBINE %ux%u seed %u pixel %u,%u: model %08x, CPU path %08x\n", width, height, seed, x, y, got, want);
          return "picture";
        }
        if (g != w) gCombineOff1++;
      }
    }
  return NULL;
}

/* What the raster refuses of COMBINE, by its reason, and what a taken key holds. */
static void combineRefusals(void) {
  /* CoreGraphics' set A: colour PREVIOUS x TEXTURE, alpha PREVIOUS x TEXTURE, scales 1 */
  static const CombineUnit setA = {0x8570, {0x2100, 0x2100}, {{0x8578, 0x1702, 0x8576}, {0x8578, 0x1702, 0x8576}}, {{0x0300, 0x0300, 0x0302}, {0x0302, 0x0302, 0x0302}}, {1, 1}};
  XenosGLDState s;
  XenosGLDRaster rs;
  const char *problem = NULL;
  CombineUnit c[2];
  XenosRasterReason why;
  seedState = 4242;
  combineTextures();
  plainState(&s, &rs);
#define COMBINE_TRY(two) (xenos_raster_begin(&gRaster, 128, 128), xenos_raster_clear(&gRaster, XR_CLEAR_COLOR, &s, &rs), \
                          combineQuad(c, two, 0, 1, 0, 0, 64, 64, NULL, &problem))
  c[0] = c[1] = setA;
  why = COMBINE_TRY(0);
  expect(why == XR_OK && gRaster.batches == 1 && gRaster.batch[0].key.mode == XF_COMBINE && gRaster.batch[0].key.mode1 == 0 &&
         gRaster.batch[0].key.combine[0] == (XF_COMBINE_VALID | 1u | (3u | 0u << 2) << 5 | (0u | 0u << 2) << 9) &&
         gRaster.batch[0].key.combine[1] == (XF_COMBINE_VALID | 1u | (3u | 2u << 2) << 5 | (0u | 2u << 2) << 9) &&
         gRaster.batch[0].key.combine1[0] == 0, "set A on unit 0: taken, its key", (uint32_t)why, gRaster.batches ? gRaster.batch[0].key.combine[0] : 0);
  why = COMBINE_TRY(1);
  expect(why == XR_OK && gRaster.batches == 1 && gRaster.batch[0].key.mode == XF_COMBINE && gRaster.batch[0].key.mode1 == XF_COMBINE &&
         gRaster.batch[0].key.combine1[0] == gRaster.batch[0].key.combine[0] && gRaster.batch[0].key.combine1[1] == gRaster.batch[0].key.combine[1],
         "set A on both units: taken, unit 1's words from the raster state", (uint32_t)why, gRaster.batches ? gRaster.batch[0].key.combine1[0] : 0);
  c[0] = setA; c[0].function[0] = 0x86ae;                /* DOT3_RGB */
  why = COMBINE_TRY(0);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "DOT3 refused (XT_FORMAT)", (uint32_t)why, (uint32_t)gRaster.textureReason);
  c[0] = setA; c[0].source[0][1] = 0x84c1;               /* TEXTURE1: crossbar */
  why = COMBINE_TRY(0);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "a TEXTUREn source refused (XT_FORMAT)", (uint32_t)why, (uint32_t)gRaster.textureReason);
  c[0] = setA; c[0].operand[1][0] = 0x0300;              /* SRC_COLOR in the alpha's part */
  why = COMBINE_TRY(0);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "a colour operand in alpha refused (XT_FORMAT)", (uint32_t)why, (uint32_t)gRaster.textureReason);
  c[0] = setA; c[0].scale[0] = 3;
  why = COMBINE_TRY(0);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "a scale of 3 refused (XT_FORMAT)", (uint32_t)why, (uint32_t)gRaster.textureReason);
  c[0] = setA; c[1] = setA; c[1].function[1] = 0x86af;   /* unit 1: DOT3_RGBA in the alpha's part */
  why = COMBINE_TRY(1);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "unit 1's DOT3 refused (XT_FORMAT)", (uint32_t)why, (uint32_t)gRaster.textureReason);
  c[0] = setA; c[0].mode = 0x0104; c[1] = setA;          /* unit 0 ADD under a unit 1: GL's clamp between the units (r38) */
  why = COMBINE_TRY(1);
  expect(why == XR_TEXTURE && gRaster.textureReason == XT_FORMAT, "unit 0's ADD under a COMBINE unit 1 refused, as before", (uint32_t)why, (uint32_t)gRaster.textureReason);
#undef COMBINE_TRY
  (void)problem;
  gTexCount = 0;
}

static void combinePhase(void) {
  static const uint32_t sizes[3][2] = {{64, 64}, {128, 96}, {100, 90}};
  const unsigned checksBefore = gChecks;
  unsigned bad = 0;
  for (uint32_t i = 0; i < 3; i++)
    for (uint32_t seed = 1; seed <= 150; seed++) {
      const char *problem = combineFrame(sizes[i][0], sizes[i][1], 20000 + seed);
      if (problem && bad++ < 8) printf("  COMBINE %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 20000 + seed, problem);
      expect(problem == NULL, "a COMBINE frame through the raster against the CPU path", seed, i);
    }
  gTexCount = 0;
  combineRefusals();
  printf("GL_COMBINE through the raster (gpu-combine, a proposal): frames compared %u, drawings %u (two units %u: both COMBINE %u, unit 0 only %u, "
         "unit 1 only %u), pixels %u, channels 1 off %u; keys left out for the model's 96 words %u\n", gCombineFrames, gCombineDrawings,
         gCombineTwo, gCombineKinds[0], gCombineKinds[1] - (gCombineDrawings - gCombineTwo), gCombineKinds[2], gCombinePixels, gCombineOff1, gCombineTooLong);
  printf("  batches %u, submissions %u, of them ending inside a band (XR_SPLIT) %u; its checks %u; the checks before it %u\n", gCombineBatches, gCombineParts,
         gCombinePieces, gChecks - checksBefore, checksBefore);
}

int main(void) {
  static const uint32_t sizes[][2] = {{64, 64}, {100, 90}, {160, 200}, {320, 240}, {333, 271}, {640, 480}};
  if (getenv("XR_MARGIN")) xenos_raster_strip_margin = (uint32_t)atoi(getenv("XR_MARGIN"));   /* r46: a run with another margin */
  if (getenv("XR_STREAMS")) xenos_raster_shared_streams = atoi(getenv("XR_STREAMS")) != 0;   /* r50d: conf `streams shared` */
  if (getenv("XR_SPLIT")) xenos_raster_split_words = (uint32_t)atoi(getenv("XR_SPLIT"));   /* r50f: conf `split N` */
  gPictureOffset = kCommandOffset + kMaxWords * 4;
  gPictureOffset = (gPictureOffset + 4095) / 4096 * 4096;
  gTextureOffset = gPictureOffset + 4 * 1920 * 1088;
  gLastOffset = gTextureOffset + kTextureBytes;   /* r46 */
  gMemoryWords = (gLastOffset + kLastBytes) / 4;
  gMemory = malloc(gMemoryWords * 4);
  gEdram = malloc(XENOS_EDRAM_TILES * sizeof *gEdram);
  refColor = malloc(1920 * 1088 * 4);
  refDepth = malloc(1920 * 1088 * 4);
  refUnsure = malloc(1920 * 1088);
  refStencil = malloc(1920 * 1088);
  gStencilMemory = malloc(XENOS_EDRAM_TILES * kTilePixels);
  if (getenv("XR_COMBINE_ONLY")) {              /* gpu-combine: the COMBINE phase alone (seconds), for work on it; not a run for the record */
    combinePhase();
    printf("test-raster, the COMBINE phase alone: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
    return gFailures != 0;
  }
  reasons();
  handChecks();
  handTextures();
  for (uint32_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
    for (uint32_t seed = 1; seed <= 60; seed++) {
      const char *problem = frame(sizes[i][0], sizes[i][1], seed);
      if (problem) printf("  %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], seed, problem);
      expect(problem == NULL, "a frame", seed, i);
    }
  for (uint32_t seed = 1; seed <= 8; seed++) {                     /* the real sizes: with depth, two bands */
    const char *problem = frame(1920, 1080, 1000 + seed);
    if (problem) printf("  1920x1080 seed %u: %s\n", 1000 + seed, problem);
    expect(problem == NULL, "a 1080p frame", seed, 0);
  }
  printf("frames %u (taken %u, with depth %u, in two bands or more %u), triangles %u, depth-tested drawings with an offset %u, pixels %u, "
         "not compared (depth too close) %u\n", gFrames, gTaken, gDepthFrames, gBands2, gTriangles, gOffsets, gPixels, gUnsure);
  expect(gOffsets >= 100, "enough offsets", gOffsets, 0);
  printf("frames built in parts on purpose %u (most parts in one frame %u)\n", gForcedSplit, gMostParts);
  if (xenos_raster_split_words) {                /* r50f */
    printf("r50f split at %u words: %u pieces ended without a resolve, the longest part %u words\n", xenos_raster_split_words,
           gSplitPieces, gSplitMostWords);
    expect(gSplitPieces >= 10, "r50f: bands split over submissions", gSplitPieces, 0);
  } else expect(gForcedSplit >= 3 && gMostParts == 2, "frames built in two parts", gForcedSplit, gMostParts);
  expect(gUnsure * 1000 < gPixels, "few pixels too close to call", gUnsure, gPixels);
  printf("alpha test: drawings %u, pixels tested %u, of them failing it %u, ties not compared %u\n", gAlphaDrawings, gAlphaPixels,
         gAlphaKilled, gAlphaTies);
  expect(gAlphaDrawings >= 500 && gAlphaKilled * 10 >= gAlphaPixels && (gAlphaPixels - gAlphaKilled) * 10 >= gAlphaPixels,
         "alpha tests that pass and fail often", gAlphaKilled, gAlphaPixels);
  expect(gAlphaTies * 200 < gAlphaPixels, "few alpha ties (the window of 1e-3 takes about 0.2 %)", gAlphaTies, gAlphaPixels);
  printf("perspective: drawings %u, pixels %u, of them differing from affine interpolation %u, rounding ties not compared %u\n",
         gPerspectiveDrawings, gPerspectivePixels, gPerspectiveAffine, gPerspectiveHalves);
  expect(gPerspectiveDrawings >= 300, "enough perspective drawings", gPerspectiveDrawings, 0);
  expect(gPerspectiveAffine * 20 >= gPerspectivePixels, "perspective that an affine GPU would get wrong", gPerspectiveAffine, gPerspectivePixels);
  expect(gPerspectiveHalves * 1000 < gPerspectivePixels, "few perspective ties", gPerspectiveHalves, gPerspectivePixels);
  /* Frames with textures: their own seeds, so the frames above stay as they were. */
  {
    const unsigned untexturedFrames = gFrames, untexturedPixels = gPixels, untexturedUnsure = gUnsure;
    gTexturing = 1;
    for (uint32_t i = 0; i < 5; i++)
      for (uint32_t seed = 1; seed <= 80; seed++) {
        const char *problem = frame(sizes[i][0], sizes[i][1], 5000 + seed);
        if (problem) printf("  textured %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 5000 + seed, problem);
        expect(problem == NULL, "a textured frame", seed, i);
      }
    for (uint32_t seed = 1; seed <= 4; seed++) {
      const char *problem = frame(1920, 1080, 6000 + seed);
      if (problem) printf("  textured 1920x1080 seed %u: %s\n", 6000 + seed, problem);
      expect(problem == NULL, "a textured 1080p frame", seed, 0);
    }
    gTexturing = 0;
    printf("textured frames %u compared (drawings textured %u, batches %u, frames mixing textured and plain batches %u), pixels %u, "
           "textured pixels %u, not compared %u (of them a texel choice too close to call %u)\n", gFrames - untexturedFrames, gTexDrawings,
           gTexBatches, gTexMixed, gPixels - untexturedPixels, gTexturedPixels, gUnsure - untexturedUnsure, gTexelEdges);
    printf("  frames longer than one submission (split between bands) %u, with one band longer than a submission (not taken) %u, "
           "largest submission %u words; the fewest batches before one that did not fit (r44) %u; planned again with more bands (r45) "
           "%u times, most bands %u, still too long %u\n  frames refused:", gTexSplit, gTexBandTooLong, gTexWords, gFewestOver,
           gMoreBands, gMostBands, gStillTooLong);
    for (int r = 1; r < XT_REASONS; r++) if (gTexRefused[r]) printf(" %s %u", xenos_texture_name((XenosTextureReason)r), gTexRefused[r]);
    printf("; modes replace %u modulate %u decal %u blend %u add %u; bases", gTexModes[0], gTexModes[1], gTexModes[2], gTexModes[3], gTexModes[4]);
    for (int b = 0; b < XT_BASES; b++) printf(" %u", gTexBases[b]);
    printf("; nearest %u linear %u; levels", gTexFilters[0], gTexFilters[1]);
    for (int k = 0; k < XT_MAX_LEVELS; k++) if (gTexLevels[k]) printf(" %d:%u", k, gTexLevels[k]);
    printf("; clamp S wrap %u mirror %u last texel %u halfway %u; textures not usable %u\n", gTexClamps[0], gTexClamps[1], gTexClamps[2],
           gTexClamps[4], gTexUnusable);
    printf("  trilinear batches %u\n", gTexTrilinear);
    printf("  textured perspective drawings %u: taken %u, refused (level or filter would change) %u\n", gTexPerspective,
           gTexPerspectiveTaken, gTexPerspectiveRefused);
    expect(gTexPerspectiveTaken >= 50 && gTexPerspectiveRefused >= 20, "textured perspective taken and refused", gTexPerspectiveTaken,
           gTexPerspectiveRefused);
    expect(gTexTrilinear >= 100, "enough trilinear batches", gTexTrilinear, 0);
    expect(gTexFrames >= 250, "enough textured frames", gTexFrames, 0);
    expect(gTexBandTooLong * 10 < gTexFrames, "few frames with a band longer than one submission", gTexBandTooLong, gTexFrames);
    expect(gTexMixed >= 100, "enough frames switching shaders", gTexMixed, 0);
    /* Per frame (2026-12-04; before: 2 %, then 3 % of all textured frames' pixels). Nearest samples are too close to call within
       four float steps of a texel edge, |u| 4.8e-7: in 1080p frames with 16 texels a pixel that is a few per cent of a large
       drawing, and a few such drawings made the share swing between 0.5 and 5 % with the random sequence. */
    printf("  textured frames with more than 10 %% not compared %u of %u (all textured frames' pixels not compared: %.2f %%)\n",
           gTexFramesMostlyUnsure, gFrames - untexturedFrames, 100.0 * (gUnsure - untexturedUnsure) / (gPixels - untexturedPixels));
    expect(gTexFramesMostlyUnsure * 20 < gFrames - untexturedFrames, "few textured frames mostly too close to call", gTexFramesMostlyUnsure, 0);
    for (int k = 0; k < 5; k++) expect(gTexModes[k] > 50, "every mode", (uint32_t)k, gTexModes[k]);
    for (int b = 0; b < XT_BASES; b++) expect(gTexBases[b] > 50, "every base", (uint32_t)b, gTexBases[b]);
  }
  /* Rectangle textures (run g05t): their own seeds, after the 2D ones. */
  {
    const unsigned framesBefore = gFrames, splitBefore = gTexSplit, bandBefore = gTexBandTooLong;
    unsigned refusedBefore[XT_REASONS];
    memcpy(refusedBefore, gTexRefused, sizeof refusedBefore);
    gTexturing = gRectangles = 1;
    for (uint32_t i = 0; i < 5; i++)
      for (uint32_t seed = 1; seed <= 40; seed++) {
        const char *problem = frame(sizes[i][0], sizes[i][1], 7000 + seed);
        if (problem) printf("  rectangle %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 7000 + seed, problem);
        expect(problem == NULL, "a frame with rectangle textures", seed, i);
      }
    gTexturing = gRectangles = 0;
    printf("rectangle textures: frames compared %u, drawings %u (sizes not powers of two %u, a linear filter %u, GL_CLAMP %u), "
           "taken %u; frames split %u, with a band too long %u; refused:", gFrames - framesBefore, gRectDrawings, gRectOdd, gRectLinear,
           gRectClamp, gRectTaken, gTexSplit - splitBefore, gTexBandTooLong - bandBefore);
    for (int r = 1; r < XT_REASONS; r++)
      if (gTexRefused[r] != refusedBefore[r]) printf(" %s %u", xenos_texture_name((XenosTextureReason)r), gTexRefused[r] - refusedBefore[r]);
    printf("\n");
    expect(gRectTaken >= 200 && gRectOdd * 2 > gRectDrawings && gRectLinear * 3 > gRectDrawings, "enough rectangle drawings",
           gRectTaken, gRectOdd);
  }
  /* S1: stencil and colour masks: their own seeds, after the others (whose frames stay as they were) */
  {
    const unsigned framesBefore = gFrames, pixelsBefore = gPixels, unsureBefore = gUnsure;
    gStencil = 1;
    for (uint32_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
      for (uint32_t seed = 1; seed <= 60; seed++) {
        const char *problem = frame(sizes[i][0], sizes[i][1], 8000 + seed);
        if (problem) printf("  stencil %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 8000 + seed, problem);
        expect(problem == NULL, "a stencil frame", seed, i);
      }
    for (uint32_t seed = 1; seed <= 4; seed++) {
      const char *problem = frame(1920, 1080, 9000 + seed);
      if (problem) printf("  stencil 1920x1080 seed %u: %s\n", 9000 + seed, problem);
      expect(problem == NULL, "a stencil 1080p frame", seed, 0);
    }
    gStencil = 0;
    printf("stencil (S1): frames %u compared, drawings with the test %u, with a colour mask %u; pixels tested %u, failing the stencil "
           "test %u, failing the depth test after it %u, stencil values changed %u; pixels compared %u, not compared %u\n",
           gFrames - framesBefore, gStencilDrawings, gMaskDrawings, gStencilPixels, gStencilFailed, gStencilDepthFailed, gStencilChanged,
           gPixels - pixelsBefore - (gUnsure - unsureBefore), gUnsure - unsureBefore);
    expect(gFrames - framesBefore >= 250, "enough stencil frames", gFrames - framesBefore, 0);
    expect(gStencilDrawings >= 1000 && gMaskDrawings >= 300, "enough stencil and mask drawings", gStencilDrawings, gMaskDrawings);
    expect(gStencilFailed * 10 >= gStencilPixels && (gStencilPixels - gStencilFailed) * 10 >= gStencilPixels,
           "stencil tests that pass and fail often", gStencilFailed, gStencilPixels);
    expect(gStencilDepthFailed >= 1000 && gStencilChanged >= 10000, "depth failures and stencil changes", gStencilDepthFailed, gStencilChanged);
  }
  /* r36: frames without a colour clear, started from the drawable's picture: their own seeds, after the others */
  {
    static uint8_t v[3][256];
    const uint8_t *list[3] = {v[0], v[1], v[2]};
    XenosGLDState s;
    XenosGLDRaster rs;
    const unsigned framesBefore = gFrames, pixelsBefore = gPixels;
    In corner[3] = {{0}};
    plainState(&s, &rs);
    corner[1].x = 10; corner[2].y = 10;
    for (int k = 0; k < 3; k++) { corner[k].w = 1; corner[k].c[0] = corner[k].c[3] = 1; vertexBytes(v[k], &corner[k]); }
    /* without a picture named: refused as before; a picture with too few row bytes is not taken */
    xenos_raster_begin(&gRaster, 64, 64);
    expect(xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, list, 3, &s, &rs, NULL) == XR_NO_CLEAR, "r36: no picture: XR_NO_CLEAR", 0, 0);
    xenos_raster_begin(&gRaster, 64, 64);
    xenos_raster_picture(&gRaster, kBgAddress, 64 * 4 - 4, 1);
    expect(xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, list, 3, &s, &rs, NULL) == XR_NO_CLEAR, "r36: short rows: XR_NO_CLEAR", 0, 0);
    xenos_raster_begin(&gRaster, 64, 64);
    xenos_raster_picture(&gRaster, kBgAddress, 64 * 4, 1);
    const XenosRasterReason first = xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, list, 3, &s, &rs, NULL);
    if (first != XR_OK) printf("  r36 first drawing: %s (texture %d)\n", xenos_raster_name(first), (int)gRaster.textureReason);
    expect(first == XR_OK && gRaster.background &&
           gRaster.textures == 1 && gRaster.batches == 2 && gRaster.vertices == 9 && gRaster.drawn == 1,
           "r36: the picture is the first batch", gRaster.batches, gRaster.vertices);
    s.depthTest = 1;
    expect(xenos_raster_draw(&gRaster, XR_SLOT_TRIANGLES, list, 3, &s, &rs, NULL) == XR_NO_CLEAR, "r36: depth without its clear", 0, 0);
    gBgBytes = malloc((size_t)(640 * 4 + 8) * 480);
    gBackground = 1;
    for (int phase = 0; phase < 4; phase++) {   /* r46: phases 2 and 3 as 0 and 1 with the background from a copy (gLast) */
      gTexturing = phase & 1;
      gLast = phase >= 2;
      for (uint32_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        for (uint32_t seed = 1; seed <= 12; seed++) {
          const char *problem = frame(sizes[i][0], sizes[i][1], 9000 + 100 * (phase & 1) + seed);
          if (problem) printf("  background %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 9000 + 100 * (phase & 1) + seed, problem);
          expect(problem == NULL, "r36: a frame from the picture", seed, i);
        }
    }
    gTexturing = gBackground = gLast = 0;
    printf("background (r46): frames read from the copy of the drawable %u\n", gLastFrames);
    expect(gLastFrames >= 100, "r46: frames with the background from the copy", gLastFrames, 100);
    printf("background (r36): frames %u (rows top %u, without any clear %u), compared %u, pixels %u; clears after drawings or of a "
           "part %u (depth %u, colour %u)\n", gBgFrames, gBgTop1, gBgNoClear, gFrames - framesBefore, gPixels - pixelsBefore, gLateClears,
           gLateDepth, gLateColor);
    expect(gLateDepth >= 30 && gLateColor >= 30, "r36: enough late clears", gLateDepth, gLateColor);
    expect(gFrames - framesBefore >= 100 && gBgTop1 * 3 > gBgFrames && gBgNoClear * 5 > gBgFrames, "r36: enough frames from the picture",
           gFrames - framesBefore, gBgTop1);
  }
  /* r38: two texture units (Quake 3's lightmaps, inferred): unit 1's environment over unit 0's, against GL's chain */
  {
    const unsigned framesBefore = gFrames, pixelsBefore = gPixels, unsureBefore = gUnsure;
    gTexturing = gTwoUnits = 1;
    for (uint32_t i = 0; i < 5; i++)
      for (uint32_t seed = 1; seed <= 60; seed++) {
        const char *problem = frame(sizes[i][0], sizes[i][1], 11000 + seed);
        if (problem) printf("  two units %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 11000 + seed, problem);
        expect(problem == NULL, "r38: a frame with two units", seed, i);
      }
    gTexturing = gTwoUnits = 0;
    printf("two units (r38): drawings %u, taken %u, refused for trilinear %u; unit 1's modes replace %u modulate %u decal %u blend %u "
           "add %u; frames compared %u, pixels %u, not compared %u\n", gTwoDrawings, gTwoTaken, gTwoTrilinear, gTwoModes[0], gTwoModes[1],
           gTwoModes[2], gTwoModes[3], gTwoModes[4], gFrames - framesBefore, gPixels - pixelsBefore, gUnsure - unsureBefore);
    expect(gTwoTaken >= 300, "r38: enough two-unit drawings taken", gTwoTaken, 0);
    for (int k = 0; k < 5; k++) expect(gTwoModes[k] >= 30, "r38: every mode of unit 1", (uint32_t)k, gTwoModes[k]);
  }
  /* r46r: the squared bounds against r41's square root and log2, point for point: 200,000 random perspective triangles (sizes
     from under a pixel to the whole frame, every bias from -16 to 16, 1 to 13 switches, bands 0.05 and 0.3, a quarter of them
     with an edge-on w near 0), own generator so the rest of the test is unchanged. The share may differ only where a point
     lies within 1e-9 of a bound (rounding), so: equal in all but 1 in 10,000 triangles, never by more than one point. */
  {
    uint32_t seed = 46, same = 0, differ = 0, worse = 0, all = 0;
    double pointsAll = 0;
#define R46R_RND(n) ((seed = seed * 1664525u + 1013904223u), (seed >> 8) % (n))
#define R46R_UNIT() (R46R_RND(1u << 20) / (double)(1u << 20))
    for (int n = 0; n < 200000; n++) {
      XenosTextureInfo info;
      XenosTextureChoice c;
      float x[3], y[3], ss[3], ts[3], rw[3];
      const double size = R46R_RND(4) == 0 ? 2 : R46R_RND(2) ? 300 : 1920, band = R46R_RND(4) == 0 ? 0.3 : 0.05;
      double a1, a2, s1, s2;
      uint32_t points;
      memset(&info, 0, sizeof info);
      memset(&c, 0, sizeof c);
      info.level[0].width = 1u << (R46R_RND(11)); info.level[0].height = 1u << (R46R_RND(11));
      c.chain = 1; c.level = 0; c.top = 1 + R46R_RND(13); c.bias = (int32_t)R46R_RND(33) - 16;
      for (int k = 0; k < 3; k++) {
        x[k] = (float)(R46R_UNIT() * size); y[k] = (float)(R46R_UNIT() * size);
        rw[k] = (float)(R46R_RND(4) == 0 ? 1e-4 + R46R_UNIT() * 1e-3 : 0.05 + R46R_UNIT() * 2);
        ss[k] = (float)(R46R_UNIT() * 16 - 8); ts[k] = (float)(R46R_UNIT() * 16 - 8);
      }
      s1 = refBandShare(&info, &c, x, y, ss, ts, rw, band, &a1, &points);
      s2 = xenos_texture_band_share(&info, &c, x, y, ss, ts, rw, band, &a2);
      {                                        /* r46u: the memo's form, its bounds kept across calls, the same share */
        static XenosTextureMemo memo;
        double a3, s3;
        xenos_texture_memo_start(&memo, &info, 0);
        s3 = xenos_texture_memo_band_share(&memo, &c, x, y, ss, ts, rw, band, &a3);
        s3 = xenos_texture_memo_band_share(&memo, &c, x, y, ss, ts, rw, band, &a3);
        expect(s3 == s2 && a3 == a2, "r46u: the memo's band share as band_share's", n, 0);
      }
      all++; pointsAll += points;
      expect(a1 == a2, "r46r: the same area", n, 0);
      if (s1 == s2) same++;
      else {
        differ++;
        if (fabs(s1 - s2) * points > 1 + 1e-9) worse++;
      }
    }
#undef R46R_RND
#undef R46R_UNIT
    printf("r46r band bounds: %u triangles, %.0f n squared, the same share %u, differ %u (more than one point %u)\n", all, pointsAll,
           same, differ, worse);
    expect(differ * 10000u <= all, "r46r: squared bounds equal to r41's share in all but 1 in 10,000 triangles", differ, all);
    expect(worse == 0, "r46r: never more than one point apart", worse, 0);
  }
  /* r41: xenos_texture_band_share (4 to 64 points per triangle) against every pixel centre of 3,000 random perspective triangles:
     the shares of the whole within 1.5 percentage points, and of each block of 50 triangles (a frame's worth; the GLD reports
     the band per frame) within 2 (10 fixed points per triangle were 4 off here, and 39 for one large triangle alone). */
  {
    double estimate = 0, dense = 0, area = 0, blockEstimate = 0, blockDense = 0, blockArea = 0;
    unsigned worst = 0, large = 0;
    for (int n = 0; n < 3000; n++) {
      XenosTextureInfo info;
      XenosTextureChoice c;
      float x[3], y[3], ss[3], ts[3], rw[3];
      double a, share, inBand = 0, pixels = 0;
      memset(&info, 0, sizeof info);
      memset(&c, 0, sizeof c);
      info.level[0].width = 1u << (2 + rnd(7)); info.level[0].height = 1u << (2 + rnd(7));
      c.chain = 1; c.level = 0; c.top = 8; c.bias = (int32_t)rnd(33) - 16;
      for (int k = 0; k < 3; k++) {
        x[k] = (float)(unit() * 300); y[k] = (float)(unit() * 300); rw[k] = (float)(0.05 + unit() * 2);
        ss[k] = (float)(unit() * 8 - 4); ts[k] = (float)(unit() * 8 - 4);
      }
      share = xenos_texture_band_share(&info, &c, x, y, ss, ts, rw, 0.05, &a);
      if (n % 50 == 0 && blockArea > 0) {
        const unsigned off = (unsigned)(fabs(blockEstimate - blockDense) / blockArea * 100 + 0.5);
        large++;
        if (off > worst) worst = off;
        blockEstimate = blockDense = blockArea = 0;
      }
      if (a < 1) continue;
      {
        const double d = ((double)x[1] - x[0]) * ((double)y[2] - y[0]) - ((double)x[2] - x[0]) * ((double)y[1] - y[0]);
        for (int py = 0; py < 300; py++)
          for (int px = 0; px < 300; px++) {
            const double cx = px + 0.5, cy = py + 0.5;
            double b[3], q, sv, tv, lam, rho, l3[3][3];
            int in = 1;
            for (int i = 0; i < 3; i++) {
              const int j = (i + 1) % 3, k = (i + 2) % 3;
              b[i] = ((x[j] - cx) * (y[k] - cy) - (x[k] - cx) * (y[j] - cy)) / d;
              if (b[i] < 0) in = 0;
            }
            if (!in) continue;
            /* s, t at the centre and one pixel right and up, by the exact perspective rule, then the derivatives from a tiny step */
            for (int m = 0; m < 3; m++) {
              const double ex = m == 1 ? 1e-3 : 0, ey = m == 2 ? 1e-3 : 0;
              double bb[3];
              for (int i = 0; i < 3; i++) {
                const int j = (i + 1) % 3, k = (i + 2) % 3;
                bb[i] = ((x[j] - cx - ex) * (y[k] - cy - ey) - (x[k] - cx - ex) * (y[j] - cy - ey)) / d;
              }
              q = bb[0] * rw[0] + bb[1] * rw[1] + bb[2] * rw[2];
              sv = (bb[0] * ss[0] * rw[0] + bb[1] * ss[1] * rw[1] + bb[2] * ss[2] * rw[2]) / q;
              tv = (bb[0] * ts[0] * rw[0] + bb[1] * ts[1] * rw[1] + bb[2] * ts[2] * rw[2]) / q;
              l3[m][0] = sv; l3[m][1] = tv;
            }
            rho = fmax(hypot((l3[1][0] - l3[0][0]) / 1e-3 * info.level[0].width, (l3[1][1] - l3[0][1]) / 1e-3 * info.level[0].height),
                       hypot((l3[2][0] - l3[0][0]) / 1e-3 * info.level[0].width, (l3[2][1] - l3[0][1]) / 1e-3 * info.level[0].height));
            lam = (rho > 0 ? log2(rho) : -1e30) + c.bias / 32.0;
            {
              int near = fabs(lam) < 0.05;
              for (int k = 0; k < 8 && !near; k++) near = fabs(lam - (k + 0.5)) < 0.05;
              inBand += near;
            }
            pixels++;
          }
      }
      if (pixels < 1) continue;
      estimate += share * pixels; dense += inBand; area += pixels;
      blockEstimate += share * pixels; blockDense += inBand; blockArea += pixels;
    }
    printf("band estimate (r41): %.0f pixels of random perspective triangles, within 0.05 of a switch %.2f %% by the sample points per "
           "triangle against %.2f %% by every pixel; %u blocks of 50 triangles, worst %u points off\n", area,
           100 * estimate / area, 100 * dense / area, large, worst);
    expect(fabs(estimate - dense) / area < 0.015, "r41: the band estimate over the whole", (uint32_t)(estimate), (uint32_t)dense);
    expect(worst <= 2, "r41: the band estimate per block of 50 triangles", worst, large);
  }
  /* r42: GL_CLAMP with linear filtering on the GPU (clamp mode 4, the border black or white), the hardware's black taken as
     (0, 0, 0, 0) and as (0, 0, 0, 1) in turn, with and without the mip chains; the reference samples GL's border converted
     to the texture's base */
  {
    const unsigned framesBefore = gFrames, pixelsBefore = gPixels;
    for (int black = 0; black < 2; black++)
      for (int mips = 0; mips < 2; mips++) {
        gTexturing = gBorderPhase = xenos_texture_border_gpu = xenos_raster_rgb_shared = xenos_raster_keep_constants = 1;   /* r45: shared programs here and in the game phase */
        gUploadsOnce = xenos_raster_convert_blocks = gPlace = 1;   /* r46: the build's cuts here and in the game phase */
        gMipGpu = xenos_raster_mip_gpu = mips;
        gRefLambdaBand = mips ? 0.05 : 1e-6;
        xenos_texture_border_black = black ? 0xFF000000u : 0;
        for (uint32_t i = 0; i < 5; i++)
          for (uint32_t seed = 1; seed <= 40; seed++) {
            const uint32_t s = 13000 + 100 * (2 * black + mips) + seed;
            const char *problem = frame(sizes[i][0], sizes[i][1], s);
            if (problem) printf("  border %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], s, problem);
            expect(problem == NULL, "r42: a frame with GL_CLAMP on the GPU", s, i);
          }
      }
    gTexturing = gBorderPhase = xenos_texture_border_gpu = gMipGpu = xenos_raster_mip_gpu = 0;
    xenos_raster_rgb_shared = xenos_raster_keep_constants = 1;
    gUploadsOnce = xenos_raster_convert_blocks = gPlace = 1;
    xenos_texture_border_black = 0;
    gRefLambdaBand = 1e-6;
    {
      /* r45: a game's frame (queue 153: Quake 3's frame 4, about 729 calls): 300 to 449 drawings at 640 x 480 with up to 120
         textures (aliases of the three), so a band is longer than one submission and the frame is planned again with more
         bands, each building only the batches that reach it. */
      const unsigned moreBefore = gMoreBands, stillBefore = gStillTooLong, framesBefore45 = gFrames, longBefore = gTooLong;
      gTexturing = gMany = 1;
      gAliases = 40;
      for (uint32_t seed = 1; seed <= 24; seed++) {
        const char *problem = frame(640, 480, 14000 + seed);
        if (problem) printf("  many 640x480 seed %u: %s\n", 14000 + seed, problem);
        expect(problem == NULL, "r45: a game's frame", 14000 + seed, 0);
      }
      gTexturing = gMany = xenos_raster_rgb_shared = xenos_raster_keep_constants = 0;
      gUploadsOnce = xenos_raster_convert_blocks = gPlace = 0;
      gAliases = 0;
      printf("r46: texture copies kept between builds: frames %u, textures found in the area %u, every copy dropped %u times\n",
             gPlaceFrames, gPlacedTextures, gPlaceState.resets);
      expect(gPlacedTextures > 0, "r46: textures were found in the area", gPlacedTextures, 0);
      printf("r46: restarts that kept the first attempt's textures and vertices (uploads once) %u\n", gUploadsKept);
      if (!xenos_raster_split_words)   /* r50f: a split band is never planned again, so no restart under XR_SPLIT */
        expect(gUploadsKept > 0, "r46: uploads once was used by a restart", gUploadsKept, 0);
      printf("a game's frame (r45): frames compared %u of 24, planned again with more bands %u times, still too long %u; "
             "refused at record time as too long (C) %u, drawings taken before them %u, the most words a band wanted %u; "
             "the fullest band taken %u words; extra bands batches reach (a batch in k bands counts k - 1) %u, batches %u (all phases); "
             "texels too close to call at float precision (all phases) %u\n", gFrames - framesBefore45, gMoreBands - moreBefore,
             gStillTooLong - stillBefore, gTooLong - longBefore, gTooLongTaken, gTooLongMost, gFullest, gMultiBand, gMultiBatches,
             gFloatEdges);
      printf("r46 C's count against the words built, the finest plan, all phases so far: bands %u, count less margin less built: least %d, most %d\n",
             gSlackBands, gSlackLeast, gSlackMost);
      if (!xenos_raster_split_words)   /* r50f: no finest plan without restarts; a split band's words are its last piece's */
        expect(gSlackBands > 0 && gSlackLeast >= 0, "r46: C never counts a band below its built words", gSlackLeast, 0);
      expect(gFrames - framesBefore45 == 24, "r45: every game frame compared (whole, or C's part)", gFrames - framesBefore45, 24);
      expect(gStillTooLong - stillBefore == 0, "r45 C: no game frame too long at build", gStillTooLong - stillBefore, 0);
      {
        /* r46n: `count on`: the same 24 game frames with C's limit raised: none refused as too long; the frames whose fullest
           band is over one submission are the ones refused above, and are skipped as the glue does; the rest built and compared */
        const unsigned refusedBefore = gTooLong - longBefore, longCount = gTooLong, framesCount = gFrames, stillCount = gStillTooLong;
        gCount = 1; xenos_raster_strip_limit = 1u << 20;
        gTexturing = gMany = xenos_raster_rgb_shared = xenos_raster_keep_constants = 1;
        gUploadsOnce = xenos_raster_convert_blocks = gPlace = 1;
        gAliases = 40;
        for (uint32_t seed = 1; seed <= 24; seed++) {
          const char *problem = frame(640, 480, 14000 + seed);
          if (problem) printf("  count 640x480 seed %u: %s\n", 14000 + seed, problem);
          expect(problem == NULL, "r46n: a game's frame counted", 14000 + seed, 0);
        }
        gCount = 0; xenos_raster_strip_limit = XR_PART_WORDS;
        gTexturing = gMany = xenos_raster_rgb_shared = xenos_raster_keep_constants = 0;
        gUploadsOnce = xenos_raster_convert_blocks = gPlace = 0;
        gAliases = 0;
        printf("r46n count on: game frames over one submission %u (refused as too long without it: %u), the fullest band %u words; "
               "compared %u, too long at record time %u, at build %u\n", gCountOver, refusedBefore, gCountMost, gFrames - framesCount,
               gTooLong - longCount, gStillTooLong - stillCount);
        expect(gTooLong == longCount, "r46n: none refused as too long", gTooLong - longCount, 0);
        expect(gCountOver == refusedBefore && gCountOver > 0, "r46n: the frames over are those refused without it", gCountOver, refusedBefore);
        expect(gFrames - framesCount == 24 - gCountOver, "r46n: every other frame compared", gFrames - framesCount, 24 - gCountOver);
        expect(gStillTooLong == stillCount, "r46n: none too long at build", gStillTooLong - stillCount, 0);
      }
      {
        /* r46p (A2): the same 24 game frames with a kernel that takes 7,680 words (gs1): C's limit and the parts that size;
           none refused as too long, every frame built and compared */
        const unsigned longA2 = gTooLong, framesA2 = gFrames, stillA2 = gStillTooLong, moreA2 = gMoreBands;
        gPartWords = kXenosCheckLimitWords; xenos_raster_strip_limit = kXenosCheckLimitWords;
        gTexturing = gMany = xenos_raster_rgb_shared = xenos_raster_keep_constants = 1;
        gUploadsOnce = xenos_raster_convert_blocks = gPlace = 1;
        gAliases = 40;
        for (uint32_t seed = 1; seed <= 24; seed++) {
          const char *problem = frame(640, 480, 14000 + seed);
          if (problem) printf("  A2 640x480 seed %u: %s\n", 14000 + seed, problem);
          expect(problem == NULL, "r46p: a game's frame at 7680 words", 14000 + seed, 0);
        }
        gPartWords = kXenosCheckMaxWords; xenos_raster_strip_limit = XR_PART_WORDS;
        gTexturing = gMany = xenos_raster_rgb_shared = xenos_raster_keep_constants = 0;
        gUploadsOnce = xenos_raster_convert_blocks = gPlace = 0;
        gAliases = 0;
        printf("r46p A2 at %u words: game frames compared %u of 24, refused as too long %u, too long at build %u, planned again with "
               "more bands %u\n", (unsigned)kXenosCheckLimitWords, gFrames - framesA2, gTooLong - longA2, gStillTooLong - stillA2,
               gMoreBands - moreA2);
        expect(gTooLong == longA2 && gFrames - framesA2 == 24 && gStillTooLong == stillA2, "r46p: every game frame at 7680 words whole",
               gTooLong - longA2, gFrames - framesA2);
      }
    }
    printf("GL_CLAMP on the GPU (r42): drawings taken with GL_CLAMP and a linear filter %u, in %u frames; frames compared %u, "
           "pixels %u; refused XT_BORDER %u (a border neither black nor white)\n", gBorderTaken, gBorderFetchFrames,
           gFrames - framesBefore, gPixels - pixelsBefore, gTexRefused[XT_BORDER]);
    expect(gBorderTaken >= 200, "r42: enough GL_CLAMP drawings taken", gBorderTaken, 0);
  }
  /* r39: the GPU's mip chain, its level chosen per pixel (the model: GL's rule from the coordinates' differences to the next
     pixel), against GL's per-pixel choice; a pixel within 0.05 of a switch of GL's lambda is not compared */
  {
    const unsigned framesBefore = gFrames, pixelsBefore = gPixels, unsureBefore = gUnsure, takenBefore = gTexPerspectiveTaken;
    const unsigned refusedBefore = gTexPerspectiveRefused;
    gTexturing = gMipGpu = xenos_raster_mip_gpu = 1;
    gRefLambdaBand = 0.05;
    gRefBandPixels = 0;
    for (uint32_t i = 0; i < 5; i++)
      for (uint32_t seed = 1; seed <= 80; seed++) {
        const char *problem = frame(sizes[i][0], sizes[i][1], 12000 + seed);
        if (problem) printf("  mip chain %ux%u seed %u: %s\n", sizes[i][0], sizes[i][1], 12000 + seed, problem);
        expect(problem == NULL, "r39: a frame with mip chains", seed, i);
      }
    gTexturing = gMipGpu = xenos_raster_mip_gpu = 0;
    gRefLambdaBand = 1e-6;
    printf("mip chains (r39): perspective drawings taken %u, still refused (XT_PERSPECTIVE) %u; chains refused: trilinear %u, "
           "filter %u, lod %u, border %u; fetches from a chain %u; frames compared %u, pixels %u, not compared %u (near a level switch %u)\n",
           gTexPerspectiveTaken - takenBefore, gTexPerspectiveRefused - refusedBefore, gChainRefused[XT_TRILINEAR], gChainRefused[XT_FILTER],
           gChainRefused[XT_LOD], gChainRefused[XT_BORDER], gChainFetches, gFrames - framesBefore, gPixels - pixelsBefore,
           gUnsure - unsureBefore, gRefBandPixels);
    printf("  pixels where rho by differences gives another texel than GL's exact one (not compared) %u\n", gChainTwoWays);
    expect(gChainFetches >= 40000, "r39: enough pixels sampled from a chain", gChainFetches, 0);
    expect((gUnsure - unsureBefore) * 50 < gPixels - pixelsBefore, "r39: under 2 % of the pixels not compared", gUnsure - unsureBefore,
           gPixels - pixelsBefore);
  }
  expect(gStillTooLong == 0, "r45 C: no frame too long at build (all phases)", gStillTooLong, 0);
  combinePhase();                            /* gpu-combine: after everything older, so the older checks' count is theirs */
  printf("test-raster: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
