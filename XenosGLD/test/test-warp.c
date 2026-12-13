/*
 * test-warp: host test of r12's warps (xenos_compose.c warp(), xenos_2d.c's warp operation) against the GLD's CPU path
 * (xenos_cpu_draw.c), which draws these quads today: random strips like the Dock's genie (trapezoids with horizontal top and
 * bottom edges, w other than 1), some at half-pixel positions (centres on edges: the tie rule), some of any convex shape.
 *   1. Coverage: the pixels xenos_compose_covers says are exactly the CPU path's, and per row the spans the GPU gets
 *      (xenos_warp_span, triangle 0 then 1) are disjoint and are exactly those pixels.
 *   2. The vertices the GPU gets (xenos_2d_record's scratch, decoded): rectangles at those spans, and their texture
 *      coordinates at every pixel centre within 1/1000 texel of the CPU path's.
 *   3. The commands pass XenosGPU's command check.
 *   4. The pictures: the CPU path's against the layer painted with GL's sampling (xenos_compose_texel) and against the filter
 *      shader's model (xenos_2d_filtered); red, green and blue, worst difference counted, limits below.
 *   5. What must be refused, with its reason.
 * A result of the host is no proof for the GPU: the GPU's pixels are the self-test's (xenos-test warp) on the Xbox.
 *   gcc -std=c99 -Wall -O2 -I XenosGLD/src -I libxenos -I XenosGPU/src -o test-warp XenosGLD/test/test-warp.c \
 *       XenosGLD/src/xenos_compose.c XenosGLD/src/xenos_cpu_draw.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c \
 *       libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c \
 *       libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 */
#include "xenos_compose.h"
#include "xenos_compose_op.h"
#include "xenos_2d.h"
#include "xenos_cpu_draw.h"
#include "xenos_warp.h"
#include "XenosCommandCheck.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 160, H = 96, TW = 70, TH = 50, ROW = 75 };
enum { kDst = 0x01000000, kSrc = 0x02000000, kScratch = 0x03000000, kWords = 1 << 16 };
static uint32_t texels[ROW * TH], background[W * H], cpu[W * H], mark[W * H], gl[W * H], shader[W * H], region[TW * TH];
static uint32_t scratchWords[XENOS_2D_SCRATCH / 4], commands[kWords];
static unsigned checks, failures, state32 = 12;
static unsigned taken, notConvex, shapes, refusedAlpha, invisible, worstGL[4], worstShader[4], pixels, segmentsSeen, chunksSeen;

static uint32_t rnd(uint32_t limit) {
  state32 = state32 * 1103515245u + 12345u;
  return limit ? (state32 >> 8) % limit : 0;
}
static double uniform(double a, double b) { return a + (b - a) * (double)rnd(1 << 20) / (double)(1 << 20); }
static void expect(int ok, const char *what, double a, double b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%g, %g)\n", what, a, b);
}
static float decode(uint32_t word) {
  union { float f; uint32_t u; } bits;
  bits.u = word;
  return bits.f;
}
static uint32_t powerOfTwo(uint32_t v) { uint32_t p = 1; while (p < v) p <<= 1; return p; }
static uint32_t roundUp(uint32_t v, uint32_t a) { return (v + a - 1) / a * a; }

typedef struct { XenosGLDVertex v[4]; XenosGLDState s; XenosGLDTexture t; } Draw;

/* r16: every w 1 (the word "shear"), and half of the strips screen rectangles whose bottom row's s is moved (the genie's
   strips in 78's Dock: rectangles on screen, sheared in the texture) */
