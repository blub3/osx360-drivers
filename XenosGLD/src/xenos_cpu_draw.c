/*
 * xenos_cpu_draw.c: see xenos_cpu_draw.h.
 */
#include "xenos_cpu_draw.h"
#include <math.h>
#include <string.h>

const char *xenos_cpu_name(XenosCpuReason reason) {
  static const char *names[XCD_REASONS] = {"ok", "number of vertices", "texture environment", "combiner source", "combiner operand", "blend factor", "filter", "wrap mode",
                                           "texture", "alpha function", "a test, fog, logic operation or polygon mode", "a fragment program"};
  return (unsigned)reason < XCD_REASONS ? names[reason] : "?";
}

XenosCpuKind xenos_cpu_kind(const XenosCpuState *s) {
  int u, units = 0;
  for (u = 0; u < XCD_UNITS; u++) units += s->unit[u].enabled != 0;
  if (units >= 3) return XCK_THREE;
  if (units == 2) return XCK_TWO;
  if (units == 0) return XCK_FILL;
  for (u = 0; u < XCD_UNITS; u++)
    if (s->unit[u].enabled) return s->unit[u].texture.minFilter == XCD_LINEAR || s->unit[u].texture.magFilter == XCD_LINEAR ? XCK_ONE_LINEAR : XCK_ONE_NEAREST;
  return XCK_FILL;
}

const char *xenos_cpu_kind_name(XenosCpuKind kind) {
  static const char *names[XCK_KINDS] = {"fill", "one unit, nearest", "one unit, linear", "two units", "three units"};
  return (unsigned)kind < XCK_KINDS ? names[kind] : "?";
}

static int factorKnown(uint32_t f) { return f == XCD_ZERO || f == XCD_ONE || f == XCD_SRC_ALPHA || f == XCD_ONE_MINUS_SRC_ALPHA; }
static int operandKnown(uint32_t o, int alpha) {
  return o == XCD_SRC_ALPHA || o == XCD_ONE_MINUS_SRC_ALPHA || (!alpha && (o == XCD_SRC_COLOR || o == XCD_ONE_MINUS_SRC_COLOR));
}
static int combineKnown(uint32_t op) {
  return op == XCD_REPLACE || op == XCD_MODULATE || op == XCD_ADD || op == XCD_ADD_SIGNED || op == XCD_INTERPOLATE || op == XCD_SUBTRACT;
}
static int sourceKnown(const XenosCpuState *s, uint32_t source) {
  if (source == XCD_TEXTURE || source == XCD_CONSTANT || source == XCD_PRIMARY || source == XCD_PREVIOUS) return 1;
  return source >= XCD_TEXTURE0 && source < XCD_TEXTURE0 + XCD_UNITS && s->unit[source - XCD_TEXTURE0].enabled;
}

