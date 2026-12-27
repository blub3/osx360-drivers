/*
 * xenos_compose.c: see xenos_compose.h.
 */
#include "xenos_compose_op.h"
#include "xenos_sample.h"
#include "xenos_warp.h"
#include <math.h>
#include <string.h>

enum { GL_ONE_ = 1, GL_SRC_ALPHA_ = 0x302, GL_INV_SRC_ALPHA_ = 0x303, GL_GREATER_ = 0x204, GL_NEAREST_ = 0x2600,
       GL_SMOOTH_ = 0x1d01, GL_FLAT_ = 0x1d00, GL_FILL_ = 0x1b02, GL_MODULATE_ = 0x2100,
       GL_RGB8_ = 0x8051, GL_RGBA8_ = 0x8058, GL_BGRA_ = 0x80e1, GL_8888_REV_ = 0x8367, GL_ALPHA_ = 0x1906, GL_UNSIGNED_BYTE_ = 0x1401,
       GL_LINEAR_ = 0x2601, GL_CLAMP_TO_EDGE_ = 0x812f };
static const double kTolerance = 0.02;                   /* GLEngine moves edges by about 0.002 pixels */
/* h8b: the Dock draws its tiles a few hundredths off whole pixels (h8: 0.022, 0.030). An edge less than half a pixel from a
   whole position covers the same pixel centres, so for a fill any such offset gives GL's pixels. For a copy the texel sampled
   at a pixel centre moves by the offsets of position and texture coordinate together (at most 2 x 1/16 here, plus the rounding
   of the span, together well under half a texel), which leaves nearest filtering on the same texel; linear filtering would
   blend in the neighbour, so a linear copy keeps kTolerance. */
static const double kNearTolerance = 1.0 / 16;

/* C3 (c3c): linear stretched copies through the 2D path's filter shader (xenos_2d_shader_filter). Off by default; the caller
   switches both on together (the pretend build only, with XENOS_SHADER_FILTER=1). */
int xenos_compose_shader_filter = 0;
int xenos_compose_alpha_zero = 0;

/* B-04 (2026-12-04, work-ahead): nearest stretched copies that shrink. b04s-1 to b04s-3 measured the GPU's nearest choice on
   b04: GL's texel at every sample 1/1024 texel or more from an edge (1,000 random copies, 981 shrinking, 3.77 million pixels,
   0 unlike GL); at an exact edge either neighbour, as GL's own float rounding (the tests leave those samples out, as for the
   copies that do not shrink). c2c's shift of 0.11 texel came before c3b's fix of the quad's edges [guess: that was its
   cause]. Off by default; the limits word "shrink" switches it on. */
int xenos_compose_shrink_nearest = 0;

/* r11 (2026-12-13, the owner's "animations are missing"): the Dock's and the Finder's window animations draw tiles as
   axis-aligned rectangles a fraction of a pixel off whole positions (E1b: 425 of 1,136 drawings refused as "not at whole
   pixels", 72 % of the CPU path's pixels). GL covers the pixels whose centres are inside; with corners an edge's own pixel
   centres apart that is a whole rectangle again, mapped from the float corners as C2's stretched copies are. Edges within
   kCentreMargin of a pixel centre are refused (which side takes the centre is GL's tie rule). Off by default; the limits word
   "frac" switches it on. A linear one needs the filter shader (xenos_compose_shader_filter, the word "filter"). */
int xenos_compose_fractional = 0;
static const double kCentreMargin = 1.0 / 1024;
static int coverEdge(double edge, int32_t *out) {      /* the first pixel whose centre is right of (below) the edge */
  const double c = edge - 0.5, f = c - floor(c);
  if (!(edge > -100000 && edge < 100000) || f < kCentreMargin || f > 1 - kCentreMargin) return 0;
  *out = (int32_t)ceil(c);
  return 1;
}
/* The corners as two x and two y values (window y from the top), each corner one of the four; then the covered pixels'
   edges in x and y, the way decide() wants its whole corners. */
static int fractionalRect(const XenosGLDVertex *v, double height, int32_t *x, int32_t *y) {
  double xa = v[0].x, xb = v[0].x, ya = height - v[0].y, yb = height - v[0].y;
  int32_t ia, ib, ja, jb, i;
  for (i = 1; i < 4; i++) {
    const double vx = v[i].x, vy = height - v[i].y;
    if (vx < xa) xa = vx;
    if (vx > xb) xb = vx;
    if (vy < ya) ya = vy;
    if (vy > yb) yb = vy;
  }
  for (i = 0; i < 4; i++) {
    const double vx = v[i].x, vy = height - v[i].y;
    if (!(fabs(vx - xa) < 1e-3 || fabs(vx - xb) < 1e-3) || !(fabs(vy - ya) < 1e-3 || fabs(vy - yb) < 1e-3)) return 0;
  }
  if (!coverEdge(xa, &ia) || !coverEdge(xb, &ib) || !coverEdge(ya, &ja) || !coverEdge(yb, &jb)) return 0;
  for (i = 0; i < 4; i++) {
    x[i] = fabs((double)v[i].x - xa) < 1e-3 ? ia : ib;
    y[i] = fabs(height - v[i].y - ya) < 1e-3 ? ja : jb;
  }
  return 1;
}


const char *xenos_compose_name(XenosComposeReason reason) {
  static const char *names[XC_REASONS] = {
    "ok", "dispatch slot", "number of vertices", "perspective", "not a rectangle", "not at whole pixels", "colour", "test or fog or logic operation",
    "colour mask", "shade model", "polygon mode", "blending", "second texture unit", "texture target", "texture environment", "texture not readable",
    "texture format", "texture size", "texture coordinates", "too many layers", "outside the picture", "alpha test",
    "linear filtering of a stretched copy", "a stretched copy that shrinks"
  };
  return reason < XC_REASONS ? names[reason] : "?";
}

