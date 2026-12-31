/*
 * xenos_raster.c: see xenos_raster.h (roadmap G-03, first form).
 */
#include "xenos_raster.h"

double xenos_raster_z_scale = 1;
int xenos_raster_depth_part;                    /* r49 */
int xenos_raster_shared_streams;               /* r50d */
enum { kRegIndexOffset = 0x2102 };             /* r50d: VGT_INDX_OFFSET (the command checker's plain registers) */
float xenos_raster_refused_z, xenos_raster_refused_w;
XenosRasterRefusedDepth xenos_raster_refused_depth;   /* r54z */

static uint32_t noClearSite;                   /* r53d: the site of the last XR_NO_CLEAR returned, for refuse() */
int xenos_raster_homogeneous;
int xenos_raster_depth_free;                   /* r53e: conf `depthfree on` */
int xenos_raster_mip_gpu;
int xenos_raster_lod_gpu;                    /* gpulod (decision 61): the GPU chooses the level for every mipmapped drawing */
double xenos_raster_nearest_offset = 0;   /* A1b: texels added to s and t of NEAREST triangles (0: none) */
#include "xenos_bands.h"
#include "xenos_vertex_tests.h"
#include <math.h>
#include <string.h>

const float xenos_raster_depth_unit = 1.0f / 16777216.0f;

/* r54z: the depth state of a refusal for its depth range */
static void refusedDepth(uint32_t site, const XenosGLDState *s, const XenosGLDRaster *rs) {
  XenosRasterRefusedDepth *d = &xenos_raster_refused_depth;
  memset(d, 0, sizeof *d);
  d->site = site;
  d->depthTest = s->depthTest;
  d->depthFunc = rs->depthFunc;
  d->depthMask = rs->depthMask;
  d->offsetFill = rs->offsetFill;
  d->depthNear = rs->depthNear;
  d->depthFar = rs->depthFar;
  d->offsetFactor = rs->offsetFactor;
  d->offsetUnits = rs->offsetUnits;
}

static const char *const names[XR_REASONS] = {
  "ok", "slot", "vertices", "perspective", "texture", "alpha test", "fog", "logic operation", "stencil", "polygon mode",
  "colour mask", "blending", "depth out of range", "no clear first", "clear", "too many", "size", "too long"};

const char *xenos_raster_name(XenosRasterReason reason) { return reason < XR_REASONS ? names[reason] : "?"; }

/* r47b (G5 against Xbox, 12-15: memcmp 4.8 times the G5's time against 3.1 for all): the batch's parts, each a whole number of
   words and zeroed before they are filled (no stray padding), compared word by word, inline; the same answer as memcmp's == 0 */
typedef uint32_t __attribute__((may_alias)) XrWord;
static inline int sameWords(const void *a, const void *b, size_t bytes) {
  const XrWord *x = (const XrWord *)a, *y = (const XrWord *)b;
  size_t i, n = bytes / 4;
  if (bytes % 4 || ((uintptr_t)a | (uintptr_t)b) % 4) return !memcmp(a, b, bytes);
  for (i = 0; i < n; i++) if (x[i] != y[i]) return 0;
  return 1;
}

#if defined(__BIG_ENDIAN__) && __BIG_ENDIAN__
typedef float __attribute__((may_alias)) XrNativeFloat;   /* r47b: GLEngine's words are this processor's floats */
#endif
static float real(const uint8_t *p) {
#if defined(__BIG_ENDIAN__) && __BIG_ENDIAN__
  /* r47b (G5 against Xbox, 12-15: the vertex read 5.3 times the G5's time against 3.1 for all): the word put together from
     bytes and then copied into a float is a store and a load of the same word, slow on the Xbox's in-order core; on a
     big-endian processor an aligned float is loaded as it is (the same value) */
  if (((uintptr_t)p & 3) == 0) return *(const XrNativeFloat *)p;
#endif
  {
    const uint32_t word = xgs32(p);
    float value;
    memcpy(&value, &word, 4);
    return value;
  }
}

void xenos_raster_read_vertex(const uint8_t *v, XenosRasterVertex *out) {
  unsigned i;
  out->x = real(v + XGS_V_WINDOW);
  out->y = real(v + XGS_V_WINDOW + 4);
  out->z = real(v + XGS_V_WINDOW + 8);
  out->w = real(v + XGS_V_WINDOW + 12);
  for (i = 0; i < 4; i++) out->color[i] = real(v + XGS_V_COLOR + 4 * i);
  out->s = real(v + XGS_V_TEX0);
  out->t = real(v + XGS_V_TEX0 + 4);
  out->q = real(v + XGS_V_TEX0 + 12);
  out->s1 = real(v + XGS_V_TEX1);
  out->t1 = real(v + XGS_V_TEX1 + 4);
  out->q1 = real(v + XGS_V_TEX1 + 12);
}

/* r51b: the raster's own quads (the drawable's picture, a clear's) have GLEngine's layout, also when they are drawn inside a
   queued drawing whose vertices are packed */
static XenosRasterReason drawOwn(XenosRaster *r, const uint8_t *const *list, const XenosGLDState *s, const XenosGLDRaster *rs,
                                 const XenosRasterUnit *unit) {
  const int packed = r->packedVertices;
  XenosRasterReason why;
  r->packedVertices = 0;
  why = xenos_raster_draw(r, XR_SLOT_TRIANGLES, list, 6, s, rs, unit);
  r->packedVertices = packed;
  return why;
}

void xenos_raster_read_packed(const uint8_t *v, XenosRasterVertex *out) {   /* r51b */
  unsigned i;
  out->x = real(v + XR_PACKED_WINDOW);
  out->y = real(v + XR_PACKED_WINDOW + 4);
  out->z = real(v + XR_PACKED_WINDOW + 8);
  out->w = real(v + XR_PACKED_WINDOW + 12);
  for (i = 0; i < 4; i++) out->color[i] = real(v + XR_PACKED_COLOR + 4 * i);
  out->s = real(v + XR_PACKED_TEX0);
  out->t = real(v + XR_PACKED_TEX0 + 4);
  out->q = real(v + XR_PACKED_TEX0 + 12);
  out->s1 = real(v + XR_PACKED_TEX1);
  out->t1 = real(v + XR_PACKED_TEX1 + 4);
  out->q1 = real(v + XR_PACKED_TEX1 + 12);
}

void xenos_raster_begin(XenosRaster *r, uint32_t width, uint32_t height) {
  r->packedVertices = 0;                               /* r51b */
  r->width = width;
  r->height = height;
  r->finestDepth = -1;
  xenos_texture_cache_reset(&r->textureCache);   /* r46x */
  r->reason = width == 0 || height == 0 || width > XENOS_BANDS_MAX_SIDE || height > XENOS_BANDS_MAX_SIDE ? XR_SIZE : XR_OK;
  r->drawn = r->refusedAt = 0;
  r->bands = 0;                                  /* r45 */
  r->strips = r->stripRows = r->stripMembers = r->tooLongWanted = r->tooLongStrip = 0;   /* r45 C */
  r->cleared = r->clearedDepth = r->usesDepth = 0;
  r->depthLeft = r->depthTop = r->depthRight = r->depthBottom = 0;   /* r49 */
  r->clearedStencil = r->usesStencil = 0;
  r->clearStencil = 0;
  r->clearColor = 0;
  r->clearDepth = 1;
  r->vertices = r->batches = 0;
  r->offsetClamps = 0;                           /* r58a */
  r->textures = r->textureBytes = 0;
  r->textureReason = XT_OK;
  memset(r->levelsWhere, 0, sizeof r->levelsWhere);   /* r55p */
  r->noClearAt = 0;                              /* r53d */
  r->bgAddress = r->bgRowBytes = 0;
  r->bgRowsTop = r->background = 0;
  r->twoUnits = 0;
  r->chainArea = r->bandArea = 0;
}

void xenos_raster_picture(XenosRaster *r, uint32_t address, uint32_t rowBytes, int rowsTop) {
  r->bgAddress = rowBytes >= r->width * 4 && !(rowBytes & 3) ? address : 0;
  r->bgRowBytes = rowBytes;
  r->bgRowsTop = rowsTop;
}

static void put16be(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32be(uint8_t *p, uint32_t v) { put16be(p, v >> 16); put16be(p + 2, v); }
static void putRealBe(uint8_t *p, float f) { uint32_t u; memcpy(&u, &f, 4); put32be(p, u); }

/* r36: the picture as the frame's first drawing: two triangles over the whole drawable, a rectangle texture (one level, the
   drawable's memory as GL_BGRA with 8888_REV: ARGB in memory), NEAREST at texel centres, GL_REPLACE, no blend, no depth
   (a depth clear of the frame is the clearing quad's, drawn before it), colour writes on, no scissor. */
static XenosRasterReason drawPicture(XenosRaster *r, const XenosGLDState *now, const XenosGLDRaster *rsNow) {
  uint8_t vtx[6][XGS_VERTEX_BYTES];
  const uint8_t *list[6];
  static const float corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};   /* GL window x, y over w and h */
  XenosGLDState s = *now;
  XenosGLDRaster rs = *rsNow;
  XenosRasterUnit unit;
  uint8_t *c = r->bgContainer;
  uint32_t i;
  memset(c, 0, sizeof r->bgContainer);
  put16be(c + XGS_T_INTERNAL, 0x8058);                     /* GL_RGBA8 */
  put16be(c + XGS_T_WRAP_S, 0x812f); put16be(c + XGS_T_WRAP_T, 0x812f);   /* CLAMP_TO_EDGE */
  put16be(c + XGS_T_MIN, 0x2600); put16be(c + XGS_T_MAG, 0x2600);         /* NEAREST */
  putRealBe(c + XGS_T_MIN_LOD, -1000); putRealBe(c + XGS_T_MAX_LOD, 1000);
  put32be(c + XGS_T_REVISION, 1);
  put16be(c + XGS_T_WIDTH, r->width); put16be(c + XGS_T_HEIGHT, r->height);
  put16be(c + XGS_T_ROW, r->bgRowBytes / 4);
  put16be(c + XGS_T_FORMAT, 0x80e1); put16be(c + XGS_T_TYPE, 0x8367);    /* GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV */
  put32be(c + XGS_T_PICTURE, r->bgAddress);
  memset(&unit, 0, sizeof unit);
  unit.id = XR_BACKGROUND_ID;
  unit.container = c;
  s.scissorOn = 0; s.blendOn = 0; s.colorMask = 0xF; s.alphaTest = 0; s.depthTest = 0; s.stencilTest = 0; s.logicOp = 0;
  s.fog = 0; s.shade = 0x1d01; s.polygonFront = s.polygonBack = 0x1b02;
  s.targets[0] = XGS_TARGET_RECTANGLE; s.targets[1] = s.targets[2] = 0;
  memset(s.env, 0, sizeof s.env);
  s.env[0] = 0x1e01u << 16;                                /* GL_REPLACE */
  rs.cullOn = 0; rs.offsetFill = 0;
  for (i = 0; i < 6; i++) {
    const float x = corner[i][0] * r->width, y = corner[i][1] * r->height;
    uint8_t *v = vtx[i];
    memset(v, 0, XGS_VERTEX_BYTES);
    putRealBe(v + XGS_V_WINDOW, x); putRealBe(v + XGS_V_WINDOW + 4, y);
    putRealBe(v + XGS_V_WINDOW + 8, 0); putRealBe(v + XGS_V_WINDOW + 12, 1);
    putRealBe(v + XGS_V_COLOR, 1); putRealBe(v + XGS_V_COLOR + 4, 1); putRealBe(v + XGS_V_COLOR + 8, 1); putRealBe(v + XGS_V_COLOR + 12, 1);
    /* in texels: the picture's row for GL's window y (y up) is height - y with its first row the top, else y */
    putRealBe(v + XGS_V_TEX0, x); putRealBe(v + XGS_V_TEX0 + 4, r->bgRowsTop ? r->height - y : y);
    putRealBe(v + XGS_V_TEX0 + 12, 1);
    list[i] = vtx[i];
  }
  return drawOwn(r, list, &s, &rs, &unit);            /* r51b: its own vertices, GLEngine's layout */
}

static XenosRasterReason refuse(XenosRaster *r, XenosRasterReason reason) {
  if (r->reason == XR_OK) {
    r->reason = reason;
    r->refusedAt = r->drawn;
    if (reason == XR_NO_CLEAR) r->noClearAt = noClearSite;   /* r53d */
  }
  return reason;
}

