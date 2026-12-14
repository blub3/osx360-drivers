/*
 * test-compose: host test of xenos_compose.c (GPU plan step 4.3, g1c). Random updates as the compositor draws them, seen
 * twice: as GL would draw them (an own pixel loop in doubles that knows only vertices and state) and as the layers that
 * xenos_compose says (with libxenos' own CPU reference). Then every kind of drawing that must be refused, with its reason.
 *   gcc -std=c99 -Wall -I XenosGLD/src -I libxenos -o test-compose XenosGLD/test/test-compose.c XenosGLD/src/xenos_compose.c \
 *       libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c \
 *       libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm  (with -I XenosGPU/src)
 */
#include "xenos_compose.h"
#include "xenos_compose_op.h"
#include "xenos_2d.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 90, H = 60, TW = 70, TH = 50, ROW = 75, QUADS = 6 };
static uint32_t texels[ROW * TH], gl[W * H], mine[W * H];
static uint8_t edge[W * H];              /* C2: a nearest sample within 1e-4 of a texel edge: float rounding picks the side */
static unsigned checks, failures;
static uint32_t state32 = 77;
static unsigned compared;
static int gFilter;                     /* C3: xenos_compose_shader_filter in this part of the test */

static uint32_t rnd(uint32_t limit) {
  state32 = state32 * 1664525u + 1013904223u;
  return (state32 >> 8) % limit;
}

static void expect(int ok, const char *what, unsigned a, unsigned b) {
  checks++;
  if (!ok) {
    if (failures++ < 15) printf("FAIL: %s (%u, %u)\n", what, a, b);
  }
}

typedef struct { uint32_t slot; XenosGLDVertex v[4]; XenosGLDState s; XenosGLDTexture t; int textured; } Draw;
static const uint32_t kSetA[XGS_S_ENV_WORDS] = { 0x85700000, 0x21002100, 0x85781702, 0x85768578, 0x17028576, 0x03000300, 0x03020302,
                                                 0x03020302, 0x3f800000, 0x3f800000 };

static void plainState(XenosGLDState *s) {
  memset(s, 0, sizeof *s);
  s->colorMask = 15;
  s->shade = 0x1d01;
  s->polygonFront = s->polygonBack = 0x1b02;
  s->srcRGB = s->srcA = 1;
  s->dstRGB = s->dstA = 0x303;
  s->env[0] = 0x21000000;
}