static int unitW;
static unsigned shearedRects;
static void makeStrip(Draw *d, int shape) {
  const int half = rnd(3) == 0;
  double ytop = uniform(-5, H + 5), hh = uniform(0.3, 40), xl = uniform(-10, W - 20), wt = uniform(0.5, 120);
  double xb = xl + uniform(-20, 20), wb = fmax(0.5, wt + uniform(-20, 20)), s0 = uniform(0, 5), s1 = s0 + uniform(1, TW - 6);
  double t0 = uniform(0, 10), t1 = t0 + uniform(-10, 35);
  double xs[4] = { xl, xl + wt, xb + wb, xb }, ys[4] = { ytop, ytop, ytop - hh, ytop - hh };
  double ss[4] = { s0, s1, s1, s0 }, ts[4] = { t0, t0, t1, t1 };
  const uint32_t alpha = rnd(3) ? 255 : rnd(256);
  int i, k, order = rnd(2);
  if (shape) for (i = 0; i < 4; i++) ys[i] += uniform(-3, 3);         /* any convex quad (mostly) */
  if (unitW && !shape && rnd(2)) {                                    /* r16: a screen rectangle, sheared in the texture */
    const double shift = uniform(-5, 5);
    xs[2] = xs[1]; xs[3] = xs[0];
    ss[2] += shift; ss[3] += shift;
    shearedRects++;
  }
  memset(d, 0, sizeof *d);
  for (i = 0; i < 4; i++) {
    const int j = order ? (4 - i) % 4 : i;                            /* the other turn */
    if (half) { xs[j] = floor(xs[j] * 2 + 0.5) / 2; ys[j] = floor(ys[j] * 2 + 0.5) / 2; }
    d->v[i].x = (float)xs[j];
    d->v[i].y = (float)ys[j];
    d->v[i].w = (float)uniform(0.94, 1.0);
    d->v[i].s = (float)ss[j];
    d->v[i].t = (float)ts[j];
    for (k = 0; k < 4; k++) d->v[i].color[k] = alpha / 255.0f;
  }
  d->v[0].w = 0.97f;
  if (unitW) for (i = 0; i < 4; i++) d->v[i].w = 1.0f;
  d->s.colorMask = 15;
  d->s.shade = 0x1d01;
  d->s.polygonFront = d->s.polygonBack = 0x1b02;
  d->s.srcRGB = d->s.srcA = 1;
  d->s.dstRGB = d->s.dstA = 0x303;
  d->s.env[0] = 0x21000000;
  d->s.targets[0] = 4;
  d->s.blendOn = rnd(4) != 0;
  if (rnd(4) == 0) { d->s.alphaTest = 1; d->s.alphaFunc = 0x204; d->s.alphaRef = 0; }
  if (rnd(4) == 0) {
    d->s.scissorOn = 1;
    d->s.scissorX = rnd(W); d->s.scissorY = rnd(H); d->s.scissorW = rnd(W); d->s.scissorH = rnd(H);
  }
  d->t.internal = 0x8058; d->t.format = 0x80e1; d->t.type = 0x8367; d->t.picture = 0x1000; d->t.name = 3;
  d->t.width = TW; d->t.height = TH; d->t.row = ROW;
  d->t.minFilter = d->t.magFilter = 0x2601;
  d->t.wrapS = d->t.wrapT = 0x812f;
}

/* The CPU path, as the GLD calls it for this drawing; colour: a flat colour without a texture and blending (coverage). */
static void cpuDraw(const Draw *d, uint32_t *target, int coverage) {
  XenosCpuState s;
  XenosCpuVertex v[4];
  XenosCpuTarget t = { target, W, H };
  memset(&s, 0, sizeof s);
  memset(v, 0, sizeof v);
  if (!coverage) {
    s.unit[0].enabled = 1;
    s.unit[0].texture.pixels = texels;
    s.unit[0].texture.width = TW; s.unit[0].texture.height = TH; s.unit[0].texture.row = ROW;
    s.unit[0].texture.magFilter = s.unit[0].texture.minFilter = XCD_LINEAR;
    s.unit[0].texture.wrapS = s.unit[0].texture.wrapT = XCD_CLAMP_TO_EDGE;
    s.unit[0].texture.format = XCD_TEX_RGBA;
    s.unit[0].mode = XCD_MODULATE;
    s.blend = d->s.blendOn != 0;
    s.srcRGB = s.srcAlpha = XCD_ONE;
    s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA;
    s.alphaTest = d->s.alphaTest != 0;
    s.alphaFunc = XCD_GREATER;
  }
  s.scissor = d->s.scissorOn != 0;
  s.scissorX = (int32_t)d->s.scissorX; s.scissorY = (int32_t)d->s.scissorY;
  s.scissorW = (int32_t)d->s.scissorW; s.scissorH = (int32_t)d->s.scissorH;
  s.colorMask = 15;
  for (int i = 0; i < 4; i++) {
    v[i].x = d->v[i].x;
    v[i].y = d->v[i].y;
    for (int k = 0; k < 4; k++) v[i].color[k] = coverage ? 1.0 : d->v[i].color[k];
    v[i].st[0][0] = d->v[i].s;
    v[i].st[0][1] = d->v[i].t;
  }
  xenos_cpu_draw(&t, &s, v, 4, 3);
}

/* r19: libxenos' warp layout (xenos_2d.c kWarpRows, kWarpUVs, kWarpPositions): 16 rows a chunk in 4 KiB (r12: 3 in 1 KiB). */
enum { kTestWarpRows = 16, kTestWarpUVs = 192, kTestWarpPositions = 1792 };

