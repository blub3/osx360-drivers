/*
 * test-cpu-draw: host test of xenos_cpu_draw.c (GPU plan step 4.3, r3b).
 *   (1) 1:1 drawings against libxenos' reference (xenos_2d_reference): exactly equal;
 *   (2) scaled rectangles with every filter, wrap mode, combiner set-up of CoreGraphics (and random ones), blending, alpha test,
 *       scissor and mask against a reference written here on its own, in doubles: at most 1 off per channel (the two compute the
 *       texture coordinate in different ways, which differ in the last bits; a value at half a step can round either way);
 *       at most one pixel in 100,000 may be 1 off (a fault that leaves everything 1 off must not pass); how many is printed;
 *   (3) polygons: every pixel centre inside is drawn once, none outside, no pixel twice;
 *   (4) every refusal.
 *   gcc -std=c99 -Wall -I XenosGLD/src -I libxenos -o test-cpu-draw XenosGLD/test/test-cpu-draw.c XenosGLD/src/xenos_cpu_draw.c libxenos/xenos_2d.c \
 *       libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c \
 *       XenosGPU/src/XenosCommandCheck.c -I XenosGPU/src -lm
 */
#include "xenos_cpu_draw.h"
#include "xenos_2d.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 96, H = 72, TW = 50, TH = 40, TR = 56 };
static uint32_t picture[W * H], expected[W * H], texels[3][TR * TH];
static unsigned checks, failures, offByOne, compared;
static uint32_t state = 5;
static uint32_t rnd(uint32_t limit) { state = state * 1664525u + 1013904223u; return (state >> 8) % limit; }
static double frnd(void) { return rnd(1u << 20) / (double)(1u << 20); }
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static void fillTexels(void) {
  for (int u = 0; u < 3; u++)
    for (int i = 0; i < TR * TH; i++) { const uint32_t a = rnd(4) ? 255 : rnd(256); texels[u][i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1); }
}

static void plain(XenosCpuState *s) {
  memset(s, 0, sizeof *s);
  s->colorMask = 15;
  for (int u = 0; u < XCD_UNITS; u++) {
    XenosCpuUnit *n = &s->unit[u];
    n->texture.pixels = texels[u]; n->texture.width = TW; n->texture.height = TH; n->texture.row = TR;
    n->texture.magFilter = n->texture.minFilter = XCD_NEAREST; n->texture.wrapS = n->texture.wrapT = XCD_CLAMP_TO_EDGE;
    n->mode = XCD_MODULATE; n->scaleRGB = n->scaleAlpha = 1;
  }
}

/* CoreGraphics' set A on unit 0; alpha source TEXTURE or CONSTANT. */
static void setA(XenosCpuUnit *n, uint32_t alphaSource) {
  n->mode = XCD_COMBINE; n->combineRGB = n->combineAlpha = XCD_MODULATE;
  n->sourceRGB[0] = n->sourceAlpha[0] = XCD_PREVIOUS; n->sourceRGB[1] = XCD_TEXTURE; n->sourceAlpha[1] = alphaSource;
  n->operandRGB[0] = n->operandRGB[1] = XCD_SRC_COLOR; n->operandAlpha[0] = n->operandAlpha[1] = XCD_SRC_ALPHA;
}

/* A rectangle (x0, y0)-(x1, y1) in window coordinates as a quad, the texture coordinates of unit u (s0, t0)-(s1, t1); t grows
   downwards, as CoreGraphics draws (y of the window grows upwards). */
static void rectangle(XenosCpuVertex v[4], double x0, double y0, double x1, double y1, double s0, double t0, double s1, double t1, const double color[4]) {
  const double xs[4] = {x0, x1, x1, x0}, ys[4] = {y1, y1, y0, y0}, ss[4] = {s0, s1, s1, s0}, ts[4] = {t0, t0, t1, t1};
  memset(v, 0, 4 * sizeof *v);
  for (int i = 0; i < 4; i++) {
    v[i].x = xs[i]; v[i].y = ys[i];
    for (int u = 0; u < XCD_UNITS; u++) { v[i].st[u][0] = ss[i] + u * 1.5; v[i].st[u][1] = ts[i] + u * 0.75; }
    for (int k = 0; k < 4; k++) v[i].color[k] = color[k];
  }
}