void xenos_compose_begin(XenosCompose *c, uint32_t width, uint32_t height) {
  memset(c, 0, sizeof *c);
  c->width = width;
  c->height = height;
}

/* A float that must be a whole number within tolerance; 0 if it is not or is out of range. *offset (if given) grows to the
   largest distance seen. */
static int wholeWithin(double value, double tolerance, int32_t *out, double *offset) {
  const double nearest = floor(value + 0.5);
  if (!(fabs(value - nearest) <= tolerance) || nearest < -100000 || nearest > 100000) return 0;
  *out = (int32_t)nearest;
  if (offset && fabs(value - nearest) > *offset) *offset = fabs(value - nearest);
  return 1;
}
static int whole(double value, int32_t *out) { return wholeWithin(value, kTolerance, out, NULL); }

static int level(float value, uint32_t *out) {           /* a colour value that is a multiple of 1/255 */
  int32_t n;
  if (!(value >= -0.001f && value <= 1.001f) || !whole((double)value * 255, &n)) return 0;
  *out = (uint32_t)(n < 0 ? 0 : n > 255 ? 255 : n);
  return 1;
}

/* B-04 (2026-12-04): one texel per pixel at a fractional offset, nearest. GL takes texel floor(s) at each pixel centre; with
   s - x and t - row the same at every corner (the scale exactly 1, the same way round) that is one whole offset for all
   pixels, kept when the centres stay kShiftMargin from a texel edge (GLEngine's float error is far below it). In b03-2 the
   Dock's labels came this way (t 31.44 at a whole row): 23 updates refused as "texture coordinates". */
static const double kShiftMargin = 1.0 / 64;
static int nearestShift(const XenosGLDVertex *v, double height, int32_t *sx, int32_t *sy) {
  const double ds = (double)v[0].s - v[0].x, dt = (double)v[0].t - (height - v[0].y);
  double fs, ft;
  int i;
  for (i = 1; i < 4; i++)
    if (fabs((double)v[i].s - v[i].x - ds) > 1e-3 || fabs((double)v[i].t - (height - v[i].y) - dt) > 1e-3) return 0;
  fs = 0.5 + ds - floor(0.5 + ds);
  ft = 0.5 + dt - floor(0.5 + dt);
  if (fs < kShiftMargin || fs > 1 - kShiftMargin || ft < kShiftMargin || ft > 1 - kShiftMargin) return 0;
  *sx = (int32_t)floor(0.5 + ds);
  *sy = (int32_t)floor(0.5 + dt);
  return 1;
}

static XenosComposeReason tests(const XenosGLDState *s) {
  if (s->depthTest || s->stencilTest || s->logicOp || s->fog) return XC_TESTS;
  if (s->alphaTest && (s->alphaFunc != GL_GREATER_ || s->alphaRef != 0.0f)) return XC_ALPHA_TEST;
  if ((s->colorMask & 14) != 14) return XC_MASK;
  if (s->shade != GL_SMOOTH_ && s->shade != GL_FLAT_) return XC_SHADE;
  if (s->polygonFront != GL_FILL_ || s->polygonBack != GL_FILL_) return XC_POLYGON;
  if (s->targets[1] != 0 || s->targets[2] != 0) return XC_UNIT1;
  return XC_OK;
}

/* The environment multiplies the texture with the colour: GL_MODULATE, or CoreGraphics' set A. */
static int modulates(const XenosGLDState *s, int *opaqueAlpha) {
  static const uint32_t setA[XGS_S_ENV_WORDS] = { 0x85700000, 0x21002100, 0x85781702, 0x85768578, 0x17028576, 0x03000300, 0x03020302,
                                                  0x03020302, 0x3f800000, 0x3f800000 };
  if (s->env[0] >> 16 == GL_MODULATE_ || memcmp(s->env, setA, sizeof setA) == 0) return 1;
  /* The unblended backing-store layers use a constant alpha of 1 in place of texture alpha. */
  if (s->alphaTest && !s->blendOn && s->envAlpha == 1.0f && s->env[4] == 0x85768576 &&
      memcmp(s->env, setA, 4 * sizeof setA[0]) == 0 && memcmp(s->env + 5, setA + 5, 5 * sizeof setA[0]) == 0) {
    *opaqueAlpha = 1;
    return 1;
  }
  return 0;
}

/* r12 (limits word "warp", off by default): a quad with w other than 1, which the CPU path draws as two triangles (0,1,2) and
   (0,2,3) with s and t interpolated without perspective (xenos_cpu_draw.c), taken as a warp (xenos_2d.h): the same triangles,
   pixels and coordinates, drawn by the GPU row by row through C3's filter shader. In queue 69's part 4 the Dock's genie sent
   2,772 such quads to the CPU path in 217 s, 6.9 of its 8.1 Mpx. Only what a linear stretched copy may be: one texture of
   RGBA or RGB texels, linear both ways, clamped to the edge, one colour at every corner; both triangles of the same turn (so
   that they do not overlap); at most kWarpRows rows. */