/* 2 and 3: every chunk recorded, its commands checked, its segments decoded and compared. */
static void gpuGeometry(const XenosComposeLayer *l, const Xenos2DOp *op0) {
  Xenos2DOp op = *op0;
  Xenos2DScratch scratch = { kScratch, scratchWords };
  const XenosCheckRegion regions[3] = { { kDst, 0x00400000 }, { kSrc, 0x00400000 }, { kScratch, XENOS_2D_SCRATCH } };
  uint8_t used[3];
  const XenosCheckContext context = { W, H, regions, 3, used };
  uint32_t chunks, n, pitch = roundUp(l->srcW, 64);
  expect(xenos_2d_surface_init(&op.dst, kDst, W, H) != 0, "dst surface", 0, 0);
  expect(xenos_2d_linear_init(&op.src, kSrc, l->srcW, l->srcH, pitch, XENOS_2D_ARGB) != 0, "src surface", l->srcW, l->srcH);
  chunks = xenos_2d_chunks(&op);
  expect(chunks == (l->bottom - l->top + kTestWarpRows - 1) / kTestWarpRows, "the warp's chunks", chunks, l->bottom - l->top);
  for (n = 0; n < chunks; n++) {
    XenosCmd cmd = { commands, 0, kWords, 0 };
    XenosCheckResult result;
    const uint32_t top = l->top + kTestWarpRows * n, bottom = top + kTestWarpRows < l->bottom ? top + kTestWarpRows : l->bottom,
                   base = top / 32 * 32;
    const uint32_t areaBottom = roundUp(bottom, 8), clipW = powerOfTwo(roundUp(l->right, 8)), clipH = powerOfTwo(roundUp(areaBottom - base, 32));
    const uint32_t at = n * XENOS_2D_SCRATCH_CHUNK;
    uint32_t segment = 0, y, tri;
    expect(xenos_2d_record(&cmd, &op, n, &scratch) == 1 && !cmd.overflow, "recorded", n, cmd.count);
    expect(xenosCheckCommands(commands, cmd.count, &context, &result) == kXenosCheckOK, "the command check", result.reason, result.detail);
    chunksSeen++;
    for (y = top; y < bottom; y++)
      for (tri = 0; tri < 2; tri++) {
        uint32_t left, right, x;
        float px[3], py[3], u[3], v[3];
        if (!xenos_warp_span(&op, tri, y, &left, &right)) continue;
        for (int i = 0; i < 3; i++) {
          const uint32_t k = 6 * segment + (uint32_t)i;
          px[i] = (decode(scratchWords[(at + kTestWarpPositions + 12 * k) / 4]) + 1) * (float)clipW / 2;
          py[i] = (1 - decode(scratchWords[(at + kTestWarpPositions + 12 * k + 4) / 4])) * (float)clipH / 2 + (float)base;
          u[i] = decode(scratchWords[(at + kTestWarpUVs + 8 * k) / 4]);
          v[i] = decode(scratchWords[(at + kTestWarpUVs + 8 * k + 4) / 4]);
        }
        expect(fabsf(px[0] - (float)left) < 1e-3f && fabsf(px[1] - (float)right) < 1e-3f && fabsf(px[2] - (float)left) < 1e-3f,
               "a segment's x", px[0], left);
        expect(fabsf(py[0] - (float)y) < 1e-3f && fabsf(py[1] - (float)y) < 1e-3f && fabsf(py[2] - (float)(y + 1)) < 1e-3f,
               "a segment's y", py[0], y);
        for (x = left; x < right; x++) {
          double s, t;
          const double f = ((double)x + 0.5 - left) / (double)(right - left);
          const double gs = u[0] + f * (u[1] - u[0]) + 0.5 * (u[2] - u[0]), gt = v[0] + f * (v[1] - v[0]) + 0.5 * (v[2] - v[0]);
          const int which = xenos_warp_covers(&op, x, y, &s, &t);
          expect(which == (int)tri + 1, "a segment pixel's triangle", which, tri + 1);
          expect(fabs(gs - s) < 1e-3 && fabs(gt - t) < 1e-3, "a segment's coordinates", gs - s, gt - t);
        }
        segment++;
        segmentsSeen++;
      }
    expect(segment <= 2 * kTestWarpRows, "segments in a chunk", segment, 2 * kTestWarpRows);
  }
}