/* ---- the reference, written on its own ---- */
static double c01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void refTexel(const XenosCpuTexture *t, long x, long y, double o[4]) {
  if (x < 0 || y < 0 || x >= (long)t->width || y >= (long)t->height) { o[0] = o[1] = o[2] = o[3] = 0; return; }
  const uint32_t w = ((const uint32_t *)t->pixels)[y * t->row + x];
  o[0] = ((w >> 16) & 255) / 255.0; o[1] = ((w >> 8) & 255) / 255.0; o[2] = (w & 255) / 255.0; o[3] = (w >> 24) / 255.0;
}
static void refAxis(double c, unsigned size, unsigned wrap, int linear, long *i0, long *i1, double *f) {
  if (!linear) {
    if (wrap == XCD_CLAMP_TO_BORDER) { *i0 = (c < 0 || c >= size) ? -1 : (long)floor(c); }
    else { double d = c < 0 ? 0 : c; long i = (long)floor(d); *i0 = i > (long)size - 1 ? (long)size - 1 : i; }
    *i1 = *i0; *f = 0; return;
  }
  double d = c;
  if (wrap == XCD_CLAMP_TO_EDGE) { if (d < 0.5) d = 0.5; if (d > size - 0.5) d = size - 0.5; }
  if (wrap == XCD_CLAMP) { if (d < 0) d = 0; if (d > size) d = size; }
  d -= 0.5;
  *i0 = (long)floor(d); *i1 = *i0 + 1; *f = d - floor(d);
  if (wrap == XCD_CLAMP_TO_EDGE) { if (*i0 < 0) *i0 = 0; if (*i1 >= (long)size) *i1 = (long)size - 1; }
}
static void refSample(const XenosCpuTexture *t, double s, double tt, int linear, double o[4]) {
  long x0, x1, y0, y1; double a, b, p[4][4];
  refAxis(s, t->width, t->wrapS, linear, &x0, &x1, &a);
  refAxis(tt, t->height, t->wrapT, linear, &y0, &y1, &b);
  if (!linear) { if (x0 < 0 || y0 < 0) { o[0] = o[1] = o[2] = o[3] = 0; return; } refTexel(t, x0, y0, o); return; }
  refTexel(t, x0, y0, p[0]); refTexel(t, x1, y0, p[1]); refTexel(t, x0, y1, p[2]); refTexel(t, x1, y1, p[3]);
  for (int k = 0; k < 4; k++) o[k] = (1 - a) * (1 - b) * p[0][k] + a * (1 - b) * p[1][k] + (1 - a) * b * p[2][k] + a * b * p[3][k];
}
static double refArg(const double *c, unsigned operand, int k) {
  return operand == XCD_SRC_COLOR ? c[k] : operand == XCD_ONE_MINUS_SRC_COLOR ? 1 - c[k] : operand == XCD_SRC_ALPHA ? c[3] : 1 - c[3];
}
/* Draws a rectangle whose corners are not at pixel centres: a pixel is in it if its centre is. */
static void refRectangle(const XenosCpuState *s, double x0, double y0, double x1, double y1, const double st[XCD_UNITS][4], const double color[4]) {
  for (int py = 0; py < H; py++)
    for (int px = 0; px < W; px++) {
      const double cx = px + 0.5, cy = py + 0.5;
      if (cx < x0 || cx >= x1 || cy < y0 || cy >= y1) continue;
      if (s->scissor && (px < s->scissorX || px >= s->scissorX + s->scissorW || py < s->scissorY || py >= s->scissorY + s->scissorH)) continue;
      double frag[4], prev[4], tex[XCD_UNITS][4];
      for (int k = 0; k < 4; k++) frag[k] = prev[k] = c01(color[k]);
      for (int u = 0; u < XCD_UNITS; u++) {
        const XenosCpuUnit *n = &s->unit[u];
        if (!n->enabled) continue;
        /* s at the centre, t from the top edge of the rectangle */
        const double fs = (cx - x0) / (x1 - x0), ft = (y1 - cy) / (y1 - y0);
        const double ss = st[u][0] + fs * (st[u][2] - st[u][0]), tt = st[u][1] + ft * (st[u][3] - st[u][1]);
        const double scaleX = fabs((st[u][2] - st[u][0]) / (x1 - x0)), scaleY = fabs((st[u][3] - st[u][1]) / (y1 - y0));
        const double rho = scaleX > scaleY ? scaleX : scaleY;
        const int minify = rho > 0 && log2(rho) + n->lodBias > 0;
        refSample(&n->texture, ss, tt, (minify ? n->texture.minFilter : n->texture.magFilter) == XCD_LINEAR, tex[u]);
      }
      for (int u = 0; u < XCD_UNITS; u++) {
        const XenosCpuUnit *n = &s->unit[u];
        double next[4];
        if (!n->enabled) continue;
        if (n->mode == XCD_REPLACE) for (int k = 0; k < 4; k++) next[k] = tex[u][k];
        else if (n->mode == XCD_MODULATE) for (int k = 0; k < 4; k++) next[k] = prev[k] * tex[u][k];
        else for (int k = 0; k < 4; k++) {
          const int alpha = k == 3;
          const unsigned op = alpha ? n->combineAlpha : n->combineRGB;
          double a[3] = {0, 0, 0};
          const int used = op == XCD_REPLACE ? 1 : op == XCD_INTERPOLATE ? 3 : 2;
          for (int j = 0; j < used; j++) {
            const unsigned src = alpha ? n->sourceAlpha[j] : n->sourceRGB[j];
            const double *c = src == XCD_TEXTURE ? tex[u] : src == XCD_CONSTANT ? n->constant : src == XCD_PRIMARY ? frag : src == XCD_PREVIOUS ? prev : tex[src - XCD_TEXTURE0];
            a[j] = refArg(c, alpha ? n->operandAlpha[j] : n->operandRGB[j], k);
          }
          const double r = op == XCD_REPLACE ? a[0] : op == XCD_MODULATE ? a[0] * a[1] : op == XCD_ADD ? a[0] + a[1] : op == XCD_ADD_SIGNED ? a[0] + a[1] - 0.5 :
                           op == XCD_SUBTRACT ? a[0] - a[1] : a[0] * a[2] + a[1] * (1 - a[2]);
          next[k] = c01((alpha ? n->scaleAlpha : n->scaleRGB) * r);
        }
        memcpy(prev, next, sizeof prev);
      }
      if (s->alphaTest) {
        const long a = lround(c01(prev[3]) * 255), r = lround(c01(s->alphaRef) * 255);    /* at 8 bits, as GLRendererFloat (r3c) */
        const unsigned f = s->alphaFunc;
        const int pass = f == XCD_NEVER ? 0 : f == XCD_LESS ? a < r : f == XCD_EQUAL ? a == r : f == XCD_LEQUAL ? a <= r : f == XCD_GREATER ? a > r : f == XCD_NOTEQUAL ? a != r : f == XCD_GEQUAL ? a >= r : 1;
        if (!pass) continue;
      }
      uint32_t *p = &expected[(H - 1 - py) * W + px], old = *p, out = 0;
      const unsigned shifts[4] = {16, 8, 0, 24}, bits[4] = {8, 4, 2, 1};
      for (int k = 0; k < 4; k++) {
        const double d = ((old >> shifts[k]) & 255) / 255.0, sa = prev[3];
        double v = prev[k];
        if (s->blend) {
          const unsigned sf = k == 3 ? s->srcAlpha : s->srcRGB, df = k == 3 ? s->dstAlpha : s->dstRGB;
          const double fs = sf == XCD_ZERO ? 0 : sf == XCD_ONE ? 1 : sf == XCD_SRC_ALPHA ? sa : 1 - sa;
          const double fd = df == XCD_ZERO ? 0 : df == XCD_ONE ? 1 : df == XCD_SRC_ALPHA ? sa : 1 - sa;
          v = prev[k] * fs + d * fd;
        }
        const unsigned c = (unsigned)floor(c01(v) * 255 + 0.5);
        out |= ((s->colorMask & bits[k]) ? c : ((old >> shifts[k]) & 255)) << shifts[k];
      }
      *p = out;
    }
}