int xenos_compose_warp = 0;
int xenos_compose_shear = 0;
uint32_t xenos_compose_max_layers = XC_DEFAULT_LAYERS;
enum { kWarpRows = 192 };
static XenosComposeReason warp(XenosCompose *c, const XenosGLDVertex *v, const XenosGLDState *s, const XenosGLDTexture *t) {
  XenosComposeLayer layer;
  uint32_t color[4], k, i;
  int opaqueAlpha = 0, mode = XC_REPLACE;
  double minX = 1e30, maxX = -1e30, minY = 1e30, maxY = -1e30, a1, a2, smin = 1e30, smax = -1e30, tmin = 1e30, tmax = -1e30;
  int32_t x0, x1, y0, y1, ix0, ix1, iy0, iy1;
  if (!xenos_compose_shader_filter) return XC_W;
  for (k = 0; k < 4; k++) {
    if (!level(v[0].color[k], &color[k])) return XC_COLOR;
    for (i = 1; i < 4; i++) if (fabsf(v[i].color[k] - v[0].color[k]) > 0.0005f) return XC_COLOR;
  }
  for (i = 0; i < 4; i++) {
    if (!(fabsf(v[i].x) < 65536 && fabsf(v[i].y) < 65536 && fabsf(v[i].s) < 65536 && fabsf(v[i].t) < 65536)) return XC_W;
    minX = fmin(minX, v[i].x); maxX = fmax(maxX, v[i].x);
    minY = fmin(minY, v[i].y); maxY = fmax(maxY, v[i].y);
  }
  a1 = ((double)v[1].x - v[0].x) * ((double)v[2].y - v[0].y) - ((double)v[2].x - v[0].x) * ((double)v[1].y - v[0].y);
  a2 = ((double)v[2].x - v[0].x) * ((double)v[3].y - v[0].y) - ((double)v[3].x - v[0].x) * ((double)v[2].y - v[0].y);
  if (a1 * a2 < 0) return XC_SHAPE;                       /* the triangles would overlap */
  if (s->targets[0] != XGS_TARGET_RECTANGLE) return s->targets[0] ? XC_TARGET : XC_W;
  if (s->blendOn) {
    if (s->srcRGB != s->srcA || s->dstRGB != s->dstA || s->dstRGB != GL_INV_SRC_ALPHA_ || s->srcRGB != GL_ONE_) return XC_BLEND;
    mode = XC_PREMULTIPLIED;
  }
  if (!modulates(s, &opaqueAlpha)) return XC_ENVIRONMENT;
  if (t == NULL) return XC_TEXTURE_MISSING;
  if (color[0] != color[1] || color[0] != color[2] || color[0] != color[3]) return XC_COLOR;
  if ((t->internal != GL_RGBA8_ && t->internal != GL_RGB8_) || t->format != GL_BGRA_ || t->type != GL_8888_REV_) return XC_TEXTURE_FORMAT;
  if (t->width == 0 || t->height == 0 || t->width > 8192 || t->height > 8192 || t->row < t->width || t->row > 8192 || t->picture == 0)
    return XC_TEXTURE_SIZE;
  if (t->minFilter != GL_LINEAR_ || t->magFilter != GL_LINEAR_ || t->wrapS != GL_CLAMP_TO_EDGE_ || t->wrapT != GL_CLAMP_TO_EDGE_)
    return XC_TEXTURE_COORDINATES;
  memset(&layer, 0, sizeof layer);
  layer.kind = XC_COPY;
  layer.mode = (XenosComposeMode)mode;
  layer.source = opaqueAlpha || t->internal == GL_RGB8_ ? XC_SOURCE_OPAQUE : XC_SOURCE_ARGB;
  layer.alphaTest = s->alphaTest != 0;
  /* as a linear stretched copy's (C3): filtered alpha is tested unrounded, so premultiplied only (xenos_compose_texels_taken) */
  if (layer.alphaTest && (color[3] != 255 || (layer.source != XC_SOURCE_OPAQUE && mode != XC_PREMULTIPLIED))) return XC_ALPHA_TEST;
  /* The pixels whose centres can be inside, within the scissor and the picture (y from the top). */
  x0 = (int32_t)floor(minX - 0.5); x1 = (int32_t)ceil(maxX + 0.5);
  y0 = (int32_t)floor((double)c->height - maxY - 0.5); y1 = (int32_t)ceil((double)c->height - minY + 0.5);
  if (s->scissorOn) {
    const int32_t sl = (int32_t)s->scissorX, sr = sl + (int32_t)s->scissorW, sb = (int32_t)c->height - (int32_t)s->scissorY, st = sb - (int32_t)s->scissorH;
    if ((s->scissorX | s->scissorY | s->scissorW | s->scissorH) > 65535) return XC_AREA;
    if (sl > x0) x0 = sl;
    if (sr < x1) x1 = sr;
    if (st > y0) y0 = st;
    if (sb < y1) y1 = sb;
  }
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > (int32_t)c->width) x1 = (int32_t)c->width;
  if (y1 > (int32_t)c->height) y1 = (int32_t)c->height;
  if (x0 >= x1 || y0 >= y1 || (a1 == 0 && a2 == 0)) return XC_OK;          /* nothing of it can be seen */
  if (y1 - y0 > kWarpRows) return XC_W;
  /* The texels its samples can reach: s and t are linear over each triangle, so at most and at least at the rectangle's
     corners; one more on each side for linear filtering. Clamping inside them is the texture's, as for a stretched copy. */
  for (k = 0; k < 2; k++) {
    const uint32_t j[3] = { 0, 1 + k, 2 + k };
    const double area = k ? a2 : a1;
    double ps[3], pt[3];
    if (area == 0) continue;
    #define PLANE(p, f) \
      p[0] = (((double)v[j[1]].f - v[j[0]].f) * ((double)v[j[2]].y - v[j[0]].y) - ((double)v[j[2]].f - v[j[0]].f) * ((double)v[j[1]].y - v[j[0]].y)) / area; \
      p[1] = (((double)v[j[2]].f - v[j[0]].f) * ((double)v[j[1]].x - v[j[0]].x) - ((double)v[j[1]].f - v[j[0]].f) * ((double)v[j[2]].x - v[j[0]].x)) / area; \
      p[2] = (double)v[j[0]].f - p[0] * v[j[0]].x - p[1] * v[j[0]].y
    PLANE(ps, s);
    PLANE(pt, t);
    #undef PLANE
    for (i = 0; i < 4; i++) {
      const double gx = i & 1 ? x1 : x0, gy = (double)c->height - (i & 2 ? y1 : y0);
      smin = fmin(smin, ps[0] * gx + ps[1] * gy + ps[2]); smax = fmax(smax, ps[0] * gx + ps[1] * gy + ps[2]);
      tmin = fmin(tmin, pt[0] * gx + pt[1] * gy + pt[2]); tmax = fmax(tmax, pt[0] * gx + pt[1] * gy + pt[2]);
    }
  }
  if (!(smin > -65536 && smax < 65536 && tmin > -65536 && tmax < 65536)) return XC_TEXTURE_COORDINATES;
  ix0 = (int32_t)floor(smin) - 1; ix1 = (int32_t)floor(smax) + 2;
  iy0 = (int32_t)floor(tmin) - 1; iy1 = (int32_t)floor(tmax) + 2;
  if (ix0 < 0) ix0 = 0;
  if (iy0 < 0) iy0 = 0;
  if (ix1 > (int32_t)t->width) ix1 = (int32_t)t->width;
  if (iy1 > (int32_t)t->height) iy1 = (int32_t)t->height;
  if (ix0 >= ix1) { ix0 = ix0 >= (int32_t)t->width ? (int32_t)t->width - 1 : 0; ix1 = ix0 + 1; }
  if (iy0 >= iy1) { iy0 = iy0 >= (int32_t)t->height ? (int32_t)t->height - 1 : 0; iy1 = iy0 + 1; }
  layer.scaled = layer.linear = layer.warp = 1;
  layer.srcX = (uint32_t)ix0;
  layer.srcY = (uint32_t)iy0;
  layer.srcW = (uint32_t)(ix1 - ix0);
  layer.srcH = (uint32_t)(iy1 - iy0);
  for (i = 0; i < 4; i++) {
    layer.wx[i] = v[i].x; layer.wy[i] = v[i].y; layer.ws[i] = v[i].s; layer.wt[i] = v[i].t;
  }
  layer.warpHeight = c->height;
  layer.fade = 255 - color[3];
  layer.texture = *t;
  if (c->count >= xenos_compose_max_layers || c->count >= XC_MAX_LAYERS) return XC_TOO_MANY;
  layer.left = (uint32_t)x0;
  layer.right = (uint32_t)x1;
  layer.top = (uint32_t)y0;
  layer.bottom = (uint32_t)y1;
  c->layer[c->count++] = layer;
  return XC_OK;
}

