/*
 * fs-span.h (2026-12-27, gpusys; queue row 216, decision 73 (3)): fs-test span's frames, one frame split over two
 * submissions. Plain C over libxenos' command words, shared by fs-test (Tiger) and the host test test-fs-span.c.
 *
 * The question: does EDRAM keep its contents between two submissions of the full-screen client, across the kernel's words
 * after the first and before the second (XenosGPU_Ring.cpp, XenosGPU_Submit.cpp)? xenos_2d_record draws and resolves in
 * one chunk, so span has its own words: the same words as xenos_2d_record's fill of the whole frame (one chunk: 1,080 rows
 * fit in EDRAM at once), cut in two:
 *   fs_span_draw     submission 1: the chunk's set-up and the fill into EDRAM, no resolve (xenos_2d_record's words up to
 *                    the fill's wait, unchanged);
 *   fs_span_resolve  submission 2: the chunk's set-up again (the kernel's display state lies between), then the resolve of
 *                    the EDRAM into the buffer not shown and a second resolve into the client's own read-back surface, which
 *                    the CPU reads (an uncached mapping, XenosGPU_Memory.cpp).
 * test-fs-span.c checks these words against xenos_2d_record's on the host. A frame drawn and resolved in one submission (the
 * control) is fs_span_one: xenos_2d_record's words unchanged, then the read-back's resolve.
 * The view is always the whole frame (EDRAM pitch 1,920, 1,088 rows, base 0); a fill of part of it (the control c2's
 * overwrite of the left half) only narrows the scissor and the quad, so every fill lands on the same EDRAM tiles.
 */
#ifndef fs_span_h
#define fs_span_h

#include "fs-frame.h"
#include "xenos_state.h"
#include "xenos_vertex_tests.h"

enum { kSpanViewHeight = 1088, kSpanClip = 2048, kSpanQuadAt = 128, kSpanResolveAt = 384 };

static inline void fs_span_float(const Xenos2DScratch *scratch, uint32_t at, float value) {
  scratch->cpu[at / 4] = xenos_float(value);
}

/* The scratch (one 4 KiB slot, as xenos_2d_record's chunk 0): the colour quad [left, right) x [0, 1080) at 128 and the
   resolve rectangle of the whole frame at 384, zeros at 384 + 0x40 (the same floats as xenos_2d's putColorQuad). */
static inline void fs_span_scratch(const Xenos2DScratch *scratch, uint32_t left, uint32_t right, uint32_t argb) {
  const float w = (float)kSpanClip, h = (float)kSpanClip;
  const float xs[6] = { (float)left, (float)right, (float)left, (float)right, (float)right, (float)left };
  const float ys[6] = { 0, 0, (float)kFsHeight, 0, (float)kFsHeight, (float)kFsHeight };
  const float rx[3] = { 0, (float)kFsWidth, 0 }, ry[3] = { (float)kFsHeight, (float)kFsHeight, 0 };
  uint32_t i, c, at = kSpanQuadAt;
  for (i = 0; i < 6; i++, at += 32) {
    fs_span_float(scratch, at, 2.0f * xs[i] / w - 1.0f);
    fs_span_float(scratch, at + 4, 1.0f - 2.0f * ys[i] / h);
    fs_span_float(scratch, at + 8, 0);
    fs_span_float(scratch, at + 12, 1.0f);
    for (c = 0; c < 3; c++) fs_span_float(scratch, at + 16 + 4 * c, ((argb >> (16 - 8 * c)) & 0xff) / 255.0f);
    fs_span_float(scratch, at + 28, (argb >> 24) / 255.0f);
  }
  for (i = 0; i < 3; i++) {
    fs_span_float(scratch, kSpanResolveAt + 12 * i, 2.0f * rx[i] / w - 1.0f);
    fs_span_float(scratch, kSpanResolveAt + 12 * i + 4, 1.0f - 2.0f * ry[i] / h);
    fs_span_float(scratch, kSpanResolveAt + 12 * i + 8, 0);
  }
  for (i = 0; i < 8; i++) fs_span_float(scratch, kSpanResolveAt + 0x40 + 4 * i, 0);
}

/* The chunk's set-up (xenos_2d_record's first words for a fill of the whole of dst). */
static inline void fs_span_setup(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch, XenosState *base) {
  xenos_wait_idle(cmd);
  xenos_sync_memory(cmd, scratch->gpu, XENOS_2D_SCRATCH_CHUNK, XENOS_COHER_VERTEX_CACHE);
  xenos_sync_memory(cmd, dst->gpu, dst->pitch * dst->rows * 4, xenos_texture_sync_actions);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, 2);
  xenos_put(cmd, kFsWidth);                  /* the EDRAM pitch: 1,920 is a whole number of 80-pixel tiles */
  xenos_put(cmd, 0);                         /* RB_COLOR_INFO: EDRAM base 0 */
  xenos_reg(cmd, XENOS_REG_RB_COPY_CONTROL, 0);
  xenos_viewport(cmd, kSpanClip, kSpanClip);
  xenos_scissors(cmd, kFsWidth, kSpanViewHeight);
  xenos_state_default(base, kFsWidth, kSpanViewHeight);
  xenos_state_emit(cmd, base);
}