/* (1) 1:1 drawings against xenos_2d_reference. */
static void againstLibxenos(unsigned rounds) {
  for (unsigned n = 0; n < rounds; n++) {
    XenosCpuState s;
    XenosCpuVertex v[4];
    Xenos2DOp op;
    const int copy = rnd(2), x = (int)rnd(W - 10), y = (int)rnd(H - 10), w = 1 + (int)rnd((uint32_t)(W - x)), h = 1 + (int)rnd((uint32_t)(H - y));
    const int sx = (int)rnd(TW), sy = (int)rnd(TH), cw = w < TW - sx ? w : TW - sx, ch = h < TH - sy ? h : TH - sy;
    const unsigned mode = rnd(3), fade = rnd(3) ? 0 : rnd(256);
    const uint32_t color = rnd(1u << 24) | rnd(256) << 24;
    for (int i = 0; i < W * H; i++) picture[i] = expected[i] = rnd(1u << 31) * 2 + rnd(2);
    plain(&s);
    memset(&op, 0, sizeof op);
    op.mode = (Xenos2DMode)mode;
    double c[4] = {(color >> 16 & 255) / 255.0, (color >> 8 & 255) / 255.0, (color & 255) / 255.0, (color >> 24) / 255.0};
    if (copy) {
      if (mode == XENOS_2D_STRAIGHT) continue;            /* copies are opaque or premultiplied (xenos_2d) */
      op.kind = XENOS_2D_COPY; op.fade = fade;
      s.unit[0].enabled = 1;
      if (rnd(2)) setA(&s.unit[0], XCD_TEXTURE);
      c[0] = c[1] = c[2] = c[3] = (255 - fade) / 255.0;
    } else {
      op.kind = XENOS_2D_FILL; op.color = color;
    }
    if (mode != XENOS_2D_REPLACE) {
      s.blend = 1; s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA; s.srcAlpha = XCD_ONE;
      s.srcRGB = mode == XENOS_2D_STRAIGHT ? XCD_SRC_ALPHA : XCD_ONE;
    }
    const int ww = copy ? cw : w, hh = copy ? ch : h;
    rectangle(v, x, H - y - hh, x + ww, H - y, sx, sy, sx + ww, sy + hh, c);
    xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
    for (int yy = 0; yy < hh; yy++)
      for (int xx = 0; xx < ww; xx++) {
        uint32_t *e = &expected[(y + yy) * W + x + xx];
        *e = xenos_2d_reference(&op, copy ? texels[0][(sy + yy) * TR + sx + xx] : 0, *e);
      }
    int same = 1;
    for (int i = 0; i < W * H; i++) if (picture[i] != expected[i]) { same = 0; if (failures < 5) printf("  1:1 round %u pixel %d: 0x%08x, libxenos 0x%08x (copy %d mode %u fade %u)\n", n, i, picture[i], expected[i], copy, mode, fade); break; }
    expect(same, "1:1 against libxenos", (long)n, 0);
  }
}