static XenosComposeReason decide(XenosCompose *c, uint32_t slot, const XenosGLDVertex *v, uint32_t count, const XenosGLDState *s,
                                 const XenosGLDTexture *t) {
  XenosComposeReason reason;
  XenosComposeLayer layer;
  int32_t x[4], y[4], x0, x1, y0, y1, sx0 = 0, sy0 = 0, i;
  int blended, textured, mode = XC_REPLACE, oneToOne = 1, shifted = 0;
  uint32_t color[4], k;
  double scaledDs = 0, scaledDt = 0, scaledSl = 0, scaledTt = 0;   /* C2: the mapping of a stretched copy */
  int wrapsInside = 0;                   /* B-04: a wrap mode other than CLAMP_TO_EDGE, taken if every sample stays inside */
  int fractional = 0;                    /* r11: corners off whole pixels, covered pixels from their centres (fractionalRect) */
  double offset = 0;                       /* the largest distance of a corner or texture coordinate from a whole number */
  if (slot != XC_SLOT_QUADS && slot != XC_SLOT_POLYGON && slot != XC_SLOT_POINTERS) return XC_SLOT;
  if (count != 4) return XC_VERTICES;
  if ((reason = tests(s)) != XC_OK) return reason;
  for (i = 0; i < 4; i++) {
    if (!(fabs((double)v[i].w - 1) < 1e-4)) return xenos_compose_warp ? warp(c, v, s, t) : XC_W;
    if (!fractional && (!wholeWithin(v[i].x, kNearTolerance, &x[i], &offset) || !wholeWithin((double)c->height - v[i].y, kNearTolerance, &y[i], &offset))) {
      if (!xenos_compose_fractional) return XC_PIXELS;
      fractional = 1;                    /* r11: decided below, once every w is known to be 1 */
    }
  }
  if (fractional && !fractionalRect(v, (double)c->height, x, y))
    return xenos_compose_shear && xenos_compose_warp && s->targets[0] ? warp(c, v, s, t) : XC_PIXELS;   /* r16 */
  /* A rectangle, with its corners in order around it. */
  x0 = x[0] < x[2] ? x[0] : x[2];
  x1 = x[0] < x[2] ? x[2] : x[0];
  y0 = y[0] < y[2] ? y[0] : y[2];
  y1 = y[0] < y[2] ? y[2] : y[0];
  if (!((x[1] == x[2] && y[1] == y[0] && x[3] == x[0] && y[3] == y[2]) || (x[1] == x[0] && y[1] == y[2] && x[3] == x[2] && y[3] == y[0])))
    return xenos_compose_shear && xenos_compose_warp && s->targets[0] ? warp(c, v, s, t) : XC_SHAPE;      /* r16 */
  if (x0 == x1 || y0 == y1) return XC_OK;                /* no area: GL draws nothing */
  for (k = 0; k < 4; k++) {
    if (!level(v[0].color[k], &color[k])) return XC_COLOR;
    for (i = 1; i < 4; i++) if (fabsf(v[i].color[k] - v[0].color[k]) > 0.0005f) return XC_COLOR;
  }
  textured = s->targets[0] != 0;
  if (textured && s->targets[0] != XGS_TARGET_RECTANGLE) return XC_TARGET;
  blended = s->blendOn != 0;
  if (blended) {
    if (s->srcRGB != s->srcA || s->dstRGB != s->dstA || s->dstRGB != GL_INV_SRC_ALPHA_) return XC_BLEND;
    if (s->srcRGB == GL_ONE_) mode = XC_PREMULTIPLIED;
    else if (s->srcRGB == GL_SRC_ALPHA_ && !textured) mode = XC_STRAIGHT;
    else return XC_BLEND;
  }
  memset(&layer, 0, sizeof layer);
  layer.kind = textured ? XC_COPY : XC_FILL;
  layer.mode = (XenosComposeMode)mode;
  layer.alphaTest = s->alphaTest != 0;
  if (textured) {
    int32_t s0, t0, sa, ta;
    int opaqueAlpha = 0;
    if (!modulates(s, &opaqueAlpha)) return XC_ENVIRONMENT;
    if (t == NULL) return XC_TEXTURE_MISSING;
    if (layer.alphaTest && t->internal == GL_ALPHA_ && t->format == GL_ALPHA_ && t->type == GL_UNSIGNED_BYTE_) {
      if (s->env[0] >> 16 != GL_MODULATE_) return XC_ENVIRONMENT;
      if (color[0] || color[1] || color[2] || color[3] != 255) return XC_COLOR;
      layer.source = XC_SOURCE_ALPHA;
    } else {
      if (color[0] != color[1] || color[0] != color[2] || color[0] != color[3]) return XC_COLOR;
      if ((t->internal != GL_RGBA8_ && !(layer.alphaTest && t->internal == GL_RGB8_)) || t->format != GL_BGRA_ || t->type != GL_8888_REV_)
        return XC_TEXTURE_FORMAT;
      if (opaqueAlpha || t->internal == GL_RGB8_) layer.source = XC_SOURCE_OPAQUE;
    }
    if (t->width == 0 || t->height == 0 || t->width > 8192 || t->height > 8192 || t->row < t->width || t->row > 8192 || t->picture == 0)
      return XC_TEXTURE_SIZE;
    /* One texel per pixel, the same way round: texture minus window position is the same at every corner. */
    if (fractional) oneToOne = 0;          /* r11: always the stretched copy's mapping from the float corners */
    else {
      double texOffset = offset;
      oneToOne = wholeWithin(v[0].s, kNearTolerance, &s0, &texOffset) && wholeWithin(v[0].t, kNearTolerance, &t0, &texOffset);
      for (i = 1; i < 4 && oneToOne; i++)
        oneToOne = wholeWithin(v[i].s, kNearTolerance, &sa, &texOffset) && wholeWithin(v[i].t, kNearTolerance, &ta, &texOffset) &&
                   sa - x[i] == s0 - x[0] && ta - y[i] == t0 - y[0];
      if (oneToOne) offset = texOffset;
    }
    if (!oneToOne && !fractional && t->minFilter == GL_NEAREST_ && t->magFilter == GL_NEAREST_ && nearestShift(v, (double)c->height, &sx0, &sy0))
      oneToOne = shifted = 1;
    /* r13 (2026-12-13, the Dock look: 31 drawings of a window's tiles, 256 x 55 at x 16.036, 8.6 s of CPU and 72 % with their
       catch-ups): a linear one-to-one copy off whole pixels was refused below ("not at whole pixels"); it is a stretched copy
       of scale 1, which C2's linear path draws from the float corners as GL interpolates them. Only with "frac" and "filter". */
    if (oneToOne && offset > kTolerance && (t->minFilter != GL_NEAREST_ || t->magFilter != GL_NEAREST_) && xenos_compose_fractional &&
        xenos_compose_shader_filter)
      oneToOne = 0;
    if (oneToOne) {
      /* With point sampling and no vertex fade, alpha is already an exact UNORM8 value. Faded, the test is dropped for valid
         premultiplied texels (B-04, see droppedTest). */
      if (layer.alphaTest && (t->minFilter != GL_NEAREST_ || t->magFilter != GL_NEAREST_)) {
        /* decision 16, route 1 (see alphaZero): only premultiplied texels of their own alpha, at opaque colour */
        if (!xenos_compose_alpha_zero || mode != XC_PREMULTIPLIED || layer.source != XC_SOURCE_ARGB || color[3] != 255) return XC_ALPHA_TEST;
        layer.alphaTest = 0;
        layer.alphaZero = 1;
      }
      if (layer.alphaTest && color[3] != 255) {
        if (mode != XC_PREMULTIPLIED || layer.source != XC_SOURCE_ARGB) return XC_ALPHA_TEST;
        layer.alphaTest = 0;
        layer.droppedTest = 1;
      }
      /* near-whole is enough only with nearest filtering (see kNearTolerance) */
      if (offset > kTolerance && (t->minFilter != GL_NEAREST_ || t->magFilter != GL_NEAREST_)) return XC_PIXELS;
      if (!shifted) {
        sx0 = s0 - x[0];
        sy0 = t0 - y[0];
      }
    } else {
      /* C2: a stretched copy. Axis-aligned (s follows x only, t follows y only), one filter for both directions, clamped to
         the edge; the mapping from the corners as GL interpolates it (their float positions, not the rounded ones). */
      int l = 0, r = 0, tp = 0, bt = 0;
      double xl, xr, yt, yb;
      /* B-04 (2026-12-04, b03-5's window shadows): an ALPHA source is uploaded as (A, 0, 0, 0) texels, so its nearest stretched
         copy is that of those texels; filtered it stays refused. */
      if (layer.source == XC_SOURCE_ALPHA && t->minFilter != GL_NEAREST_) return XC_TEXTURE_COORDINATES;
      if (t->minFilter != t->magFilter || (t->minFilter != GL_NEAREST_ && t->minFilter != GL_LINEAR_)) return XC_TEXTURE_COORDINATES;
      /* Other wrap modes than CLAMP_TO_EDGE (B-04): nearest only, and only where no visible sample leaves the texture (checked
         below, once the visible part is known): there every wrap mode picks the same texel. */
      if (t->wrapS != GL_CLAMP_TO_EDGE_ || t->wrapT != GL_CLAMP_TO_EDGE_) {
        if (t->minFilter != GL_NEAREST_) return XC_TEXTURE_COORDINATES;
        wrapsInside = 1;
      }
      /* Alpha test with an opaque colour; filtered alpha is tested in GL unrounded (a sliver above 0 passes), so linear only
         where the texture's alpha is 1 everywhere */
      if (layer.alphaTest && (color[3] != 255 || (t->minFilter == GL_LINEAR_ && layer.source != XC_SOURCE_OPAQUE &&
                                                  !(xenos_compose_shader_filter && mode == XC_PREMULTIPLIED))))
        return XC_ALPHA_TEST;
      for (i = 0; i < 4; i++) {
        int k;
        for (k = 0; k < 4; k++) {
          if ((x[i] == x[k] && fabs((double)v[i].s - v[k].s) > 1e-3) || (y[i] == y[k] && fabs((double)v[i].t - v[k].t) > 1e-3))
            return xenos_compose_shear && xenos_compose_warp ? warp(c, v, s, t) : XC_TEXTURE_COORDINATES;     /* r16: sheared */
        }
        if (x[i] < x[l]) l = i;
        if (x[i] > x[r]) r = i;
        if (y[i] < y[tp]) tp = i;
        if (y[i] > y[bt]) bt = i;
      }
      xl = v[l].x; xr = v[r].x; yt = (double)c->height - v[tp].y; yb = (double)c->height - v[bt].y;
      scaledDs = ((double)v[r].s - v[l].s) / (xr - xl);
      scaledDt = ((double)v[bt].t - v[tp].t) / (yb - yt);
      if (!(fabs(scaledDs) < 65536 && fabs(scaledDt) < 65536)) return XC_TEXTURE_COORDINATES;
      scaledSl = v[l].s - xl * scaledDs;               /* s at window x = 0, t at window row 0 (from the top) */
      scaledTt = v[tp].t - yt * scaledDt;
      /* c2b: the GPU's bilinear filter weighs in steps of 1/64 texel, up to 7 off GL's; the owner chose to keep linear
         stretched copies on the CPU path (2026-12-03). The sampling code below them stays for a later shader filter. */
      /* C3 (c3b passed as the owner judged it): with the filter shader they are taken, shrinking ones too, since its four
         point fetches sit on texel centres */
      if (t->minFilter == GL_LINEAR_ && !xenos_compose_shader_filter) return XC_LINEAR_STRETCH;
      /* c2c: shrinking by 2.75 texels per pixel, the GPU's nearest sample lands at least 0.11 texel further along than GL's;
         at most one texel per pixel (c2b and c2c found it exact there; 1e-4 for the float corners of a 1:1 mapping) */
      if (t->minFilter != GL_LINEAR_ && !xenos_compose_shrink_nearest && (fabs(scaledDs) > 1 + 1e-4 || fabs(scaledDt) > 1 + 1e-4))
        return XC_SHRINKING_STRETCH;
      layer.scaled = 1;
      layer.linear = t->minFilter == GL_LINEAR_;
    }
    layer.fade = 255 - color[3];
    layer.texture = *t;
  } else {
    layer.color = color[3] << 24 | color[0] << 16 | color[1] << 8 | color[2];
  }
  /* The picture and the scissor (from the bottom). */
  if (s->scissorOn) {
    const int32_t sl = (int32_t)s->scissorX, sr = sl + (int32_t)s->scissorW, sb = (int32_t)c->height - (int32_t)s->scissorY, st = sb - (int32_t)s->scissorH;
    if ((s->scissorX | s->scissorY | s->scissorW | s->scissorH) > 65535) return XC_AREA;
    if (sl > x0) x0 = sl;
    if (sr < x1) x1 = sr;
    if (st > y0) y0 = st;
    if (sb < y1) y1 = sb;
  }
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > (int32_t)c->width) x1 = (int32_t)c->width;
  if (y1 > (int32_t)c->height) y1 = (int32_t)c->height;
  if (x0 >= x1 || y0 >= y1) return XC_OK;                /* nothing of it can be seen */
  if (textured && layer.scaled) {
    /* C2: the texels the samples of the visible part can reach (one more on each side for linear filtering); clamping inside
       them is the texture's clamping, since they reach its edge wherever a sample could go beyond it */
    const double sa0 = scaledSl + x0 * scaledDs, sa1 = scaledSl + x1 * scaledDs, ta0 = scaledTt + y0 * scaledDt, ta1 = scaledTt + y1 * scaledDt;
    if (wrapsInside) {
      /* GL's samples at the first and last visible pixel centres, at least 1/1024 texel inside the texture (b04s: the GPU picks
         GL's texel at that distance from an edge); the GPU clamps to the edge, GL's mode then has nothing to wrap */
      const double u0 = scaledSl + (x0 + 0.5) * scaledDs, u1 = scaledSl + (x1 - 0.5) * scaledDs;
      const double v0 = scaledTt + (y0 + 0.5) * scaledDt, v1 = scaledTt + (y1 - 0.5) * scaledDt, in = 1.0 / 1024;
      if ((t->wrapS != GL_CLAMP_TO_EDGE_ && (fmin(u0, u1) < in || fmax(u0, u1) > t->width - in)) ||
          (t->wrapT != GL_CLAMP_TO_EDGE_ && (fmin(v0, v1) < in || fmax(v0, v1) > t->height - in)))
        return XC_TEXTURE_COORDINATES;
    }
    int32_t ix0 = (int32_t)floor(fmin(sa0, sa1)) - 1, ix1 = (int32_t)floor(fmax(sa0, sa1)) + 2;
    int32_t iy0 = (int32_t)floor(fmin(ta0, ta1)) - 1, iy1 = (int32_t)floor(fmax(ta0, ta1)) + 2;
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > (int32_t)t->width) ix1 = (int32_t)t->width;
    if (iy1 > (int32_t)t->height) iy1 = (int32_t)t->height;
    if (ix0 >= ix1) { ix0 = ix0 >= (int32_t)t->width ? (int32_t)t->width - 1 : 0; ix1 = ix0 + 1; }     /* all beyond one edge */
    if (iy0 >= iy1) { iy0 = iy0 >= (int32_t)t->height ? (int32_t)t->height - 1 : 0; iy1 = iy0 + 1; }
    layer.srcX = (uint32_t)ix0;
    layer.srcY = (uint32_t)iy0;
    layer.srcW = (uint32_t)(ix1 - ix0);
    layer.srcH = (uint32_t)(iy1 - iy0);
    layer.s0 = (float)(sa0 - ix0);
    layer.t0 = (float)(ta0 - iy0);
    layer.ds = (float)scaledDs;
    layer.dt = (float)scaledDt;
  } else if (textured) {
    if (sx0 + x0 < 0 || sy0 + y0 < 0 || sx0 + x1 > (int32_t)t->width || sy0 + y1 > (int32_t)t->height) return XC_TEXTURE_SIZE;
    layer.srcX = (uint32_t)(sx0 + x0);
    layer.srcY = (uint32_t)(sy0 + y0);
  }
  if (c->count >= xenos_compose_max_layers || c->count >= XC_MAX_LAYERS) return XC_TOO_MANY;
  layer.left = (uint32_t)x0;
  layer.right = (uint32_t)x1;
  layer.top = (uint32_t)y0;
  layer.bottom = (uint32_t)y1;
  c->layer[c->count++] = layer;
  return XC_OK;
}

