/*
 * xenos_warp.h
 * libxenos: r12's warps (xenos_2d.h, Xenos2DOp.warp): which pixels a warp has and its texture coordinates there, as the GLD's
 * CPU path (XenosGLD/src/xenos_cpu_draw.c) decides them. Inline, so that the GLD's compose step can use it without the 2D
 * path's objects. Portable C99.
 */
#ifndef xenos_warp_h
#define xenos_warp_h
#include <math.h>
#include <stdint.h>
#include "xenos_2d.h"

/* r12: a warp's triangle as the GLD's CPU path takes it (xenos_cpu_draw.c, triangle()): corners (0, 1, 2) or (0, 2, 3) in GL's
   window coordinates, the same doubles and the same order of operations, so that the same pixels are inside. */
typedef struct { double x[3], y[3], area; } WarpTriangle;
static inline int warpTriangle(const Xenos2DOp *op, uint32_t tri, WarpTriangle *w) {
  const uint32_t k[3] = { 0, 1 + tri, 2 + tri };
  for (unsigned i = 0; i < 3; i++) {
    w->x[i] = op->wx[k[i]];
    w->y[i] = op->wy[k[i]];
  }
  w->area = (w->x[1] - w->x[0]) * (w->y[2] - w->y[0]) - (w->x[2] - w->x[0]) * (w->y[1] - w->y[0]);
  return fabs(w->area) > 1e-12;
}

/* The centre (cx, cy) is inside; on an edge only if it is a top or a left one. */
static inline int warpInside(const WarpTriangle *w, double cx, double cy) {
  for (unsigned i = 0; i < 3; i++) {
    const unsigned a = (i + 1) % 3, b = (i + 2) % 3;
    double dx = w->x[b] - w->x[a], dy = w->y[b] - w->y[a];
    const double e = ((w->x[a] - cx) * (w->y[b] - cy) - (w->x[b] - cx) * (w->y[a] - cy)) / w->area;
    if (e < 0) return 0;
    if (e == 0) {
      if (w->area < 0) { dx = -dx; dy = -dy; }
      if (!(dy > 0 || (dy == 0 && dx < 0))) return 0;
    }
  }
  return 1;
}

/* An attribute over the triangle: value = p[0] x + p[1] y + p[2]. */
static inline void warpPlane(const WarpTriangle *w, double v0, double v1, double v2, double p[3]) {
  p[0] = ((v1 - v0) * (w->y[2] - w->y[0]) - (v2 - v0) * (w->y[1] - w->y[0])) / w->area;
  p[1] = ((v2 - v0) * (w->x[1] - w->x[0]) - (v1 - v0) * (w->x[2] - w->x[0])) / w->area;
  p[2] = v0 - p[0] * w->x[0] - p[1] * w->y[0];
}

static inline void warpPlanes(const Xenos2DOp *op, uint32_t tri, const WarpTriangle *w, double ps[3], double pt[3]) {
  warpPlane(w, op->ws[0], op->ws[1 + tri], op->ws[2 + tri], ps);
  warpPlane(w, op->wt[0], op->wt[1 + tri], op->wt[2 + tri], pt);
}

/* GL's window coordinates of a point of dst (x from the left, y from the top). */
static inline double warpX(const Xenos2DOp *op, double x) { return x - (double)op->warpLeft; }
static inline double warpY(const Xenos2DOp *op, double y) { return (double)op->warpHeight - (y - (double)op->warpTop); }

/* The triangle (1 or 2) whose pixel (x, y) of dst it is, with s and t at the pixel's centre in src's texels; 0 if neither. */
static inline int xenos_warp_covers(const Xenos2DOp *op, uint32_t x, uint32_t y, double *s, double *t) {
  const double cx = warpX(op, (double)x + 0.5), cy = warpY(op, (double)y + 0.5);
  if (!op->warp || x < op->rect.left || x >= op->rect.right || y < op->rect.top || y >= op->rect.bottom) return 0;
  for (uint32_t tri = 0; tri < 2; tri++) {
    WarpTriangle w;
    double ps[3], pt[3];
    if (!warpTriangle(op, tri, &w) || !warpInside(&w, cx, cy)) continue;
    warpPlanes(op, tri, &w, ps, pt);
    *s = ps[0] * cx + ps[1] * cy + ps[2] - (double)op->warpS;
    *t = pt[0] * cx + pt[1] * cy + pt[2] - (double)op->warpT;
    return (int)tri + 1;
  }
  return 0;
}

/* The pixels [*left, *right) of row y of dst that triangle tri (0 or 1) has, inside rect; 0 if none. */
static inline int xenos_warp_span(const Xenos2DOp *op, uint32_t tri, uint32_t y, uint32_t *left, uint32_t *right) {
  WarpTriangle w;
  double lo = -1e18, hi = 1e18, a, b;
  const double cy = warpY(op, (double)y + 0.5);
  int64_t x, first = -1, last = -1, from, to;
  if (!op->warp || tri > 1 || y < op->rect.top || y >= op->rect.bottom || op->rect.left >= op->rect.right || !warpTriangle(op, tri, &w))
    return 0;
  /* Where the row's centre line is inside, roughly (each edge function is k cx + m); then exactly, by the rule itself, from
     two pixels outside of that on either side. Between the first and the last pixel inside, all are (a triangle is convex). */
  for (unsigned i = 0; i < 3; i++) {
    const unsigned ia = (i + 1) % 3, ib = (i + 2) % 3;
    const double k = -(w.y[ib] - w.y[ia]) / w.area, m = (w.x[ia] * (w.y[ib] - cy) - w.x[ib] * (w.y[ia] - cy)) / w.area;
    if (k > 0) lo = fmax(lo, -m / k);
    else if (k < 0) hi = fmin(hi, -m / k);
    else if (m < -1e-9) return 0;
  }
  a = floor(lo - 0.5) - 2 + (double)op->warpLeft;
  b = ceil(hi - 0.5) + 2 + (double)op->warpLeft;
  from = a > (double)op->rect.left ? (int64_t)a : (int64_t)op->rect.left;
  to = b < (double)op->rect.right - 1 ? (int64_t)b : (int64_t)op->rect.right - 1;
  for (x = from; x <= to && first < 0; x++)
    if (warpInside(&w, warpX(op, (double)x + 0.5), cy)) first = x;
  if (first < 0) return 0;
  for (x = to; x >= first && last < 0; x--)
    if (warpInside(&w, warpX(op, (double)x + 0.5), cy)) last = x;
  *left = (uint32_t)first;
  *right = (uint32_t)last + 1;
  return 1;
}

#endif
