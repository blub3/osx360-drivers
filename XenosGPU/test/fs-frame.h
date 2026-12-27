/*
 * fs-frame.h: one frame of fs-test, the full-screen test (docs/gpusys-fullscreen-test-plan.md). Plain C over libxenos' 2D
 * recorder, shared by fs-test (Tiger) and the host test test-fs-frame.c.
 *
 * A frame fills the whole 1920 x 1080 buffer in the scanout's byte order. With the bar (the modes the owner looks at): a
 * dark background and a white bar 64 pixels wide over the whole height at x = 16 n mod 1856, so that a torn frame shows as
 * a break in the bar. Without it (the compare): the whole frame in fs_color(n), which differs from fs_color(n - 2), the
 * colour the same buffer held before.
 */
#ifndef fs_frame_h
#define fs_frame_h

#include <stdint.h>
#include <string.h>
#include "xenos_cmd.h"
#include "xenos_2d.h"

enum { kFsWidth = 1920, kFsHeight = 1080, kFsBar = 64, kFsStep = 16 };
enum { kFsBackground = 0xFF203040u, kFsBarColor = 0xFFFFFFFFu };

static inline uint32_t fs_color(uint32_t frame) {
  return 0xFF000000u | ((0x203040u + frame * 0x010305u) & 0x00FFFFFFu);
}

static inline uint32_t fs_bar_x(uint32_t frame) {
  return (frame * kFsStep) % (kFsWidth - kFsBar);
}

/* The buffer at gpu as a destination: tiled, 1920 x 1080, the scanout's byte order. */
static inline void fs_surface(Xenos2DSurface *surface, uint32_t gpu) {
  xenos_2d_surface_init(surface, gpu, kFsWidth, kFsHeight);
  surface->format = XENOS_2D_SCANOUT;
}

/* Records frame n into dst after what cmd holds. Each operation's chunks get their own scratch slots (a chunk writes its
   vertices at its slot: xenos-test's screen test, 2026-12-04). Returns 1, 0 if it does not fit. */
static inline int fs_record_frame(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch, uint32_t frame,
                                  int bar) {
  Xenos2DOp op[2];
  uint32_t o, c, chunks, slot = 0;
  const uint32_t count = bar ? 2 : 1;
  memset(op, 0, sizeof op);
  op[0].kind = op[1].kind = XENOS_2D_FILL;
  op[0].mode = op[1].mode = XENOS_2D_REPLACE;
  op[0].dst = op[1].dst = *dst;
  op[0].rect.left = op[0].rect.top = 0;
  op[0].rect.right = kFsWidth;
  op[0].rect.bottom = kFsHeight;
  op[0].color = bar ? kFsBackground : fs_color(frame);
  op[1].rect.left = fs_bar_x(frame);
  op[1].rect.right = op[1].rect.left + kFsBar;
  op[1].rect.top = 0;
  op[1].rect.bottom = kFsHeight;
  op[1].color = kFsBarColor;
  for (o = 0; o < count; o++) {
    Xenos2DScratch mine;
    chunks = xenos_2d_chunks(&op[o]);
    if (chunks == 0 || slot + chunks > XENOS_2D_MAX_CHUNKS) return 0;
    mine.gpu = scratch->gpu + slot * XENOS_2D_SCRATCH_CHUNK;
    mine.cpu = scratch->cpu + slot * XENOS_2D_SCRATCH_CHUNK / 4;
    for (c = 0; c < chunks; c++) {
      if (!xenos_2d_record(cmd, &op[o], c, &mine)) return 0;
    }
    slot += chunks;
  }
  return !cmd->overflow;
}

/*
 * fs2 (2026-12-15, the game's path: gpu's note of 17:24): a frame the CPU draws, as Apple's renderer leaves a frame in
 * memory, copied by the GPU into the buffer not shown. The source is linear 32-bit ARGB in the client's own allocation
 * (pitch a multiple of 64 pixels); scaled: a smaller picture stretched to the whole screen (nearest texel).
 */

/* The CPU's picture of frame n: the background and the bar, scaled to width (the bar kFsBar * width / kFsWidth wide). */
static inline void fs_draw_linear(volatile uint32_t *words, uint32_t width, uint32_t height, uint32_t pitch, uint32_t frame) {
  const uint32_t bar = kFsBar * width / kFsWidth, left = fs_bar_x(frame) * width / kFsWidth;
  uint32_t x, y;
  for (y = 0; y < height; y++) {
    volatile uint32_t *row = words + y * pitch;
    for (x = 0; x < width; x++) row[x] = (x >= left && x < left + bar) ? kFsBarColor : kFsBackground;
  }
}

/* Records the copy of src (linear ARGB, src->width x src->height) onto the whole of dst after what cmd holds. Returns 1,
   0 if it does not fit. */
static inline int fs_record_copy(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DSurface *src,
                                 const Xenos2DScratch *scratch) {
  Xenos2DOp op;
  uint32_t c, chunks;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.dst = *dst;
  op.src = *src;
  op.rect.right = kFsWidth;
  op.rect.bottom = kFsHeight;
  if (src->width != kFsWidth || src->height != kFsHeight) {
    op.scaled = 1;
    op.ds = (float)src->width / kFsWidth;
    op.dt = (float)src->height / kFsHeight;
  }
  chunks = xenos_2d_chunks(&op);
  if (chunks == 0 || chunks > XENOS_2D_MAX_CHUNKS) return 0;
  for (c = 0; c < chunks; c++) {
    if (!xenos_2d_record(cmd, &op, c, scratch)) return 0;
  }
  return !cmd->overflow;
}

#endif /* fs_frame_h */