void xenos_compose_source_size(const XenosComposeLayer *layer, uint32_t *width, uint32_t *height) {
  *width = layer->scaled ? layer->srcW : layer->right - layer->left;
  *height = layer->scaled ? layer->srcH : layer->bottom - layer->top;
}

uint32_t xenos_compose_texel(const XenosComposeLayer *layer, const uint32_t *texels, uint32_t x, uint32_t y) {
  if (layer->warp) {                     /* r12: GL's sample at the CPU path's coordinates; 0 where the warp has no pixel */
    Xenos2DOp op;
    double s, t;
    xenos_compose_op(layer, &op);
    return xenos_warp_covers(&op, x, y, &s, &t) ? xenos_sample(texels, layer->srcW, layer->srcW, layer->srcH, 1, s, t) : 0;
  }
  if (!layer->scaled) return texels[(y - layer->top) * (layer->right - layer->left) + x - layer->left];
  return xenos_sample(texels, layer->srcW, layer->srcW, layer->srcH, layer->linear,
                      (double)layer->s0 + ((double)x + 0.5 - layer->left) * layer->ds,
                      (double)layer->t0 + ((double)y + 0.5 - layer->top) * layer->dt);
}

void xenos_compose_op(const XenosComposeLayer *layer, Xenos2DOp *op) {
  memset(op, 0, sizeof *op);
  op->kind = layer->kind == XC_FILL ? XENOS_2D_FILL : XENOS_2D_COPY;
  op->mode = (Xenos2DMode)layer->mode;
  op->rect.left = layer->left; op->rect.top = layer->top; op->rect.right = layer->right; op->rect.bottom = layer->bottom;
  op->color = layer->color;
  op->fade = layer->fade;
  op->alphaTest = layer->alphaTest;
  op->scaled = layer->scaled;
  op->linear = layer->linear;
  op->s0 = layer->s0; op->t0 = layer->t0; op->ds = layer->ds; op->dt = layer->dt;
  if (layer->warp) {                     /* r12: the picture at the destination's top left; src from (srcX, srcY) of the texture */
    op->warp = 1;
    memcpy(op->wx, layer->wx, sizeof op->wx); memcpy(op->wy, layer->wy, sizeof op->wy);
    memcpy(op->ws, layer->ws, sizeof op->ws); memcpy(op->wt, layer->wt, sizeof op->wt);
    op->warpHeight = layer->warpHeight;
    op->warpS = (float)layer->srcX;
    op->warpT = (float)layer->srcY;
    op->s0 = op->t0 = op->ds = op->dt = 0;
  }
}