/* A random drawing that must be accepted. */
static void makeDraw(Draw *d) {
  const int w = 1 + (int)rnd(45), h = 1 + (int)rnd(35), x = (int)rnd(W + 20) - 10, y = (int)rnd(H + 20) - 10, flip = (int)rnd(2);
  const int kind = (int)rnd(4);
  int x0, x1, y0, y1, i, s, t;
  memset(d, 0, sizeof *d);
  plainState(&d->s);
  d->slot = rnd(3) == 0 ? XC_SLOT_POLYGON : rnd(2) ? XC_SLOT_QUADS : XC_SLOT_POINTERS;
  d->textured = kind != 0;
  x0 = x; x1 = x + w; y0 = y; y1 = y + h;
  s = (int)rnd(20); t = (int)rnd(12);
  if (d->textured) {                     /* the whole visible part must lie in the texture */
    if (w + s > TW) s = TW - w < 0 ? 0 : TW - w;
    if (h + t > TH) t = TH - h < 0 ? 0 : TH - h;
    d->s.targets[0] = 4;
    d->t.internal = 0x8058; d->t.format = 0x80e1; d->t.type = 0x8367; d->t.picture = 0x1000; d->t.name = 3;
    d->t.width = TW; d->t.height = TH; d->t.row = ROW;
    if (rnd(2)) memcpy(d->s.env, kSetA, sizeof kSetA);
  }
  for (i = 0; i < 4; i++) {
    const int cx = i == 0 || i == 3 ? x0 : x1, cy = i < 2 ? (flip ? y1 : y0) : (flip ? y0 : y1);
    const float jitter = ((int)rnd(5) - 2) * 0.001f;
    d->v[i].x = (float)cx + jitter;
    d->v[i].y = (float)(H - cy) + jitter;
    d->v[i].w = 1;
    d->v[i].s = (float)(s + cx - x0);
    d->v[i].t = (float)(t + cy - y0);
  }
  if (d->textured) {
    const uint32_t alpha = rnd(3) ? 255 : rnd(256);
    for (i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d->v[i].color[k] = alpha / 255.0f;
    d->s.blendOn = rnd(3) != 0;
  } else {
    uint32_t c[4];
    for (int k = 0; k < 4; k++) c[k] = rnd(256);
    d->s.blendOn = rnd(3) != 0;
    if (d->s.blendOn) { if (rnd(2)) d->s.srcRGB = d->s.srcA = 0x302; else for (int k = 0; k < 3; k++) c[k] = c[k] * c[3] / 255; }
    for (i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d->v[i].color[k] = c[k] / 255.0f;
  }
  if (rnd(3) == 0) {
    d->s.scissorOn = 1;
    d->s.scissorX = rnd(W); d->s.scissorY = rnd(H); d->s.scissorW = rnd(W); d->s.scissorH = rnd(H);
  }
}

/* GL 2.0's wrap of a nearest texel index (section 3.8.8): REPEAT, MIRRORED_REPEAT, else clamped to the edge. */
static int glWrap(int i, int size, uint32_t wrap) {
  if (wrap == 0x2901) return ((i % size) + size) % size;
  if (wrap == 0x8370) {
    const int m = ((i % (2 * size)) + 2 * size) % (2 * size);
    return m < size ? m : 2 * size - 1 - m;
  }
  return i < 0 ? 0 : i >= size ? size - 1 : i;
}

/* As GL: every pixel whose centre is inside the corners; texel by the interpolated coordinate. */
static void glDraw(const Draw *d) {
  double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
  int low = 0, high = 0, i;
  for (i = 0; i < 4; i++) {
    minX = fmin(minX, d->v[i].x); maxX = fmax(maxX, d->v[i].x);
    minY = fmin(minY, d->v[i].y); maxY = fmax(maxY, d->v[i].y);
    if (d->v[i].x < d->v[low].x + 0.5 && d->v[i].y < d->v[low].y + 0.5) low = i;       /* the corner with the smallest x and y */
    if (d->v[i].x > d->v[high].x - 0.5 && d->v[i].y > d->v[high].y - 0.5) high = i;    /* and the opposite one */
  }
  /* r11: a rectangle thinner than half a pixel (the window animations' strips) confuses the choice above; where a corner is
     exactly at both minima (and one at both maxima) it is that one */
  for (i = 0; i < 4; i++) {
    if (d->v[i].x == minX && d->v[i].y == minY) low = i;
    if (d->v[i].x == maxX && d->v[i].y == maxY) high = i;
  }
  for (int py = 0; py < H; py++)
    for (int px = 0; px < W; px++) {
      const double wx = px + 0.5, wy = H - py - 0.5;
      double src[4], alpha;
      uint32_t *pixel = &gl[py * W + px], out;
      if (wx < minX || wx > maxX || wy < minY || wy > maxY) continue;
      if (d->s.scissorOn && (wx < d->s.scissorX || wx >= d->s.scissorX + d->s.scissorW || wy < d->s.scissorY || wy >= d->s.scissorY + d->s.scissorH)) continue;
      for (i = 0; i < 4; i++) src[i] = d->v[0].color[i];
      if (d->textured) {
        /* the coordinate interpolated between opposite corners, as GL does for a rectangle (h8b: corners off whole pixels) */
        const double ds = (double)d->v[high].s - d->v[low].s, dx = (double)d->v[high].x - d->v[low].x;
        const double dt = (double)d->v[high].t - d->v[low].t, dy = (double)d->v[high].y - d->v[low].y;
        const double s = d->v[low].s + (wx - d->v[low].x) * ds / dx, t = d->v[low].t + (wy - d->v[low].y) * dt / dy;
        const int opaque = d->t.internal == 0x8051;
        double m[4] = { 0, 0, 0, 0 };
        if (d->t.minFilter == 0x2601) {
          /* GL's linear filtering of a rectangle texture clamped to the edge: s in [1/2, width - 1/2], the four texels around
             s - 1/2 (the last one clamped), weighted, no rounding */
          const double cs = fmin(fmax(s, 0.5), d->t.width - 0.5) - 0.5, ct = fmin(fmax(t, 0.5), d->t.height - 0.5) - 0.5;
          const int i0 = (int)floor(cs), j0 = (int)floor(ct), i1 = i0 + 1 < (int)d->t.width ? i0 + 1 : i0, j1 = j0 + 1 < (int)d->t.height ? j0 + 1 : j0;
          const double a = cs - i0, b = ct - j0;
          const uint32_t c[4] = { texels[j0 * ROW + i0], texels[j0 * ROW + i1], texels[j1 * ROW + i0], texels[j1 * ROW + i1] };
          const double weight[4] = { (1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b };
          for (int q = 0; q < 4; q++) {
            m[0] += weight[q] * (c[q] >> 16 & 255) / 255.0; m[1] += weight[q] * (c[q] >> 8 & 255) / 255.0;
            m[2] += weight[q] * (c[q] & 255) / 255.0; m[3] += weight[q] * (opaque ? 255 : c[q] >> 24) / 255.0;
          }
        } else {                         /* nearest: GL's wrap modes (GL_CLAMP and CLAMP_TO_EDGE alike for nearest) */
          const int si = glWrap((int)floor(s), (int)d->t.width, d->t.wrapS), ti = glWrap((int)floor(t), (int)d->t.height, d->t.wrapT);
          const uint32_t texel = texels[ti * ROW + si];
          m[0] = (texel >> 16 & 255) / 255.0; m[1] = (texel >> 8 & 255) / 255.0; m[2] = (texel & 255) / 255.0;
          m[3] = (opaque ? 255 : texel >> 24) / 255.0;
          if (fabs(s - floor(s + 0.5)) < 1e-4 || fabs(t - floor(t + 0.5)) < 1e-4) edge[py * W + px] = 1;
        }
        for (i = 0; i < 4; i++) src[i] *= m[i];
      }
      if (d->s.alphaTest && !(src[3] > 0)) continue;
      alpha = src[3];
      out = *pixel & 0xff000000u;
      for (i = 0; i < 3; i++) {
        const unsigned shift = 16 - 8 * i;
        const double was = (*pixel >> shift & 255) / 255.0;
        double value = src[i];
        if (d->s.blendOn) value = value * (d->s.srcRGB == 0x302 ? alpha : 1) + was * (1 - alpha);
        if (value > 1) value = 1;
        out |= (uint32_t)(value * 255 + 0.5) << shift;
      }
      *pixel = out;
    }
}

/* The layers as the display paints them: the texels each one takes (as xenos_compose_copy_row would; the test's texture is
   not at the layer's picture address), then the 2D reference per pixel with xenos_compose_texel. */
/* r15 (decision 36): a layer drawn from its own texels (its part, staged at 0, 0) and from the whole texture (staged at 0, 0,
   the op moved by xenos_compose_op_whole), both through libxenos' model of the GPU's sampling (xenos_2d_sample, and
   xenos_2d_filtered for the filter shader). Written before the first run: unscaled copies equal everywhere; stretched ones
   at most 1 in a channel, on at most 0.1 % of their pixels (the moved origin is a float: s0 + srcX rounds differently). */
static unsigned wholePixels, wholeDiffer, wholeWorst, wholeUnscaledDiffer;
static uint32_t channelDiff(uint32_t a, uint32_t b) {
  uint32_t k, worst = 0;
  for (k = 0; k < 32; k += 8) {
    const uint32_t d = (a >> k & 255) > (b >> k & 255) ? (a >> k & 255) - (b >> k & 255) : (b >> k & 255) - (a >> k & 255);
    if (d > worst) worst = d;
  }
  return worst;
}
static void wholeCompare(const XenosComposeLayer *l, const Xenos2DOp *partOp, const uint32_t *region, uint32_t sw, uint32_t sh) {
  static uint32_t whole[TW * TH];
  Xenos2DOp part = *partOp, all = *partOp;
  uint32_t x, y;
  for (y = 0; y < TH; y++)
    for (x = 0; x < TW; x++)
      whole[y * TW + x] = l->source == XC_SOURCE_ALPHA ? texels[y * ROW + x] & 0xff000000u
                                                        : texels[y * ROW + x] | (l->source == XC_SOURCE_OPAQUE ? 0xff000000u : 0);
  part.src.width = sw; part.src.height = sh;
  xenos_compose_op_whole(l, &all);
  all.src.width = TW; all.src.height = TH;
  for (y = l->top; y < l->bottom; y++)
    for (x = l->left; x < l->right; x++) {
      uint32_t a, b, d;
      if (!l->scaled) {
        a = region[(y - l->top) * sw + x - l->left];
        b = whole[(all.srcY + y - l->top) * TW + all.srcX + x - l->left];
        wholeUnscaledDiffer += a != b;
      } else {
        a = xenos_2d_sample(&part, region, sw, x, y);
        b = xenos_2d_sample(&all, whole, TW, x, y);
        if (l->linear) {
          const uint32_t fa = xenos_2d_filtered(&part, region, sw, x, y, 0x80402010u), fb = xenos_2d_filtered(&all, whole, TW, x, y, 0x80402010u);
          if (channelDiff(fa, fb) > channelDiff(a, b)) { a = fa; b = fb; }
        }
      }
      d = channelDiff(a, b);
      wholePixels++;
      wholeDiffer += d != 0;
      if (d > wholeWorst) wholeWorst = d;
    }
}

static void layersDraw(const XenosCompose *c) {
  static uint32_t region[ROW * TH];
  for (uint32_t n = 0; n < c->count; n++) {
    const XenosComposeLayer *l = &c->layer[n];
    Xenos2DOp op;
    uint32_t sw, sh;
    xenos_compose_op(l, &op);
    if (l->kind == XC_COPY) {
      xenos_compose_source_size(l, &sw, &sh);
      expect(l->srcX + sw <= TW && l->srcY + sh <= TH && sw && sh, "a layer's texels outside the texture", l->srcX + sw, l->srcY + sh);
      if (l->srcX + sw > TW || l->srcY + sh > TH) continue;
      for (uint32_t y = 0; y < sh; y++)
        for (uint32_t x = 0; x < sw; x++)
          region[y * sw + x] = l->source == XC_SOURCE_ALPHA ? texels[(l->srcY + y) * ROW + l->srcX + x] & 0xff000000u
                                                             : texels[(l->srcY + y) * ROW + l->srcX + x] | (l->source == XC_SOURCE_OPAQUE ? 0xff000000u : 0);
    }
    if (l->kind == XC_COPY) wholeCompare(l, &op, region, sw, sh);
    for (uint32_t y = l->top; y < l->bottom; y++)
      for (uint32_t x = l->left; x < l->right; x++) {
        const uint32_t source = l->kind == XC_COPY ? xenos_compose_texel(l, region, x, y) : 0;
        mine[y * W + x] = xenos_2d_reference(&op, source, mine[y * W + x]);
      }
  }
}

static void update(unsigned seed) {
  XenosCompose c;
  Draw d[QUADS];
  unsigned n = 1 + rnd(QUADS), worst = 0, limit = 0, i;
  memset(edge, 0, sizeof edge);
  for (i = 0; i < ROW * TH; i++) {                      /* premultiplied */
    const uint32_t a = rnd(4) ? 255 : rnd(256);
    texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1);
  }
  for (i = 0; i < W * H; i++) gl[i] = mine[i] = state32 = state32 * 1664525u + 1013904223u;
  xenos_compose_begin(&c, W, H);
  for (i = 0; i < n; i++) {
    XenosComposeReason r;
    makeDraw(&d[i]);
    r = xenos_compose_draw(&c, d[i].slot, d[i].v, 4, &d[i].s, d[i].textured ? &d[i].t : NULL);
    if (r == XC_TEXTURE_SIZE) { state32 ^= 0x5555; return; }          /* the visible part left the texture: rare, refused */
    expect(r == XC_OK, xenos_compose_name(r), seed, i);
    if (r != XC_OK) return;
    if (c.count) limit = 1;
    glDraw(&d[i]);
  }
  compared++;
  layersDraw(&c);
  for (i = 0; i < c.count; i++) if (c.layer[i].fade && c.layer[i].mode != XC_REPLACE) limit = 2;
  for (i = 0; i < W * H; i++)
    for (unsigned shift = 0; shift < 24; shift += 8) {
      int delta = abs((int)(gl[i] >> shift & 255) - (int)(mine[i] >> shift & 255));
      if ((unsigned)delta > worst) worst = delta;
    }
  /* Rounding adds up over layers: one step each. */
  expect(worst <= limit * (c.count ? c.count : 1), "the picture differs", seed, worst);
  for (i = 0; i < c.count; i++) {
    const XenosComposeLayer *l = &c.layer[i];
    expect(l->left < l->right && l->top < l->bottom && l->right <= W && l->bottom <= H, "a layer outside the picture", seed, i);
    if (l->kind == XC_COPY) expect(l->srcX + (l->right - l->left) <= TW && l->srcY + (l->bottom - l->top) <= TH, "a source outside the texture", seed, i);
  }
}

/* One layer alone, opaque: exactly the picture. */
static void exact(void) {
  for (unsigned n = 0; n < 400; n++) {
    XenosCompose c;
    Draw d;
    unsigned worst = 0;
    for (unsigned i = 0; i < ROW * TH; i++) texels[i] = 0xff000000u | (rnd(1 << 12) << 12 | rnd(1 << 12));
    for (unsigned i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    makeDraw(&d);
    d.s.blendOn = 0;
    if (d.textured) for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
    xenos_compose_begin(&c, W, H);
    if (xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, d.textured ? &d.t : NULL) != XC_OK) continue;
    glDraw(&d);
    layersDraw(&c);
    for (unsigned i = 0; i < W * H; i++) if ((gl[i] ^ mine[i]) & 0xffffff) worst++;
    expect(worst == 0, "an opaque layer is not exact", n, worst);
  }
}

/* h8b: corners and texture coordinates up to 1/16 off whole numbers (each edge and each coordinate on its own, as the Dock's
   tiles are), with nearest filtering: accepted, and the opaque picture exactly GL's. Beyond 1/16, or with linear filtering
   beyond 0.02: refused. */
static void nearWhole(void) {
  unsigned n, accepted = 0, refusedFar = 0, refusedLinear = 0, acceptedLinearSmall = 0, farStretched = 0;
  for (n = 0; n < 1500; n++) {
    XenosCompose c;
    Draw d;
    unsigned worst = 0, i;
    double off[8];
    const int far = n % 5 == 4, linear = n % 7 == 6;
    for (i = 0; i < ROW * TH; i++) texels[i] = 0xff000000u | (rnd(1 << 12) << 12 | rnd(1 << 12));
    for (i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    makeDraw(&d);
    d.s.blendOn = 0;
    if (d.textured) {
      for (i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
      d.t.minFilter = d.t.magFilter = linear ? 0x2601 : 0x2600;
    }
    /* left, right, bottom, top edges; s at left and right, t at bottom and top: each its own offset */
    for (i = 0; i < 8; i++) off[i] = ((double)rnd(2001) - 1000) / 1000 * (1.0 / 16 - 0.0005);
    if (far) off[rnd(d.textured ? 8 : 4)] = rnd(2) ? 0.07 : -0.07;
    if (linear && !far) { for (i = 0; i < 8; i++) off[i] *= 0.3; off[0] = 0.03; }        /* one edge past 0.02 */
    {
      float lx = 1e9f, hx = -1e9f, ly = 1e9f, hy = -1e9f;
      for (i = 0; i < 4; i++) { lx = fminf(lx, d.v[i].x); hx = fmaxf(hx, d.v[i].x); ly = fminf(ly, d.v[i].y); hy = fmaxf(hy, d.v[i].y); }
      for (i = 0; i < 4; i++) {
        const int left = d.v[i].x < lx + 0.5f, bottom = d.v[i].y < ly + 0.5f;
        d.v[i].x = (float)(floor(d.v[i].x + 0.5) + off[left ? 0 : 1]);
        d.v[i].y = (float)(floor(d.v[i].y + 0.5) + off[bottom ? 2 : 3]);
        d.v[i].s = (float)(floor(d.v[i].s + 0.5) + off[left ? 4 : 5]);
        d.v[i].t = (float)(floor(d.v[i].t + 0.5) + off[bottom ? 6 : 7]);
      }
      (void)hx; (void)hy;
    }
    xenos_compose_begin(&c, W, H);
    {
      const XenosComposeReason r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, d.textured ? &d.t : NULL);
      if (r == XC_TEXTURE_SIZE) continue;                                     /* rare: the visible part left the texture */
      /* 0.07 off: refused; or (B-04, nearest, textured) taken as the nearest stretched copy it is, then GL's picture exactly
         (the test's wrap modes are 0, which only a sample outside the texture would have made matter) */
      if (far && r == XC_OK && c.count == 0) continue;                         /* nothing of it visible */
      if (far && r == XC_OK && d.textured && !linear && c.count == 1 && c.layer[0].scaled) farStretched++;
      else if (far) {
        refusedFar += r != XC_OK;
        expect(r == XC_PIXELS || r == XC_TEXTURE_COORDINATES || r == XC_SHRINKING_STRETCH, "near-whole: 0.07 off refused", n, r);
        continue;
      }
      if (linear && d.textured) { refusedLinear += r != XC_OK; expect(r == XC_PIXELS, "near-whole: a linear copy 0.03 off refused", n, r); continue; }
      expect(r == XC_OK, "near-whole: up to 1/16 off accepted", n, r);
      if (r != XC_OK) continue;
    }
    accepted++;
    glDraw(&d);
    layersDraw(&c);
    for (i = 0; i < W * H; i++) if ((gl[i] ^ mine[i]) & 0xffffff) worst++;
    expect(worst == 0, "near-whole: an opaque layer is not exact", n, worst);
  }
  /* a linear copy only 0.015 off: still accepted, as before h8b */
  for (n = 0; n < 50; n++) {
    XenosCompose c;
    Draw d;
    do makeDraw(&d); while (!d.textured);
    d.t.minFilter = d.t.magFilter = 0x2601;
    for (int i = 0; i < 4; i++) d.v[i].x = (float)(floor(d.v[i].x + 0.5) + 0.015);
    xenos_compose_begin(&c, W, H);
    { const XenosComposeReason r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t); if (r != XC_TEXTURE_SIZE) { acceptedLinearSmall += r == XC_OK; expect(r == XC_OK, "near-whole: a linear copy 0.015 off accepted", n, r); } }
  }
  expect(accepted > 800 && refusedFar > 150 && refusedLinear > 50 && acceptedLinearSmall > 30, "near-whole: too few of each", accepted, refusedFar);
  printf("near-whole: %u accepted (%u of them 0.07 off, taken as nearest stretched copies), %u 0.07 off refused\n", accepted, farStretched, refusedFar);
}

/* C2: a stretched copy as the compositor draws menus and the magnified Dock: the rectangle's edges up to 1/16 off whole
   pixels, s and t at its edges anywhere from 10 texels before the texture to 10 after it (magnified, shrunk, mirrored,
   clamped), nearest or linear filtering, clamped to the edge. */
static void makeStretch(Draw *d, int linear) {
  const int w = 1 + (int)rnd(60), h = 1 + (int)rnd(45), x = (int)rnd(W + 20) - 10, y = (int)rnd(H + 20) - 10, flip = (int)rnd(2);
  double off[4], sl, sr, tt, tb;
  int i;
  memset(d, 0, sizeof *d);
  plainState(&d->s);
  d->slot = rnd(3) == 0 ? XC_SLOT_POLYGON : rnd(2) ? XC_SLOT_QUADS : XC_SLOT_POINTERS;
  d->textured = 1;
  d->s.targets[0] = 4;
  d->t.internal = 0x8058; d->t.format = 0x80e1; d->t.type = 0x8367; d->t.picture = 0x1000; d->t.name = 3;
  d->t.width = TW; d->t.height = TH; d->t.row = ROW;
  d->t.minFilter = d->t.magFilter = linear ? 0x2601 : 0x2600;
  d->t.wrapS = d->t.wrapT = 0x812f;
  if (rnd(2)) memcpy(d->s.env, kSetA, sizeof kSetA);
  for (i = 0; i < 4; i++) off[i] = ((double)rnd(2001) - 1000) / 1000 * (1.0 / 16 - 0.0005);
  sl = (double)rnd((TW + 20) * 100) / 100 - 10; sr = (double)rnd((TW + 20) * 100) / 100 - 10;
  tt = (double)rnd((TH + 20) * 100) / 100 - 10; tb = (double)rnd((TH + 20) * 100) / 100 - 10;
  if (rnd(4) == 0) { sr = sl + w * (rnd(2) ? 2 : 0.5); tb = tt + h * (rnd(2) ? 3 : 1); }      /* simple ratios too */
  if (rnd(2) == 0) {                     /* not shrinking (at most a texel per pixel), now and then mirrored, as the GPU takes them */
    sr = sl + w * (double)(1 + rnd(8)) / 8 * (rnd(4) ? 1 : -1);
    tb = tt + h * (double)(1 + rnd(8)) / 8 * (rnd(4) ? 1 : -1);
  }
  for (i = 0; i < 4; i++) {
    const int left = i == 0 || i == 3, top = i < 2 ? !flip : flip;
    d->v[i].x = (float)((left ? x : x + w) + off[left ? 0 : 1]);
    d->v[i].y = (float)(H - (top ? y : y + h) + off[top ? 2 : 3]);
    d->v[i].w = 1;
    d->v[i].s = (float)(left ? sl : sr);
    d->v[i].t = (float)(top ? tt : tb);
  }
  {
    uint32_t alpha = rnd(3) ? 255 : rnd(256);
    if (rnd(4) == 0) {                   /* alpha-tested: opaque colour; linear only from an opaque (RGB8) texture */
      d->s.alphaTest = 1; d->s.alphaFunc = 0x204; alpha = 255;
      if (linear && !(gFilter && rnd(2))) d->t.internal = 0x8051;     /* C3: with the filter also RGBA (premultiplied texels) */
    }
    for (i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d->v[i].color[k] = alpha / 255.0f;
  }
  d->s.blendOn = rnd(3) != 0;
  if (rnd(3) == 0) {
    d->s.scissorOn = 1;
    d->s.scissorX = rnd(W); d->s.scissorY = rnd(H); d->s.scissorW = rnd(W); d->s.scissorH = rnd(H);
  }
}

/* Whether a stretched drawing of makeStretch shrinks: more than one texel per pixel in x or y, from its corners as GL has them
   (the same rule as xenos_compose.c, worked out here independently from vertices 0, 1 and 2). */
static int stretchShrinks(const Draw *d) {
  const double ds = ((double)d->v[1].s - d->v[0].s) / ((double)d->v[1].x - d->v[0].x);
  const double dt = ((double)d->v[2].t - d->v[1].t) / ((double)d->v[2].y - d->v[1].y);
  return fabs(ds) > 1 + 1e-4 || fabs(dt) > 1 + 1e-4;
}

/* Updates of one to three drawings, stretched and 1:1 mixed, as GL draws them and as the layers say. Limit per pixel: the
   owner's sum over the layers (1 each, 2 for a faded blended one); a single opaque nearest stretched copy: exact. Nearest
   samples within 1e-4 of a texel edge are left out (float rounding picks the side, in GL as here). A linear stretched copy
   refuses the update with its own reason (c2b: the owner chose nearest only). */
static void stretched(unsigned updates, int filter, int shrink) {
  unsigned n, scaled[2] = { 0, 0 }, pixels = 0, edges = 0, hist[4] = { 0, 0, 0, 0 }, refusedLinear = 0, refusedShrinking = 0;
  unsigned shrinkingLinear = 0, testedLinear = 0, shrinkingNearest = 0, exactShrinking = 0;
  gFilter = xenos_compose_shader_filter = filter;
  xenos_compose_shrink_nearest = shrink;
  for (n = 0; n < updates; n++) {
    XenosCompose c;
    Draw d[3];
    unsigned count = 1 + rnd(3), i, worst = 0, limit = 0, opaqueNearest;
    for (i = 0; i < ROW * TH; i++) { const uint32_t a = rnd(4) ? 255 : rnd(256); texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1); }
    for (i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    memset(edge, 0, sizeof edge);
    xenos_compose_begin(&c, W, H);
    for (i = 0; i < count; i++) {
      const int stretch = i == 0 || rnd(2), linear = shrink ? rnd(4) == 0 : (int)rnd(2);   /* B-04: mostly nearest */
      XenosComposeReason r;
      uint32_t had = c.count;
      if (stretch) makeStretch(&d[i], linear); else makeDraw(&d[i]);
      r = xenos_compose_draw(&c, d[i].slot, d[i].v, 4, &d[i].s, d[i].textured ? &d[i].t : NULL);
      if (r == XC_TEXTURE_SIZE && !stretch) break;                    /* a 1:1 copy whose visible part left the texture */
      if (stretch && linear && !filter && r != XC_OK) {
        expect(r == XC_LINEAR_STRETCH && c.count == 0 && c.reason == r, "C2: a linear stretched copy refuses the update with its reason", n, r);
        refusedLinear++;
        break;
      }
      if (stretch && linear && filter && d[i].s.alphaTest && d[i].t.internal == 0x8058 && !d[i].s.blendOn) {
        /* C3: alpha-tested from RGBA unblended: a sliver of alpha would show the whole colour, so refused */
        expect(r == XC_ALPHA_TEST && c.count == 0, "C3: an unblended alpha-tested linear copy from RGBA refuses the update", n, r);
        refusedLinear++;
        break;
      }
      if (stretch && !linear) {          /* c2c: shrinking ones refuse the update, the others are taken; B-04: with shrink all */
        const int shrinks = stretchShrinks(&d[i]);
        if (shrinks && shrink) shrinkingNearest += r == XC_OK;
        else if (shrinks) {
          expect(r == XC_SHRINKING_STRETCH && c.count == 0 && c.reason == r, "C2: a shrinking stretched copy refuses the update with its reason", n, r);
          refusedShrinking++;
          break;
        }
        expect(r != XC_SHRINKING_STRETCH, "C2: a stretched copy that does not shrink refused as shrinking", n, r);
      }
      expect(r == XC_OK, xenos_compose_name(r), n, i);
      if (r != XC_OK) break;
      if (stretch && c.count > had) {
        expect(c.layer[had].scaled == 1 && c.layer[had].linear == linear && (filter || !linear), "C2/C3: the stretched layer", n, i);
        if (filter && linear) {
          static uint32_t region[ROW * TH];
          uint32_t sw, sh;
          xenos_compose_source_size(&c.layer[had], &sw, &sh);
          for (uint32_t y = 0; y < sh; y++) for (uint32_t x = 0; x < sw; x++) region[y * sw + x] = texels[(c.layer[had].srcY + y) * ROW + c.layer[had].srcX + x];
          expect(xenos_compose_texels_taken(&c, region) && c.reason == XC_OK, "C3: premultiplied texels refused", n, i);
          shrinkingLinear += stretchShrinks(&d[i]);
          testedLinear += d[i].s.alphaTest && d[i].t.internal == 0x8058;
        }
        scaled[linear]++;
      }
      glDraw(&d[i]);
    }
    if (c.reason != XC_OK || i < count) continue;
    layersDraw(&c);
    for (i = 0; i < c.count; i++) limit += c.layer[i].fade && c.layer[i].mode != XC_REPLACE ? 2 : 1;
    opaqueNearest = c.count == 1 && c.layer[0].scaled && !c.layer[0].linear && c.layer[0].mode == XC_REPLACE && !c.layer[0].fade;
    for (i = 0; i < W * H; i++) {
      if (edge[i]) { edges++; continue; }
      for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned delta = (unsigned)abs((int)(gl[i] >> shift & 255) - (int)(mine[i] >> shift & 255));
        if (delta > worst) worst = delta;
      }
      pixels++;
    }
    hist[worst > 3 ? 3 : worst]++;
    expect(worst <= limit, "C2: a stretched update beyond the limit", n, worst);
    if (opaqueNearest) expect(worst == 0, "C2: an opaque nearest stretched copy is not exact", n, worst);
    if (opaqueNearest && shrink && (fabs(c.layer[0].ds) > 1 + 1e-4 || fabs(c.layer[0].dt) > 1 + 1e-4)) exactShrinking++;
  }
  if (shrink) {
    expect(refusedShrinking == 0 && shrinkingNearest > updates / 4 && exactShrinking > updates / 50, "B-04: too few shrinking nearest layers",
           shrinkingNearest, exactShrinking);
    printf("stretched (B-04 shrink): %u shrinking nearest layers taken, %u alone and opaque (exact)\n", shrinkingNearest, exactShrinking);
  }
  if (!filter && !shrink)
    expect(scaled[0] > updates / 6 && scaled[1] == 0 && refusedLinear > updates / 3 && refusedShrinking > updates / 10 && edges * 1000 < pixels,
           "C2: too few stretched layers", scaled[0], refusedShrinking);
  else if (filter)
    expect(scaled[0] > updates / 6 && scaled[1] > updates / 4 && shrinkingLinear > updates / 20 && testedLinear > updates / 100 &&
           refusedShrinking > updates / 10 && edges * 1000 < pixels, "C3: too few linear stretched layers", scaled[1], shrinkingLinear);
  printf("stretched%s: %u nearest layers, %u linear (%u shrinking, %u alpha-tested from RGBA); %u linear and %u shrinking refused; updates worst 0/1/2/3+: %u %u %u %u; %u edge samples left out of %u\n",
         filter ? " (C3 filter)" : "", scaled[0], scaled[1], shrinkingLinear, testedLinear, refusedLinear, refusedShrinking, hist[0], hist[1], hist[2], hist[3], edges, pixels);
  gFilter = xenos_compose_shader_filter = 0;
  xenos_compose_shrink_nearest = 0;
}

/* r11 (2026-12-13): stretched copies and fills whose corners are anywhere between whole pixels, as the window animations draw
   them (E1b), with "frac" on; linear ones with the filter shader only. Judged against GL's own picture (glDraw: the pixels whose
   centres are inside, the coordinate interpolated) with stretched()'s limits. Edges within 1/1024 of a pixel centre are refused
   (GL's tie rule decides those); nothing else may be. */
static void fractionalStretch(unsigned updates, int filter) {
  unsigned n, taken = 0, linearTaken = 0, fills = 0, ties = 0, refusedLinear = 0, refusedShrinking = 0, refusedAlpha = 0;
  unsigned hist[4] = { 0, 0, 0, 0 }, edges = 0, pixels = 0, exactOnes = 0, shrinkingLinear = 0, oneToOneCases = 0, oneToOneTaken = 0;
  int oneToOneCase = 0;
  gFilter = xenos_compose_shader_filter = filter;
  xenos_compose_fractional = 1;
  for (n = 0; n < updates; n++) {
    XenosCompose c;
    Draw d;
    const int linear = (int)rnd(2), fill = rnd(8) == 0;
    double ex[2], ey[2], minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
    unsigned i, worst = 0, limit;
    XenosComposeReason r;
    for (i = 0; i < ROW * TH; i++) { const uint32_t a = rnd(4) ? 255 : rnd(256); texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1); }
    for (i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    memset(edge, 0, sizeof edge);
    makeStretch(&d, linear);
    if (fill) { d.textured = 0; d.s.targets[0] = 0; d.s.alphaTest = 0; }
    for (i = 0; i < 2; i++) { ex[i] = (double)rnd(1000) / 1000 - 0.5; ey[i] = (double)rnd(1000) / 1000 - 0.5; }
    for (i = 0; i < 4; i++) {
      minX = fmin(minX, d.v[i].x); maxX = fmax(maxX, d.v[i].x); minY = fmin(minY, d.v[i].y); maxY = fmax(maxY, d.v[i].y);
    }
    /* r13: now and then a copy at scale 1 with whole texture coordinates (one texel per pixel), as the Dock look's window tiles
       (256 x 55 at x 16.036), moved off whole pixels below as one piece */
    oneToOneCase = d.textured && rnd(3) == 0;
    if (oneToOneCase) {
      /* offsets of 0 or beyond 0.025: up to kTolerance (0.02) a linear copy counts as exact, a known limit since r3 (GLEngine
         moves edges by about 0.002 pixels), which a random texture at full contrast turns into up to 5 steps */
      double s0, t0, shift = (double)rnd(1000) / 1000 - 0.5, shiftY = (double)rnd(1000) / 1000 - 0.5;
      if (rnd(3) == 0) shift = (0.025 + (double)rnd(1000) / 1000 * (1.0 / 16 - 0.03)) * (rnd(2) ? 1 : -1);   /* the Dock tiles' band */
      if (fabs(shift) < 0.025) shift = 0;
      if (fabs(shiftY) < 0.025) shiftY = 0;
      for (i = 0; i < 4; i++) {
        d.v[i].x = (float)(floor(d.v[i].x + 0.5)); d.v[i].y = (float)(floor(d.v[i].y + 0.5));
      }
      minX = 1e9; maxX = -1e9; minY = 1e9; maxY = -1e9;
      for (i = 0; i < 4; i++) { minX = fmin(minX, d.v[i].x); maxX = fmax(maxX, d.v[i].x); minY = fmin(minY, d.v[i].y); maxY = fmax(maxY, d.v[i].y); }
      s0 = (double)rnd((uint32_t)(TW - (maxX - minX)) + 1);                  /* the copy inside the texture */
      t0 = (double)rnd((uint32_t)(TH - (maxY - minY)) + 1);
      for (i = 0; i < 4; i++) { d.v[i].s = (float)(s0 + d.v[i].x - minX); d.v[i].t = (float)(t0 + maxY - d.v[i].y); }
      ex[0] = ex[1] = shift; ey[0] = ey[1] = shiftY;
      oneToOneCases++;
    }
    for (i = 0; i < 4; i++) {
      d.v[i].x = (float)(d.v[i].x + (d.v[i].x == minX ? ex[0] : ex[1]));
      d.v[i].y = (float)(d.v[i].y + (d.v[i].y == minY ? ey[0] : ey[1]));
    }
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, d.textured ? &d.t : NULL);
    if ((r == XC_PIXELS || r == XC_ALPHA_TEST) && oneToOneCase && linear && !filter) { refusedLinear++; continue; }   /* r13: only with the filter */
    if (r == XC_PIXELS) { ties++; continue; }
    if (r == XC_OK && oneToOneCase && linear) oneToOneTaken++;
    if (d.textured && linear && !filter && !(r == XC_OK && (c.count == 0 || oneToOneCase))) {   /* r13: at whole pixels an exact copy */      /* (no pixel centre covered: nothing to draw) */
      expect(r == XC_LINEAR_STRETCH, "r11: a linear fractional copy without the filter", n, r);
      refusedLinear++;
      continue;
    }
    if (r == XC_SHRINKING_STRETCH) { expect(d.textured && !linear, "r11: shrinking refused but not nearest", n, r); refusedShrinking++; continue; }
    if (r == XC_ALPHA_TEST) { expect(d.s.alphaTest && linear, "r11: alpha test refused but not linear", n, r); refusedAlpha++; continue; }
    expect(r == XC_OK, xenos_compose_name(r), n, 0);
    if (r != XC_OK) continue;
    if (c.count == 1 && d.textured) {
      expect(c.layer[0].scaled == 1 || oneToOneCase, "r11: a fractional copy is a stretched layer", n, 0);   /* r13: at scale 1 exact or stretched */
      if (filter && linear) {
        static uint32_t region[ROW * TH];
        uint32_t sw, sh;
        xenos_compose_source_size(&c.layer[0], &sw, &sh);
        for (uint32_t y = 0; y < sh; y++) for (uint32_t x = 0; x < sw; x++) region[y * sw + x] = texels[(c.layer[0].srcY + y) * ROW + c.layer[0].srcX + x];
        expect(xenos_compose_texels_taken(&c, region) && c.reason == XC_OK, "r11: premultiplied texels refused", n, 0);
        if (c.reason != XC_OK) continue;
        linearTaken++;
        shrinkingLinear += stretchShrinks(&d);
      }
    }
    taken++;
    fills += fill;
    glDraw(&d);
    layersDraw(&c);
    limit = c.count && c.layer[0].fade && c.layer[0].mode != XC_REPLACE ? 2 : 1;
    for (i = 0; i < W * H; i++) {
      if (edge[i]) { edges++; continue; }
      for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned delta = (unsigned)abs((int)(gl[i] >> shift & 255) - (int)(mine[i] >> shift & 255));
        if (delta > worst) worst = delta;
      }
      pixels++;
    }
    hist[worst > 3 ? 3 : worst]++;
    expect(worst <= limit, "r11: a fractional update beyond the limit", n, worst);
    if (c.count == 1 && (!d.textured || !c.layer[0].linear) && c.layer[0].mode == XC_REPLACE && !c.layer[0].fade) {
      expect(worst == 0, "r11: an opaque nearest or filled fractional rectangle is not exact", n, worst);
      exactOnes++;
    }
  }
  expect(taken > updates / 3 && ties < updates / 50 + 2 && edges * 500 < pixels && (!filter || linearTaken > updates / 6) && exactOnes > updates / 40,
         "r11: too few fractional rectangles taken", taken, ties);
  expect(!filter || oneToOneTaken > oneToOneCases / 8, "r13: too few linear one-to-one copies off whole pixels taken", oneToOneTaken, oneToOneCases);
  printf("fractional%s: %u one-to-one at a fraction (%u linear ones taken); %u taken (%u linear, %u of them shrinking; %u fills, %u exact alone), %u ties and %u linear, %u shrinking, %u alpha refused; worst 0/1/2/3+: %u %u %u %u; %u edge samples left out of %u\n",
         filter ? " (filter)" : "", oneToOneCases, oneToOneTaken, taken, linearTaken, shrinkingLinear, fills, exactOnes, ties, refusedLinear, refusedShrinking, refusedAlpha,
         hist[0], hist[1], hist[2], hist[3], edges, pixels);
  gFilter = xenos_compose_shader_filter = 0;
  xenos_compose_fractional = 0;
}

