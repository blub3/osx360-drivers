/*
 * fs-depth.h (2026-12-27, gpusys; queue row 221, the lead's word of 05:47): fs-test depth's frames. Does EDRAM keep its
 * DEPTH between two submissions of the full-screen client? (fs-span.h asked it for colour: kept, row 216.) Plain C over
 * libxenos' words, shared by fs-test (Tiger) and the host test test-fs-depth.c.
 *
 * The whole frame with depth does not fit in EDRAM (2 x 1,632 tiles of 2,048), so the test draws one band: the top
 * 1,920 x 544 pixels, xenos_bands_plan's single band (colour at EDRAM tile 0, depth at tile 816), with the words of
 * libxenos' band test (xenos_band_build: the colour shaders, RB_COPY_CONTROL 0, the HiZ control 0x2203 at 0, the state,
 * xenos_band_begin; depth cleared by drawing the whole band at z = 1 with the test ALWAYS; directXClip, z from 0 to 1),
 * whose 1080p with depth in two bands ran on this GPU (docs/GPU-DRIVER-TECHNICAL-AUDIT.md, 2.4, VERIFIED).
 *
 * HiZ is off (0x2203 written 0, as the band test writes it): the test reads what the EDRAM's depth buffer holds, not
 * HiZ's own store; whether HiZ's store would survive is not asked (its words are not known here).
 *
 * A frame (n): colour A = fs_color(n), B = fs_span_other(n).
 *   first  the set-up; the band at z = 1 in A with depth written (the clear); the near box [630, 1290) x [130, 410) at
 *          z = 0.25 in A, the test ALWAYS, depth written (or, in the control d2, not written); no resolve.
 *   second the set-up again; the far shape (the whole band at z = 0.5 in B, the test LESS); the resolves of the band
 *          into the buffer not shown and into the client's read-back surface.
 * Where the near box's depth is held, the far shape is hidden (A); elsewhere it shows (B). d1 draws both in one
 * submission (the depth words work); d2 leaves out the near box's depth write (then B everywhere: the result comes from
 * the depth written). The box's edges lie 10 pixels or more from every sample point (fs_depth_y, fs_span_x).
 */
#ifndef fs_depth_h
#define fs_depth_h

#include "fs-span.h"
#include "xenos_bands.h"

enum { kDepthHeight = 544, kDepthBoxLeft = 630, kDepthBoxRight = 1290, kDepthBoxTop = 130, kDepthBoxBottom = 410,
       kDepthClearAt = 0, kDepthNearAt = 192, kDepthFarAt = 384, kDepthRectAt = 1024, kDepthHiZ = 0x2203,
       kDepthSamplesY = 15, kDepthSamples = kSpanSamplesX * kDepthSamplesY };
#define kDepthZNear 0.25f
#define kDepthZFar 0.5f

static inline int fs_depth_plan(XenosBands *plan) {
  return xenos_bands_plan(plan, kFsWidth, kDepthHeight, 1) && plan->bands == 1 && plan->bandRows == kDepthHeight;
}

/* Sample rows: y = 0, 40, ..., 520 and 543. */
static inline uint32_t fs_depth_y(uint32_t j) { return j + 1 < kDepthSamplesY ? 40 * j : kDepthHeight - 1; }
static inline int fs_depth_in_box(uint32_t x, uint32_t y) {
  return x >= kDepthBoxLeft && x < kDepthBoxRight && y >= kDepthBoxTop && y < kDepthBoxBottom;
}

/* A vertex of the band test (xenos_band_tests.c's putVertex): clip x, y of the whole picture, z, w 1, the colour. */
static inline void fs_depth_vertex(const Xenos2DScratch *s, uint32_t at, uint32_t x, uint32_t y, float z, uint32_t argb) {
  const float v[8] = { 2.0f * x / kFsWidth - 1.0f, 1.0f - 2.0f * y / kDepthHeight, z, 1.0f, ((argb >> 16) & 0xff) / 255.0f,
                       ((argb >> 8) & 0xff) / 255.0f, (argb & 0xff) / 255.0f, 1.0f };
  for (uint32_t i = 0; i < 8; i++) s->cpu[at / 4 + i] = xenos_float(v[i]);
}

static inline void fs_depth_rect(const Xenos2DScratch *s, uint32_t at, uint32_t l, uint32_t t, uint32_t r, uint32_t b,
                                 float z, uint32_t argb) {
  const uint32_t xs[6] = { l, r, l, r, r, l }, ys[6] = { t, t, b, t, b, b };
  for (uint32_t i = 0; i < 6; i++) fs_depth_vertex(s, at + 32 * i, xs[i], ys[i], z, argb);
}

