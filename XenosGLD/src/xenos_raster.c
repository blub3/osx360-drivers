/*
 * xenos_raster.c: see xenos_raster.h (roadmap G-03, first form).
 */
#include "xenos_raster.h"
#include "xenos_bands.h"
#include "xenos_vertex_tests.h"
#include <math.h>
#include <string.h>

const float xenos_raster_depth_unit = 1.0f / 16777216.0f;

static const char *const names[XR_REASONS] = {
  "ok", "slot", "vertices", "perspective", "texture", "alpha test", "fog", "logic operation", "stencil", "polygon mode",
  "colour mask", "blending", "depth out of range", "no clear first", "clear", "too many", "size"};

const char *xenos_raster_name(XenosRasterReason reason) { return reason < XR_REASONS ? names[reason] : "?"; }

static float real(const uint8_t *p) {
  const uint32_t word = xgs32(p);
  float value;
  memcpy(&value, &word, 4);
  return value;
}

void xenos_raster_read_vertex(const uint8_t *v, XenosRasterVertex *out) {
  unsigned i;
  out->x = real(v + XGS_V_WINDOW);
  out->y = real(v + XGS_V_WINDOW + 4);
  out->z = real(v + XGS_V_WINDOW + 8);
  out->w = real(v + XGS_V_WINDOW + 12);
  for (i = 0; i < 4; i++) out->color[i] = real(v + XGS_V_COLOR + 4 * i);
}

void xenos_raster_begin(XenosRaster *r, uint32_t width, uint32_t height) {
  r->width = width;
  r->height = height;
  r->reason = width == 0 || height == 0 || width > XENOS_BANDS_MAX_SIDE || height > XENOS_BANDS_MAX_SIDE ? XR_SIZE : XR_OK;
  r->drawn = r->refusedAt = 0;
  r->cleared = r->clearedDepth = r->usesDepth = 0;
  r->clearColor = 0;
  r->clearDepth = 1;
  r->vertices = r->batches = 0;
}