/* GL's blend factor as the GPU's, or -1 (the constant colour factors and SRC_ALPHA_SATURATE are not taken yet). */
static int factor(uint32_t gl) {
  switch (gl) {
    case 0: return XENOS_BLEND_ZERO;
    case 1: return XENOS_BLEND_ONE;
    case 0x300: return XENOS_BLEND_SRC_COLOR;
    case 0x301: return XENOS_BLEND_INV_SRC_COLOR;
    case 0x302: return XENOS_BLEND_SRC_ALPHA;
    case 0x303: return XENOS_BLEND_INV_SRC_ALPHA;
    case 0x304: return XENOS_BLEND_DST_ALPHA;
    case 0x305: return XENOS_BLEND_INV_DST_ALPHA;
    case 0x306: return XENOS_BLEND_DST_COLOR;
    case 0x307: return XENOS_BLEND_INV_DST_COLOR;
    default: return -1;
  }
}

static int equation(uint32_t gl) {
  switch (gl) {
    case 0x8006: return XENOS_OP_ADD;
    case 0x800a: return XENOS_OP_SUBTRACT;
    case 0x800b: return XENOS_OP_REV_SUBTRACT;
    case 0x8007: return XENOS_OP_MIN;
    case 0x8008: return XENOS_OP_MAX;
    default: return -1;
  }
}

static uint32_t channel(float c) {
  return c <= 0 ? 0 : c >= 1 ? 255 : (uint32_t)(c * 255.0f + 0.5f);
}

/* The picture rows [top, bottom) and columns [left, right) the GL scissor leaves (GL's y from the bottom). */
static void scissorRect(const XenosRaster *r, const XenosGLDState *s, uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) {
  *left = 0; *top = 0; *right = r->width; *bottom = r->height;
  if (s->scissorOn) {
    const int64_t x0 = (int32_t)s->scissorX, y0 = (int32_t)s->scissorY, x1 = x0 + s->scissorW, y1 = y0 + s->scissorH;
    const int64_t t = (int64_t)r->height - y1, b = (int64_t)r->height - y0;
    *left = x0 < 0 ? 0 : x0 > r->width ? r->width : (uint32_t)x0;
    *right = x1 < (int64_t)*left ? *left : x1 > r->width ? r->width : (uint32_t)x1;
    *top = t < 0 ? 0 : t > r->height ? r->height : (uint32_t)t;
    *bottom = b < (int64_t)*top ? *top : b > r->height ? r->height : (uint32_t)b;
  }
}

/* r36: a clear after drawings, or of a part (frames with a picture named only): a drawing over the whole drawable under the
   clear's scissor, colour (GL's colour mask applies to a clear) and depth (ALWAYS, the clear's value) as the mask says. */
static XenosRasterReason drawClear(XenosRaster *r, uint32_t mask, const XenosGLDState *now, const XenosGLDRaster *rsNow, int full) {
  uint8_t vtx[6][XGS_VERTEX_BYTES];
  const uint8_t *list[6];
  static const float corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
  XenosGLDState s = *now;
  XenosGLDRaster rs = *rsNow;
  const double depth = rs.clearDepth < 0 ? 0 : rs.clearDepth > 1 ? 1 : rs.clearDepth;
  uint32_t i, k;
  if (mask & XR_CLEAR_STENCIL) return refuse(r, XR_CLEAR);
  if (mask & XR_CLEAR_DEPTH) {
    uint32_t left, top, right, bottom;
    if (!rsNow->depthMask) return refuse(r, XR_CLEAR);
    scissorRect(r, now, &left, &top, &right, &bottom);
    if (!r->clearedDepth) {                     /* the frame's first depth clear: over the whole drawable, or (r49) a part */
      if (!full && !xenos_raster_depth_part) return refuse(r, XR_CLEAR);
      r->clearedDepth = 1;
      r->depthLeft = left; r->depthTop = top; r->depthRight = right; r->depthBottom = bottom;
    } else if (full || (left <= r->depthLeft && top <= r->depthTop && right >= r->depthRight && bottom >= r->depthBottom)) {
      r->depthLeft = left; r->depthTop = top; r->depthRight = right; r->depthBottom = bottom;   /* r49: the part grows */
    }
  }
  s.blendOn = 0; s.alphaTest = 0; s.stencilTest = 0; s.logicOp = 0; s.fog = 0; s.shade = 0x1d01;
  s.polygonFront = s.polygonBack = 0x1b02;
  s.targets[0] = s.targets[1] = s.targets[2] = 0;
  if (!(mask & XR_CLEAR_COLOR)) s.colorMask = 0;
  s.depthTest = (mask & XR_CLEAR_DEPTH) != 0;
  rs.depthFunc = 0x207; rs.depthMask = 1;                  /* ALWAYS, written */
  rs.cullOn = 0; rs.offsetFill = 0;
  for (i = 0; i < 6; i++) {
    uint8_t *v = vtx[i];
    memset(v, 0, XGS_VERTEX_BYTES);
    putRealBe(v + XGS_V_WINDOW, corner[i][0] * r->width); putRealBe(v + XGS_V_WINDOW + 4, corner[i][1] * r->height);
    putRealBe(v + XGS_V_WINDOW + 8, (float)(depth / xenos_raster_z_scale)); putRealBe(v + XGS_V_WINDOW + 12, 1);
    for (k = 0; k < 4; k++) putRealBe(v + XGS_V_COLOR + 4 * k, rs.clearColor[k] < 0 ? 0.0f : rs.clearColor[k] > 1 ? 1.0f : rs.clearColor[k]);
    list[i] = vtx[i];
  }
  r->drawn--;                                    /* the drawing counts as this clear */
  return drawOwn(r, list, &s, &rs, NULL);             /* r51b: its own vertices, GLEngine's layout */
}

XenosRasterReason xenos_raster_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs) {
  uint32_t left, top, right, bottom;
  int full;
  r->drawn++;
  if (r->reason != XR_OK) return r->reason;
  scissorRect(r, s, &left, &top, &right, &bottom);
  full = left == 0 && top == 0 && right == r->width && bottom == r->height;
  if (r->vertices != 0 || !full) {               /* a clear after drawings, or of a part */
    if (!r->bgAddress) return refuse(r, XR_CLEAR);
    return drawClear(r, mask, s, rs, full);
  }
  if (mask & XR_CLEAR_COLOR) {
    if (s->colorMask != 0xF) return refuse(r, XR_CLEAR);
    r->cleared = 1;
    r->clearColor = channel(rs->clearColor[3]) << 24 | channel(rs->clearColor[0]) << 16 | channel(rs->clearColor[1]) << 8 |
                    channel(rs->clearColor[2]);
  }
  if (mask & XR_CLEAR_DEPTH) {
    if (!rs->depthMask) return refuse(r, XR_CLEAR);
    r->clearedDepth = 1;
    r->depthLeft = r->depthTop = 0; r->depthRight = r->width; r->depthBottom = r->height;   /* r49: all of it */
    r->clearDepth = rs->clearDepth < 0 ? 0.0f : rs->clearDepth > 1 ? 1.0f : (float)rs->clearDepth;
  }
  if (mask & XR_CLEAR_STENCIL) {                     /* S1: the 8 bits of the GPU's D24S8 (a part masked off: refused) */
    if ((rs->stencilWriteMask & 0xff) != 0xff) return refuse(r, XR_CLEAR);
    r->clearedStencil = 1;
    r->clearStencil = rs->clearStencil & 0xff;
  }
  return XR_OK;
}

/* S1: GL's stencil operation as the GPU's (XENOS_STENCIL_*), or -1. */
static int stencilOp(uint32_t gl) {
  switch (gl) {
    case 0x1e00: return XENOS_STENCIL_KEEP;
    case 0: return XENOS_STENCIL_ZERO;
    case 0x1e01: return XENOS_STENCIL_REPLACE;
    case 0x1e02: return XENOS_STENCIL_INCR_CLAMP;
    case 0x1e03: return XENOS_STENCIL_DECR_CLAMP;
    case 0x150a: return XENOS_STENCIL_INVERT;
    case 0x8507: return XENOS_STENCIL_INCR_WRAP;      /* EXT_stencil_wrap */
    case 0x8508: return XENOS_STENCIL_DECR_WRAP;
    default: return -1;
  }
}

/* The state of a drawing, or a reason. */
static XenosRasterReason stateOf(XenosRaster *r, const XenosGLDState *s, const XenosGLDRaster *rs, XenosState *out) {
  uint32_t left, top, right, bottom;
  /* r38: unit 1 on GL_TEXTURE_2D with unit 0 on GL_TEXTURE_2D is taken (the second unit); unit 2 not */
  if (s->targets[2] || (s->targets[1] && (s->targets[1] != XGS_TARGET_2D || s->targets[0] != XGS_TARGET_2D)) ||
      (s->targets[0] && s->targets[0] != XGS_TARGET_2D && s->targets[0] != XGS_TARGET_RECTANGLE))
    return XR_TEXTURE;
  if (s->fog) return XR_FOG;
  if (s->logicOp) return XR_LOGIC_OP;
  if (s->polygonFront != 0x1b02 || s->polygonBack != 0x1b02) return XR_POLYGON_MODE;
  memset(out, 0, sizeof *out);                  /* batches are compared with memcmp: no stray padding */
  xenos_state_default(out, r->width, r->height);
  out->directXClip = 1;
  /* S1: GL's colour mask (state bits R 8, G 4, B 2, A 1) as RB_COLOR_MASK's (R 1, G 2, B 4, A 8, libxenos's xenos_state.h);
     Chess draws its board's stencil mark with none and its reflection without alpha (queue 121) */
  out->colorMask = (uint8_t)((s->colorMask & 8 ? 1 : 0) | (s->colorMask & 4 ? 2 : 0) | (s->colorMask & 2 ? 4 : 0) | (s->colorMask & 1 ? 8 : 0));
  if (s->stencilTest) {
    /* S1: GL's stencil test on the GPU's 8 stencil bits: the functions in GL's order are the GPU's (0x200 + n), the
       operations mapped; one set for both faces (a back set that differs, two-sided stencil, refused); the reference clamped
       to 0..255 as GL clamps it to the buffer's bits, the masks cut to 8 bits. The frame must clear its stencil first (as
       depth). That the drawable has 8 stencil bits is assumed [open: a pixel format without stencil passes every test in GL]. */
    const int fail = stencilOp(rs->stencilFail), zfail = stencilOp(rs->stencilDepthFail), pass = stencilOp(rs->stencilPass);
    const int32_t ref = (int32_t)rs->stencilRef;
    if (rs->stencilFunc < 0x200 || rs->stencilFunc > 0x207 || fail < 0 || zfail < 0 || pass < 0) return XR_STENCIL;
    if (rs->backStencilFunc != rs->stencilFunc || rs->backStencilFail != rs->stencilFail ||
        rs->backStencilDepthFail != rs->stencilDepthFail || rs->backStencilPass != rs->stencilPass) return XR_STENCIL;
    if (!r->clearedStencil) { noClearSite = XR_NC_STENCIL; return XR_NO_CLEAR; }
    out->stencil = 1;
    out->stencilFunc = (uint8_t)(rs->stencilFunc - 0x200);
    out->stencilFail = (uint8_t)fail; out->stencilDepthFail = (uint8_t)zfail; out->stencilPass = (uint8_t)pass;
    out->stencilRef = (uint8_t)(ref < 0 ? 0 : ref > 255 ? 255 : ref);
    out->stencilReadMask = (uint8_t)(rs->stencilValueMask & 0xff);
    out->stencilWriteMask = (uint8_t)(rs->stencilWriteMask & 0xff);
    r->usesStencil = 1;
  }
  if (s->blendOn) {
    const int cs = factor(s->srcRGB), cd = factor(s->dstRGB), as = factor(s->srcA), ad = factor(s->dstA);
    const int ce = equation(rs->equationRGB), ae = equation(rs->equationAlpha);
    if (cs < 0 || cd < 0 || as < 0 || ad < 0 || ce < 0 || ae < 0) return XR_BLEND;
    out->blend = 1;
    out->colorSrc = (uint8_t)cs; out->colorDst = (uint8_t)cd; out->colorOp = (uint8_t)ce;
    out->alphaSrc = (uint8_t)as; out->alphaDst = (uint8_t)ad; out->alphaOp = (uint8_t)ae;
  }
  if (s->alphaTest && s->alphaFunc != 0x207) {
    /* GL's alpha test as Apple's renderer does it: at the framebuffer's 8 bits, round(a * 255) against round(ref * 255) (r3c;
       the CPU path's alphaPasses). The GPU compares the shader's alpha as a float with RB_ALPHA_REF, so the reference goes
       half a step to the side where rounding (half up) changes the answer, and the function is chosen to match:
       LESS r -> LESS r - 1/2, LEQUAL r -> LESS r + 1/2, GREATER r -> GEQUAL r + 1/2, GEQUAL r -> GEQUAL r - 1/2, NEVER -> NEVER.
       EQUAL and NOTEQUAL would need two compares: refused. [guess, not seen on hardware: the GPU tests the float alpha the
       shader exports before it is converted to 8 bits, as C3's r3c found for GREATER 0] */
    const double ref = s->alphaRef < 0 ? 0 : s->alphaRef > 1 ? 1 : (double)s->alphaRef, r8 = floor(ref * 255 + 0.5);
    out->alphaTest = 2;
    switch (s->alphaFunc) {
      case 0x200: out->alphaFunc = XENOS_FUNC_NEVER; out->alphaRef = 0; break;
      case 0x201: out->alphaFunc = XENOS_FUNC_LESS; out->alphaRef = (float)((r8 - 0.5) / 255); break;
      case 0x203: out->alphaFunc = XENOS_FUNC_LESS; out->alphaRef = (float)((r8 + 0.5) / 255); break;
      case 0x204: out->alphaFunc = XENOS_FUNC_GEQUAL; out->alphaRef = (float)((r8 + 0.5) / 255); break;
      case 0x206: out->alphaFunc = XENOS_FUNC_GEQUAL; out->alphaRef = (float)((r8 - 0.5) / 255); break;
      default: return XR_ALPHA_TEST;
    }
    /* GL clamps the fragment's alpha to [0, 1] before the test; the GPU's export may not be clamped (GL_ADD can pass 1). At
       the ends the answer is fixed, so it does not depend on that: GREATER 255 and LESS 0 never pass, LEQUAL 255 and GEQUAL 0
       always do. */
    if ((s->alphaFunc == 0x204 && r8 == 255) || (s->alphaFunc == 0x201 && r8 == 0)) { out->alphaFunc = XENOS_FUNC_NEVER; out->alphaRef = 0; }
    if ((s->alphaFunc == 0x203 && r8 == 255) || (s->alphaFunc == 0x206 && r8 == 0)) out->alphaTest = 0, out->alphaFunc = 0, out->alphaRef = 0;
  }
  r->depthNeed = XR_DN_NONE;
  if (s->depthTest) {
    uint32_t site = 0;
    if (rs->depthFunc < 0x200 || rs->depthFunc > 0x207) { refusedDepth(2, s, rs); return XR_DEPTH_RANGE; }
    if (!r->clearedDepth) site = XR_NC_DEPTH;
    else if (r->depthLeft != 0 || r->depthTop != 0 || r->depthRight != r->width || r->depthBottom != r->height) {
      uint32_t l, t, rt, b;                     /* r49: a part's depth only: the drawing's scissor inside it */
      scissorRect(r, s, &l, &t, &rt, &b);
      if (l < r->depthLeft || t < r->depthTop || rt > r->depthRight || b > r->depthBottom) site = XR_NC_DEPTH_PART;
    }
    if (site) {                                  /* r53e: a test no stored depth can fail is dropped (`depthfree on`) */
      /* r53h (decision 109 (b)): depth writes on as well, where the frame has had no depth clear at all (check 2): a stored
         depth lies in [0, 1], so LEQUAL at window depth 0 passes against anything, a 0 written in the frame too, and ALWAYS
         passes; every depth-tested drawing of such a frame is of these kinds or the frame is refused, so its colours do not
         depend on depth and the GPU writes none. Under a part's depth clear (check 3) writes stay refused: a writing drawing
         reaching into the cleared part would leave Apple's buffer there unlike the GPU's for a later drawing tested in it.
         The depth range 0 to 1 and no polygon offset, so a window depth of 0 is the vertex's own. */
      const int writesOk = site == XR_NC_DEPTH;
      if (!xenos_raster_depth_free || (rs->depthMask && !writesOk) || (rs->depthFunc != 0x203 && rs->depthFunc != 0x207) ||
          rs->depthNear != 0.0f || rs->depthFar != 1.0f || rs->offsetFill) {
        noClearSite = site;
        return XR_NO_CLEAR;
      }
      r->depthNeed = rs->depthFunc == 0x207 ? XR_DN_ANY : XR_DN_ZERO;
      r->depthNeedSite = site;
    }
  }
  if (s->depthTest && r->depthNeed == XR_DN_NONE) {
    out->depthTest = 1;
    out->depthWrite = rs->depthMask ? 1 : 0;
    out->depthFunc = (uint8_t)(rs->depthFunc - 0x200);
    r->usesDepth = 1;
  }
  scissorRect(r, s, &left, &top, &right, &bottom);
  out->scissorLeft = (uint16_t)left; out->scissorTop = (uint16_t)top;
  out->scissorRight = (uint16_t)right; out->scissorBottom = (uint16_t)bottom;
  return XR_OK;
}