XenosCpuReason xenos_cpu_check(const XenosCpuState *s, uint32_t count) {
  int u, k;
  if (count < 3 || count > XCD_MAX_VERTICES) return XCD_COUNT;
  for (u = 0; u < XCD_UNITS; u++) {
    const XenosCpuUnit *n = &s->unit[u];
    if (!n->enabled) continue;
    if (!n->texture.pixels || (unsigned)n->texture.format > XCD_TEX_ALPHA || n->texture.width == 0 || n->texture.height == 0 ||
        n->texture.row < n->texture.width || n->texture.width > 16384 || n->texture.height > 16384)
      return XCD_BAD_TEXTURE;
    if ((n->texture.magFilter != XCD_NEAREST && n->texture.magFilter != XCD_LINEAR) || (n->texture.minFilter != XCD_NEAREST && n->texture.minFilter != XCD_LINEAR)) return XCD_FILTER;
    if ((n->texture.wrapS != XCD_CLAMP && n->texture.wrapS != XCD_CLAMP_TO_EDGE && n->texture.wrapS != XCD_CLAMP_TO_BORDER) ||
        (n->texture.wrapT != XCD_CLAMP && n->texture.wrapT != XCD_CLAMP_TO_EDGE && n->texture.wrapT != XCD_CLAMP_TO_BORDER)) return XCD_WRAP;
    if (n->mode == XCD_COMBINE) {
      int rgb, alpha;                    /* how many arguments: REPLACE 1, INTERPOLATE 3, the others 2 */
      if (!combineKnown(n->combineRGB) || !combineKnown(n->combineAlpha)) return XCD_MODE;
      rgb = n->combineRGB == XCD_REPLACE ? 1 : n->combineRGB == XCD_INTERPOLATE ? 3 : 2;
      alpha = n->combineAlpha == XCD_REPLACE ? 1 : n->combineAlpha == XCD_INTERPOLATE ? 3 : 2;
      for (k = 0; k < rgb; k++) { if (!sourceKnown(s, n->sourceRGB[k])) return XCD_SOURCE; if (!operandKnown(n->operandRGB[k], 0)) return XCD_OPERAND; }
      for (k = 0; k < alpha; k++) { if (!sourceKnown(s, n->sourceAlpha[k])) return XCD_SOURCE; if (!operandKnown(n->operandAlpha[k], 1)) return XCD_OPERAND; }
      if (!(n->scaleRGB == 1 || n->scaleRGB == 2 || n->scaleRGB == 4) || !(n->scaleAlpha == 1 || n->scaleAlpha == 2 || n->scaleAlpha == 4)) return XCD_MODE;
    } else if (n->mode != XCD_MODULATE && n->mode != XCD_REPLACE) {
      return XCD_MODE;
    }
  }
  if (s->blend && (!factorKnown(s->srcRGB) || !factorKnown(s->dstRGB) || !factorKnown(s->srcAlpha) || !factorKnown(s->dstAlpha))) return XCD_FACTOR;
  if (s->alphaTest && (s->alphaFunc < XCD_NEVER || s->alphaFunc > XCD_ALWAYS)) return XCD_FUNCTION;
  return XCD_OK;
}

static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* r13 (2026-12-13, the Dock look: 4.3 us per pixel on the Xbox, 1.46 on the G5): the same results with less work for a
   PowerPC. A channel's value i / 255.0 from a table of those same doubles (no division); floor() of a value in range by a
   32-bit conversion (no library call, no 64-bit conversion); the edge functions' signs without the division by the area. */
static double kChannel[256];
static int channelsMade;
static void makeChannels(void) {
  int i;
  for (i = 0; i < 256; i++) kChannel[i] = i / 255.0;
  channelsMade = 1;
}
static int64_t floorInt(double c) {     /* (int64_t)floor(c) */
  if (c > -1e9 && c < 1e9) {
    int32_t i = (int32_t)c;              /* towards zero; one less where that is above c */
    if ((double)i > c) i--;
    return i;
  }
  return (int64_t)floor(c);
}

static void texel(const XenosCpuTexture *t, int64_t x, int64_t y, double out[4]) {
  /* outside the texture (only with CLAMP and CLAMP_TO_BORDER): the border colour, which is (0, 0, 0, 0) */
  if (x < 0 || y < 0 || x >= (int64_t)t->width || y >= (int64_t)t->height) { out[0] = out[1] = out[2] = out[3] = 0; return; }
  const uint32_t index = (uint32_t)y * t->row + (uint32_t)x;
  if (t->format == XCD_TEX_ALPHA) {
    out[0] = out[1] = out[2] = 0;
    out[3] = kChannel[((const uint8_t *)t->pixels)[index]];
    return;
  }
  const uint32_t w = ((const uint32_t *)t->pixels)[index];
  out[0] = kChannel[w >> 16 & 255];
  out[1] = kChannel[w >> 8 & 255];
  out[2] = kChannel[w & 255];
  out[3] = kChannel[w >> 24];
}

/* One coordinate made into texel indices. Rectangle textures are not normalised. */
static int64_t wrapNearest(double c, uint32_t size, uint32_t wrap) {
  int64_t i;
  if (wrap == XCD_CLAMP_TO_BORDER) { if (c < 0 || c >= size) return -1; }
  else c = c < 0 ? 0 : c > size ? size : c;
  i = floorInt(c);
  if (wrap != XCD_CLAMP_TO_BORDER && i >= (int64_t)size) i = (int64_t)size - 1;
  return i;
}