static XenosRasterReason refuse(XenosRaster *r, XenosRasterReason reason) {
  if (r->reason == XR_OK) {
    r->reason = reason;
    r->refusedAt = r->drawn;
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

XenosRasterReason xenos_raster_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs) {
  uint32_t left, top, right, bottom;
  r->drawn++;
  if (r->reason != XR_OK) return r->reason;
  if (r->vertices != 0) return refuse(r, XR_CLEAR);                      /* a clear after drawings */
  scissorRect(r, s, &left, &top, &right, &bottom);
  if (left != 0 || top != 0 || right != r->width || bottom != r->height) return refuse(r, XR_CLEAR);
  if (mask & XR_CLEAR_COLOR) {
    if (s->colorMask != 0xF) return refuse(r, XR_CLEAR);
    r->cleared = 1;
    r->clearColor = channel(rs->clearColor[3]) << 24 | channel(rs->clearColor[0]) << 16 | channel(rs->clearColor[1]) << 8 |
                    channel(rs->clearColor[2]);
  }
  if (mask & XR_CLEAR_DEPTH) {
    if (!rs->depthMask) return refuse(r, XR_CLEAR);
    r->clearedDepth = 1;
    r->clearDepth = rs->clearDepth < 0 ? 0.0f : rs->clearDepth > 1 ? 1.0f : (float)rs->clearDepth;
  }
  return XR_OK;
}

/* The state of a drawing, or a reason. */
static XenosRasterReason stateOf(XenosRaster *r, const XenosGLDState *s, const XenosGLDRaster *rs, XenosState *out) {
  uint32_t left, top, right, bottom;
  if (s->targets[0] || s->targets[1] || s->targets[2]) return XR_TEXTURE;
  if (s->alphaTest) return XR_ALPHA_TEST;
  if (s->fog) return XR_FOG;
  if (s->logicOp) return XR_LOGIC_OP;
  if (s->stencilTest) return XR_STENCIL;
  if (s->polygonFront != 0x1b02 || s->polygonBack != 0x1b02) return XR_POLYGON_MODE;
  if (s->colorMask != 0xF) return XR_MASK;
  memset(out, 0, sizeof *out);                  /* batches are compared with memcmp: no stray padding */
  xenos_state_default(out, r->width, r->height);
  out->directXClip = 1;
  if (s->blendOn) {
    const int cs = factor(s->srcRGB), cd = factor(s->dstRGB), as = factor(s->srcA), ad = factor(s->dstA);
    const int ce = equation(rs->equationRGB), ae = equation(rs->equationAlpha);
    if (cs < 0 || cd < 0 || as < 0 || ad < 0 || ce < 0 || ae < 0) return XR_BLEND;
    out->blend = 1;
    out->colorSrc = (uint8_t)cs; out->colorDst = (uint8_t)cd; out->colorOp = (uint8_t)ce;
    out->alphaSrc = (uint8_t)as; out->alphaDst = (uint8_t)ad; out->alphaOp = (uint8_t)ae;
  }
  if (s->depthTest) {
    if (rs->depthFunc < 0x200 || rs->depthFunc > 0x207) return XR_DEPTH_RANGE;
    if (!r->clearedDepth) return XR_NO_CLEAR;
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

static float grid(double v) { return (float)(floor(v * 16 + 0.5) / 16); }

XenosRasterReason xenos_raster_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                                    const XenosGLDState *s, const XenosGLDRaster *rs) {
  XenosRasterVertex v[XR_MAX_VERTICES < 1024 ? XR_MAX_VERTICES : 1024];
  XenosState state;
  XenosRasterReason why;
  uint32_t triangles, t, i, first = r->vertices;
  const int flat = s->shade == 0x1d00;
  r->drawn++;
  if (r->reason != XR_OK) return r->reason;
  if (!r->cleared) return refuse(r, XR_NO_CLEAR);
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
  if (r->vertices + triangles * 3 > XR_MAX_VERTICES) return refuse(r, XR_TOO_MANY);
  for (i = 0; i < count; i++) {
    xenos_raster_read_vertex(vertices[i], &v[i]);
    if (v[i].w != 1.0f) return refuse(r, XR_PERSPECTIVE);     /* +0x0c is 1/w (g03p); w = 1 only, for now */
  }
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
      const double x0 = v[k[0]].x, y0 = v[k[0]].y, z0 = v[k[0]].z, x1 = v[k[1]].x, y1 = v[k[1]].y, z1 = v[k[1]].z;
      const double x2 = v[k[2]].x, y2 = v[k[2]].y, z2 = v[k[2]].z, area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
      if (area != 0) {
        const double dzdx = ((z1 - z0) * (y2 - y0) - (z2 - z0) * (y1 - y0)) / area;
        const double dzdy = ((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) / area;
        offset = rs->offsetFactor * fmax(fabs(dzdx), fabs(dzdy)) + rs->offsetUnits * (double)xenos_raster_depth_unit;
      }
    }
    for (j = 0; j < 3; j++) {
      XenosRasterVertex *out = &r->vertex[r->vertices + t * 3 + j];
      const XenosRasterVertex *in = &v[k[j]];
      const double z = in->z + offset;
      if (z < -1e-6 || z > 1 + 1e-6) return refuse(r, XR_DEPTH_RANGE);
      out->x = grid(in->x);
      out->y = grid((double)r->height - in->y);
      out->z = z < 0 ? 0.0f : z > 1 ? 1.0f : (float)z;
      out->w = 1;
      memcpy(out->color, (flat ? &v[provoking] : in)->color, sizeof out->color);
    }
  }
  if (triangles == 0) return XR_OK;
  r->vertices += triangles * 3;
  if (r->batches > 0 && !memcmp(&r->batch[r->batches - 1].state, &state, sizeof state) &&
      r->batch[r->batches - 1].first + r->batch[r->batches - 1].count == first) {
    r->batch[r->batches - 1].count += triangles * 3;
    return XR_OK;
  }
  if (r->batches == XR_MAX_BATCHES) return refuse(r, XR_TOO_MANY);
  r->batch[r->batches].state = state;
  r->batch[r->batches].first = first;
  r->batch[r->batches].count = triangles * 3;
  r->batches++;
  return XR_OK;
}

XenosRasterReason xenos_raster_end(XenosRaster *r) {
  if (r->reason == XR_OK && !r->cleared) refuse(r, XR_NO_CLEAR);
  return r->reason;
}

/* ---- The batch ---- */

enum { kHiZReg = 0x2203, kRectBytes = 4096 };

static uint32_t power(uint32_t n) {
  uint32_t p = 1;
  while (p < n) p <<= 1;
  return p;
}

uint32_t xenos_raster_vertex_bytes(const XenosRaster *r) {
  return ((6 + r->vertices) * XR_VERTEX_BYTES + 4095) / 4096 * 4096 + kRectBytes;
}

static void putVertex(const XenosRasterMemory *m, uint32_t index, float p, float x, float y, float z, const float color[4]) {
  const float values[8] = {(2 * x - p) / p, (p - 2 * y) / p, z, 1.0f, color[0], color[1], color[2], color[3]};
  uint32_t i;
  for (i = 0; i < 8; i++) m->vertexCpu[index * 8 + i] = xenos_float(values[i]);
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

uint32_t xenos_raster_build(const XenosRaster *r, const XenosRasterMemory *m, XenosCmd *cmd) {
  static const float quad[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0}, uv[] = {0, 1, 1, 1, 0, 0, 1, 0};
  const float p = (float)power(r->width > r->height ? r->width : r->height);
  const uint32_t rectOffset = xenos_raster_vertex_bytes(r) - kRectBytes, rect = m->vertexGpu + rectOffset;
  const float clear[4] = {(r->clearColor >> 16 & 255) / 255.0f, (r->clearColor >> 8 & 255) / 255.0f, (r->clearColor & 255) / 255.0f,
                          (r->clearColor >> 24) / 255.0f};
  const float xs[6] = {0, 1, 0, 1, 1, 0}, ys[6] = {0, 0, 1, 0, 1, 1};
  XenosBands plan;
  XenosState base, clearing;
  uint32_t i, band, b;
  if (r->reason != XR_OK || !r->cleared || m->vertexBytes < xenos_raster_vertex_bytes(r)) return 0;
  if (!xenos_bands_plan(&plan, r->width, r->height, r->usesDepth || r->clearedDepth)) return 0;
  for (i = 0; i < 6; i++) putVertex(m, i, p, xs[i] * r->width, ys[i] * r->height, r->clearDepth, clear);
  for (i = 0; i < r->vertices; i++) putVertex(m, 6 + i, p, r->vertex[i].x, r->vertex[i].y, r->vertex[i].z, r->vertex[i].color);
  for (i = 0; i < 12; i++) m->vertexCpu[rectOffset / 4 + i] = xenos_float(quad[i]);
  for (i = 0; i < 8; i++) m->vertexCpu[rectOffset / 4 + 16 + i] = xenos_float(uv[i]);
  xenos_state_default(&base, r->width, plan.bandRows);
  base.directXClip = 1;
  clearing = base;
  if (plan.depth) {
    clearing.depthTest = clearing.depthWrite = 1;
    clearing.depthFunc = XENOS_FUNC_ALWAYS;
  }
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, m->vertexGpu, rectOffset, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, rect, kRectBytes, XENOS_COHER_VERTEX_CACHE);
  for (band = 0; band < plan.bands; band++) {
    const uint32_t top = xenos_band_top(&plan, band), rows = xenos_band_height(&plan, band);
    XenosState previous = clearing;
    xenos_vertex_color_shaders(cmd);
    xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
    xenos_reg(cmd, kHiZReg, 0);
    xenos_state_emit(cmd, &clearing);
    bandBegin(cmd, &plan, band, p);
    xenos_vertices(cmd, m->vertexGpu, 6 * XR_VERTEX_BYTES, rect + 0x40, 32);
    xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
    for (b = 0; b < r->batches; b++) {
      XenosState s = r->batch[b].state;
      const uint32_t t = s.scissorTop > top ? s.scissorTop : top, e = s.scissorBottom < top + rows ? s.scissorBottom : top + rows;
      if (t >= e || s.scissorLeft >= s.scissorRight) continue;
      s.scissorTop = (uint16_t)(t - top);
      s.scissorBottom = (uint16_t)(e - top);
      xenos_state_emit_changes(cmd, &s, &previous);
      previous = s;
      xenos_vertices(cmd, m->vertexGpu + (6 + r->batch[b].first) * XR_VERTEX_BYTES, r->batch[b].count * XR_VERTEX_BYTES, rect + 0x40, 32);
      xenos_draw(cmd, XENOS_PRIM_TRILIST, r->batch[b].count);
    }
    xenos_wait_idle(cmd);
    xenos_state_emit_changes(cmd, &base, &previous);
    xenos_vertices(cmd, rect, 48, rect + 0x40, 32);
    xenos_display_shaders(cmd);
    xenos_band_resolve(cmd, &plan, band, m->pictureGpu);
  }
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, m->pictureGpu, plan.destBytes, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
  return cmd->overflow ? 0 : cmd->count;
}