int xenos_compose_covers(const XenosComposeLayer *layer, uint32_t x, uint32_t y) {
  Xenos2DOp op;
  double s, t;
  if (x < layer->left || x >= layer->right || y < layer->top || y >= layer->bottom) return 0;
  if (!layer->warp) return 1;
  xenos_compose_op(layer, &op);
  return xenos_warp_covers(&op, x, y, &s, &t) != 0;
}

int xenos_compose_op_clipped(const XenosComposeLayer *layer, int32_t originX, int32_t originY, int32_t left, int32_t top,
                             int32_t right, int32_t bottom, Xenos2DOp *op) {
  const int32_t l = (int32_t)layer->left + originX, t = (int32_t)layer->top + originY;
  const int32_t r = (int32_t)layer->right + originX, b = (int32_t)layer->bottom + originY;
  const int32_t cl = l > left ? l : left, ct = t > top ? t : top, cr = r < right ? r : right, cb = b < bottom ? b : bottom;
  if (left < 0 || top < 0 || cl >= cr || ct >= cb) return 0;
  xenos_compose_op(layer, op);
  op->rect.left = (uint32_t)cl; op->rect.top = (uint32_t)ct; op->rect.right = (uint32_t)cr; op->rect.bottom = (uint32_t)cb;
  op->warpLeft = originX;                /* r12: a warp's corners stay where they are; only what is drawn is clipped */
  op->warpTop = originY;
  if (layer->warp) return 1;
  if (layer->kind == XC_COPY && !layer->scaled) {
    op->srcX += (uint32_t)(cl - l);
    op->srcY += (uint32_t)(ct - t);
  } else if (layer->kind == XC_COPY) {
    op->s0 = (float)((double)layer->s0 + (double)(cl - l) * layer->ds);
    op->t0 = (float)((double)layer->t0 + (double)(ct - t) * layer->dt);
  }
  return 1;
}