static void linearIndices(double c, uint32_t size, uint32_t wrap, int64_t *i0, int64_t *i1, double *a) {
  double u = c;
  if (wrap == XCD_CLAMP_TO_EDGE) u = u < 0.5 ? 0.5 : u > size - 0.5 ? size - 0.5 : u;
  else if (wrap == XCD_CLAMP) u = u < 0 ? 0 : u > size ? size : u;
  u -= 0.5;
  *i0 = floorInt(u);
  *i1 = *i0 + 1;
  *a = u - (*i0 > -1000000000 && *i0 < 1000000000 ? (double)(int32_t)*i0 : floor(u));   /* r13: floor(u), without a 64-bit conversion */
  if (wrap == XCD_CLAMP_TO_EDGE) {
    if (*i0 < 0) *i0 = 0;
    if (*i1 > (int64_t)size - 1) *i1 = (int64_t)size - 1;
  }
}

static void sample(const XenosCpuTexture *t, double s, double tt, int linear, double out[4]) {
  if (!linear) {
    const int64_t x = wrapNearest(s, t->width, t->wrapS), y = wrapNearest(tt, t->height, t->wrapT);
    texel(t, x, y, out);
  } else {
    int64_t x0, x1, y0, y1;
    double a, b, c00[4], c10[4], c01[4], c11[4];
    int k;
    linearIndices(s, t->width, t->wrapS, &x0, &x1, &a);
    linearIndices(tt, t->height, t->wrapT, &y0, &y1, &b);
    texel(t, x0, y0, c00); texel(t, x1, y0, c10); texel(t, x0, y1, c01); texel(t, x1, y1, c11);
    for (k = 0; k < 4; k++) out[k] = (1 - a) * (1 - b) * c00[k] + a * (1 - b) * c10[k] + (1 - a) * b * c01[k] + a * b * c11[k];
  }
  /* The texture source alpha of RGB is 1, including samples that use a border colour. */
  if (t->format == XCD_TEX_RGB) out[3] = 1;
}

static double factor(uint32_t f, double srcAlpha) {
  return f == XCD_ZERO ? 0 : f == XCD_ONE ? 1 : f == XCD_SRC_ALPHA ? srcAlpha : 1 - srcAlpha;
}

static double operand(const double c[4], uint32_t o, int channel) {
  switch (o) {
    case XCD_SRC_COLOR: return c[channel];
    case XCD_ONE_MINUS_SRC_COLOR: return 1 - c[channel];
    case XCD_SRC_ALPHA: return c[3];
    default: return 1 - c[3];
  }
}

static double combine(uint32_t op, double a0, double a1, double a2) {
  switch (op) {
    case XCD_REPLACE: return a0;
    case XCD_MODULATE: return a0 * a1;
    case XCD_ADD: return a0 + a1;
    case XCD_ADD_SIGNED: return a0 + a1 - 0.5;
    case XCD_SUBTRACT: return a0 - a1;
    default: return a0 * a2 + a1 * (1 - a2);
  }
}

static uint32_t channel8(double v) { return (uint32_t)(int32_t)(clamp01(v) * 255 + 0.5); }   /* 0 to 255.5: truncation is floor */

/* The alpha test compares at the framebuffer's 8 bits, as GLRendererFloat does (r3c, update 71: an alpha of 157.3/255 does not pass
   GREATER 157/255 there). */
static int alphaPasses(uint32_t f, double alpha, double reference) {
  const uint32_t a = channel8(alpha), ref = channel8(reference);
  switch (f) {
    case XCD_NEVER: return 0;
    case XCD_LESS: return a < ref;
    case XCD_EQUAL: return a == ref;
    case XCD_LEQUAL: return a <= ref;
    case XCD_GREATER: return a > ref;
    case XCD_NOTEQUAL: return a != ref;
    case XCD_GEQUAL: return a >= ref;
    default: return 1;
  }
}