static void one(int shape) {
  XenosCompose c;
  XenosComposeReason r;
  Draw d;
  uint32_t i, x, y, k;
  makeStrip(&d, shape);
  for (i = 0; i < ROW * TH; i++) {                        /* premultiplied texels, some clear, some opaque */
    const uint32_t a = rnd(4) == 0 ? 0 : rnd(4) == 0 ? 255 : rnd(256);
    texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1);
  }
  for (i = 0; i < W * H; i++) background[i] = 0xff000000u | rnd(1 << 24);
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t);
  {
    const double a1 = ((double)d.v[1].x - d.v[0].x) * ((double)d.v[2].y - d.v[0].y) - ((double)d.v[2].x - d.v[0].x) * ((double)d.v[1].y - d.v[0].y);
    const double a2 = ((double)d.v[2].x - d.v[0].x) * ((double)d.v[3].y - d.v[0].y) - ((double)d.v[3].x - d.v[0].x) * ((double)d.v[2].y - d.v[0].y);
    if (a1 * a2 < 0) {                   /* the triangles would overlap */
      expect(r == XC_SHAPE, "a quad whose triangles turn differently refused", r, 0);
      notConvex++;
      return;
    }
  }
  if (d.s.alphaTest && (!d.s.blendOn || d.v[0].color[3] != 1.0f)) {     /* as a linear stretched copy (C3) */
    expect(r == XC_ALPHA_TEST, "an alpha-tested unblended or faded warp refused", r, 0);
    refusedAlpha++;
    return;
  }
  expect(r == XC_OK, "a warp taken", r, 0);
  if (r != XC_OK) return;
  /* 1: coverage */
  memset(mark, 0, sizeof mark);
  cpuDraw(&d, mark, 1);
  if (c.count == 0) {
    for (i = 0; i < W * H; i++) expect(mark[i] == 0, "no layer, but the CPU path draws", i, mark[i]);
    invisible++;
    return;
  }
  expect(c.count == 1 && c.layer[0].warp && c.layer[0].scaled && c.layer[0].linear, "one warp layer", c.count, 0);
  {
    const XenosComposeLayer *l = &c.layer[0];
    Xenos2DOp op;
    xenos_compose_op(l, &op);
    for (y = 0; y < H; y++) {
      uint32_t spanned = 0;
      for (x = 0; x < W; x++) {
        const int in = xenos_compose_covers(l, x, y), cpuIn = (mark[y * W + x] & 0xffffff) != 0;
        expect(in == cpuIn, "coverage against the CPU path", x, y);
      }
      for (uint32_t tri = 0; tri < 2; tri++) {
        uint32_t left, right;
        if (!xenos_warp_span(&op, tri, y, &left, &right)) continue;
        for (x = left; x < right; x++) {
          double s, t;
          expect(xenos_warp_covers(&op, x, y, &s, &t) == (int)tri + 1, "a span's pixel", x, y);
        }
        spanned += right - left;
      }
      for (x = 0, k = 0; x < W; x++) k += xenos_compose_covers(l, x, y);
      expect(spanned == k, "the spans are the row's pixels", spanned, k);
    }
    /* the region of texels the layer takes */
    for (y = 0; y < l->srcH; y++)
      for (x = 0; x < l->srcW; x++) region[y * l->srcW + x] = texels[(l->srcY + y) * ROW + l->srcX + x];
    if (!xenos_compose_texels_taken(&c, region)) { refusedAlpha++; return; }
    taken++;
    gpuGeometry(l, &op);
    /* 4: the pictures */
    memcpy(cpu, background, sizeof cpu);
    cpuDraw(&d, cpu, 0);
    memcpy(gl, background, sizeof gl);
    memcpy(shader, background, sizeof shader);
    op.src.width = l->srcW;
    op.src.height = l->srcH;
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++) {
        if (!xenos_compose_covers(l, x, y)) continue;
        gl[y * W + x] = xenos_2d_reference(&op, xenos_compose_texel(l, region, x, y), background[y * W + x]);
        shader[y * W + x] = xenos_2d_filtered(&op, region, l->srcW, x, y, background[y * W + x]);
      }
    for (i = 0; i < W * H; i++) {
      unsigned a = 0, b = 0;
      for (k = 0; k < 24; k += 8) {
        const int p = (int)(cpu[i] >> k & 255);
        a = (unsigned)fmax(a, abs(p - (int)(gl[i] >> k & 255)));
        b = (unsigned)fmax(b, abs(p - (int)(shader[i] >> k & 255)));
      }
      worstGL[a > 3 ? 3 : a]++;
      worstShader[b > 3 ? 3 : b]++;
      pixels += xenos_compose_covers(l, i % W, i / W);
    }
  }
  if (shape) shapes++;
}