void xenos_compose_copy_row(const XenosComposeLayer *layer, uint32_t row, volatile uint32_t *out) {
  const uint32_t width = layer->scaled ? layer->srcW : layer->right - layer->left;
  const uint32_t offset = (layer->srcY + row) * layer->texture.row + layer->srcX;
  uint32_t x;
  if (layer->source == XC_SOURCE_ALPHA) {
    const uint8_t *from = (const uint8_t *)(uintptr_t)layer->texture.picture + offset;
    for (x = 0; x < width; x++) out[x] = (uint32_t)from[x] << 24;
  } else {
    const uint32_t *from = (const uint32_t *)(uintptr_t)layer->texture.picture + offset;
    const uint32_t alpha = layer->source == XC_SOURCE_OPAQUE ? 0xff000000u : 0;
    for (x = 0; x < width; x++) out[x] = from[x] | alpha;
  }
}

int xenos_compose_alpha_zero_holds(const XenosComposeLayer *l, const uint32_t *texels) {
  uint32_t i, n;
  if (!l->alphaZero) return 1;
  n = (l->right - l->left) * (l->bottom - l->top);
  for (i = 0; i < n; i++)
    if (texels[i] < 0x01000000u && texels[i] != 0) return 0;      /* alpha 0, some colour */
  return 1;
}