/* The fill, clipped to [left, right) x [0, 1080), into EDRAM (the colour is the scratch's). *state: the state after it. */
static inline void fs_span_fill(XenosCmd *cmd, const Xenos2DScratch *scratch, const XenosState *base, uint32_t left,
                                uint32_t right, XenosState *state) {
  *state = *base;
  state->scissorLeft = (uint16_t)left;
  state->scissorTop = 0;
  state->scissorRight = (uint16_t)right;
  state->scissorBottom = (uint16_t)kFsHeight;
  state->alphaTest = 0;
  xenos_state_emit_changes(cmd, state, base);
  xenos_vertex_color_shaders(cmd);
  xenos_vertices(cmd, scratch->gpu + kSpanQuadAt, 192, scratch->gpu + kSpanResolveAt + 0x40, 32);
  xenos_draw(cmd, XENOS_PRIM_TRILIST, 6);
  xenos_wait_idle(cmd);
}

/* The resolve of the EDRAM's whole frame into dst (xenos_2d_record's last words). */
static inline void fs_span_resolve_into(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch) {
  xenos_display_shaders(cmd);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_scissors(cmd, kFsWidth, kSpanViewHeight);
  xenos_vertices(cmd, scratch->gpu + kSpanResolveAt, 36, scratch->gpu + kSpanResolveAt + 0x40, 32);
  xenos_resolve_target(cmd, dst->gpu, dst->pitch, kSpanViewHeight, XENOS_RESOLVE_CONVERT,
                       dst->format == XENOS_2D_SCANOUT ? XENOS_RESOLVE_SCANOUT_FORMAT : XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
  xenos_type3(cmd, XENOS_OP_EVENT_WRITE, 1);
  xenos_put(cmd, 6);                         /* CACHE_FLUSH */
  xenos_reg(cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
  xenos_sync_memory(cmd, dst->gpu, kSpanViewHeight * dst->pitch * 4, XENOS_COHER_RESOLVE);
  xenos_wait_idle(cmd);
}

/* Submission 1 (and c2's overwrite): the fill of [left, right) into EDRAM, no resolve. dst: the buffer not shown (its sync
   only, as xenos_2d_record's). Returns 1, 0 if it does not fit. */
static inline int fs_span_draw(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch, uint32_t left,
                               uint32_t right) {
  XenosState base, state;
  fs_span_setup(cmd, dst, scratch, &base);
  fs_span_fill(cmd, scratch, &base, left, right, &state);
  return !cmd->overflow;
}

/* Submission 2: the set-up, the resolve into dst (the buffer not shown), then into readback (the client's surface). */
static inline int fs_span_resolve(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DSurface *readback,
                                  const Xenos2DScratch *scratch) {
  XenosState base;
  fs_span_setup(cmd, dst, scratch, &base);
  fs_span_resolve_into(cmd, dst, scratch);
  fs_span_resolve_into(cmd, readback, scratch);
  return !cmd->overflow;
}

/* The control: one submission, xenos_2d_record's fill of the whole frame unchanged, then the read-back's resolve. */
static inline int fs_span_one(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DSurface *readback,
                              const Xenos2DScratch *scratch) {
  XenosState base, state;
  fs_span_setup(cmd, dst, scratch, &base);
  fs_span_fill(cmd, scratch, &base, 0, kFsWidth, &state);
  xenos_state_emit_changes(cmd, &base, &state);
  fs_span_resolve_into(cmd, dst, scratch);
  fs_span_resolve_into(cmd, readback, scratch);
  return !cmd->overflow;
}

/* The read-back's sample points: x = 0, 40, ..., 1880 and 1919; y = 0, 40, ..., 1040 and 1079 (49 x 28). */
enum { kSpanSamplesX = 49, kSpanSamplesY = 28, kSpanSamples = kSpanSamplesX * kSpanSamplesY };
static inline uint32_t fs_span_x(uint32_t i) { return i + 1 < kSpanSamplesX ? 40 * i : kFsWidth - 1; }
static inline uint32_t fs_span_y(uint32_t j) { return j + 1 < kSpanSamplesY ? 40 * j : kFsHeight - 1; }

/* How a colour reads back from the client's surface: the four byte orders the control may show. */
static inline uint32_t fs_span_order(uint32_t argb, uint32_t order) {
  const uint32_t swapped = (argb >> 24) | ((argb >> 8) & 0xff00) | ((argb << 8) & 0xff0000) | (argb << 24);
  const uint32_t rb = (argb & 0xff00ff00u) | ((argb >> 16) & 0xff) | ((argb & 0xff) << 16);
  const uint32_t rbSwapped = (rb >> 24) | ((rb >> 8) & 0xff00) | ((rb << 8) & 0xff0000) | (rb << 24);
  return order == 0 ? argb : order == 1 ? swapped : order == 2 ? rb : rbSwapped;
}

/* c2's overwrite: another colour than fs_color(n), and other than the frame's own for every n. */
static inline uint32_t fs_span_other(uint32_t frame) { return fs_color(frame) ^ 0x00FFFFFFu; }

#endif /* fs_span_h */