/* r46t: floor by the integer conversion where it is exact (|x| below 2^30; floor is a library call on the PowerPC: queue 171,
   13 samples of 892), floor itself elsewhere and for NaN. x is never -0 (v * 16 = -0.5 gives +0), so the sign of a zero
   result is floor's. */
static float grid(double v) {
  const double x = v * 16 + 0.5;
  if (x > -1073741824.0 && x < 1073741824.0) {
    int32_t i = (int32_t)x;                      /* toward zero */
    if ((double)i > x) i--;
    return (float)((double)i / 16);
  }
  return (float)(floor(x) / 16);
}

static XenosRasterReason refuseTexture(XenosRaster *r, XenosTextureReason why) {
  if (r->reason == XR_OK) r->textureReason = why;
  return refuse(r, XR_TEXTURE);
}

/* r55p (decision 128): XT_LEVELS with its place, for the frame's first refusal only (as textureReason) */
static XenosRasterReason refuseLevels(XenosRaster *r, uint32_t place, uint32_t detail, uint32_t id, const XenosTextureInfo *info,
                                      uint32_t level) {
  if (r->reason == XR_OK) {
    r->levelsWhere[0] = place;
    r->levelsWhere[1] = detail;
    r->levelsWhere[2] = id;
    r->levelsWhere[3] = level;
    r->levelsWhere[4] = level < XT_MAX_LEVELS ? info->level[level].width : 0;
    r->levelsWhere[5] = level < XT_MAX_LEVELS ? info->level[level].height : 0;
  }
  return refuseTexture(r, XT_LEVELS);
}

/* r55p: a check's or a choice's reason; XT_LEVELS with the check's test named */
static XenosRasterReason refuseChecked(XenosRaster *r, XenosTextureReason tr, uint32_t place, uint32_t id,
                                       const XenosTextureInfo *info) {
  uint32_t level, detail;
  if (tr != XT_LEVELS) return refuseTexture(r, tr);
  detail = xenos_texture_levels_where(info, &level);
  return refuseLevels(r, place, detail, id, info, level);
}

/* The frame's table entry of a texture's level: found, or added; -1 if the level changed inside the frame or the table is full. */
static int textureEntry(XenosRaster *r, uint32_t id, const XenosTextureInfo *info, uint32_t level, XenosTextureBase base) {
  const XenosTextureLevel *l = &info->level[level];
  uint32_t i;
  for (i = 0; i < r->textures; i++)
    if (r->texture[i].id == id && r->texture[i].levelNumber == level)
    {
      if (r->texture[i].revision != l->revision) { r->levelsEntryWhy = XR_LE_REVISION; return -1; }   /* r55p: which */
      if (r->texture[i].level.picture != l->picture) { r->levelsEntryWhy = XR_LE_PICTURE; return -1; }
      return (int)i;
    }
  if (r->textures == XR_MAX_TEXTURES) { r->levelsEntryWhy = XR_LE_FULL; return -1; }
  if (xenos_texture_bytes(l->width, l->height) > XR_MAX_TEXTURE_BYTES - r->textureBytes) {   /* r55q */
    r->levelsEntryWhy = XR_LE_BYTES;
    return -1;
  }
  r->texture[i].id = id;
  r->texture[i].levelNumber = level;
  r->texture[i].revision = l->revision;
  r->texture[i].level = *l;
  r->texture[i].base = base;
  r->texture[i].placed = 0;
  r->texture[i].offset = r->textureBytes;
  r->textureBytes += xenos_texture_bytes(l->width, l->height);
  r->textures++;
  return (int)i;
}

/* r39: the entry of a texture's whole chain (levels base to top), the GPU choosing the level per pixel; -1 if the table is full or
   a level changed since the entry was made in this frame. */
static int chainEntry(XenosRaster *r, uint32_t id, const XenosTextureInfo *info, const XenosTextureChoice *c, XenosTextureBase base) {
  const uint32_t key = XR_CHAIN | c->level, w = info->level[c->level].width, h = info->level[c->level].height;
  uint32_t i, k;
  for (i = 0; i < r->textures; i++)
    if (r->texture[i].id == id && r->texture[i].levelNumber == key) {
      if (r->texture[i].top != c->top) { r->levelsEntryWhy = XR_LE_TOP; return -1; }   /* r55p: which */
      for (k = c->level; k <= c->top; k++)
        if (r->texture[i].chain[k].revision != info->level[k].revision || r->texture[i].chain[k].picture != info->level[k].picture) {
          r->levelsEntryWhy = XR_LE_CHAIN_LEVEL | k << 8;
          return -1;
        }
      return (int)i;
    }
  if (r->textures == XR_MAX_TEXTURES) { r->levelsEntryWhy = XR_LE_FULL; return -1; }
  {                                                  /* r55q: the chain's bytes as added below, within the frame's cap */
    const uint32_t mip = (xenos_texture_bytes(w, h) + 4095) & ~4095u, need = mip + xenos_texture_chain_bytes(w, h);
    if (need < mip || need > XR_MAX_TEXTURE_BYTES - r->textureBytes) { r->levelsEntryWhy = XR_LE_BYTES; return -1; }
  }
  r->texture[i].id = id;
  r->texture[i].levelNumber = key;
  r->texture[i].revision = info->level[c->level].revision;
  r->texture[i].level = info->level[c->level];
  r->texture[i].base = base;
  r->texture[i].top = c->top;
  r->texture[i].placed = 0;
  memcpy(r->texture[i].chain, info->level, sizeof r->texture[i].chain);
  r->texture[i].offset = r->textureBytes;
  r->texture[i].mipOffset = (xenos_texture_bytes(w, h) + 4095) & ~4095u;
  r->textureBytes += r->texture[i].mipOffset + xenos_texture_chain_bytes(w, h);
  r->textures++;
  return (int)i;
}

/* Appends the triangles [first, first + count) of the vertex array under the batch b, joining the last batch if it is the same. */
int xenos_raster_rgb_shared, xenos_raster_keep_constants;
uint32_t (*xenos_raster_clock)(void);
uint32_t xenos_raster_spent[3], xenos_raster_texels, xenos_raster_build_uploaded;
int xenos_raster_convert_blocks;
uint32_t xenos_raster_band_words[XR_MAX_STRIPS];
uint32_t xenos_raster_strip_margin = XR_STRIP_MARGIN;
uint32_t xenos_raster_strip_limit = XR_PART_WORDS;   /* r46n */

/* r45: an RGB or LUMINANCE texture's texel words have alpha 255 (xenos_texture_texel), so At is 1 and GL's RGBA rules give GL's
   RGB rules in MODULATE, DECAL, BLEND and ADD (GL 2.1 tables 3.21 and 3.22: Av = Ap At = Ap; DECAL Cv = Cs). Such a batch takes the
   RGBA program: fewer shader switches (62 + 66 words each). Not REPLACE (Av = As against Ap), and not with the clamp to
   halfway and the black border, whose alpha is 0 (queue 150). */
static int blackEdge(const XenosTextureChoice *c) { return (c->clampS == 4 || c->clampT == 4) && !(c->border & 1); }

static XenosRasterReason stripsTake(XenosRaster *r, const XenosRasterBatch *b, uint32_t index, uint32_t first, uint32_t count, int join);

static XenosRasterReason addBatch(XenosRaster *r, XenosRasterBatch *b, uint32_t first, uint32_t count) {
  XenosRasterBatch *last;
  if (xenos_raster_rgb_shared && b->textured && b->key.base == XF_BASE_RGB && b->key.mode != XF_REPLACE && !blackEdge(&b->choice)) b->key.base = XF_BASE_RGBA;
  if (xenos_raster_rgb_shared && b->textured && b->key.mode1 && b->key.base1 == XF_BASE_RGB && b->key.mode1 != XF_REPLACE && !blackEdge(&b->choice1))
    b->key.base1 = XF_BASE_RGBA;
  last = r->batches ? &r->batch[r->batches - 1] : NULL;
  if (last && last->first + last->count == first && sameWords(&last->state, &b->state, sizeof b->state) && last->textured == b->textured &&
      last->texture == b->texture && sameWords(&last->choice, &b->choice, sizeof b->choice) && sameWords(&last->key, &b->key, sizeof b->key) &&
      sameWords(last->env, b->env, sizeof b->env) && last->texture1 == b->texture1 &&
      sameWords(&last->choice1, &b->choice1, sizeof b->choice1) && sameWords(last->env1, b->env1, sizeof b->env1)) {
    XenosRasterBatch grown = *last;
    XenosRasterReason why;
    grown.count += count;
    if ((why = stripsTake(r, &grown, r->batches - 1, first, count, 1)) != XR_OK) return why;   /* r45 C */
    last->count += count;
    return XR_OK;
  }
  if (r->batches == XR_MAX_BATCHES) return refuse(r, XR_TOO_MANY);
  b->first = first;
  b->count = count;
  {
    const XenosRasterReason why = stripsTake(r, b, r->batches, first, count, 0);   /* r45 C */
    if (why != XR_OK) return why;
  }
  if (b->key.mode1) r->twoUnits = 1;
  r->batch[r->batches++] = *b;
  return XR_OK;
}