/* (2) scaled rectangles against the own reference. */
static void againstReference(unsigned rounds) {
  static const uint32_t filters[2] = {XCD_NEAREST, XCD_LINEAR}, wraps[3] = {XCD_CLAMP, XCD_CLAMP_TO_EDGE, XCD_CLAMP_TO_BORDER};
  static const uint32_t factors[4] = {XCD_ZERO, XCD_ONE, XCD_SRC_ALPHA, XCD_ONE_MINUS_SRC_ALPHA};
  for (unsigned n = 0; n < rounds; n++) {
    XenosCpuState s;
    XenosCpuVertex v[4];
    double color[4], st[XCD_UNITS][4];
    /* corners that are never at a pixel centre */
    const double x0 = rnd(W) - 8 + 0.125 + 0.25 * rnd(3), y0 = rnd(H) - 8 + 0.125 + 0.25 * rnd(3), x1 = x0 + 1 + rnd(60) + 0.25 * rnd(3), y1 = y0 + 1 + rnd(50) + 0.25 * rnd(3);
    const unsigned setup = rnd(7);
    for (int i = 0; i < W * H; i++) picture[i] = expected[i] = rnd(1u << 31) * 2 + rnd(2);
    plain(&s);
    for (int k = 0; k < 4; k++) color[k] = rnd(256) / 255.0;
    for (int u = 0; u < XCD_UNITS; u++) {
      XenosCpuUnit *nu = &s.unit[u];
      nu->texture.magFilter = filters[rnd(2)]; nu->texture.minFilter = filters[rnd(2)];
      nu->texture.wrapS = wraps[rnd(3)]; nu->texture.wrapT = wraps[rnd(3)];
      nu->lodBias = (double)((int)rnd(9) - 4) / 4;
      for (int k = 0; k < 4; k++) nu->constant[k] = rnd(256) / 255.0;
      const double scale = rnd(4) ? 1 : 0.25 + rnd(16) / 4.0;
      st[u][0] = -4 + rnd(TW + 8) + frnd(); st[u][1] = -4 + rnd(TH + 8) + frnd();
      st[u][2] = st[u][0] + (x1 - x0) * scale * (rnd(5) ? 1 : -1); st[u][3] = st[u][1] + (y1 - y0) * scale;
    }
    switch (setup) {                                     /* CoreGraphics' four, and plain MODULATE */
      case 0: s.unit[0].enabled = 1; setA(&s.unit[0], rnd(2) ? XCD_TEXTURE : XCD_CONSTANT); break;
      case 1: s.unit[0].enabled = s.unit[1].enabled = 1; s.unit[1].mode = XCD_COMBINE; s.unit[1].combineRGB = s.unit[1].combineAlpha = XCD_MODULATE;
              for (int j = 0; j < 2; j++) { s.unit[1].sourceRGB[j] = s.unit[1].sourceAlpha[j] = XCD_CONSTANT; }
              s.unit[1].operandRGB[0] = XCD_SRC_COLOR; s.unit[1].operandRGB[1] = XCD_SRC_ALPHA; s.unit[1].operandAlpha[0] = s.unit[1].operandAlpha[1] = XCD_SRC_ALPHA; break;
      case 2: s.unit[0].enabled = s.unit[1].enabled = s.unit[2].enabled = 1; setA(&s.unit[0], XCD_TEXTURE);
              s.unit[1].mode = XCD_COMBINE; s.unit[1].combineRGB = XCD_SUBTRACT; s.unit[1].combineAlpha = XCD_REPLACE;
              s.unit[1].sourceRGB[0] = XCD_TEXTURE; s.unit[1].sourceRGB[1] = XCD_PREVIOUS; s.unit[1].sourceAlpha[0] = XCD_PREVIOUS;
              s.unit[1].operandRGB[0] = s.unit[1].operandRGB[1] = XCD_SRC_COLOR; s.unit[1].operandAlpha[0] = XCD_SRC_ALPHA;
              s.unit[2].mode = XCD_COMBINE; s.unit[2].combineRGB = s.unit[2].combineAlpha = XCD_MODULATE;
              s.unit[2].sourceRGB[0] = s.unit[2].sourceAlpha[0] = XCD_PREVIOUS; s.unit[2].sourceRGB[1] = s.unit[2].sourceAlpha[1] = XCD_PRIMARY;
              s.unit[2].operandRGB[0] = s.unit[2].operandRGB[1] = XCD_SRC_COLOR; s.unit[2].operandAlpha[0] = s.unit[2].operandAlpha[1] = XCD_SRC_ALPHA; break;
      case 3: s.unit[0].enabled = 1; color[0] = color[1] = color[2] = 0; break;                   /* the shadows' plain MODULATE */
      case 5: {                                          /* any combiner set-up of the kinds the path takes */
        static const uint32_t ops[6] = {XCD_REPLACE, XCD_MODULATE, XCD_ADD, XCD_ADD_SIGNED, XCD_SUBTRACT, XCD_INTERPOLATE};
        static const uint32_t sources[5] = {XCD_TEXTURE, XCD_CONSTANT, XCD_PRIMARY, XCD_PREVIOUS, XCD_TEXTURE0};
        static const uint32_t rgbOps[4] = {XCD_SRC_COLOR, XCD_ONE_MINUS_SRC_COLOR, XCD_SRC_ALPHA, XCD_ONE_MINUS_SRC_ALPHA};
        for (int u = 0; u < 2; u++) {
          XenosCpuUnit *nu = &s.unit[u];
          nu->enabled = 1; nu->mode = XCD_COMBINE; nu->combineRGB = ops[rnd(6)]; nu->combineAlpha = ops[rnd(6)];
          nu->scaleRGB = 1 << rnd(3); nu->scaleAlpha = 1 << rnd(3);
          for (int j = 0; j < 3; j++) {
            nu->sourceRGB[j] = sources[rnd(5)]; nu->sourceAlpha[j] = sources[rnd(5)];
            nu->operandRGB[j] = rgbOps[rnd(4)]; nu->operandAlpha[j] = rgbOps[2 + rnd(2)];
          }
        }
        break;
      }
      case 6: s.unit[0].enabled = 1; s.unit[0].mode = XCD_REPLACE; if (rnd(2)) { s.unit[1].enabled = 1; s.unit[1].mode = XCD_MODULATE; } break;
      default: break;                                    /* no texture: a fill */
    }
    if (rnd(3)) { s.blend = 1; s.srcRGB = factors[rnd(4)]; s.dstRGB = factors[rnd(4)]; s.srcAlpha = factors[rnd(4)]; s.dstAlpha = factors[rnd(4)]; }
    if (rnd(4) == 0) { s.alphaTest = 1; s.alphaFunc = XCD_NEVER + rnd(8); s.alphaRef = rnd(256) / 255.0; }
    if (rnd(3) == 0) { s.scissor = 1; s.scissorX = (int)rnd(W); s.scissorY = (int)rnd(H); s.scissorW = (int)rnd(W); s.scissorH = (int)rnd(H); }
    if (rnd(5) == 0) s.colorMask = rnd(16);
    rectangle(v, x0, y0, x1, y1, 0, 0, 0, 0, color);
    for (int i = 0; i < 4; i++)
      for (int u = 0; u < XCD_UNITS; u++) {
        v[i].st[u][0] = (i == 0 || i == 3) ? st[u][0] : st[u][2];
        v[i].st[u][1] = i < 2 ? st[u][1] : st[u][3];
      }
    xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
    refRectangle(&s, x0, y0, x1, y1, st, color);
    int differ = 0, worst = 0, first = -1;
    for (int i = 0; i < W * H; i++)
      if (picture[i] != expected[i]) {
        differ++;
        offByOne++;
        if (first < 0) first = i;
        for (int sh = 0; sh < 32; sh += 8) { int d = abs((int)(picture[i] >> sh & 255) - (int)(expected[i] >> sh & 255)); if (d > worst) worst = d; }
      }
    if (worst > 1 && failures < 6) printf("  scaled round %u set-up %u: %d pixels differ, worst %d, first %d: 0x%08x against 0x%08x\n", n, setup, differ, worst, first, picture[first], expected[first]);
    expect(worst <= 1, "a scaled rectangle against the reference", (long)n, worst);
    compared += W * H;
  }
}