/* r11: with "frac" off, a fractional rectangle is still refused as before; with it on, a sheared quad or one with w not 1 too. */
static void fractionalRefusals(void) {
  Draw d;
  XenosCompose c;
  XenosComposeReason r;
  makeStretch(&d, 0);
  d.v[0].x += 0.3f; d.v[3].x += 0.3f;   /* the left edge, both its corners */
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
  expect(r == XC_PIXELS, "r11: frac off, a fractional rectangle refused as not at whole pixels", r, 0);
  xenos_compose_fractional = 1;
  d.v[0].x += 0.2f;                      /* sheared: corner 0 alone moves */
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
  expect(r == XC_PIXELS, "r11: a sheared quad refused", r, 0);
  d.v[0].x -= 0.2f; d.v[1].w = 0.997f;
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
  expect(r == XC_W, "r11: w not 1 refused as perspective", r, 0);
  d.v[1].w = 1;
  d.v[0].x = d.v[3].x = (float)(floor(d.v[0].x) + 0.5);   /* the left edge on pixel centres: GL's tie rule decides */
  xenos_compose_begin(&c, W, H);
  r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
  expect(r == XC_PIXELS, "r11: an edge on pixel centres refused", r, 0);
  xenos_compose_fractional = 0;
}

/* B-04 (2026-12-04, b03-5's refusals "texture coordinates"): window shadows, nearest stretched copies of an ALPHA texture (black,
   alpha-tested, premultiplied); and nearest stretched copies with REPEAT, MIRRORED_REPEAT or GL_CLAMP, taken only where no
   visible sample leaves the texture. Judged against GL's picture with GL's wrap modes; none shrinks (c2c's rule stays). */
