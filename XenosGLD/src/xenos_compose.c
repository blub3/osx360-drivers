/*
 * xenos_compose.c: see xenos_compose.h.
 */
#include "xenos_compose.h"
#include <math.h>
#include <string.h>

enum { GL_ONE_ = 1, GL_SRC_ALPHA_ = 0x302, GL_INV_SRC_ALPHA_ = 0x303, GL_GREATER_ = 0x204, GL_NEAREST_ = 0x2600,
       GL_SMOOTH_ = 0x1d01, GL_FLAT_ = 0x1d00, GL_FILL_ = 0x1b02, GL_MODULATE_ = 0x2100,
       GL_RGB8_ = 0x8051, GL_RGBA8_ = 0x8058, GL_BGRA_ = 0x80e1, GL_8888_REV_ = 0x8367, GL_ALPHA_ = 0x1906, GL_UNSIGNED_BYTE_ = 0x1401 };
static const double kTolerance = 0.02;                   /* GLEngine moves edges by about 0.002 pixels */
/* h8b: the Dock draws its tiles a few hundredths off whole pixels (h8: 0.022, 0.030). An edge less than half a pixel from a
   whole position covers the same pixel centres, so for a fill any such offset gives GL's pixels. For a copy the texel sampled
   at a pixel centre moves by the offsets of position and texture coordinate together (at most 2 x 1/16 here, plus the rounding
   of the span, together well under half a texel), which leaves nearest filtering on the same texel; linear filtering would
   blend in the neighbour, so a linear copy keeps kTolerance. */
static const double kNearTolerance = 1.0 / 16;

const char *xenos_compose_name(XenosComposeReason reason) {
  static const char *names[XC_REASONS] = {
    "ok", "dispatch slot", "number of vertices", "perspective", "not a rectangle", "not at whole pixels", "colour", "test or fog or logic operation",
    "colour mask", "shade model", "polygon mode", "blending", "second texture unit", "texture target", "texture environment", "texture not readable",
    "texture format", "texture size", "texture coordinates", "too many layers", "outside the picture", "alpha test"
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

static XenosComposeReason decide(XenosCompose *c, uint32_t slot, const XenosGLDVertex *v, uint32_t count, const XenosGLDState *s,
                                 const XenosGLDTexture *t) {
  XenosComposeReason reason;
  XenosComposeLayer layer;
  int32_t x[4], y[4], x0, x1, y0, y1, sx0 = 0, sy0 = 0, i;
  int blended, textured, mode = XC_REPLACE;
  uint32_t color[4], k;
  double offset = 0;                       /* the largest distance of a corner or texture coordinate from a whole number */
  if (slot != XC_SLOT_QUADS && slot != XC_SLOT_POLYGON && slot != XC_SLOT_POINTERS) return XC_SLOT;
  if (count != 4) return XC_VERTICES;
  if ((reason = tests(s)) != XC_OK) return reason;
  for (i = 0; i < 4; i++) {
    if (!(fabs((double)v[i].w - 1) < 1e-4)) return XC_W;
    if (!wholeWithin(v[i].x, kNearTolerance, &x[i], &offset) || !wholeWithin((double)c->height - v[i].y, kNearTolerance, &y[i], &offset))
      return XC_PIXELS;
  }
  /* A rectangle, with its corners in order around it. */
  x0 = x[0] < x[2] ? x[0] : x[2];
  x1 = x[0] < x[2] ? x[2] : x[0];
  y0 = y[0] < y[2] ? y[0] : y[2];
  y1 = y[0] < y[2] ? y[2] : y[0];
  if (!((x[1] == x[2] && y[1] == y[0] && x[3] == x[0] && y[3] == y[2]) || (x[1] == x[0] && y[1] == y[2] && x[3] == x[2] && y[3] == y[0])))
    return XC_SHAPE;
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
    /* With point sampling and no vertex fade, alpha is already an exact UNORM8 value. */
    if (layer.alphaTest && (color[3] != 255 || t->minFilter != GL_NEAREST_ || t->magFilter != GL_NEAREST_)) return XC_ALPHA_TEST;
    if (t->width == 0 || t->height == 0 || t->width > 8192 || t->height > 8192 || t->row < t->width || t->row > 8192 || t->picture == 0)
      return XC_TEXTURE_SIZE;
    /* One texel per pixel, the same way round: texture minus window position is the same at every corner. */
    if (!wholeWithin(v[0].s, kNearTolerance, &s0, &offset) || !wholeWithin(v[0].t, kNearTolerance, &t0, &offset)) return XC_TEXTURE_COORDINATES;
    for (i = 1; i < 4; i++) {
      if (!wholeWithin(v[i].s, kNearTolerance, &sa, &offset) || !wholeWithin(v[i].t, kNearTolerance, &ta, &offset) ||
          sa - x[i] != s0 - x[0] || ta - y[i] != t0 - y[0]) return XC_TEXTURE_COORDINATES;
    }
    /* near-whole is enough only with nearest filtering (see kNearTolerance) */
    if (offset > kTolerance && (t->minFilter != GL_NEAREST_ || t->magFilter != GL_NEAREST_)) return XC_PIXELS;
    sx0 = s0 - x[0];
    sy0 = t0 - y[0];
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
  if (textured) {
    if (sx0 + x0 < 0 || sy0 + y0 < 0 || sx0 + x1 > (int32_t)t->width || sy0 + y1 > (int32_t)t->height) return XC_TEXTURE_SIZE;
    layer.srcX = (uint32_t)(sx0 + x0);
    layer.srcY = (uint32_t)(sy0 + y0);
  }
  if (c->count == XC_MAX_LAYERS) return XC_TOO_MANY;
  layer.left = (uint32_t)x0;
  layer.right = (uint32_t)x1;
  layer.top = (uint32_t)y0;
  layer.bottom = (uint32_t)y1;
  c->layer[c->count++] = layer;
  return XC_OK;
}

void xenos_compose_copy_row(const XenosComposeLayer *layer, uint32_t row, volatile uint32_t *out) {
  const uint32_t width = layer->right - layer->left;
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