/* (3) polygons: once inside, never outside. */
static void coverage(unsigned rounds) {
  for (unsigned n = 0; n < rounds; n++) {
    XenosCpuState s;
    XenosCpuVertex v[12];
    const unsigned count = 3 + rnd(8);
    const double cx = rnd(W) + frnd(), cy = rnd(H) + frnd(), r = 2 + rnd(60) + frnd(), turn = frnd() * 6.2831853;   /* also over the edges */
    const double color[4] = {0.5, 0.25, 0.75, 0.5};
    plain(&s);
    s.blend = 1; s.srcRGB = s.srcAlpha = XCD_SRC_ALPHA; s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA;    /* twice drawn is seen */
    memset(v, 0, sizeof v);
    for (unsigned i = 0; i < count; i++) {
      const double angle = turn + (rnd(2) ? 1 : -1) * 0 + 6.2831853 * i / count;
      v[i].x = cx + r * cos(angle); v[i].y = cy + r * sin(angle);
      for (int k = 0; k < 4; k++) v[i].color[k] = color[k];
    }
    if (rnd(2)) for (unsigned i = 0; i < count / 2; i++) { XenosCpuVertex t = v[i]; v[i] = v[count - 1 - i]; v[count - 1 - i] = t; }   /* the other way round */
    for (int i = 0; i < W * H; i++) picture[i] = 0xff000000u;
    const uint32_t written = xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, count, 0);
    unsigned inside = 0, wrongInside = 0, wrongOutside = 0;
    /* drawn once over opaque black: colour times alpha 0.5, alpha 0.5 * 0.5 + 1 * 0.5, each rounded once */
    const uint32_t once = (uint32_t)floor(0.75 * 255 + 0.5) << 24 | (uint32_t)floor(0.25 * 255 + 0.5) << 16 | (uint32_t)floor(0.125 * 255 + 0.5) << 8 | (uint32_t)floor(0.375 * 255 + 0.5);
    for (int py = 0; py < H; py++)
      for (int px = 0; px < W; px++) {
        const double x = px + 0.5, y = py + 0.5;
        int in = 1;
        double sign = 0;
        for (unsigned i = 0; i < count; i++) {
          const XenosCpuVertex *a = &v[i], *b = &v[(i + 1) % count];
          const double e = (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
          if (sign == 0) sign = e > 0 ? 1 : -1;
          if (e * sign <= 0) in = 0;
        }
        const uint32_t p = picture[(H - 1 - py) * W + px];
        if (in) { inside++; wrongInside += p != once; }
        else if (p != 0xff000000u) wrongOutside++;
      }
    expect(written == inside, "every pixel inside once", (long)written, (long)inside);
    expect(wrongInside == 0 && wrongOutside == 0, "inside drawn once, outside untouched", (long)wrongInside, (long)wrongOutside);
  }
}