static void b04Stretch(unsigned updates) {
  static const uint32_t wraps[4] = {0x812f, 0x2901, 0x8370, 0x2900};
  unsigned n, shadows = 0, wrapped = 0, outside = 0, hist[4] = {0, 0, 0, 0}, edges = 0, pixels = 0, exactOnes = 0;
  for (n = 0; n < updates; n++) {
    XenosCompose c;
    Draw d[3];
    unsigned count = 1 + rnd(3), i, worst = 0, limit = 0;
    for (i = 0; i < ROW * TH; i++) { const uint32_t a = rnd(4) ? 255 : rnd(256); texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1); }
    for (i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    memset(edge, 0, sizeof edge);
    xenos_compose_begin(&c, W, H);
    for (i = 0; i < count; i++) {
      const int shadow = rnd(2) == 0;
      XenosComposeReason r;
      uint32_t had = c.count;
      do makeStretch(&d[i], 0); while (stretchShrinks(&d[i]));
      if (shadow) {                      /* as b03-5's: ALPHA bytes, MODULATE with opaque black, alpha test > 0, premultiplied */
        d[i].t.internal = d[i].t.format = 0x1906;
        d[i].t.type = 0x1401;
        memset(d[i].s.env, 0, sizeof d[i].s.env);
        d[i].s.env[0] = 0x21000000;
        d[i].s.alphaTest = 1;
        d[i].s.alphaFunc = 0x204;
        d[i].s.blendOn = 1;
        d[i].s.srcRGB = d[i].s.srcA = 1;
        for (int k = 0; k < 4; k++) for (int q = 0; q < 4; q++) d[i].v[k].color[q] = q == 3 ? 1.0f : 0.0f;
      }
      if (rnd(2)) { d[i].t.wrapS = wraps[rnd(4)]; d[i].t.wrapT = wraps[rnd(4)]; }
      r = xenos_compose_draw(&c, d[i].slot, d[i].v, 4, &d[i].s, &d[i].t);
      if (r == XC_TEXTURE_COORDINATES && (d[i].t.wrapS != 0x812f || d[i].t.wrapT != 0x812f)) { outside++; break; }
      expect(r == XC_OK, xenos_compose_name(r), n, i);
      if (r != XC_OK) break;
      if (c.count > had) {
        expect(c.layer[had].scaled == 1 && c.layer[had].linear == 0, "B-04: a nearest stretched layer", n, i);
        expect((c.layer[had].source == XC_SOURCE_ALPHA) == shadow, "B-04: the shadow's ALPHA source", n, i);
        shadows += shadow;
        wrapped += d[i].t.wrapS != 0x812f || d[i].t.wrapT != 0x812f;
      }
      glDraw(&d[i]);
    }
    if (c.reason != XC_OK || i < count) continue;
    layersDraw(&c);
    for (i = 0; i < c.count; i++) limit += c.layer[i].fade && c.layer[i].mode != XC_REPLACE ? 2 : 1;
    for (i = 0; i < W * H; i++) {
      if (edge[i]) { edges++; continue; }
      for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned delta = (unsigned)abs((int)(gl[i] >> shift & 255) - (int)(mine[i] >> shift & 255));
        if (delta > worst) worst = delta;
      }
      pixels++;
    }
    hist[worst > 3 ? 3 : worst]++;
    compared++;
    expect(worst <= limit, "B-04: a shadow or wrapped stretched update beyond the limit", n, worst);
    if (c.count == 1 && !c.layer[0].fade) { expect(worst == 0, "B-04: one unfaded nearest stretched layer not exact", n, worst); exactOnes++; }
  }
  expect(shadows > updates / 3 && wrapped > updates / 5 && outside > updates / 20 && exactOnes > updates / 10 && edges * 1000 < pixels,
         "B-04: too few shadows or wrapped copies", shadows, wrapped);
  {                                      /* MIRRORED_REPEAT in t, one texel a pixel, the last 5 rows beyond the texture: refused */
    Draw d;
    XenosCompose c;
    XenosComposeReason r;
    makeStretch(&d, 0);
    d.s.scissorOn = 0;
    d.s.alphaTest = 0;
    d.t.internal = 0x8058;
    d.t.wrapT = 0x8370;
    for (int i = 0; i < 4; i++) {
      d.v[i].x = i == 0 || i == 3 ? 2.0f : 32.0f; d.v[i].y = (float)H - (i < 2 ? 5.0f : 25.0f);
      d.v[i].s = i == 0 || i == 3 ? 1.0f : 16.0f; d.v[i].t = i < 2 ? (float)TH - 15 : (float)TH + 5;
      for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
    }
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    expect(r == XC_TEXTURE_COORDINATES && c.count == 0, "B-04: wrap T MIRRORED with samples outside refused", r, 0);
    for (int i = 2; i < 4; i++) d.v[i].t = (float)TH;                                /* 15 rows over 20: inside, taken */
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    expect(r == XC_OK && c.count == 1 && c.layer[0].scaled, "B-04: wrap T MIRRORED with every sample inside taken", r, 0);
    /* REPEAT in s, one texel a pixel over the texture's width, shifted 0.6 texel: only the last column samples beyond it
       (TW + 0.1: GL wraps it to texel 0) */
    d.t.wrapT = 0x812f;
    d.t.wrapS = 0x2901;
    for (int i = 0; i < 4; i++) {
      d.v[i].x = i == 0 || i == 3 ? 5.0f : 5.0f + TW;
      d.v[i].s = i == 0 || i == 3 ? 0.6f : 0.6f + TW;
      d.v[i].t = i < 2 ? 2.0f : 12.0f;
    }
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    expect(r == XC_TEXTURE_COORDINATES && c.count == 0, "B-04: wrap S REPEAT with only the last column outside refused", r, 0);
    for (int i = 0; i < 4; i++) d.v[i].s -= 0.2f;                                    /* the last column at TW - 0.1: taken */
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    expect(r == XC_OK && c.count == 1 && c.layer[0].scaled, "B-04: wrap S REPEAT with the last column inside taken", r, 0);
  }
  printf("stretched (B-04 shadows and wraps): %u ALPHA shadows, %u copies with other wrap modes taken, %u refused (a sample outside); "
         "updates worst 0/1/2/3+: %u %u %u %u (%u single layers exact); %u edge samples left out of %u\n", shadows, wrapped, outside,
         hist[0], hist[1], hist[2], hist[3], exactOnes, edges, pixels);
}