/* Row 230 (2026-12-27), a measuring build only (-DXR_STAGE_TIMES, raster-replay): drawOne's time in four stages, summed in the
   processor's tick counter (PowerPC's time base, x86's TSC): 0 the checks and stateOf, 1 the textures, 2 the vertices read,
   and per triangle 3 its vertex writes (with the polygon offset), 4 its texture level choice, 5 addBatch. Refused drawings leave their stage unsummed. Nothing of it in the GLD. The asm takes one instruction a
   line: Apple's assembler reads `;` as a comment (the first G5 build read the time base once and never left the loop). */
#ifdef XR_STAGE_TIMES
double xenos_raster_stage_ticks[6];
static inline uint64_t xrTicks(void) {
#if defined(__ppc__) || defined(__powerpc__)
  uint32_t hi, lo, again;
  do { __asm__ volatile("mftbu %0\n\tmftb %1\n\tmftbu %2" : "=r"(hi), "=r"(lo), "=r"(again)); } while (hi != again);
  return (uint64_t)hi << 32 | lo;
#else
  uint32_t lo, hi; __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); return (uint64_t)hi << 32 | lo;
#endif
}
#define XR_STAGE_START uint64_t xrT = xrTicks()
#define XR_STAGE(k) do { const uint64_t xrN = xrTicks(); xenos_raster_stage_ticks[k] += (double)(xrN - xrT); xrT = xrN; } while (0)
#else
#define XR_STAGE_START do { } while (0)
#define XR_STAGE(k) do { } while (0)
#endif

static XenosRasterReason drawOne(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                 const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit);

/* r45: a drawing refused partway (C, too many batches, a texture of a later triangle) leaves none of its triangles in the
   batches: r->vertices never counted them, and a move (xenos_gld_app.c) builds the frame as it stands. */
XenosRasterReason xenos_raster_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                    const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit) {
  XenosRasterReason why;
  r->keepBatches = r->batches;
  r->keepCount = r->batches ? r->batch[r->batches - 1].count : 0;
  why = drawOne(r, slot, vertices, count, s, rs, unit);
  if (why != XR_OK && r->batches >= r->keepBatches) {
    r->batches = r->keepBatches;
    if (r->batches) r->batch[r->batches - 1].count = r->keepCount;
  }
  return why;
}