/* Partial derivatives of an attribute over a triangle (constant without perspective). */
typedef struct { double a, b, c; } Plane;           /* value = a * x + b * y + c */
static Plane plane(const XenosCpuVertex *p0, const XenosCpuVertex *p1, const XenosCpuVertex *p2, double v0, double v1, double v2, double area) {
  Plane p;
  p.a = ((v1 - v0) * (p2->y - p0->y) - (v2 - v0) * (p1->y - p0->y)) / area;
  p.b = ((v2 - v0) * (p1->x - p0->x) - (v1 - v0) * (p2->x - p0->x)) / area;
  p.c = v0 - p.a * p0->x - p.b * p0->y;
  return p;
}

static uint32_t triangle(const XenosCpuTarget *target, const XenosCpuState *s, const XenosCpuVertex *p0, const XenosCpuVertex *p1, const XenosCpuVertex *p2,
                         const double flatColor[4]) {
  const double area = (p1->x - p0->x) * (p2->y - p0->y) - (p2->x - p0->x) * (p1->y - p0->y);
  Plane color[4], st[XCD_UNITS][2];
  int linearMin[XCD_UNITS];
  double minX, maxX, minY, maxY;
  int64_t x0, x1, y0, y1, px, py;
  uint32_t written = 0;
  int k, u;
  if (!(fabs(area) > 1e-12)) return 0;
  for (k = 0; k < 4; k++) color[k] = plane(p0, p1, p2, p0->color[k], p1->color[k], p2->color[k], area);
  for (u = 0; u < XCD_UNITS; u++) {
    double rho;
    for (k = 0; k < 2; k++) st[u][k] = plane(p0, p1, p2, p0->st[u][k], p1->st[u][k], p2->st[u][k], area);
    /* the scale factor of the texture over the triangle; above 1 (after the bias) is minification */
    rho = fmax(sqrt(st[u][0].a * st[u][0].a + st[u][1].a * st[u][1].a), sqrt(st[u][0].b * st[u][0].b + st[u][1].b * st[u][1].b));
    linearMin[u] = rho > 0 && log2(rho) + s->unit[u].lodBias > 0;
  }
  minX = fmin(p0->x, fmin(p1->x, p2->x)); maxX = fmax(p0->x, fmax(p1->x, p2->x));
  minY = fmin(p0->y, fmin(p1->y, p2->y)); maxY = fmax(p0->y, fmax(p1->y, p2->y));
  x0 = (int64_t)floor(minX - 0.5) - 1; x1 = (int64_t)ceil(maxX + 0.5) + 1;
  y0 = (int64_t)floor(minY - 0.5) - 1; y1 = (int64_t)ceil(maxY + 0.5) + 1;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > (int64_t)target->width) x1 = (int64_t)target->width;
  if (y1 > (int64_t)target->height) y1 = (int64_t)target->height;
  for (py = y0; py < y1; py++) {            /* py: window row from the bottom */
    const double cy = (double)(int32_t)py + 0.5;    /* r13: whole numbers and halves are exact; no 64-bit conversion per pixel */
    double cx = (double)(int32_t)x0 - 0.5;
    for (px = x0; px < x1; px++) {
      cx += 1;
      double e[3], frag[4], prev[4], tex[XCD_UNITS][4];
      const XenosCpuVertex *q[3] = {p0, p1, p2};
      int inside = 1, i;
      uint32_t *pixel, old, out;
      /* the edge functions; centres exactly on an edge belong to the triangle if it is a top or a left edge. Only their
         signs count: the sign of n / area is the sign of n times area's, and it is 0 exactly where n is (n's smallest size
         and area's largest keep the quotient far from underflow). */
      for (i = 0; i < 3 && inside; i++) {
        const XenosCpuVertex *a = q[(i + 1) % 3], *b = q[(i + 2) % 3];
        double dx = b->x - a->x, dy = b->y - a->y;
        e[i] = (a->x - cx) * (b->y - cy) - (b->x - cx) * (a->y - cy);
        if (e[i] != 0 && (e[i] < 0) != (area < 0)) inside = 0;
        else if (e[i] == 0) {
          if (area < 0) { dx = -dx; dy = -dy; }
          inside = dy > 0 || (dy == 0 && dx < 0);
        }
      }
      if (!inside) continue;
      if (s->scissor && (px < s->scissorX || px >= (int64_t)s->scissorX + s->scissorW || py < s->scissorY || py >= (int64_t)s->scissorY + s->scissorH)) continue;
      for (k = 0; k < 4; k++) frag[k] = clamp01(flatColor ? flatColor[k] : color[k].a * cx + color[k].b * cy + color[k].c);
      for (u = 0; u < XCD_UNITS; u++)
        if (s->unit[u].enabled) {
          const XenosCpuTexture *t = &s->unit[u].texture;
          const int linear = (linearMin[u] ? t->minFilter : t->magFilter) == XCD_LINEAR;
          sample(t, st[u][0].a * cx + st[u][0].b * cy + st[u][0].c, st[u][1].a * cx + st[u][1].b * cy + st[u][1].c, linear, tex[u]);
        }
      memcpy(prev, frag, sizeof prev);
      for (u = 0; u < XCD_UNITS; u++) {
        const XenosCpuUnit *n = &s->unit[u];
        double next[4];
        if (!n->enabled) continue;
        if (n->mode != XCD_COMBINE) {
          if (n->mode == XCD_REPLACE) {
            memcpy(next, tex[u], sizeof next);
            if (n->texture.format == XCD_TEX_RGB) next[3] = prev[3];
          } else {
            for (k = 0; k < 4; k++) next[k] = prev[k] * tex[u][k];
          }
          /* An alpha-only texture leaves the fragment RGB alone in REPLACE and MODULATE. */
          if (n->texture.format == XCD_TEX_ALPHA) memcpy(next, prev, 3 * sizeof next[0]);
        } else {
          const double *source[2][3];
          int part;
          for (part = 0; part < 2; part++)
            for (k = 0; k < 3; k++) {
              const uint32_t src = part ? n->sourceAlpha[k] : n->sourceRGB[k];
              source[part][k] = src == XCD_TEXTURE ? tex[u] : src == XCD_CONSTANT ? n->constant : src == XCD_PRIMARY ? frag :
                                src == XCD_PREVIOUS ? prev : tex[src - XCD_TEXTURE0 < XCD_UNITS ? src - XCD_TEXTURE0 : 0];
            }
          for (k = 0; k < 3; k++)
            next[k] = clamp01(n->scaleRGB * combine(n->combineRGB, operand(source[0][0], n->operandRGB[0], k), operand(source[0][1], n->operandRGB[1], k),
                                                    operand(source[0][2], n->operandRGB[2], k)));
          next[3] = clamp01(n->scaleAlpha * combine(n->combineAlpha, operand(source[1][0], n->operandAlpha[0], 3), operand(source[1][1], n->operandAlpha[1], 3),
                                                    operand(source[1][2], n->operandAlpha[2], 3)));
        }
        memcpy(prev, next, sizeof prev);
      }
      if (s->alphaTest && !alphaPasses(s->alphaFunc, prev[3], s->alphaRef)) continue;
      pixel = &target->pixels[(target->height - 1 - (uint32_t)py) * target->width + (uint32_t)px];
      old = *pixel;
      out = 0;
      for (k = 0; k < 4; k++) {
        const unsigned shift = k == 3 ? 24 : 16 - 8 * (unsigned)k, bit = k == 3 ? 1 : 8 >> k;
        const double d = kChannel[old >> shift & 255];
        double v = prev[k];
        if (s->blend) v = prev[k] * factor(k == 3 ? s->srcAlpha : s->srcRGB, prev[3]) + d * factor(k == 3 ? s->dstAlpha : s->dstRGB, prev[3]);
        out |= ((s->colorMask & bit) ? channel8(v) : (old >> shift & 255)) << shift;
      }
      *pixel = out;
      written++;
    }
  }
  return written;
}

uint32_t xenos_cpu_draw(const XenosCpuTarget *target, const XenosCpuState *s, const XenosCpuVertex *v, uint32_t count, uint32_t provoking) {
  uint32_t i, written = 0;
  double flatColor[4];
  if (xenos_cpu_check(s, count) != XCD_OK || provoking >= count) return 0;
  if (!channelsMade) makeChannels();
  for (i = 0; i < 4; i++) flatColor[i] = clamp01(v[provoking].color[i]);
  for (i = 1; i + 1 < count; i++) written += triangle(target, s, &v[0], &v[i], &v[i + 1], s->flat ? flatColor : NULL);
  return written;
}