/* C3: with the filter, what is taken now and what still refused; and xenos_compose_texels_taken. */
static void filterRefusals(void) {
  Draw d;
  XenosCompose c;
  static uint32_t region[ROW * TH];
  uint32_t sw, sh;
  xenos_compose_shader_filter = 1;
  for (unsigned n = 0; n < 40; n++) {
    makeStretch(&d, 1);
    d.s.scissorOn = 0; d.s.alphaTest = 0; d.t.internal = 0x8058; d.s.blendOn = 1;
    for (int i = 0; i < 4; i++) {                            /* fully visible, 30 x 20, 2.75 texels per pixel in x */
      d.v[i].x = i == 0 || i == 3 ? 2.0f : 32.0f; d.v[i].y = (float)H - (i < 2 ? 5.0f : 25.0f);
      d.v[i].s = i == 0 || i == 3 ? 1.0f : 1.0f + 30 * 2.75f; d.v[i].t = i < 2 ? 2.0f : 12.0f;
      for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
    }
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 && c.layer[0].linear, "C3: a shrinking linear copy taken", n, 0);
    d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
    xenos_compose_begin(&c, W, H);
    {
      const int taken = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 && c.layer[0].alphaTest;
      expect(taken, "C3: alpha-tested blended linear RGBA taken", n, 0);
      if (!taken) continue;
    }
    xenos_compose_source_size(&c.layer[0], &sw, &sh);
    for (uint32_t i = 0; i < sw * sh; i++) { const uint32_t a = rnd(256); region[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1); }
    expect(xenos_compose_texels_taken(&c, region) && c.reason == XC_OK && c.count == 1, "C3: premultiplied texels kept", n, 0);
    region[rnd(sw * sh)] = 0x10ff0000u >> (8 * rnd(3));    /* one texel with a colour above its alpha */
    expect(!xenos_compose_texels_taken(&c, region) && c.reason == XC_ALPHA_TEST && c.count == 0, "C3: a texel not premultiplied refuses the update", n, 0);
    d.s.blendOn = 0;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST && c.count == 0, "C3: alpha-tested unblended linear RGBA refused", n, 0);
    d.s.alphaTest = 0; d.s.blendOn = 1; d.t.minFilter = d.t.magFilter = 0x2600;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_SHRINKING_STRETCH, "C3: a shrinking nearest copy still refused", n, 0);
    d.t.minFilter = d.t.magFilter = 0x2601;
    xenos_compose_shader_filter = 0;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_LINEAR_STRETCH, "C3: without the filter linear still refused", n, 0);
    xenos_compose_shader_filter = 1;
  }
  /* a nearest alpha-tested layer: its texels are not looked at */
  d.s.alphaTest = 1; d.s.alphaFunc = 0x204; d.t.minFilter = d.t.magFilter = 0x2600;
  for (int i = 0; i < 4; i++) d.v[i].s = i == 0 || i == 3 ? 1.0f : 16.0f;                  /* 1/2 texel per pixel */
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 && !c.layer[0].linear, "C3: the nearest alpha-tested copy", 0, 0);
  region[0] = 0x00ffffffu;
  expect(xenos_compose_texels_taken(&c, region) && c.count == 1, "C3: a nearest layer's texels looked at", 0, 0);
  xenos_compose_shader_filter = 0;
}