static XenosRasterReason drawOne(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                 const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit) {
  XenosRasterVertex v[XR_MAX_VERTICES < 1024 ? XR_MAX_VERTICES : 1024];
  XenosState state;
  XenosRasterReason why;
  XenosRasterBatch batch;
  XenosTextureInfo info;
  XenosTextureBase textureBase = XT_RGBA;
  uint32_t triangles, t, i, first = r->vertices;
  const int flat = s->shade == 0x1d00, rectangle = s->targets[0] == XGS_TARGET_RECTANGLE;
  const int textured = s->targets[0] == XGS_TARGET_2D || rectangle;
  const int two = textured && !rectangle && s->targets[1] == XGS_TARGET_2D;   /* r38 */
  XenosTextureInfo info1;
  XenosTextureBase textureBase1 = XT_RGBA;
  XenosTextureMemo memo, memo1;                /* r46s: the drawing's textures chosen once for all its triangles */
  /* r46s: the drawing's table entries, found once: info and the memo's chain choice do not change in the drawing, so chainEntry
     and textureEntry (for one level) give the same entry for every later triangle */
  int chainKept = -1, chainKept1 = -1, levelKept = -1, levelKept1 = -1;
  uint32_t levelKeptAt = 0, levelKeptAt1 = 0;
  double scaleS = 1, scaleT = 1;             /* a rectangle's coordinates are in texels: divided by its size for the GPU */
  r->drawn++;
  XR_STAGE_START;
  if (r->reason != XR_OK) return r->reason;
  if (!r->cleared) {
    XenosRasterReason why0;
    if (!r->bgAddress) { noClearSite = XR_NC_BACKGROUND; return refuse(r, XR_NO_CLEAR); }
    r->cleared = r->background = 1;              /* r36: the picture first, then this drawing */
    r->drawn--;                                  /* the picture's drawing counts as this one: drawn stays as GL's count */
    if ((why0 = drawPicture(r, s, rs)) != XR_OK) return why0;
    first = r->vertices;                         /* this drawing's vertices come after the picture's */
    r->keepBatches = r->batches;                 /* r45: the picture stays if this drawing is refused */
    r->keepCount = r->batches ? r->batch[r->batches - 1].count : 0;
  }
  switch (slot) {
    case XR_SLOT_TRIANGLES: triangles = count / 3; break;
    case XR_SLOT_QUADS: triangles = count / 4 * 2; break;
    case XR_SLOT_QUAD_STRIP: triangles = count >= 4 ? (count - 2) / 2 * 2 : 0; break;
    case XR_SLOT_STRIP: case XR_SLOT_FAN: case XR_SLOT_POLYGON: case XR_SLOT_POINTERS: triangles = count >= 3 ? count - 2 : 0; break;
    default: return refuse(r, XR_SLOT);
  }
  /* GLEngine clips a primitive at the scissor and hands the pieces over as polygons by pointers; which vertex then gives a flat
     colour is not known [open]. */
  if (flat && slot == XR_SLOT_POINTERS) return refuse(r, XR_SLOT);
  if (count > sizeof v / sizeof v[0] || (triangles == 0 && count != 0)) return refuse(r, XR_VERTICES);
  if ((why = stateOf(r, s, rs, &state)) != XR_OK) return refuse(r, why);
  XR_STAGE(0);
  if (r->vertices + triangles * 3 > XR_MAX_VERTICES) return refuse(r, XR_TOO_MANY);
  memset(&batch, 0, sizeof batch);             /* compared with memcmp: no stray padding */
  batch.state = state;
  if (textured) {
    uint32_t top;
    XenosTextureReason tr;
    int b;
    if (unit == NULL) return refuseTexture(r, XT_TARGET);
    xenos_texture_read(unit->container, &info);
    /* A rectangle (run g05t: the 2D container's layout, at state 4dfc, target word 4): one level, GL's NEAREST or LINEAR only,
       its coordinates in texels. It is the 2D path's texture of that one level with s and t divided by its size; GL's lambda
       for it (rho from the coordinates in texels) is the 2D rule's for the divided ones. */
    if (rectangle) {
      if (info.base != 0 || (info.minFilter != 0x2600 && info.minFilter != 0x2601)) return refuseTexture(r, XT_FILTER);
      if (info.level[0].width == 0 || info.level[0].height == 0) return refuseLevels(r, XR_LW_RECT, 0, unit->id, &info, 0);
      scaleS = 1.0 / info.level[0].width;
      scaleT = 1.0 / info.level[0].height;
    }
    if ((tr = xenos_texture_check(&info, &top)) != XT_OK) return refuseChecked(r, tr, XR_LW_CHECK, unit->id, &info);
    xenos_texture_memo_start_cached(&memo, &info, unit->unitBias, &r->textureCache, &top);
    if ((b = xenos_texture_base(info.internal)) < 0 || !xenos_fragment_key(s->env[0] >> 16, info.internal, &batch.key))
      return refuseTexture(r, XT_FORMAT);
    textureBase = (XenosTextureBase)b;
    batch.textured = 1;
    memcpy(batch.env, unit->envColor, sizeof batch.env);
    if (two) {                                 /* r38: unit 1, GL_TEXTURE_2D only, its environment after unit 0's */
      XenosFragmentKey k1;
      uint32_t top1;
      if (unit->container1 == NULL) return refuseTexture(r, XT_TARGET);
      xenos_texture_read(unit->container1, &info1);
      if ((tr = xenos_texture_check(&info1, &top1)) != XT_OK) return refuseChecked(r, tr, XR_LW_CHECK1, unit->id1, &info1);
      xenos_texture_memo_start_cached(&memo1, &info1, unit->unitBias1, &r->textureCache, &top1);
      if ((b = xenos_texture_base(info1.internal)) < 0 || !xenos_fragment_key(s->env1 >> 16, info1.internal, &k1))
        return refuseTexture(r, XT_FORMAT);
      textureBase1 = (XenosTextureBase)b;
      batch.key.mode1 = k1.mode;
      batch.key.base1 = k1.base;
      if (!xenos_fragment_known(batch.key)) return refuseTexture(r, XT_FORMAT);
      memcpy(batch.env1, unit->envColor1, sizeof batch.env1);
    }
  }
  XR_STAGE(1);
  for (i = 0; i < count; i++) {
    if (r->packedVertices) xenos_raster_read_packed(vertices[i], &v[i]);   /* r51b: the queue's packed copy */
    else xenos_raster_read_vertex(vertices[i], &v[i]);
    /* +0x0c is 1/w (g03p). w other than 1 (work-ahead): colours and texture coordinates perspective-correct; a textured
       triangle only where one level and filter are GL's choice over all of it (xenos_texture_choose_w, else XT_PERSPECTIVE). */
    if (v[i].w != 1.0f && (!(v[i].w > 1e-6f) || !(v[i].w < 1e6f))) return refuse(r, XR_PERSPECTIVE);
    if (textured && v[i].q != 1.0f) {
      /* r28: the generic renderer's window vertices (queue 118: Chess, q 1/280 in every frame) may hold s, t and q times
         1/w, the +0x0c word; with `homogeneous on`, a q equal to that word within 1e-6 of it is divided out */
      const float d = v[i].q - v[i].w;
      if (xenos_raster_homogeneous && v[i].q > 1e-6f && (d < 0 ? -d : d) <= 1e-6f * v[i].w) {
        v[i].s /= v[i].q; v[i].t /= v[i].q; v[i].q = 1.0f;
      } else {
        xenos_raster_refused_z = v[i].q; xenos_raster_refused_w = v[i].w;   /* r27: its q; r28: and its 1/w */
        return refuseTexture(r, XT_PROJECTIVE);
      }
    }
    if (two && v[i].q1 != 1.0f) {             /* r38: unit 1's q by the same rule */
      const float d = v[i].q1 - v[i].w;
      if (xenos_raster_homogeneous && v[i].q1 > 1e-6f && (d < 0 ? -d : d) <= 1e-6f * v[i].w) {
        v[i].s1 /= v[i].q1; v[i].t1 /= v[i].q1; v[i].q1 = 1.0f;
      } else {
        xenos_raster_refused_z = v[i].q1; xenos_raster_refused_w = v[i].w;
        return refuseTexture(r, XT_PROJECTIVE);
      }
    }
  }
  XR_STAGE(2);
  for (t = 0; t < triangles; t++) {
    uint32_t k[3], provoking, j;
    double offset = 0;
    switch (slot) {
      case XR_SLOT_TRIANGLES: k[0] = 3 * t; k[1] = 3 * t + 1; k[2] = 3 * t + 2; provoking = k[2]; break;
      case XR_SLOT_QUADS:
        k[0] = t / 2 * 4; k[1] = k[0] + 1 + t % 2; k[2] = k[0] + 2 + t % 2; provoking = t / 2 * 4 + 3; break;
      case XR_SLOT_QUAD_STRIP: {
        const uint32_t q = t / 2 * 2;
        if (t % 2 == 0) { k[0] = q; k[1] = q + 1; k[2] = q + 3; } else { k[0] = q; k[1] = q + 3; k[2] = q + 2; }
        provoking = q + 3;
        break;
      }
      case XR_SLOT_STRIP: k[0] = t; k[1] = t + 1; k[2] = t + 2; provoking = t + 2; break;
      case XR_SLOT_FAN: k[0] = 0; k[1] = t + 1; k[2] = t + 2; provoking = t + 2; break;
      default: k[0] = 0; k[1] = t + 1; k[2] = t + 2; provoking = 0; break;          /* polygon: the first vertex */
    }
    if (rs->offsetFill) {                    /* GL's polygon offset: factor times the larger depth slope, plus units steps */
      const double zs = xenos_raster_z_scale;
      const double x0 = v[k[0]].x, y0 = v[k[0]].y, z0 = v[k[0]].z * zs, x1 = v[k[1]].x, y1 = v[k[1]].y, z1 = v[k[1]].z * zs;
      const double x2 = v[k[2]].x, y2 = v[k[2]].y, z2 = v[k[2]].z * zs, area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
      if (area != 0) {
        const double dzdx = ((z1 - z0) * (y2 - y0) - (z2 - z0) * (y1 - y0)) / area;
        const double dzdy = ((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) / area;
        offset = rs->offsetFactor * fmax(fabs(dzdx), fabs(dzdy)) + rs->offsetUnits * (double)xenos_raster_depth_unit;
      }
    }
    for (j = 0; j < 3; j++) {
      XenosRasterVertex *out = &r->vertex[r->vertices + t * 3 + j];
      const XenosRasterVertex *in = &v[k[j]];
      const double before = in->z * xenos_raster_z_scale;
      double z = before + offset;
      /* r58a (row 321's hitch; rows 270 and 278 had it too): an offset that takes a depth out of [0, 1] is no refusal. GL 1.5
         and 2.1, 3.5.5: depths are limited to [0, 1] after the offset "or by clamping the vertex values". A steep triangle (a
         mark on a wall seen from its side) has a large slope and so a large offset. A vertex that is itself outside is judged
         by its sum, as before (GLEngine has clipped, so it does not come); a depth that is not a number is refused. */
      if (rs->offsetFill && before >= -1e-6 && before <= 1 + 1e-6) {
        if (z < 0) { z = 0; r->offsetClamps++; } else if (z > 1) { z = 1; r->offsetClamps++; }
      }
      if (!(z >= -1e-6 && z <= 1 + 1e-6)) {
        xenos_raster_refused_z = (float)z;
        refusedDepth(1, s, rs);                /* r54z */
        xenos_raster_refused_depth.z = (float)z;
        xenos_raster_refused_depth.vertexZ = in->z;
        xenos_raster_refused_depth.offset = (float)offset;
        xenos_raster_refused_depth.slot = slot;
        xenos_raster_refused_depth.count = count;
        xenos_raster_refused_depth.vertex = t * 3 + (uint32_t)j;
        return refuse(r, XR_DEPTH_RANGE);
      }
      if (r->depthNeed == XR_DN_ZERO && z != 0.0) {   /* r53e: LEQUAL passes everywhere only at depth 0 */
        xenos_raster_refused_z = (float)z;
        noClearSite = r->depthNeedSite;
        return refuse(r, XR_NO_CLEAR);
      }
      out->x = grid(in->x);
      out->y = grid((double)r->height - in->y);
      out->z = z < 0 ? 0.0f : z > 1 ? 1.0f : (float)z;
      out->w = in->w;
      memcpy(out->color, (flat ? &v[provoking] : in)->color, sizeof out->color);
      out->s = rectangle ? (float)(in->s * scaleS) : in->s;
      out->t = rectangle ? (float)(in->t * scaleT) : in->t;
      out->q = 1;
      out->s1 = two ? in->s1 : 0.0f;
      out->t1 = two ? in->t1 : 0.0f;
      out->q1 = 1;
    }
    XR_STAGE(3);
    if (textured) {
      /* GL's level and filter for this triangle, from the positions the GPU draws (the y flip leaves rho as it is). */
      const XenosRasterVertex *o = &r->vertex[r->vertices + t * 3];
      const float xs[3] = {o[0].x, o[1].x, o[2].x}, ys[3] = {o[0].y, o[1].y, o[2].y};
      const float ss[3] = {o[0].s, o[1].s, o[2].s}, ts[3] = {o[0].t, o[1].t, o[2].t}, rws[3] = {o[0].w, o[1].w, o[2].w};
      XenosTextureReason tr;
      int entry;
      /* gpulod (decision 61): a mipmapped texture the GPU's chain can take is drawn with it, whatever GL's level per pixel
         would be; no level is chosen on the CPU and decision 41's band is not counted. Others as before. */
      const int lodGpu = xenos_raster_lod_gpu && !rectangle && xenos_texture_memo_choose_chain(&memo, &batch.choice) == XT_OK;
      tr = lodGpu ? XT_OK : xenos_texture_memo_choose_w(&memo, xs, ys, ss, ts, rws, &batch.choice);
      if (tr == XT_PERSPECTIVE && xenos_raster_mip_gpu && !rectangle) tr = xenos_texture_memo_choose_chain(&memo, &batch.choice);
      if (tr != XT_OK) return refuseChecked(r, tr, XR_LW_CHOOSE, unit->id, &info);
      if (batch.choice.chain) {                /* r39: the GPU chooses the level per pixel */
        if (chainKept < 0) chainKept = chainEntry(r, unit->id, &info, &batch.choice, textureBase);
        if ((entry = chainKept) < 0) return refuseLevels(r, XR_LW_CHAIN, r->levelsEntryWhy, unit->id, &info, batch.choice.level);
        if (!lodGpu) {                         /* r41: decision 41's band, counted */
          double area;
          const double share = xenos_texture_memo_band_share(&memo, &batch.choice, xs, ys, ss, ts, rws, 0.05, &area);
          r->chainArea += area;
          r->bandArea += share * area;
        }
        batch.texture = batch.texture2 = (uint32_t)entry;
        batch.key.trilinear = 0;
      } else {
      if (batch.choice.filter == 0 && xenos_raster_nearest_offset != 0) {
        /* A1b (queue 81, scene 2): on an exact texel boundary GL's NEAREST takes floor(u), the GPU the texel before it; a
           shift of the coordinates by a small part of a texel of the chosen level moves those samples over (the caller's
           setting, 0: none) */
        const XenosTextureLevel *lv = &info.level[batch.choice.level];
        uint32_t j2;
        for (j2 = 0; j2 < 3 && lv->width && lv->height; j2++) {
          r->vertex[r->vertices + t * 3 + j2].s += (float)(xenos_raster_nearest_offset / lv->width);
          r->vertex[r->vertices + t * 3 + j2].t += (float)(xenos_raster_nearest_offset / lv->height);
        }
      }
      if (levelKept < 0 || levelKeptAt != batch.choice.level) {
        levelKept = textureEntry(r, unit->id, &info, batch.choice.level, textureBase);
        levelKeptAt = batch.choice.level;
      }
      if ((entry = levelKept) < 0) return refuseLevels(r, XR_LW_LEVEL, r->levelsEntryWhy, unit->id, &info, batch.choice.level);
      batch.texture = (uint32_t)entry;
      batch.key.trilinear = batch.choice.fraction > 0;
      if (batch.key.trilinear && (entry = textureEntry(r, unit->id, &info, batch.choice.level2, textureBase)) < 0)
        return refuseLevels(r, XR_LW_LEVEL2, r->levelsEntryWhy, unit->id, &info, batch.choice.level2);
      batch.texture2 = (uint32_t)entry;
      batch.choice.lambda = 0;                 /* not part of the binding */
      }
      if (two) {                               /* r38: unit 1's level and filter from its own coordinates; no trilinear */
        const float s1s[3] = {o[0].s1, o[1].s1, o[2].s1}, t1s[3] = {o[0].t1, o[1].t1, o[2].t1};
        const int lodGpu1 = xenos_raster_lod_gpu && xenos_texture_memo_choose_chain(&memo1, &batch.choice1) == XT_OK;
        tr = lodGpu1 ? XT_OK : xenos_texture_memo_choose_w(&memo1, xs, ys, s1s, t1s, rws, &batch.choice1);
        if (tr == XT_PERSPECTIVE && xenos_raster_mip_gpu) tr = xenos_texture_memo_choose_chain(&memo1, &batch.choice1);
        if (tr != XT_OK) return refuseChecked(r, tr, XR_LW_CHOOSE1, unit->id1, &info1);
        if (batch.key.trilinear || batch.choice1.fraction > 0) return refuseTexture(r, XT_TRILINEAR);
        if (batch.choice1.chain && !lodGpu1) { /* r41 */
          double area;
          const double share = xenos_texture_memo_band_share(&memo1, &batch.choice1, xs, ys, s1s, t1s, rws, 0.05, &area);
          r->chainArea += area;
          r->bandArea += share * area;
        }
        if (batch.choice1.chain) {
          if (chainKept1 < 0) chainKept1 = chainEntry(r, unit->id1, &info1, &batch.choice1, textureBase1);
          entry = chainKept1;
        } else {
          if (levelKept1 < 0 || levelKeptAt1 != batch.choice1.level) {
            levelKept1 = textureEntry(r, unit->id1, &info1, batch.choice1.level, textureBase1);
            levelKeptAt1 = batch.choice1.level;
          }
          entry = levelKept1;
        }
        if (entry < 0) return refuseLevels(r, XR_LW_UNIT1, r->levelsEntryWhy, unit->id1, &info1, batch.choice1.level);
        batch.texture1 = (uint32_t)entry;
        batch.choice1.lambda = 0;
      }
    }
    XR_STAGE(4);
    if ((why = addBatch(r, &batch, first + t * 3, 3)) != XR_OK) return why;
    XR_STAGE(5);
  }
  r->vertices += triangles * 3;
  return XR_OK;
}

XenosRasterReason xenos_raster_end(XenosRaster *r) {
  if (r->reason == XR_OK && !r->cleared) { noClearSite = XR_NC_END; refuse(r, XR_NO_CLEAR); }
  return r->reason;
}

/* ---- The batch ---- */

enum { kHiZReg = 0x2203, kRectBytes = 4096 };

static uint32_t power(uint32_t n) {
  uint32_t p = 1;
  while (p < n) p <<= 1;
  return p;
}

/* Vertex memory: the positions and colours (the clear quad's 6, then the frame's), the coordinates (XR_UV_BYTES each), the
   resolve rectangle; each part 4 KiB aligned. */
static uint32_t positionBytes(const XenosRaster *r) { return ((6 + r->vertices) * XR_VERTEX_BYTES + 4095) / 4096 * 4096; }
static uint32_t uvBytes(const XenosRaster *r) { return (r->vertices * XR_UV_BYTES + 4095) / 4096 * 4096; }
static uint32_t uv1Bytes(const XenosRaster *r) { return r->twoUnits ? uvBytes(r) : 0; }   /* r38: unit 1's, after unit 0's */
uint32_t xenos_raster_vertex_bytes(const XenosRaster *r) { return positionBytes(r) + uvBytes(r) + uv1Bytes(r) + kRectBytes; }
uint32_t xenos_raster_texture_bytes(const XenosRaster *r) { return r->textureBytes; }

/* rw: the vertex's 1/w. Other than 1, the GPU gets (x, y, z, 1) times w and divides by w itself (PA_CL_VTE_CNTL 0x40F, as every
   path: VTX_XY_FMT and VTX_Z_FMT 0, W0 is w), and interpolates the colour with perspective correction [guess, not seen on
   hardware]. Its division is not exact, and the hardware cuts positions down to 1/16 pixel, so such a vertex goes 1/64 pixel
   right of and below its grid position: the quotient stays above the grid point and is cut down to it. */
/* r47b: a float stored into the vertex memory as a float: the same bytes as its bit pattern stored as a word (xenos_float), without
   a store and a load of the same word (slow on the Xbox's in-order core) and without the call */
typedef volatile float __attribute__((may_alias)) XrVertexFloat;
#define XR_PUT_FLOAT(m, word, value) (((XrVertexFloat *)(m)->vertexCpu)[word] = (value))

static void putVertex(const XenosRasterMemory *m, uint32_t index, float p, float x, float y, float z, float rw, const float color[4]) {
  const double w = rw == 1.0f ? 1.0 : 1.0 / rw, nudge = rw == 1.0f ? 0 : 1.0 / 64;
  const float values[8] = {(float)((2 * (x + nudge) - p) / p * w), (float)((p - 2 * (y + nudge)) / p * w), (float)(z * w), (float)w,
                           color[0], color[1], color[2], color[3]};
  uint32_t i;
  for (i = 0; i < 8; i++) XR_PUT_FLOAT(m, index * 8 + i, values[i]);
}

/* As xenos_band_begin, with a viewport of a power of two P >= the picture's sides: x_clip = (2x - P) / P is exact for
   positions on the 1/16 grid, and so is the GPU's way back (P/2 * x_clip + P/2). */
static void bandBegin(XenosCmd *cmd, const XenosBands *plan, uint32_t band, float p) {
  const float top = (float)xenos_band_top(plan, band);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, plan->depth ? 3 : 2);
  xenos_put(cmd, plan->edramPitch | (plan->depth ? plan->edramPitch << 18 : 0));
  xenos_put(cmd, plan->colorTile);
  if (plan->depth) xenos_put(cmd, plan->depthTile);
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 5);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_PA_CL_VPORT_XSCALE - 0x2000));
  xenos_put(cmd, xenos_float(p / 2));
  xenos_put(cmd, xenos_float(p / 2));
  xenos_put(cmd, xenos_float(-p / 2));
  xenos_put(cmd, xenos_float(p / 2 - top));
  xenos_scissors(cmd, plan->width, xenos_band_height(plan, band));
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