/* Cases that random values hardly meet: alpha exactly at the reference, references outside 0 to 1, colours above 1, texels
   exactly at the border, degenerate polygons. */
static void edges(void) {
  XenosCpuState s;
  XenosCpuVertex v[4];
  static const uint32_t funcs[8] = {XCD_NEVER, XCD_LESS, XCD_EQUAL, XCD_LEQUAL, XCD_GREATER, XCD_NOTEQUAL, XCD_GEQUAL, XCD_ALWAYS};
  static const int passes[3][8] = {{0, 0, 1, 1, 0, 0, 1, 1}, {0, 1, 0, 1, 0, 1, 0, 1}, {0, 0, 0, 0, 1, 1, 1, 1}};  /* alpha = ref (at 8 bits), below, above */
  for (int f = 0; f < 8; f++)
    for (int rel = 0; rel < 3; rel++) {
      const double ref = 100 / 255.0, alpha = rel == 0 ? 100.3 / 255 : rel == 1 ? 99 / 255.0 : 101 / 255.0, c[4] = {1, 1, 1, alpha};   /* 100.3: equal at 8 bits */
      plain(&s);
      s.alphaTest = 1; s.alphaFunc = funcs[f]; s.alphaRef = ref;
      rectangle(v, 2, 2, 6, 6, 0, 0, 4, 4, c);
      for (int k = 0; k < W * H; k++) picture[k] = 0;
      expect((xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3) != 0) == passes[rel][f], "the alpha test", f, rel);
    }
  for (int high = 0; high < 2; high++) {           /* a reference outside 0 to 1 is clamped */
    const double c[4] = {1, 1, 1, high ? 1 : 0};
    plain(&s);
    s.alphaTest = 1; s.alphaFunc = high ? XCD_LESS : XCD_GREATER; s.alphaRef = high ? 1.5 : -0.5;
    rectangle(v, 2, 2, 6, 6, 0, 0, 4, 4, c);
    expect(xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3) == 0, "a reference outside 0 to 1", high, 0);
    s.alphaFunc = high ? XCD_LEQUAL : XCD_GEQUAL;
    expect(xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3) == 16, "a reference outside 0 to 1, equal", high, 0);
  }
  {                                                /* colours above 1 and below 0 are clamped */
    const double c[4] = {1.5, -0.5, 0.5, 2};
    plain(&s);
    rectangle(v, 2, 2, 6, 6, 0, 0, 4, 4, c);
    for (int k = 0; k < W * H; k++) picture[k] = 0;
    xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
    expect(picture[(H - 1 - 3) * W + 3] == 0xffff0080u, "colours clamped", (long)picture[(H - 1 - 3) * W + 3], 0);
  }
  {                                                /* a colour above 1 is clamped before it multiplies the texture */
    const double c[4] = {1.5, 1.5, 1.5, 1.5};
    plain(&s);
    s.unit[0].enabled = 1;
    rectangle(v, 2, 2, 3, 3, 0, 0, 1, 1, c);
    for (int k = 0; k < W * H; k++) picture[k] = 0;
    xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
    expect(picture[(H - 1 - 2) * W + 2] == texels[0][0], "a clamped colour times the texture", (long)picture[(H - 1 - 2) * W + 2], (long)texels[0][0]);
    s.flat = 1;
    for (int k = 0; k < W * H; k++) picture[k] = 0;
    xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
    expect(picture[(H - 1 - 2) * W + 2] == texels[0][0], "a clamped flat colour times the texture", (long)picture[(H - 1 - 2) * W + 2], (long)texels[0][0]);
  }
  {                                                /* nearest texels exactly at the borders of the texture */
    const double c[4] = {1, 1, 1, 1};
    static const uint32_t wraps[3] = {XCD_CLAMP, XCD_CLAMP_TO_EDGE, XCD_CLAMP_TO_BORDER};
    for (int w = 0; w < 3; w++) {
      plain(&s);
      s.unit[0].enabled = 1; s.unit[0].mode = XCD_REPLACE; s.unit[0].texture.wrapS = s.unit[0].texture.wrapT = wraps[w];
      /* one pixel whose centre maps to s = TW exactly, t = TH exactly */
      rectangle(v, 10, 10, 11, 11, TW - 0.5, TH - 0.5, TW + 0.5, TH + 0.5, c);
      for (int k = 0; k < W * H; k++) picture[k] = 0x12345678u;
      xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3);
      const uint32_t want = w == 2 ? 0 : texels[0][(TH - 1) * TR + TW - 1];
      expect(picture[(H - 1 - 10) * W + 10] == want, "a texel exactly at the border", w, (long)picture[(H - 1 - 10) * W + 10]);
    }
  }
  {                                                /* degenerate polygons draw nothing */
    const double c[4] = {1, 1, 1, 1};
    plain(&s);
    rectangle(v, 2, 2, 2, 9, 0, 0, 0, 0, c);
    expect(xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 3) == 0, "a polygon without area", 0, 0);
  }
}