/* C2: what the stretched path must refuse, with its reason. */
static void stretchRefusals(void) {
  static const char *names[] = { "wrap REPEAT with a sample outside", "wrap T CLAMP filtered", "min and mag differ", "a mipmap filter",
                                 "s changes along y", "t changes along x", "linear filtering", "alpha test with fade", "an alpha texture filtered",
                                 "s too steep", "shrinks in x", "shrinks in y" };
  for (unsigned which = 0; which < sizeof names / sizeof names[0]; which++)
    for (unsigned n = 0; n < 40; n++) {
      Draw d;
      XenosCompose c;
      XenosComposeReason want = XC_TEXTURE_COORDINATES, got;
      makeStretch(&d, 0);
      d.s.scissorOn = 0;
      d.s.alphaTest = 0;
      d.t.internal = 0x8058;
      for (int i = 0; i < 4; i++) {                          /* fully visible, 30 x 20, 2:1 */
        d.v[i].x = i == 0 || i == 3 ? 2.0f : 32.0f; d.v[i].y = (float)H - (i < 2 ? 5.0f : 25.0f);
        d.v[i].s = i == 0 || i == 3 ? 1.0f : 16.0f; d.v[i].t = i < 2 ? 2.0f : 12.0f;          /* 1/2 texel per pixel */
        for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
      }
      xenos_compose_begin(&c, W, H);
      expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 && c.layer[0].scaled, "C2: the plain stretched copy", which, n);
      switch (which) {
        case 0: d.t.wrapS = 0x2901; d.v[0].s = d.v[3].s = -0.5f; break;                  /* B-04: inside is taken */
        case 1: d.t.wrapT = 0x2900; d.t.minFilter = d.t.magFilter = 0x2601; break;
        case 2: d.t.magFilter = d.t.minFilter == 0x2600 ? 0x2601 : 0x2600; break;
        case 3: d.t.minFilter = d.t.magFilter = 0x2703; break;
        case 4: d.v[2].s += 3; break;
        case 5: d.v[1].t += 0.5f; break;
        case 6: d.t.minFilter = d.t.magFilter = 0x2601; want = XC_LINEAR_STRETCH; break;
        case 7: d.s.alphaTest = 1; d.s.alphaFunc = 0x204; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 0.6f; want = XC_ALPHA_TEST; break;
        case 8: d.s.alphaTest = 1; d.s.alphaFunc = 0x204; d.s.env[0] = 0x21000000; d.t.internal = d.t.format = 0x1906; d.t.type = 0x1401;
                for (int i = 0; i < 4; i++) { d.v[i].color[0] = d.v[i].color[1] = d.v[i].color[2] = 0; }
                d.t.minFilter = d.t.magFilter = 0x2601;                                    /* B-04: nearest is taken */
                break;
        case 9: d.v[1].s = d.v[2].s = 3e6f; break;
        case 10: d.v[1].s = d.v[2].s = 31.1f; want = XC_SHRINKING_STRETCH; break;          /* 30.1 texels over 30 pixels */
        case 11: d.v[2].t = d.v[3].t = -18.5f; want = XC_SHRINKING_STRETCH; break;         /* mirrored, 20.5 over 20 */
      }
      xenos_compose_begin(&c, W, H);
      got = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
      expect(got == want && c.count == 0, names[which], got, want);
    }
}