/* Builds the frame's bands from *band on: on the first part (*band 0) the CPU work and the syncs before, then as many whole bands
   as fit in cmd (a band is drawn and resolved in one submission: the EDRAM does not keep it), and after the last band the
   picture made visible. Each band starts from nothing it inherits (shaders, state in full, texture constants set anew), so a part
   that starts with a later band needs only the memory the first part wrote and synced. *band moves to the first band not built. */
uint32_t xenos_raster_build_why, xenos_raster_build_batch;

int xenos_raster_plan(const XenosRaster *r, XenosBands *plan) {
  const int depth = r->usesDepth || r->clearedDepth || r->usesStencil || r->clearedStencil;
  return r->bands ? xenos_bands_plan_forced(plan, r->width, r->height, depth, r->bands) : xenos_bands_plan(plan, r->width, r->height, depth);
}

int xenos_raster_more_bands(XenosRaster *r) {
  XenosBands plan;
  const uint32_t most = (r->height + 31) / 32;
  uint32_t want;
  if (!xenos_raster_plan(r, &plan) || plan.bands >= most) return 0;
  want = plan.bands * 2 > most ? most : plan.bands * 2;
  for (; want <= most; want++) {                 /* the forced plan gives about this many: the first that has more */
    XenosBands next;
    const uint32_t keep = r->bands;
    r->bands = want;
    if (xenos_raster_plan(r, &next) && next.bands > plan.bands) return 1;
    r->bands = keep;
  }
  return 0;
}

/* r50 (row 201: the mirror of Q3DM0 at 4 frames a second, each frame built five times): the frame's first plan, instead of
   always the coarsest. Two bounds:
   - counted: a band of a plan is whole strips (its rows a multiple of 32, as a strip's), and its words are at most the sum of
     its strips' counts (each count has the band's own words and the margin; a batch in two strips is counted in both); the
     coarsest plan, in the steps xenos_raster_more_bands takes, whose every band's sum fits partWords. An upper bound: on
     Quake 3's demo frame it says 4 bands where 1 fits (host, 7680 words).
   - hint: the caller's bands, from the frames before (the last frame's plan, halved now and then to find the way down).
   The smaller is taken: the hint keeps a light frame at one band, the count brings a heavy scene's next light frame down at
   once. A build that still overflows gives more bands as before. Returns the plan's bands (r->bands set), 0 if no plan. */
uint32_t xenos_raster_start_bands(XenosRaster *r, uint32_t partWords, uint32_t hint) {
  uint32_t count[XR_MAX_STRIPS], k, counted;
  XenosBands p;
  r->bands = 0;
  if (!xenos_raster_plan(r, &p)) return 0;
  if (r->strips <= 1 || r->strips > XR_MAX_STRIPS || r->stripRows == 0 || hint <= p.bands) return p.bands;
  for (k = 0; k < r->strips; k++) count[k] = xenos_raster_strip_count(r, k);
  for (;;) {
    uint32_t b, fits = 1;
    if (!xenos_raster_plan(r, &p)) { r->bands = 0; return 0; }
    for (b = 0; b < p.bands && fits; b++) {
      const uint32_t top = xenos_band_top(&p, b), end = top + xenos_band_height(&p, b);
      uint32_t sum = 0;
      for (k = top / r->stripRows; k < r->strips && k * r->stripRows < end; k++) sum += count[k];
      fits = sum <= partWords;
    }
    if (fits || p.bands >= hint || !xenos_raster_more_bands(r)) break;
  }
  counted = p.bands;
  if (counted <= hint) return counted;                  /* the count's plan, at most the hint's */
  {
    const uint32_t keep = r->bands;
    r->bands = hint;
    if (xenos_raster_plan(r, &p)) return p.bands;
    r->bands = keep;
    return counted;
  }
}

/* r45: the picture rows a batch's triangles can touch: from its vertices' y (picture coordinates from the top, clipped by
   GLEngine), widened by a row each way; nan: a y that is not a number (every row). */
static void rowsFrom(const XenosRaster *r, float lo, float hi, int nan, uint32_t *top, uint32_t *bottom) {
  if (nan || hi < lo) { *top = 0; *bottom = r->height; return; }    /* none, or not a number: every row */
  *top = lo < 1 ? 0 : lo >= (float)r->height ? r->height : (uint32_t)lo - 1;
  *bottom = hi + 2 >= (float)r->height ? r->height : hi < 0 ? 0 : (uint32_t)hi + 2;
}

static void vertexRows(const XenosRaster *r, uint32_t first, uint32_t count, float *lo, float *hi, int *nan) {
  uint32_t i;
  for (i = first; i < first + count; i++) {
    const float y = r->vertex[i].y;
    if (y != y) *nan = 1;
    if (y < *lo) *lo = y;
    if (y > *hi) *hi = y;
  }
}

static void batchRows(const XenosRaster *r, const XenosRasterBatch *b, uint32_t *top, uint32_t *bottom) {
  float lo = 1e30f, hi = -1e30f;
  int nan = 0;
  vertexRows(r, b->first, b->first + b->count <= r->vertices ? b->count : r->vertices > b->first ? r->vertices - b->first : 0, &lo, &hi,
             &nan);
  rowsFrom(r, lo, hi, nan, top, bottom);
}

/* r44: a 0 from buildPart says why in xenos_raster_build_why (XR_BUILD_*), and for a band that does not fit, the first batch
   whose words did not fit in xenos_raster_build_batch (r->batches: it was the band's end) */
#define BUILD_FAIL(why) do { xenos_raster_build_why = (why); return 0; } while (0)

/* The state a band starts from (base: the picture's, for the resolve; clearing: the clear quad's). */
static void bandStates(const XenosRaster *r, const XenosBands *plan, XenosState *base, XenosState *clearing) {
  xenos_state_default(base, r->width, plan->bandRows);
  base->directXClip = 1;
  *clearing = *base;
  if (plan->depth) {
    clearing->depthTest = clearing->depthWrite = 1;
    clearing->depthFunc = XENOS_FUNC_ALWAYS;
    if (r->clearedStencil) {              /* S1: the clear quad writes the clear's stencil value everywhere */
      clearing->stencil = 1;
      clearing->stencilFunc = XENOS_FUNC_ALWAYS;
      clearing->stencilFail = clearing->stencilDepthFail = clearing->stencilPass = XENOS_STENCIL_REPLACE;
      clearing->stencilRef = (uint8_t)r->clearStencil;
      clearing->stencilReadMask = clearing->stencilWriteMask = 0xff;
    }
  }
}

/* A band's start: the vertex-colour shaders, the clear quad's state, the band's surface and viewport, the clear quad drawn. */
static void bandOpen(XenosCmd *cmd, const XenosBands *plan, uint32_t band, float p, const XenosState *clearing, uint32_t vertexGpu,
                     uint32_t rect) {
  xenos_vertex_color_shaders(cmd);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_reg(cmd, kHiZReg, 0);
  xenos_state_emit(cmd, clearing);
  bandBegin(cmd, plan, band, p);
  xenos_vertices(cmd, vertexGpu, 6 * XR_VERTEX_BYTES, rect + 0x40, 32);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
}

/* r50f: a split band's later piece: as bandOpen without the clear quad (the EDRAM holds what the piece before drew); the kernel
   set its own state and zeroed the fetch constants in between, so everything the band relies on is set again here or by the
   batches (a fresh band state). */
static void bandResume(XenosCmd *cmd, const XenosBands *plan, uint32_t band, float p, const XenosState *clearing) {
  xenos_vertex_color_shaders(cmd);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_reg(cmd, kHiZReg, 0);
  xenos_state_emit(cmd, clearing);
  bandBegin(cmd, plan, band, p);
}

/* r50f: a piece's end without a resolve: the GPU idle, and the offset 0 as every band's close leaves it. */
static void pieceEnd(XenosCmd *cmd) {
  xenos_wait_idle(cmd);
  if (xenos_raster_shared_streams) xenos_reg(cmd, kRegIndexOffset, 0);
}

/* A band's end: the resolve into the picture, and after the last band the picture made visible. */
static void bandClose(XenosCmd *cmd, const XenosBands *plan, uint32_t band, const XenosState *base, const XenosState *previous,
                      uint32_t rect, uint32_t pictureGpu) {
  xenos_wait_idle(cmd);
  if (xenos_raster_shared_streams) xenos_reg(cmd, kRegIndexOffset, 0);   /* r50d: every band ends with the offset 0 */
  xenos_state_emit_changes(cmd, base, previous);
  xenos_vertices(cmd, rect, 48, rect + 0x40, 32);
  xenos_display_shaders(cmd);
  xenos_band_resolve(cmd, plan, band, pictureGpu);
  if (band + 1 == plan->bands) {
    xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
    xenos_put(cmd, 6);
    xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
    xenos_sync_memory(cmd, pictureGpu, plan->destBytes, XENOS_COHER_RESOLVE);
    xenos_wait_idle(cmd);
  }
}

/* The first part's syncs after the CPU work (vertices, rectangle, textures). */
static void uploadSyncs(XenosCmd *cmd, const XenosRaster *r, const XenosRasterMemory *m, int textures) {
  const uint32_t rectOffset = xenos_raster_vertex_bytes(r) - kRectBytes;
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, m->vertexGpu, rectOffset, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, m->vertexGpu + rectOffset, kRectBytes, XENOS_COHER_VERTEX_CACHE);
  if (textures) xenos_sync_memory(cmd, m->textureGpu, r->textureBytes, XENOS_COHER_VERTEX_AND_TEXTURE);
  if (textures && r->background && m->backgroundGpu)   /* r46: the last picture as the background, through the texture cache */
    xenos_sync_memory(cmd, m->backgroundGpu, xenos_texture_bytes(r->width, r->height), XENOS_COHER_VERTEX_AND_TEXTURE);
}

/* r46: where a texture's base level is read: its place in the texture memory, or for the background the last picture */
static uint32_t textureAt(const XenosRasterMemory *m, const XenosRasterTexture *x) {
  return x->id == XR_BACKGROUND_ID && m->backgroundGpu ? m->backgroundGpu : m->textureGpu + x->offset;
}

/* The fragment constants of a textured batch, as xenos_fragment_constants and xenos_fragment_constants2 send them (a whole group
   of 16 at XF_CONSTANT_BASE); sent unless r45's keep is on and the band last sent the same. */
static void sendConstants(XenosCmd *cmd, XenosRasterBandState *st, const XenosRasterBatch *batch) {
  uint32_t words[64], i;
  for (i = 0; i < 64; i++)
    words[i] = xenos_float(i < 4 ? batch->env[i] : batch->key.mode1 ? (i >= 8 && i < 12 ? batch->env1[i - 8] : 0.0f)
                                                                    : (i < 8 ? batch->choice.fraction : 0.0f));
  if (xenos_raster_keep_constants && st->constantsSet && !memcmp(words, st->constants, sizeof words)) return;
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + 64);
  xenos_put(cmd, XF_CONSTANT_BASE * 4);
  for (i = 0; i < 64; i++) xenos_put(cmd, words[i]);
  memcpy(st->constants, words, sizeof words);
  st->constantsSet = 1;
}

/* One batch in the band [top, top + rows) whose batches reach rows [bt, bb): 0 if it has no row in the band (scissor, or with
   cull its triangles' rows), -1 if its shaders are unknown, else 1 with its words in cmd and st moved on. */