static void rgb8(void) {
  static const uint32_t pixels[6] = {0x00402010u, 0xc0c06030u, 0xdeadbeefu, 0x20a05020u, 0x40102040u, 0xdeadbeefu};
  static const struct { uint32_t mode, filter; double s, t; uint32_t want; } cases[] = {
    { XCD_REPLACE, XCD_NEAREST, 0.5, 1.5, 0x80a05020u },       /* padded second row, preserve fragment alpha */
    { XCD_MODULATE, XCD_NEAREST, 0.5, 0.5, 0x80402010u },      /* stored high byte is zero */
    { XCD_COMBINE, XCD_LINEAR, 1.0, 0.5, 0x80804020u },        /* blend between two texels */
    { XCD_COMBINE, XCD_LINEAR, 0.25, 0.5, 0x8030180cu },       /* 3/4 texel and 1/4 border colour */
    { XCD_COMBINE, XCD_NEAREST, -0.5, 0.5, 0x80000000u }       /* only border colour */
  };
  const double color[4] = {1, 1, 1, 0.5};
  XenosCpuState s;
  XenosCpuVertex v[4];
  uint32_t pixel = 0;
  const XenosCpuTarget target = {&pixel, 1, 1};
  plain(&s);
  s.unit[0].enabled = 1;
  XenosCpuTexture *texture = &s.unit[0].texture;
  texture->pixels = pixels;
  texture->width = texture->height = 2;
  texture->row = 3;
  texture->wrapS = texture->wrapT = XCD_CLAMP_TO_BORDER;
  texture->format = XCD_TEX_RGB;
  setA(&s.unit[0], XCD_TEXTURE);
  for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    s.unit[0].mode = cases[i].mode;
    texture->magFilter = texture->minFilter = cases[i].filter;
    rectangle(v, 0, 0, 1, 1, cases[i].s, cases[i].t, cases[i].s, cases[i].t, color);
    const uint32_t written = xenos_cpu_draw(&target, &s, v, 4, 3);
    expect(written == 1 && pixel == cases[i].want, "RGB8 texture colour and alpha", (long)pixel, (long)cases[i].want);
  }
  texture->format = XCD_TEX_RGBA;
  s.unit[0].mode = XCD_REPLACE;
  rectangle(v, 0, 0, 1, 1, 0.5, 1.5, 0.5, 1.5, color);
  const uint32_t written = xenos_cpu_draw(&target, &s, v, 4, 3);
  expect(written == 1 && pixel == pixels[3], "RGBA8 REPLACE still uses texture alpha", (long)pixel, (long)pixels[3]);
}

static void alphaTexture(void) {
  static const uint8_t pixels[10] = {64, 192, 252, 253, 254, 128, 255, 252, 253, 254};
  static const struct { uint32_t mode, filter; double s, t; uint32_t want; } cases[] = {
    { XCD_REPLACE, XCD_NEAREST, 1.5, 1.5, 0xff204080u },       /* second row with padding */
    { XCD_MODULATE, XCD_NEAREST, 1.5, 0.5, 0x60204080u },      /* multiply alpha, preserve RGB */
    { XCD_COMBINE, XCD_LINEAR, 1.0, 0.5, 0x40000000u },        /* texture source has zero RGB */
    { XCD_COMBINE, XCD_LINEAR, 0.25, 0.5, 0x18000000u },       /* filter with zero-alpha border */
    { XCD_REPLACE, XCD_NEAREST, -0.5, 0.5, 0x00204080u }       /* only border colour */
  };
  const double color[4] = {32 / 255.0, 64 / 255.0, 128 / 255.0, 0.5};
  const double black[4] = {0, 0, 0, 1};
  XenosCpuState s;
  XenosCpuVertex v[4];
  uint32_t pixel = 0;
  const XenosCpuTarget target = {&pixel, 1, 1};
  plain(&s);
  s.unit[0].enabled = 1;
  XenosCpuTexture *texture = &s.unit[0].texture;
  texture->pixels = pixels;
  texture->width = texture->height = 2;
  texture->row = 5;
  texture->wrapS = texture->wrapT = XCD_CLAMP_TO_BORDER;
  texture->format = XCD_TEX_ALPHA;
  setA(&s.unit[0], XCD_TEXTURE);
  for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    s.unit[0].mode = cases[i].mode;
    texture->magFilter = texture->minFilter = cases[i].filter;
    rectangle(v, 0, 0, 1, 1, cases[i].s, cases[i].t, cases[i].s, cases[i].t, color);
    const uint32_t written = xenos_cpu_draw(&target, &s, v, 4, 3);
    expect(written == 1 && pixel == cases[i].want, "alpha texture colour and alpha", (long)pixel, (long)cases[i].want);
  }
  s.unit[0].mode = XCD_MODULATE;
  s.blend = 1;
  s.srcRGB = s.srcAlpha = XCD_ONE;
  s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA;
  pixel = 0xffc08040u;
  rectangle(v, 0, 0, 1, 1, 0.5, 1.5, 0.5, 1.5, black);
  const uint32_t written = xenos_cpu_draw(&target, &s, v, 4, 3);
  expect(written == 1 && pixel == 0xff604020u, "alpha texture shadow blended over the destination", (long)pixel, 0xff604020u);
}