static void refusals(void) {
  static unsigned hit[XC_REASONS];
  unsigned n, i;
  for (n = 0; n < 4000; n++) {
    Draw d;
    XenosCompose c;
    XenosComposeReason want = XC_OK, got;
    const XenosGLDTexture *t;
    uint32_t count = 4;
    const unsigned which = n % 40;
    do makeDraw(&d); while (((which >= 15 && which <= 27) || (which >= 31 && which <= 34) || which >= 38) && !d.textured);
    d.s.scissorOn = 0;
    for (i = 0; i < 4; i++) if (d.textured) { d.v[i].color[0] = d.v[i].color[1] = d.v[i].color[2] = d.v[i].color[3] = 1; }
    if (d.textured) {                    /* fully visible and inside the texture */
      const float xs[4] = { 2, 30, 30, 2 }, ys[4] = { 5, 5, 25, 25 };
      for (i = 0; i < 4; i++) { d.v[i].x = xs[i]; d.v[i].y = (float)H - ys[i]; d.v[i].s = xs[i] + 3; d.v[i].t = ys[i] + 4; }
    } else {
      const float xs[4] = { 2, 30, 30, 2 }, ys[4] = { 5, 5, 25, 25 };
      for (i = 0; i < 4; i++) { d.v[i].x = xs[i]; d.v[i].y = (float)H - ys[i]; }
    }
    t = d.textured ? &d.t : NULL;
    switch (which) {
      case 0: d.slot = rnd(2) ? 12 : 13; want = XC_SLOT; break;
      case 1: d.slot = 1; want = XC_SLOT; break;
      case 2: count = 3 + 2 * rnd(2); want = XC_VERTICES; break;
      case 3: d.v[rnd(4)].w = 1.5f; want = XC_W; break;
      case 4: d.v[1].x += 0.5f; want = XC_PIXELS; break;
      case 5: d.v[2].y += 0.25f; want = XC_PIXELS; break;
      case 6: d.v[1].x += 3; d.v[1].s += 3; want = XC_SHAPE; break;
      case 7: d.v[1].y += 4; d.v[1].t -= 4; want = XC_SHAPE; break;
      case 8: d.v[2].color[rnd(4)] += 0.1f; want = XC_COLOR; break;
      case 9: for (i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 0.5f; want = XC_COLOR; break;
      case 10: d.s.alphaTest = 1; d.s.alphaFunc = 0x204; d.s.alphaRef = 0.5f; want = XC_ALPHA_TEST; break;
      case 11: if (rnd(2)) d.s.depthTest = 1; else d.s.fog = 1; want = XC_TESTS; break;
      case 12: if (rnd(2)) d.s.stencilTest = 1; else d.s.logicOp = 1; want = XC_TESTS; break;
      case 13: d.s.colorMask = 7 + 2 * rnd(2); if (d.s.colorMask == 9) d.s.colorMask = 11; if ((d.s.colorMask & 14) == 14) d.s.colorMask = 12; want = XC_MASK; break;
      case 14: if (rnd(2)) d.s.polygonFront = 0x1b01; else d.s.polygonBack = 0x1b00; want = XC_POLYGON; break;
      case 15: d.s.targets[0] = 2; want = XC_TARGET; break;
      case 16: d.s.env[0] = rnd(2) ? 0x1e010000 : 0x0be20000; want = XC_ENVIRONMENT; break;
      case 17: memcpy(d.s.env, kSetA, sizeof kSetA); d.s.env[1 + rnd(9)] ^= 0x00010001; want = XC_ENVIRONMENT; break;
      case 18: memcpy(d.s.env, kSetA, sizeof kSetA); d.s.env[4] = 0x85768576; want = XC_ENVIRONMENT; break;
      case 19: t = NULL; want = XC_TEXTURE_MISSING; break;
      case 20: if (rnd(3) == 0) d.t.internal = 0x8051; else if (rnd(2)) d.t.format = 0x1908; else d.t.type = 0x1401; want = XC_TEXTURE_FORMAT; break;
      case 21: if (rnd(2)) d.t.row = TW - 1; else d.t.picture = 0; want = XC_TEXTURE_SIZE; break;
      case 22: d.v[rnd(4)].s += 1; want = XC_TEXTURE_COORDINATES; break;
      case 23: d.v[rnd(4)].t += 0.3f; want = XC_TEXTURE_COORDINATES; break;
      case 24: d.t.width = 20; d.t.row = 75; want = XC_TEXTURE_SIZE; break;
      case 25: for (i = 0; i < 4; i++) d.v[i].color[0] = 0.4f; want = XC_COLOR; break;
      case 26: d.s.targets[1] = 4; want = XC_UNIT1; break;
      case 27: for (i = 0; i < 4; i++) d.v[i].t = 2 * d.v[i].t; want = XC_TEXTURE_COORDINATES; break;
      case 28: d.s.blendOn = 1; d.s.dstRGB = 1; want = XC_BLEND; break;
      case 29: d.s.blendOn = 1; d.s.srcRGB = d.s.srcA = 0x306; want = XC_BLEND; break;
      case 31: for (i = 0; i < 4; i++) d.v[i].s -= 8; want = XC_TEXTURE_SIZE; break;          /* left of the texture */
      case 32: for (i = 0; i < 4; i++) d.v[i].t -= 12; want = XC_TEXTURE_SIZE; break;         /* above it */
      case 33: d.t.height = 20; want = XC_TEXTURE_SIZE; break;                                  /* below it */
      case 34: d.s.blendOn = 1; d.s.srcRGB = d.s.srcA = 0x302; d.s.dstRGB = d.s.dstA = 0x303; want = XC_BLEND; break;
      case 35: d.s.blendOn = 1; d.s.srcRGB = 1; d.s.srcA = 0x302; d.s.dstRGB = d.s.dstA = 0x303; want = XC_BLEND; break;
      case 36: d.s.blendOn = 1; d.s.srcRGB = d.s.srcA = 1; d.s.dstRGB = 0x303; d.s.dstA = 0x301; want = XC_BLEND; break;
      case 37: d.s.blendOn = 1; d.s.srcRGB = d.s.srcA = 1; d.s.dstRGB = d.s.dstA = 1; want = XC_BLEND; break;
      case 30: d.s.shade = 0; want = XC_SHADE; break;
      case 38:                                               /* stretched 2:1 in x, opaque BGRA, clamped, linear */
        d.t.internal = 0x8058; d.t.format = 0x80e1; d.t.type = 0x8367; d.s.alphaTest = 0;
        d.t.minFilter = d.t.magFilter = 0x2601; d.t.wrapS = d.t.wrapT = 0x812f;
        for (i = 0; i < 4; i++) d.v[i].s = 3 + 2 * (d.v[i].x - 2);
        want = XC_LINEAR_STRETCH; break;
      case 39:                                               /* the same, nearest: it shrinks */
        d.t.internal = 0x8058; d.t.format = 0x80e1; d.t.type = 0x8367; d.s.alphaTest = 0;
        d.t.minFilter = d.t.magFilter = 0x2600; d.t.wrapS = d.t.wrapT = 0x812f;
        for (i = 0; i < 4; i++) d.v[i].s = 3 + 2 * (d.v[i].x - 2);
        want = XC_SHRINKING_STRETCH; break;
    }
    if (which == 34 && d.textured == 0) continue;
    if (which == 28) { d.s.srcRGB = d.s.srcA = 1; d.s.dstRGB = 1; d.s.dstA = 0x303; }
    if (which >= 8 && which <= 9 && d.textured == 0 && which == 9) { /* a fill of 0.5: 127.5 of 255 is no level */ }
    xenos_compose_begin(&c, W, H);
    got = xenos_compose_draw(&c, d.slot, d.v, count, &d.s, t);
    expect(got == want, xenos_compose_name(got), which, got);
    expect(c.reason == want && c.count == 0 && c.refusedAt == 1, "the update is not refused as a whole", which, c.count);
    hit[want]++;
    if (want != XC_OK) {                 /* it stays refused, and a good drawing after it changes nothing */
      makeDraw(&d);
      got = xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL);
      expect(got == want && c.count == 0 && c.refusedAt == 1 && c.drawn == 2, "a refused update is taken again", which, got);
    }
  }
  for (i = 1; i < XC_REASONS; i++) if (i != XC_TOO_MANY && i != XC_AREA) expect(hit[i] != 0, "a reason never happened", i, 0);
  {                                      /* the limit of layers, and one more */
    XenosCompose c;
    Draw d;
    int full = 0;
    xenos_compose_begin(&c, W, H);
    memset(&d, 0, sizeof d);
    plainState(&d.s);
    for (i = 0; i < 4; i++) { d.v[i].x = i == 0 || i == 3 ? 1.0f : 5.0f; d.v[i].y = i < 2 ? 5.0f : 1.0f; d.v[i].w = 1; }
    for (n = 0; n < XC_DEFAULT_LAYERS; n++) full += xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_OK;
    expect(full == XC_DEFAULT_LAYERS && c.count == XC_DEFAULT_LAYERS, "XC_DEFAULT_LAYERS layers", full, c.count);
    expect(full >= 100, "C1: at least 100 layers (the magnified Dock drew up to 90, h9)", full, 100);
    expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_TOO_MANY && c.count == 0, "one layer more than the limit", 0, 0);
    /* r14: "layers" raises the limit to XC_MAX_LAYERS (the Dock's six updates of queue 77) */
    xenos_compose_max_layers = XC_MAX_LAYERS;
    xenos_compose_begin(&c, W, H);
    for (full = 0, n = 0; n < XC_MAX_LAYERS; n++) full += xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_OK;
    expect(full == XC_MAX_LAYERS && c.count == XC_MAX_LAYERS, "r14: XC_MAX_LAYERS layers with layers", full, c.count);
    expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_TOO_MANY && c.count == 0, "r14: one more than XC_MAX_LAYERS", 0, 0);
    xenos_compose_max_layers = XC_DEFAULT_LAYERS;
    xenos_compose_begin(&c, W, H);
    d.s.scissorOn = 1; d.s.scissorX = 70000; d.s.scissorW = 5;
    expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_AREA, "a scissor that is not one", 0, 0);
    /* Nothing visible is fine and gives no layer; a rectangle without area, too. */
    xenos_compose_begin(&c, W, H);
    d.s.scissorX = 80; d.s.scissorW = 5; d.s.scissorH = 5;
    expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_OK && c.count == 0 && c.reason == XC_OK, "nothing visible", 0, 0);
    d.s.scissorOn = 0;
    d.v[1].x = d.v[2].x = 1;
    d.s.blendOn = 1; d.s.dstRGB = 1;    /* a state that would be refused; GL draws nothing of it all the same */
    expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, NULL) == XC_OK && c.count == 0, "no area", 0, 0);
  }
  for (i = 0; i < XC_REASONS; i++) expect(xenos_compose_name((XenosComposeReason)i)[0] != '?', "a reason without a name", i, 0);
}

static void alphaTests(void) {
  Draw d;
  XenosCompose c;
  memset(&d, 0, sizeof d);
  plainState(&d.s);
  d.s.targets[0] = 4;
  d.s.alphaTest = 1;
  d.s.alphaFunc = 0x204;
  d.t.picture = 0x1000;
  d.t.width = d.t.height = d.t.row = 8;
  d.t.minFilter = d.t.magFilter = 0x2600;
  d.t.internal = 0x8058;
  d.t.format = 0x80e1;
  d.t.type = 0x8367;
  for (int i = 0; i < 4; i++) {
    d.v[i].s = d.v[i].x = i == 0 || i == 3 ? 0 : 8;
    d.v[i].t = i < 2 ? 0 : 8;
    d.v[i].y = H - d.v[i].t;
    d.v[i].w = 1;
    for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
  }
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 &&
         c.layer[0].alphaTest && c.layer[0].source == XC_SOURCE_ARGB, "alpha-tested RGBA copy", 0, 0);
  memcpy(d.s.env, kSetA, sizeof kSetA);
  d.s.env[4] = 0x85768576;
  d.s.envAlpha = 1.0f;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 &&
         c.layer[0].source == XC_SOURCE_OPAQUE, "window backing store uses constant alpha 1", 0, 0);
  d.s.envAlpha = 0.5f;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_ENVIRONMENT, "different constant alpha refused", 0, 0);
  d.s.env[0] = 0x21000000;
  d.t.internal = 0x8051;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 &&
         c.layer[0].source == XC_SOURCE_OPAQUE, "RGB8 with opaque source alpha", 0, 0);
  d.t.internal = d.t.format = 0x1906;
  d.t.type = 0x1401;
  d.s.blendOn = 1;
  for (int i = 0; i < 4; i++) d.v[i].color[0] = d.v[i].color[1] = d.v[i].color[2] = 0;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_OK && c.count == 1 &&
         c.layer[0].source == XC_SOURCE_ALPHA && c.layer[0].mode == XC_PREMULTIPLIED, "alpha-tested black shadow", 0, 0);
  d.t.magFilter = 0x2601;
  xenos_compose_begin(&c, W, H);
  expect(xenos_compose_draw(&c, XC_SLOT_QUADS, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "filtered alpha is refused", 0, 0);
}

/* B-04 (2026-12-04): a 1:1 nearest quad at a fractional texture offset (the Dock's labels, b03-2) and a faded alpha-tested
   premultiplied copy (the Dock's fading labels). Both one layer over a random picture, judged against GL's picture. */
static void quad(Draw *d, int x, int y, int w, int h, double ds, double dt) {
  memset(d, 0, sizeof *d);
  plainState(&d->s);
  d->textured = 1;
  d->slot = XC_SLOT_QUADS;
  d->s.targets[0] = 4;
  d->t.picture = 0x1000;
  d->t.width = TW; d->t.height = TH; d->t.row = ROW;
  d->t.minFilter = d->t.magFilter = 0x2600;
  d->t.wrapS = d->t.wrapT = 0x812f;
  d->t.internal = 0x8058; d->t.format = 0x80e1; d->t.type = 0x8367;
  for (int i = 0; i < 4; i++) {
    const int right = i == 1 || i == 2, bottom = i >= 2;
    d->v[i].x = (float)(x + (right ? w : 0));
    d->v[i].y = (float)(H - (y + (bottom ? h : 0)));
    d->v[i].s = (float)(d->v[i].x + ds);
    d->v[i].t = (float)(y + (bottom ? h : 0) + dt);
    d->v[i].w = 1;
    for (int k = 0; k < 4; k++) d->v[i].color[k] = 1;
  }
}

static unsigned pictureDiff(void) {
  unsigned worst = 0;
  for (unsigned i = 0; i < W * H; i++)
    for (unsigned shift = 0; shift < 24; shift += 8) {
      const unsigned delta = (unsigned)abs((int)(gl[i] >> shift & 255) - (int)(mine[i] >> shift & 255));
      if (delta > worst) worst = delta;
    }
  return worst;
}

static int takenTexels(XenosCompose *c) {
  static uint32_t region[ROW * TH];
  const XenosComposeLayer *l = &c->layer[c->count - 1];
  const uint32_t sw = l->right - l->left, sh = l->bottom - l->top;
  for (uint32_t y = 0; y < sh; y++)
    for (uint32_t x = 0; x < sw; x++) region[y * sw + x] = texels[(l->srcY + y) * ROW + l->srcX + x];
  return xenos_compose_texels_taken(c, region);
}