static int emitBatch(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, XenosRasterBandState *st,
                     const XenosRasterBatch *batch, uint32_t top, uint32_t rows, int cull, uint32_t bt, uint32_t bb) {
  const uint32_t rect = m->vertexGpu + xenos_raster_vertex_bytes(r) - kRectBytes;
  const uint32_t uvGpu = m->vertexGpu + positionBytes(r), uv1Gpu = uvGpu + uvBytes(r);   /* r38: unit 1's stream */
  XenosState s = batch->state;
  const uint32_t t = s.scissorTop > top ? s.scissorTop : top, e = s.scissorBottom < top + rows ? s.scissorBottom : top + rows;
  int idle;
  if (t >= e || s.scissorLeft >= s.scissorRight) return 0;
  if (cull && (bb <= top || bt >= top + rows)) return 0;   /* r45: its triangles do not reach this band's rows */
  s.scissorTop = (uint16_t)(t - top);
  s.scissorBottom = (uint16_t)(e - top);
  /* The shaders, switched only between batches that need others; the GPU idle first [to optimize later: the wait]. */
  idle = 0;
  if (batch->textured ? st->loaded == NULL || memcmp(&st->loaded->key, &batch->key, sizeof batch->key) : st->loaded != NULL) {
    xenos_wait_idle(cmd);
    idle = 1;
    if (batch->textured) {
      if (!xenos_fragment_load_shaders(cmd, batch->key)) return -1;
      sendConstants(cmd, st, batch);
      st->loaded = batch;
    } else {
      xenos_vertex_color_shaders(cmd);
      st->loaded = NULL;
    }
  } else if (batch->textured && (memcmp(st->loaded->env, batch->env, sizeof batch->env) ||
                                 st->loaded->choice.fraction != batch->choice.fraction ||
                                 memcmp(st->loaded->env1, batch->env1, sizeof batch->env1))) {
    xenos_wait_idle(cmd);                /* the same shaders, other constants: the GPU idle first, as for a switch */
    idle = 1;
    sendConstants(cmd, st, batch);
    st->loaded = batch;
  }
  xenos_state_emit_changes(cmd, &s, &st->previous);
  st->previous = s;
  if (batch->textured) {
    uint32_t fetch[12], k;
    const uint32_t words = batch->key.trilinear || batch->key.mode1 ? 12 : 6;
    const XenosRasterTexture *x = &r->texture[batch->texture];
    const XenosRasterTexture *x2 = &r->texture[batch->key.mode1 ? batch->texture1 : batch->texture2];
    const XenosTextureChoice *c2 = batch->key.mode1 ? &batch->choice1 : &batch->choice;
    if (batch->choice.chain)               /* r39 */
      xenos_texture_fetch_chain(m->textureGpu + x->offset, m->textureGpu + x->offset + x->mipOffset, x->level.width, x->level.height,
                                &batch->choice, fetch);
    else xenos_texture_fetch(textureAt(m, x), x->level.width, x->level.height, &batch->choice, fetch);
    /* constant 1: the next level (trilinear) or r38's unit 1 with its own choice */
    if (c2->chain)
      xenos_texture_fetch_chain(m->textureGpu + x2->offset, m->textureGpu + x2->offset + x2->mipOffset, x2->level.width, x2->level.height,
                                c2, fetch + 6);
    else xenos_texture_fetch(textureAt(m, x2), x2->level.width, x2->level.height, c2, fetch + 6);
    if (st->setWords < words || memcmp(fetch, st->fetchSet, words * 4)) {
      /* Never a texture constant changed under a draw in flight: the 2D path waits for the GPU after every textured draw,
         and only vertex constants and state have been changed between draws without a wait on the hardware (the band
         tests); whether the GPU keeps the old texture constant for a draw in flight is not known [to optimize later]. */
      if (!idle && st->setWords) xenos_wait_idle(cmd);
      xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 1 + words);
      xenos_put(cmd, 0x00010000);
      for (k = 0; k < words; k++) xenos_put(cmd, fetch[k]);
      memcpy(st->fetchSet, fetch, words * 4);       /* constant 1 stays as it was when only 0 is set */
      if (st->setWords < words) st->setWords = words;
    }
    if (xenos_raster_shared_streams) {
      /* r50d (conf `streams shared`): the band's textured batches share one stream group over the whole frame's vertices (set
         once, again only after an untextured batch or a change between two and three streams), and each batch names its
         first vertex in VGT_INDX_OFFSET (2 words) instead of its own group (8 words; row 201: 2 of a batch's 24 words in 3) */
      const uint32_t want = batch->key.mode1 ? 2 : 1, all = r->vertices;
      if (st->streams != want) {
        if (want == 2)
          xenos_vertices3(cmd, m->vertexGpu + 6 * XR_VERTEX_BYTES, all * XR_VERTEX_BYTES, uvGpu, all * XR_UV_BYTES, uv1Gpu,
                          all * XR_UV_BYTES);
        else xenos_vertices(cmd, m->vertexGpu + 6 * XR_VERTEX_BYTES, all * XR_VERTEX_BYTES, uvGpu, all * XR_UV_BYTES);
        st->streams = want;
      }
      if (!st->offsetKnown || st->indexOffset != batch->first) {
        xenos_reg(cmd, kRegIndexOffset, batch->first);
        st->indexOffset = batch->first;
        st->offsetKnown = 1;
      }
    } else if (batch->key.mode1)
      xenos_vertices3(cmd, m->vertexGpu + (6 + batch->first) * XR_VERTEX_BYTES, batch->count * XR_VERTEX_BYTES,
                      uvGpu + batch->first * XR_UV_BYTES, batch->count * XR_UV_BYTES, uv1Gpu + batch->first * XR_UV_BYTES,
                      batch->count * XR_UV_BYTES);
    else
      xenos_vertices(cmd, m->vertexGpu + (6 + batch->first) * XR_VERTEX_BYTES, batch->count * XR_VERTEX_BYTES,
                     uvGpu + batch->first * XR_UV_BYTES, batch->count * XR_UV_BYTES);
  } else {
    if (xenos_raster_shared_streams && (!st->offsetKnown || st->indexOffset != 0)) {   /* r50d: this batch's own group, offset 0 */
      xenos_reg(cmd, kRegIndexOffset, 0);
      st->indexOffset = 0;
      st->offsetKnown = 1;
    }
    xenos_vertices(cmd, m->vertexGpu + (6 + batch->first) * XR_VERTEX_BYTES, batch->count * XR_VERTEX_BYTES, rect + 0x40, 32);
    st->streams = 0;
  }
  xenos_draw(cmd, XENOS_PRIM_TRILIST, batch->count);
  return 1;
}

/* r46: the bytes a texture takes in the texture memory (as xtp_bytes) */
static uint32_t textureSpan(const XenosRasterTexture *x) {
  if (x->levelNumber & XR_CHAIN) return x->mipOffset + xenos_texture_chain_bytes(x->level.width, x->level.height);
  return xenos_texture_bytes(x->level.width, x->level.height);
}

/* r46: one level into its tiled surface, by blocks (conf `convert tile`) or texel by texel */
static void convertLevel(const XenosTextureLevel *l, XenosTextureBase base, const uint8_t *pixels, volatile uint32_t *to) {
  if (xenos_raster_convert_blocks) xenos_texture_convert_blocks(l, base, pixels, to, xenos_texture_pitch(l->width));
  else xenos_texture_convert(l, base, pixels, (uint32_t *)(uintptr_t)to, xenos_texture_pitch(l->width));
  xenos_raster_texels += l->width * l->height;
}

uint32_t xenos_raster_split_words, xenos_raster_split_pieces;   /* r50f */

static uint32_t buildPart(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, uint32_t *bandAt, int whole,
                          uint32_t *batchAt) {
  static const float quad[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0}, uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
  const float p = (float)power(r->width > r->height ? r->width : r->height);
  const uint32_t rectOffset = xenos_raster_vertex_bytes(r) - kRectBytes, rect = m->vertexGpu + rectOffset;
  const float clear[4] = {(r->clearColor >> 16 & 255) / 255.0f, (r->clearColor >> 8 & 255) / 255.0f, (r->clearColor & 255) / 255.0f,
                          (r->clearColor >> 24) / 255.0f};
  const float xs[6] = {0, 1, 0, 1, 1, 0}, ys[6] = {0, 0, 1, 0, 1, 1};
  XenosBands plan;
  XenosState base, clearing;
  uint32_t i, band, b, tc;
  const uint32_t uvOffset = positionBytes(r);
  const uint32_t uv1Offset = uvOffset + uvBytes(r);   /* r38: unit 1's stream */
  xenos_raster_build_why = XR_BUILD_OK;
  xenos_raster_build_batch = 0;
  xenos_raster_build_uploaded = 0;
  if (r->reason != XR_OK || !r->cleared || m->vertexBytes < xenos_raster_vertex_bytes(r)) BUILD_FAIL(XR_BUILD_FRAME);
  if (r->textures && (m->textureBytes < r->textureBytes || m->memory == NULL || m->textureCpu == NULL)) BUILD_FAIL(XR_BUILD_TEXTURE_ROOM);
  if (!xenos_raster_plan(r, &plan) || *bandAt >= plan.bands) BUILD_FAIL(XR_BUILD_PLAN);
  if (batchAt && *batchAt > r->batches) BUILD_FAIL(XR_BUILD_PLAN);
  bandStates(r, &plan, &base, &clearing);
  if (*bandAt == 0 && !(batchAt && *batchAt)) {   /* r50f: a resumed band 0 has had its uploads */
    uint32_t t0 = xenos_raster_clock ? xenos_raster_clock() : 0, t1;
    /* The textures: each level the frame uses, if it is still what it was at its drawing (its revision in the container); r46:
       converted only if this frame has not written them already (m->uploaded) */
    for (i = 0; i < r->textures; i++) {
      const XenosRasterTexture *x = &r->texture[i];
      /* r36: the drawable's picture has no GL container: the frame's own description of it stands in */
      const uint8_t *container = x->id == XR_BACKGROUND_ID ? r->bgContainer : m->memory(m->context, x->id);
      const uint8_t *pixels = m->memory(m->context, x->level.picture);
      if (container == NULL || pixels == NULL ||
          xgs32(container + XGS_T_REVISION + XGS_T_LEVEL_STEP * (x->levelNumber & 0xFF)) != x->revision ||
          xgs32(container + XGS_T_PICTURE + XGS_T_LEVEL_STEP * (x->levelNumber & 0xFF)) != x->level.picture) BUILD_FAIL(XR_BUILD_REVISION);
      /* r46: inside the texture memory (xenos_texture_place may put it anywhere in it) */
      if (x->offset % 4096 || x->offset > m->textureBytes || textureSpan(x) > m->textureBytes - x->offset) BUILD_FAIL(XR_BUILD_TEXTURE_ROOM);
      if (!m->uploaded && !x->placed && !(x->id == XR_BACKGROUND_ID && m->backgroundGpu))   /* r46: the last picture instead */
        convertLevel(&x->level, x->base, pixels, m->textureCpu + x->offset / 4);
      if (x->levelNumber & XR_CHAIN) {         /* r39: levels base + 1 to top in the chain's layout */
        const uint32_t b = x->levelNumber & 0xFF;
        uint32_t k;
        for (k = b + 1; k <= x->top; k++) {
          const XenosTextureLevel *l = &x->chain[k];
          const uint8_t *px = m->memory(m->context, l->picture);
          if (px == NULL || xgs32(container + XGS_T_REVISION + XGS_T_LEVEL_STEP * k) != l->revision ||
              xgs32(container + XGS_T_PICTURE + XGS_T_LEVEL_STEP * k) != l->picture) BUILD_FAIL(XR_BUILD_CHAIN_REVISION);
          if (!m->uploaded && !x->placed)
            convertLevel(l, x->base, px, m->textureCpu + (x->offset + x->mipOffset + xenos_texture_chain_offset(x->level.width, x->level.height, k - b)) / 4);
        }
      }
    }
    if (xenos_raster_clock) { t1 = xenos_raster_clock(); xenos_raster_spent[0] += t1 - t0; t0 = t1; }
    if (!m->uploaded) {
    for (i = 0; i < 6; i++) putVertex(m, i, p, xs[i] * r->width, ys[i] * r->height, r->clearDepth, 1.0f, clear);
    for (i = 0; i < r->vertices; i++) {
      putVertex(m, 6 + i, p, r->vertex[i].x, r->vertex[i].y, r->vertex[i].z, r->vertex[i].w, r->vertex[i].color);
      XR_PUT_FLOAT(m, uvOffset / 4 + 2 * i, r->vertex[i].s);
      XR_PUT_FLOAT(m, uvOffset / 4 + 2 * i + 1, r->vertex[i].t);
      if (r->twoUnits) {
        XR_PUT_FLOAT(m, uv1Offset / 4 + 2 * i, r->vertex[i].s1);
        XR_PUT_FLOAT(m, uv1Offset / 4 + 2 * i + 1, r->vertex[i].t1);
      }
    }
    for (i = 0; i < 12; i++) m->vertexCpu[rectOffset / 4 + i] = xenos_float(quad[i]);
    for (i = 0; i < 8; i++) m->vertexCpu[rectOffset / 4 + 16 + i] = xenos_float(uv[i]);
    }
    if (xenos_raster_clock) xenos_raster_spent[1] += xenos_raster_clock() - t0;
    xenos_raster_build_uploaded = 1;
    uploadSyncs(cmd, r, m, r->textures != 0);
  }
  if (cmd->overflow) BUILD_FAIL(XR_BUILD_UPLOAD_OVERFLOW);
  tc = xenos_raster_clock ? xenos_raster_clock() : 0;
  for (band = *bandAt; band < plan.bands; band++) {
    const uint32_t mark = cmd->count, counted = band == 0 ? 0 : mark;   /* r46: band 0 counted with the uploads before it */
    const uint32_t top = xenos_band_top(&plan, band), rows = xenos_band_height(&plan, band);
    const uint32_t resume = batchAt && band == *bandAt ? *batchAt : 0;  /* r50f: the batch a split band goes on at */
    const int splitting = batchAt != NULL && xenos_raster_split_words != 0;
    uint32_t closeMost = 0, drawn = 0;
    XenosRasterBandState st;
    uint32_t firstOver = r->batches;          /* r44: the first batch whose words did not fit */
    st.loaded = NULL;                         /* the shaders loaded: NULL the vertex-colour pair, else the batch whose key and env */
    st.setWords = 0;                          /* texture constants 0 and 1 as set in this band: the first setWords words */
    st.previous = clearing;
    st.constantsSet = 0;
    st.streams = 0;                           /* r50d: bandOpen sets its own group; the offset as the band before left it is 0, */
    st.offsetKnown = 0;                       /* but another client's is not known */
    st.indexOffset = 0;
    if (splitting) {
      /* r50f: the most the band's close can take (every register group, as with no state before) and a piece's end */
      uint32_t buf[512];
      XenosCmd c;
      xenos_cmd_init(&c, buf, 512);
      bandClose(&c, &plan, band, &base, NULL, rect, m->pictureGpu);
      pieceEnd(&c);
      closeMost = c.overflow ? 512 : c.count;
    }
    if (resume) bandResume(cmd, &plan, band, p, &clearing);
    else bandOpen(cmd, &plan, band, p, &clearing, m->vertexGpu, rect);
    for (b = resume; b < r->batches; b++) {
      const XenosRasterBatch *batch = &r->batch[b];
      const uint32_t before = cmd->count;
      uint32_t bt = 0, bb = r->height;
      int got;
      if (plan.bands > 1) batchRows(r, batch, &bt, &bb);
      got = emitBatch(r, m, cmd, &st, batch, top, rows, plan.bands > 1, bt, bb);
      if (got < 0) BUILD_FAIL(XR_BUILD_SHADERS);
      if (splitting && got > 0) {
        const int roomOut = cmd->overflow || cmd->count + closeMost > cmd->capacity;
        if (drawn > 0 && (roomOut || cmd->count - mark + closeMost > xenos_raster_split_words)) {
          /* r50f: the piece ends before this batch, with no resolve; the next part goes on at it */
          if (roomOut && !resume && band != *bandAt) {
            cmd->count = mark;                   /* a fresh band after others with no room left: it starts the next part whole */
            cmd->overflow = 0;
            goto next_part;
          }
          cmd->count = before;
          cmd->overflow = 0;
          pieceEnd(cmd);
          if (band < XR_MAX_STRIPS) xenos_raster_band_words[band] = cmd->count - counted;
          xenos_raster_split_pieces++;
          if (xenos_raster_clock) xenos_raster_spent[2] += xenos_raster_clock() - tc;
          *bandAt = band;
          *batchAt = b;
          return cmd->count;
        }
        drawn++;
      }
      if (cmd->overflow && firstOver == r->batches) firstOver = b;
    }
    bandClose(cmd, &plan, band, &base, &st.previous, rect, m->pictureGpu);
    if (band < XR_MAX_STRIPS) xenos_raster_band_words[band] = cmd->count - counted;
    if (cmd->overflow) {
      /* This band (with the end, for the last) does not fit: the part ends before it, if it has a band; else nothing fits. */
      if (whole || band == *bandAt) {
        if (xenos_raster_clock) xenos_raster_spent[2] += xenos_raster_clock() - tc;
        xenos_raster_build_batch = firstOver;
        BUILD_FAIL(XR_BUILD_BAND_OVERFLOW);
      }
      cmd->count = mark;
      cmd->overflow = 0;
      break;
    }
  }
next_part:
  if (xenos_raster_clock) xenos_raster_spent[2] += xenos_raster_clock() - tc;
  if (batchAt && band != *bandAt) *batchAt = 0;   /* r50f: the next part starts a band from its first batch */
  *bandAt = band;
  return cmd->count;
}