/* 5: what stays refused */
static void refusals(void) {
  XenosCompose c;
  Draw d;
  XenosComposeReason r;
  makeStrip(&d, 0);
  d.s.alphaTest = 0;
  xenos_compose_warp = 0;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_W, "warp off: w refused as before", 0, 0);
  xenos_compose_warp = 1;
  xenos_compose_shader_filter = 0;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_W, "warp without the filter shader refused", 0, 0);
  xenos_compose_shader_filter = 1;
  d.t.minFilter = d.t.magFilter = 0x2600;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_TEXTURE_COORDINATES, "a nearest warp refused", 0, 0);
  d.t.minFilter = d.t.magFilter = 0x2601;
  d.t.wrapS = 0x2901;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_TEXTURE_COORDINATES, "a repeating warp refused", 0, 0);
  d.t.wrapS = 0x812f;
  d.v[1].color[0] = 0.5f;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_COLOR, "colours that differ refused", 0, 0);
  d.v[1].color[0] = d.v[0].color[0];
  d.s.targets[0] = 0;
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t);
  expect(r == XC_W, "an untextured warp refused", r, 0);
  d.s.targets[0] = 4;
  /* a bow tie: the triangles turn differently */
  d.v[0].x = 10; d.v[0].y = 50; d.v[1].x = 60; d.v[1].y = 50; d.v[2].x = 10; d.v[2].y = 20; d.v[3].x = 60; d.v[3].y = 20;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_SHAPE, "a bow tie refused", 0, 0);
  /* taller than 192 rows */
  d.v[0].x = 10; d.v[0].y = 300; d.v[1].x = 60; d.v[1].y = 300; d.v[2].x = 60; d.v[2].y = -100; d.v[3].x = 10; d.v[3].y = -100;
  xenos_compose_begin(&c, 300, 400);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_W, "a warp of more than 192 rows refused", 0, 0);
}

int main(int argc, char **argv) {
  const unsigned count = argc > 1 ? (unsigned)atoi(argv[1]) : 2000;
  unsigned n;
  xenos_2d_allow_fade = 1;
  xenos_2d_shader_filter = xenos_compose_shader_filter = 1;
  xenos_compose_warp = 1;
  for (n = 0; n < count; n++) one(n % 4 == 3);
  refusals();
  {                                      /* r16: the same with every w 1, through "shear"; refused without it */
    const unsigned takenBefore = taken;
    XenosCompose c;
    Draw d;
    unitW = 1;
    xenos_compose_fractional = 1;        /* "frac", as in every Dock line */
    xenos_compose_shear = 0;
    for (n = 0; n < 200; n++) {
      makeStrip(&d, n % 4 == 3);
      xenos_compose_begin(&c, W, H);
      const XenosComposeReason r = xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t);
      expect(r != XC_OK || c.count == 0 || !c.layer[0].warp, "r16: no warp of w 1 without shear", r, n);
    }
    xenos_compose_shear = 1;
    for (n = 0; n < count; n++) one(n % 4 == 3);
    expect((taken - takenBefore) * 2 > count && shearedRects > count / 8, "r16: too few warps of w 1 taken", taken - takenBefore, shearedRects);
    printf("shear (r16): %u of %u quads of w 1 taken as warps, %u of them screen rectangles sheared in the texture\n",
           taken - takenBefore, count, shearedRects);
    xenos_compose_shear = 0;
    xenos_compose_fractional = 0;
    unitW = 0;
  }
  expect(taken * 2 > count, "too few warps taken", taken, count);
  /* Limits: GL's sampling within 1 of the CPU path (one rounding against two); the filter shader's model within 2 (C3: 1 step
     at the texels' own precision, and one more for the blending's rounding). */
  expect(worstGL[2] + worstGL[3] == 0, "GL's sampling more than 1 off the CPU path", worstGL[2], worstGL[3]);
  expect(worstShader[3] == 0, "the filter shader's model more than 2 off the CPU path", worstShader[3], 0);
  printf("warp: %u taken (%u of any shape), %u invisible, %u alpha refused, %u not convex refused; %u pixels drawn, %u chunks, %u segments\n",
         taken, shapes, invisible, refusedAlpha, notConvex, pixels, chunksSeen, segmentsSeen);
  printf("worst per pixel 0/1/2/3+: GL's sampling %u %u %u %u; filter shader %u %u %u %u\n", worstGL[0], worstGL[1], worstGL[2],
         worstGL[3], worstShader[0], worstShader[1], worstShader[2], worstShader[3]);
  printf("test-warp: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