static void b04Shift(void) {
  unsigned n, taken = 0, nearEdge = 0;
  for (n = 0; n < 1000; n++) {
    XenosCompose c;
    Draw d;
    const int w = 1 + (int)rnd(40), h = 1 + (int)rnd(30), x = (int)rnd(TW - w - 9), y = (int)rnd(TH - h - 9);
    const double fs = rnd(1000) / 1000.0, ft = rnd(1000) / 1000.0;
    const double ds = (double)rnd(8) + fs - 0.5, dt = (double)rnd(8) + ft - 0.5;   /* centre samples at frac fs, ft */
    const int alphaSource = (int)rnd(2), nearBoundary = fs < 1.0 / 64 || fs > 63.0 / 64 || ft < 1.0 / 64 || ft > 63.0 / 64;
    XenosComposeReason r;
    for (unsigned i = 0; i < ROW * TH; i++) {
      const uint32_t a = rnd(4) ? 255 : rnd(256);
      texels[i] = alphaSource ? a << 24 : (a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1));
    }
    for (unsigned i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    quad(&d, x, y, w, h, ds, dt);
    if (x + w + ds + 1 > TW || y + h + dt + 1 > TH) continue;
    d.s.blendOn = 1;
    if (alphaSource) {                   /* the labels' shadow: black, alpha-tested GL_ALPHA texture, premultiplied */
      d.t.internal = d.t.format = 0x1906; d.t.type = 0x1401;
      d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
      for (int i = 0; i < 4; i++) d.v[i].color[0] = d.v[i].color[1] = d.v[i].color[2] = 0;
    }
    memset(edge, 0, sizeof edge);
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    if (nearBoundary) {
      nearEdge++;
      /* near an edge it stays a stretched copy; since b04Stretch also from an ALPHA source (before: refused) */
      expect(r == XC_OK && c.count == 1 && c.layer[0].scaled, "B-04 shift: near an edge it stays a stretched copy", n, r);
      continue;
    }
    expect(r == XC_OK && c.count == 1 && !c.layer[0].scaled, "B-04 shift: a fractional 1:1 offset is a whole-texel copy", n, r);
    if (r != XC_OK || c.count != 1) continue;
    taken++;
    glDraw(&d);
    layersDraw(&c);
    expect(pictureDiff() <= 1, "B-04 shift: the picture differs from GL's", n, pictureDiff());
  }
  expect(taken > 700 && nearEdge > 5, "B-04 shift: cases of both kinds", taken, nearEdge);
}

static void b04Fade(void) {
  unsigned n, taken = 0, refused = 0;
  for (n = 0; n < 1000; n++) {
    XenosCompose c;
    Draw d;
    const int w = 1 + (int)rnd(40), h = 1 + (int)rnd(30), x = (int)rnd(TW - w), y = (int)rnd(TH - h);
    const unsigned level = rnd(255), bad = rnd(5) == 0;   /* level 0 to 254: a fade */
    XenosComposeReason r;
    for (unsigned i = 0; i < ROW * TH; i++) {
      const uint32_t a = rnd(3) ? rnd(256) : 0;
      texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1);
    }
    if (bad) texels[(y + rnd(h)) * ROW + x + rnd(w)] = 0x00010000u;      /* colour above alpha: not premultiplied */
    for (unsigned i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    quad(&d, x, y, w, h, 0, 0);
    d.s.blendOn = 1;
    d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = level / 255.0f;
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    expect(r == XC_OK && c.count == 1 && c.layer[0].droppedTest && !c.layer[0].alphaTest && c.layer[0].fade == 255 - level,
           "B-04 fade: a faded alpha-tested premultiplied copy is taken without the test", n, r);
    if (r != XC_OK || c.count != 1) continue;
    if (!takenTexels(&c)) {
      expect(bad && c.reason == XC_ALPHA_TEST, "B-04 fade: refused only for texels not premultiplied", n, c.reason);
      refused++;
      continue;
    }
    expect(!bad, "B-04 fade: texels not premultiplied were taken", n, 0);
    taken++;
    glDraw(&d);
    layersDraw(&c);
    expect(pictureDiff() <= 2, "B-04 fade: the picture differs from GL's by more than 2 (D-01, faded)", n, pictureDiff());
  }
  expect(taken > 600 && refused > 100, "B-04 fade: cases of both kinds", taken, refused);
  {                                      /* still refused: a faded straight blend, a faded linear filter */
    XenosCompose c;
    Draw d;
    quad(&d, 10, 10, 8, 8, 0, 0);
    d.s.blendOn = 1; d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 128 / 255.0f;
    d.t.magFilter = d.t.minFilter = 0x2601;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "B-04 fade: filtered and faded stays refused", 0, 0);
    d.t.magFilter = d.t.minFilter = 0x2600;
    d.s.blendOn = 0;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "B-04 fade: unblended and faded stays refused", 0, 0);
  }
}

/* Decision 16, route 1 (2026-12-07): a linear one-to-one alpha-tested premultiplied copy at opaque colour, taken without the
   test when every texel of alpha 0 has colour 0 (xenos_compose_alpha_zero_holds), judged against GL's picture; with a texel
   of alpha 0 and some colour it must fail the check (the CPU path draws it). Off: refused as before. */
static void alphaZero(void) {
  unsigned n, taken = 0, failed = 0;
  for (n = 0; n < 1000; n++) {
    XenosCompose c;
    Draw d;
    static uint32_t region[ROW * TH];
    const int w = 1 + (int)rnd(40), h = 1 + (int)rnd(30), x = (int)rnd(TW - w), y = (int)rnd(TH - h);
    const unsigned bad = rnd(5) == 0, above = rnd(2);    /* above: some texels with colour above alpha (allowed here) */
    XenosComposeReason r;
    int holds;
    for (unsigned i = 0; i < ROW * TH; i++) {
      const uint32_t a = rnd(3) ? rnd(256) : 0;
      const uint32_t top = above && a ? 255 : a;
      texels[i] = a << 24 | rnd(top + 1) << 16 | rnd(top + 1) << 8 | rnd(top + 1);
    }
    if (bad) texels[(y + rnd(h)) * ROW + x + rnd(w)] = 1u << (8 * rnd(3));   /* alpha 0, one colour 1 */
    for (unsigned i = 0; i < W * H; i++) gl[i] = mine[i] = rnd(1 << 24);
    quad(&d, x, y, w, h, 0, 0);
    d.t.minFilter = d.t.magFilter = 0x2601;
    d.s.blendOn = 1;
    d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
    xenos_compose_alpha_zero = 0;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "route 1 off: a linear alpha-tested copy is refused", n, 0);
    xenos_compose_alpha_zero = 1;
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    xenos_compose_alpha_zero = 0;
    expect(r == XC_OK && c.count == 1 && c.layer[0].alphaZero && !c.layer[0].alphaTest && !c.layer[0].droppedTest && !c.layer[0].scaled,
           "route 1: taken as a copy without the test", n, r);
    if (r != XC_OK || c.count != 1) continue;
    for (uint32_t yy = 0; yy < (uint32_t)h; yy++)
      for (uint32_t xx = 0; xx < (uint32_t)w; xx++) region[yy * (uint32_t)w + xx] = texels[(c.layer[0].srcY + yy) * ROW + c.layer[0].srcX + xx];
    holds = xenos_compose_alpha_zero_holds(&c.layer[0], region);
    expect(holds == !bad, "route 1: the check fails exactly for a texel of alpha 0 with colour", n, bad);
    expect(xenos_compose_texels_taken(&c, region), "route 1: the B-04 premultiplied check does not apply", n, 0);
    if (!holds) { failed++; continue; }
    taken++;
    glDraw(&d);
    layersDraw(&c);
    expect(pictureDiff() <= 1, "route 1: the picture differs from GL's", n, pictureDiff());
  }
  expect(taken > 600 && failed > 100, "route 1: cases of both kinds", taken, failed);
  {                                      /* still refused with the switch on: faded, straight blend, unblended, ALPHA source */
    XenosCompose c;
    Draw d;
    xenos_compose_alpha_zero = 1;
    quad(&d, 10, 10, 8, 8, 0, 0);
    d.t.minFilter = d.t.magFilter = 0x2601;
    d.s.blendOn = 1; d.s.alphaTest = 1; d.s.alphaFunc = 0x204;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 128 / 255.0f;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "route 1: faded stays refused", 0, 0);
    for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) d.v[i].color[k] = 1;
    d.s.blendOn = 0;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_ALPHA_TEST, "route 1: unblended stays refused", 0, 0);
    d.s.blendOn = 1; d.s.srcRGB = d.s.srcA = 0x302;
    xenos_compose_begin(&c, W, H);
    expect(xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t) == XC_BLEND, "route 1: straight blend of a texture stays refused", 0, 0);
    xenos_compose_alpha_zero = 0;
  }
}

int main(int argc, char **argv) {
  unsigned seeds = argc > 1 ? (unsigned)atoi(argv[1]) : 3000, n;
  xenos_2d_allow_fade = 1;
  refusals();
  exact();
  nearWhole();
  alphaTests();
  stretchRefusals();
  stretched(seeds, 0, 0);
  stretched(seeds, 1, 0);
  stretched(seeds, 0, 1);
  filterRefusals();
  for (n = 0; n < seeds; n++) { state32 = n * 2654435761u + 5; update(n); }
  expect(compared * 2 > seeds, "too few updates compared", compared, seeds);
  b04Shift();                            /* last, so the tests above keep their random sequences */
  b04Fade();
  b04Stretch(seeds);
  alphaZero();                           /* last: decision 16, route 1 */
  fractionalRefusals();                  /* r11, after everything else, so the tests above keep their random sequences */
  fractionalStretch(seeds, 0);
  fractionalStretch(seeds, 1);
  expect(wholePixels > 0 && wholeUnscaledDiffer == 0 && wholeWorst <= 1 && wholeDiffer * 1000u <= wholePixels,
         "r15: layers drawn from the whole texture as from their part", (long)wholeDiffer, (long)wholeWorst);
  printf("test-compose: r15 whole textures: %u pixels compared, %u differ (unscaled %u), worst %u\n", wholePixels, wholeDiffer,
         wholeUnscaledDiffer, wholeWorst);
  printf("test-compose: %s (%u updates compared, %u checks, %u failures)\n", failures ? "FAIL" : "PASS", compared, checks, failures);
  return failures != 0;
}