int xenos_compose_texels_taken(XenosCompose *c, const uint32_t *texels) {
  const XenosComposeLayer *l;
  uint32_t i;
  if (c->reason != XC_OK || c->count == 0) return 1;
  l = &c->layer[c->count - 1];
  if (!(l->kind == XC_COPY && ((l->scaled && l->linear && l->alphaTest) || l->droppedTest) && l->source == XC_SOURCE_ARGB)) return 1;
  for (i = 0; i < (l->scaled ? l->srcW * l->srcH : (l->right - l->left) * (l->bottom - l->top)); i++) {
    const uint32_t p = texels[i], a = p >> 24;
    if ((p >> 16 & 255) > a || (p >> 8 & 255) > a || (p & 255) > a) {
      c->reason = XC_ALPHA_TEST;
      c->refusedAt = c->drawn;
      c->count = 0;
      return 0;
    }
  }
  return 1;
}

XenosComposeReason xenos_compose_add_picture(XenosCompose *c, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) {
  XenosComposeLayer layer;
  if (c->reason != XC_OK) return c->reason;
  if (right > c->width) right = c->width;
  if (bottom > c->height) bottom = c->height;
  if (left >= right || top >= bottom) return XC_OK;
  if (c->count >= xenos_compose_max_layers || c->count >= XC_MAX_LAYERS) {
    c->reason = XC_TOO_MANY;
    c->refusedAt = c->drawn;
    c->count = 0;
    return XC_TOO_MANY;
  }
  memset(&layer, 0, sizeof layer);
  layer.kind = XC_COPY;
  layer.mode = XC_REPLACE;
  layer.source = XC_SOURCE_ARGB;
  layer.fromPicture = 1;
  layer.texture.width = layer.texture.row = c->width;
  layer.texture.height = c->height;
  layer.left = layer.srcX = left;
  layer.top = layer.srcY = top;
  layer.right = right;
  layer.bottom = bottom;
  c->layer[c->count++] = layer;
  return XC_OK;
}

XenosComposeReason xenos_compose_draw(XenosCompose *c, uint32_t slot, const XenosGLDVertex *v, uint32_t count,
                                      const XenosGLDState *s, const XenosGLDTexture *t) {
  XenosComposeReason reason;
  c->drawn++;
  if (c->reason != XC_OK) return c->reason;              /* refused as a whole already */
  reason = decide(c, slot, v, count, s, t);
  if (reason != XC_OK) {
    c->reason = reason;
    c->refusedAt = c->drawn;
    c->count = 0;
  }
  return reason;
}

/* r15 (decision 36): whole-texture keys */
int xenos_compose_whole_textures = 0;

int xenos_compose_whole_wanted(const XenosComposeLayer *layer) {
  uint32_t w, h;
  const uint32_t tw = layer->texture.width, th = layer->texture.height;
  if (!xenos_compose_whole_textures || layer->kind != XC_COPY || layer->fromPicture) return 0;
  if (tw == 0 || th == 0 || tw > 4096 || th > 4096 || tw * th > XC_WHOLE_MAX_TEXELS || layer->texture.row < tw) return 0;
  xenos_compose_source_size(layer, &w, &h);
  if (layer->srcX + w > tw || layer->srcY + h > th) return 0;
  return w != tw || h != th;
}

void xenos_compose_copy_whole(const XenosComposeLayer *layer, uint32_t *out) {
  XenosComposeLayer whole = *layer;
  uint32_t y;
  whole.scaled = 1;
  whole.srcX = whole.srcY = 0;
  whole.srcW = layer->texture.width;
  whole.srcH = layer->texture.height;
  for (y = 0; y < whole.srcH; y++) xenos_compose_copy_row(&whole, y, out + (size_t)y * whole.srcW);
}

void xenos_compose_op_whole(const XenosComposeLayer *layer, Xenos2DOp *op) {
  if (layer->kind != XC_COPY) return;
  if (layer->warp) { op->warpS = op->warpT = 0; return; }      /* the warp's coordinates are the texture's already */
  if (!layer->scaled) { op->srcX += layer->srcX; op->srcY += layer->srcY; return; }
  op->s0 = (float)((double)op->s0 + layer->srcX);
  op->t0 = (float)((double)op->t0 + layer->srcY);
}