/* r45 C: the finest plan's bands (the last xenos_raster_more_bands gives), with the frame's depth as it is now. */
static int finestPlan(const XenosRaster *r, XenosBands *plan) {
  const int depth = r->usesDepth || r->clearedDepth || r->usesStencil || r->clearedStencil;
  return xenos_bands_plan_forced(plan, r->width, r->height, depth, (r->height + 31) / 32);
}

/* r46s: finestPlan kept in the raster: a pure function of the frame's size (fixed from xenos_raster_begin on) and its depth word,
   made again only when that word changes (queue 171: xenos_bands_plan per drawn triangle, 2 % of Quake 3's main thread) */
static int finestPlanKept(XenosRaster *r, XenosBands *plan) {
  const int depth = r->usesDepth || r->clearedDepth || r->usesStencil || r->clearedStencil;
  if (r->finestDepth != depth) {
    r->finestOk = finestPlan(r, &r->finest);
    r->finestDepth = depth;
  }
  *plan = r->finest;
  return r->finestOk;
}

/* r45 C: the words of a strip that are not its batches': the band's start and end (with the end after its last band, the
   first part's syncs before band 0), and the margin. */
static uint32_t stripOwn(const XenosRaster *r, const XenosBands *plan, uint32_t k, const XenosState *previous) {
  static const XenosRasterMemory none, last = {.backgroundGpu = 1u << 12};   /* r46: background's sync counted */
  uint32_t buf[512];
  XenosCmd cmd;
  XenosState base, clearing;
  XenosBands worst;
  if (!xenos_bands_plan_forced(&worst, r->width, r->height, 1, plan->bands)) worst = *plan;   /* depth's surface word counted */
  xenos_cmd_init(&cmd, buf, 512);
  bandStates(r, plan, &base, &clearing);
  if (k == 0) uploadSyncs(&cmd, r, r->background ? &last : &none, 1);
  bandOpen(&cmd, &worst, k, 1, &clearing, 0, 0);
  bandClose(&cmd, plan, k, &base, previous, 0, 0);
  return cmd.overflow ? XR_PART_WORDS : cmd.count + xenos_raster_strip_margin;
}

/* r46 (G-2): an upper bound of stripOwn(r, plan, k, previous) for every previous: the close's state emitted whole (emit with no
   previous state writes every register group, a superset of any change), and band 0's syncs with the background's */
static uint32_t stripOwnMost(const XenosRaster *r, const XenosBands *plan, uint32_t k) {
  static const XenosRasterMemory last = {.backgroundGpu = 1u << 12};
  uint32_t buf[512];
  XenosCmd cmd;
  XenosState base, clearing;
  XenosBands worst;
  if (!xenos_bands_plan_forced(&worst, r->width, r->height, 1, plan->bands)) worst = *plan;
  xenos_cmd_init(&cmd, buf, 512);
  bandStates(r, plan, &base, &clearing);
  if (k == 0) uploadSyncs(&cmd, r, &last, 1);
  bandOpen(&cmd, &worst, k, 1, &clearing, 0, 0);
  {                                              /* the close of either plan, the larger (depth may come later in the frame) */
    uint32_t a[256], b[256];
    XenosCmd ca, cb;
    xenos_cmd_init(&ca, a, 256);
    xenos_cmd_init(&cb, b, 256);
    bandClose(&ca, plan, k, &base, NULL, 0, 0);
    bandClose(&cb, &worst, k, &base, NULL, 0, 0);
    if (ca.overflow || cb.overflow) return XR_PART_WORDS;
    cmd.count += ca.count > cb.count ? ca.count : cb.count;
  }
  return cmd.overflow || cmd.count > 512 ? XR_PART_WORDS : cmd.count + xenos_raster_strip_margin;
}

/* r45 C: takes the batch *b (the next batch, or with join the last batch grown by the triangles [first, first + count)) into the
   strips its rows reach, if every one of them still fits one submission; else the frame is refused there (XR_TOO_LONG) and
   nothing of b is kept. index: the batch's place in r->batch. */
static XenosRasterReason stripsTake(XenosRaster *r, const XenosRasterBatch *b, uint32_t index, uint32_t first, uint32_t count, int join) {
  static const XenosRasterMemory none;
  XenosBands plan;
  float lo = join ? r->lastLo : 1e30f, hi = join ? r->lastHi : -1e30f;
  int nan = join ? r->lastNaN : 0;
  uint32_t bt, bb, k;
  if (!finestPlanKept(r, &plan)) return XR_OK;    /* no plan: buildPart says so at build */
  if (r->strips == 0) {
    XenosState base, clearing;
    bandStates(r, &plan, &base, &clearing);
    r->strips = plan.bands > XR_MAX_STRIPS ? XR_MAX_STRIPS : plan.bands;
    r->stripRows = plan.bandRows;
    for (k = 0; k < r->strips; k++) {
      r->strip[k].at.loaded = NULL;
      r->strip[k].at.setWords = 0;
      r->strip[k].at.previous = clearing;
      r->strip[k].at.constantsSet = 0;
      r->strip[k].at.streams = r->strip[k].at.offsetKnown = r->strip[k].at.indexOffset = 0;   /* r50d */
      r->strip[k].words = r->strip[k].last = 0;
      r->stripOwnMost[k] = stripOwnMost(r, &plan, k);   /* r46 */
    }
  }
  vertexRows(r, first, count, &lo, &hi, &nan);
  rowsFrom(r, lo, hi, nan, &bt, &bb);
  {
    /* r46 (G-2): each strip's emit made once: checked against the room in a first loop, kept in a second (the emit was made
       twice before, once per pass: about half the hooks' time on the Xbox, by the host's profile) */
    XenosRasterBandState *after = r->stripAfter;
    uint32_t *words = r->stripAdd;
    uint8_t *in = r->stripIn;
    for (k = 0; k < r->strips; k++) {
      const uint32_t top = k * r->stripRows, rows = top + r->stripRows > r->height ? r->height - top : r->stripRows;
      XenosRasterStrip *strip = &r->strip[k];
      uint32_t buf[1024];
      XenosCmd cmd;
      int got;
      in[k] = 0;
      if (join && strip->last == index + 1) continue;   /* the batch is in it already: its words do not change */
      {
        /* r46m: emitBatch's own two tests for a strip the batch does not reach, before the band state's copy (360 bytes, for
           most strips of most calls) */
        const XenosState *bs = &b->state;
        const uint32_t t = bs->scissorTop > top ? bs->scissorTop : top, e = bs->scissorBottom < top + rows ? bs->scissorBottom : top + rows;
        if (t >= e || bs->scissorLeft >= bs->scissorRight) continue;
        if (r->strips > 1 && (bb <= top || bt >= top + rows)) continue;
      }
      after[k] = strip->at;
      xenos_cmd_init(&cmd, buf, 1024);
      got = emitBatch(r, &none, &cmd, &after[k], b, top, rows, r->strips > 1, bt, bb);
      if (got <= 0) continue;                    /* not in it; or shaders unknown: buildPart refuses at build */
      {
        /* r46: the exact count of the band's own words only when the bound would not fit (the same decisions, fewer emits) */
        const uint32_t limit = xenos_raster_strip_limit;   /* r46n: XR_PART_WORDS, or higher to count (conf `count on`) */
        const uint32_t want = cmd.overflow ? limit + 1 :
                              strip->words + cmd.count + r->stripOwnMost[k] <= limit ? 0 :
                              strip->words + cmd.count + stripOwn(r, &plan, k, &after[k].previous);
        if (want > limit) {
          r->tooLongWanted = want;
          r->tooLongStrip = k;
          return refuse(r, XR_TOO_LONG);
        }
      }
      in[k] = 1;
      words[k] = cmd.count;
    }
    for (k = 0; k < r->strips; k++) {
      XenosRasterStrip *strip = &r->strip[k];
      if (!in[k]) continue;
      if (after[k].loaded == b) after[k].loaded = &r->batch[index];
      strip->at = after[k];
      strip->words += words[k];
      strip->last = index + 1;
      r->stripMembers++;
    }
  }
  r->lastLo = lo;
  r->lastHi = hi;
  r->lastNaN = nan;
  return XR_OK;
}

uint32_t xenos_raster_strip_count(const XenosRaster *r, uint32_t k) {
  XenosBands plan;
  if (k >= r->strips || !finestPlan(r, &plan)) return 0;
  return r->strip[k].words + stripOwn(r, &plan, k, &r->strip[k].at.previous);
}

uint32_t xenos_raster_fullest_strip(const XenosRaster *r) {
  XenosBands plan;
  uint32_t k, most = 0;
  if (!finestPlan(r, &plan)) return 0;
  for (k = 0; k < r->strips; k++) {
    const uint32_t w = r->strip[k].words + stripOwn(r, &plan, k, &r->strip[k].at.previous);
    if (w > most) most = w;
  }
  return most;
}

uint32_t xenos_raster_build(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd) {
  uint32_t band = 0;
  return buildPart(r, m, cmd, &band, 1, NULL);
}

uint32_t xenos_raster_build_part(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, uint32_t *band) {
  return buildPart(r, m, cmd, band, 0, NULL);
}

uint32_t xenos_raster_build_split(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd, uint32_t *band, uint32_t *batch) {
  return buildPart(r, m, cmd, band, 0, batch);
}