/* The scratch of a frame: the clear, the near box, the far shape; the resolve's clip square and its UVs (as the band test). */
static inline void fs_depth_scratch(const Xenos2DScratch *s, uint32_t a, uint32_t b) {
  static const float quad[12] = { -1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0 }, uv[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  fs_depth_rect(s, kDepthClearAt, 0, 0, kFsWidth, kDepthHeight, 1.0f, a);
  fs_depth_rect(s, kDepthNearAt, kDepthBoxLeft, kDepthBoxTop, kDepthBoxRight, kDepthBoxBottom, kDepthZNear, a);
  fs_depth_rect(s, kDepthFarAt, 0, 0, kFsWidth, kDepthHeight, kDepthZFar, b);
  for (uint32_t i = 0; i < 12; i++) s->cpu[kDepthRectAt / 4 + i] = xenos_float(quad[i]);
  for (uint32_t i = 0; i < 8; i++) s->cpu[kDepthRectAt / 4 + 16 + i] = xenos_float(uv[i]);
}

/* The states: base (directXClip, as the band test); clear (ALWAYS, written); far (LESS, written). */
static inline void fs_depth_states(XenosState *base, XenosState *clear, XenosState *far) {
  xenos_state_default(base, kFsWidth, kDepthHeight);
  base->directXClip = 1;
  *clear = *far = *base;
  clear->depthTest = clear->depthWrite = 1;
  clear->depthFunc = XENOS_FUNC_ALWAYS;
  far->depthTest = far->depthWrite = 1;
  far->depthFunc = XENOS_FUNC_LESS;
}

/* The band's set-up (xenos_band_build's words before its first draw). */
static inline void fs_depth_begin(XenosCmd *cmd, const XenosBands *plan, const Xenos2DScratch *s, const XenosState *state) {
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, s->gpu, XENOS_2D_SCRATCH_CHUNK, XENOS_COHER_VERTEX_CACHE);
  xenos_vertex_color_shaders(cmd);
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_reg(cmd, kDepthHiZ, 0);
  xenos_state_emit(cmd, state);
  xenos_band_begin(cmd, plan, 0);
}

static inline void fs_depth_draw(XenosCmd *cmd, const Xenos2DScratch *s, uint32_t at) {
  xenos_vertices(cmd, s->gpu + at, 192, s->gpu + kDepthRectAt + 0x40, 32);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
}

/* The resolve of the band into dst: xenos_band_resolve's words (the scanout's format into a scanout buffer), then the
   band test's flush. The caller's state is base. */
static inline void fs_depth_resolve_into(XenosCmd *cmd, const XenosBands *plan, const Xenos2DScratch *s,
                                         const Xenos2DSurface *dst) {
  xenos_vertices(cmd, s->gpu + kDepthRectAt, 48, s->gpu + kDepthRectAt + 0x40, 32);
  xenos_display_shaders(cmd);
  xenos_viewport(cmd, plan->width, kDepthHeight);
  xenos_scissors(cmd, plan->width, kDepthHeight);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, dst->gpu, plan->destPitch, kDepthHeight, XENOS_RESOLVE_CONVERT,
                       dst->format == XENOS_2D_SCANOUT ? XENOS_RESOLVE_SCANOUT_FORMAT : XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);                         /* CACHE_FLUSH */
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, dst->gpu, plan->destBytes, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
}

/* Submission 1: the clear and the near box (its depth written if nearWrites), no resolve. */
static inline int fs_depth_first(XenosCmd *cmd, const XenosBands *plan, const Xenos2DScratch *s, int nearWrites) {
  XenosState base, clear, far, near;
  fs_depth_states(&base, &clear, &far);
  near = clear;
  near.depthWrite = nearWrites ? 1 : 0;
  fs_depth_begin(cmd, plan, s, &clear);
  fs_depth_draw(cmd, s, kDepthClearAt);
  xenos_state_emit_changes(cmd, &near, &clear);
  fs_depth_draw(cmd, s, kDepthNearAt);
  xenos_wait_idle(cmd);
  return !cmd->overflow;
}

/* Submission 2: the far shape with the test LESS, then the resolves into dst and readback. */
static inline int fs_depth_second(XenosCmd *cmd, const XenosBands *plan, const Xenos2DScratch *s, const Xenos2DSurface *dst,
                                  const Xenos2DSurface *readback) {
  XenosState base, clear, far;
  fs_depth_states(&base, &clear, &far);
  fs_depth_begin(cmd, plan, s, &far);
  fs_depth_draw(cmd, s, kDepthFarAt);
  xenos_wait_idle(cmd);
  xenos_state_emit_changes(cmd, &base, &far);
  fs_depth_resolve_into(cmd, plan, s, dst);
  fs_depth_resolve_into(cmd, plan, s, readback);
  return !cmd->overflow;
}

/* The control d1: all of it in one submission. */
static inline int fs_depth_one(XenosCmd *cmd, const XenosBands *plan, const Xenos2DScratch *s, const Xenos2DSurface *dst,
                               const Xenos2DSurface *readback) {
  XenosState base, clear, far;
  fs_depth_states(&base, &clear, &far);
  fs_depth_begin(cmd, plan, s, &clear);
  fs_depth_draw(cmd, s, kDepthClearAt);
  fs_depth_draw(cmd, s, kDepthNearAt);
  xenos_state_emit_changes(cmd, &far, &clear);
  fs_depth_draw(cmd, s, kDepthFarAt);
  xenos_wait_idle(cmd);
  xenos_state_emit_changes(cmd, &base, &far);
  fs_depth_resolve_into(cmd, plan, s, dst);
  fs_depth_resolve_into(cmd, plan, s, readback);
  return !cmd->overflow;
}

#endif /* fs_depth_h */