static void refusals(void) {
  XenosCpuState s;
  XenosCpuVertex v[4];
  const double c[4] = {1, 1, 1, 1};
  rectangle(v, 1, 1, 9, 9, 0, 0, 8, 8, c);
  struct { int which; XenosCpuReason want; } cases[] = {{0, XCD_COUNT}, {1, XCD_COUNT}, {2, XCD_MODE}, {3, XCD_MODE}, {4, XCD_SOURCE}, {5, XCD_OPERAND}, {6, XCD_OPERAND},
    {7, XCD_FACTOR}, {8, XCD_FILTER}, {9, XCD_WRAP}, {10, XCD_BAD_TEXTURE}, {11, XCD_BAD_TEXTURE}, {12, XCD_FUNCTION}, {13, XCD_SOURCE}, {14, XCD_MODE},
    {15, XCD_BAD_TEXTURE}, {16, XCD_BAD_TEXTURE}};
  for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
    plain(&s);
    s.unit[0].enabled = 1;
    setA(&s.unit[0], XCD_TEXTURE);
    uint32_t count = 4;
    switch (cases[i].which) {
      case 0: count = 2; break;
      case 1: count = XCD_MAX_VERTICES + 1; break;
      case 2: s.unit[0].mode = 0x2101; break;            /* DECAL */
      case 3: s.unit[0].combineRGB = 0x86ae; break;      /* DOT3 */
      case 4: s.unit[0].sourceRGB[1] = XCD_TEXTURE0 + 2; break;   /* unit 2 is off */
      case 5: s.unit[0].operandAlpha[1] = XCD_SRC_COLOR; break;
      case 6: s.unit[0].operandRGB[0] = 7; break;
      case 7: s.blend = 1; s.srcRGB = 0x306; break;      /* DST_COLOR */
      case 8: s.unit[0].texture.minFilter = 0x2700; break;
      case 9: s.unit[0].texture.wrapS = 0x2901; break;   /* REPEAT is not allowed for rectangles */
      case 10: s.unit[0].texture.pixels = NULL; break;
      case 11: s.unit[0].texture.row = TW - 1; break;
      case 12: s.alphaTest = 1; s.alphaFunc = 0x208; break;
      case 13: s.unit[0].sourceAlpha[0] = 0x1234; break;
      case 14: s.unit[0].scaleRGB = 3; break;
      case 15: s.unit[0].texture.width = 16385; s.unit[0].texture.row = 16385; break;
      case 16: s.unit[0].texture.format = (XenosCpuTextureFormat)3; break;
    }
    for (int k = 0; k < W * H; k++) picture[k] = 7;
    expect(xenos_cpu_check(&s, count) == cases[i].want, xenos_cpu_name(xenos_cpu_check(&s, count)), cases[i].which, cases[i].want);
    expect(xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, count, 0) == 0 && picture[W * 5 + 5] == 7, "a refused drawing drew", cases[i].which, 0);
  }
  plain(&s);
  expect(xenos_cpu_check(&s, 4) == XCD_OK && xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 4) == 0, "a provoking vertex past the end", 0, 0);
  for (int r = 0; r < XCD_REASONS; r++) expect(xenos_cpu_name((XenosCpuReason)r)[0] != '?', "a reason without a name", r, 0);
  /* flat shading: the colour of the provoking vertex */
  plain(&s);
  s.flat = 1;
  for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) v[i].color[k] = i == 2 ? 1.0 : 0.0;
  for (int k = 0; k < W * H; k++) picture[k] = 0;
  xenos_cpu_draw(&(XenosCpuTarget){picture, W, H}, &s, v, 4, 2);
  expect(picture[(H - 1 - 4) * W + 4] == 0xffffffffu, "flat shading", (long)picture[(H - 1 - 4) * W + 4], 0);
}

int main(int argc, char **argv) {
  const unsigned rounds = argc > 1 ? (unsigned)atoi(argv[1]) : 3000;
  fillTexels();
  xenos_2d_allow_fade = 1;
  refusals();
  edges();
  rgb8();
  alphaTexture();
  againstLibxenos(rounds);
  againstReference(rounds);
  coverage(rounds);
  printf("scaled: %u of %u pixels 1 off from the own reference\n", offByOne, compared);
  expect((unsigned long long)offByOne * 100000ull <= compared, "too many pixels 1 off", (long)offByOne, (long)compared);
  printf("test-cpu-draw: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
