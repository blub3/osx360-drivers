/*
 * test-fs-depth.c (2026-12-27, gpusys; queue row 221): fs-test depth's words (fs-depth.h) on the host, against libxenos'
 * band test and through XenosGPU's check. No Xbox needed.
 *   cc -std=gnu99 -Wall -I XenosGPU/src -I libxenos -I XenosGPU/test -o /tmp/test-fs-depth XenosGPU/test/test-fs-depth.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_bands.c -lm && /tmp/test-fs-depth
 * Checks: the band plan (one band of 544 rows, depth at EDRAM tile 816); the depth target, the HiZ control 0 and the depth
 * controls in each submission; submission 1 has no resolve, submission 2 no clear; the resolve into the read-back is
 * xenos_band_resolve's words with the band test's flush; the check accepts every submission into either buffer with the
 * client's regions; every submission fits in 4,096 words; the sample points and the box.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "fs-depth.h"
#include "xenos_edram.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-74s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum { kWords = 4096, kScratchGpu = 0x09000000, kScratchBytes = XENOS_2D_SCRATCH, kSecond = 0x0F800000, kDesktop = 0x1F800000,
       kReadGpu = 0x0B000000 };
static uint32_t gMine[kWords], gPart[kWords], gScratch[kScratchBytes / 4];

static uint32_t check(const uint32_t *words, uint32_t count, uint32_t readBytes) {
  XenosCheckRegion regions[4] = { { kScratchGpu, kScratchBytes }, { kSecond, 0x800000 }, { kDesktop, 0x800000 },
                                  { kReadGpu, readBytes } };
  uint8_t used[4];
  XenosCheckContext context = { 1920, 1080, regions, 4, used };
  XenosCheckResult result;
  memset(&result, 0, sizeof result);
  return xenosCheckCommands(words, count, &context, &result);
}

/* How often the words of part (n) occur in words (count). */
static uint32_t occurs(const uint32_t *words, uint32_t count, const uint32_t *part, uint32_t n) {
  uint32_t i, k = 0;
  for (i = 0; i + n <= count; i++) k += memcmp(words + i, part, n * 4) == 0;
  return k;
}
static uint32_t regWrites(const uint32_t *words, uint32_t count, uint32_t reg, uint32_t value) {
  uint32_t part[4];
  XenosCmd cmd;
  xenos_cmd_init(&cmd, part, 4);
  xenos_reg(&cmd, reg, value);
  return occurs(words, count, part, cmd.count);
}
static uint32_t draws(const uint32_t *words, uint32_t count, uint32_t prim, uint32_t n) {
  uint32_t part[4];
  XenosCmd cmd;
  xenos_cmd_init(&cmd, part, 4);
  xenos_draw(&cmd, prim, n);
  return occurs(words, count, part, cmd.count);
}

int main(void) {
  const uint32_t buffers[2] = { kSecond, kDesktop };
  XenosBands plan;
  Xenos2DSurface readback;
  Xenos2DScratch s = { kScratchGpu, gScratch };
  const uint32_t readBytes = xenos_2d_surface_init(&readback, kReadGpu, kFsWidth, kFsHeight);
  uint32_t b, target[4], t;
  XenosCmd cmd;
  const int planned = fs_depth_plan(&plan);
  expect(planned && plan.depthTile == 816 && plan.edramPitch == 1920 && plan.destPitch == 1920,
         "the plan: one band of 544 rows, depth at EDRAM tile 816 (tile, rows)", plan.depthTile, plan.bandRows);
  expect(2 * plan.tilesPerBand <= XENOS_EDRAM_TILES, "colour and depth fit in EDRAM (tiles, of)", 2 * plan.tilesPerBand,
         XENOS_EDRAM_TILES);
  fs_depth_scratch(&s, fs_color(7), fs_span_other(7));
  {
    union { uint32_t u; float f; } v[4];
    for (t = 0; t < 4; t++) v[t].u = gScratch[(kDepthNearAt + 2 * 4 * 0) / 4 + t];
    expect(v[2].f == kDepthZNear && v[3].f == 1.0f, "the near box's first vertex: z 0.25, w 1 (z*100, w*100)",
           (long)(v[2].f * 100), (long)(v[3].f * 100));
  }
  /* The depth target as xenos_band_begin writes it: RB_SURFACE_INFO, RB_COLOR_INFO, RB_DEPTH_INFO. */
  xenos_cmd_init(&cmd, target, 4);
  xenos_type0(&cmd, XENOS_REG_RB_SURFACE_INFO, 3);
  xenos_put(&cmd, plan.edramPitch | plan.edramPitch << 18);
  xenos_put(&cmd, 0);
  xenos_put(&cmd, 816);
  for (b = 0; b < 2; b++) {
    Xenos2DSurface dst;
    uint32_t n, first, firstNo, second, one, reason;
    char what[128];
    fs_surface(&dst, buffers[b]);
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_depth_first(&cmd, &plan, &s, 1);
    first = cmd.count;
    snprintf(what, sizeof what, "0x%08x: submission 1 accepted, fits (reason, words)", buffers[b]);
    reason = check(gMine, first, readBytes);
    expect(reason == kXenosCheckOK && first <= kWords, what, reason, first);
    if (b == 0) {
      expect(occurs(gMine, first, target, 4) == 1, "submission 1: the depth target once", occurs(gMine, first, target, 4), 1);
      expect(regWrites(gMine, first, kDepthHiZ, 0) == 1, "submission 1: HiZ control 0", regWrites(gMine, first, kDepthHiZ, 0), 1);
      expect(regWrites(gMine, first, 0x2200, 0x76) == 1 && regWrites(gMine, first, 0x2200, 0x72) == 0,
             "submission 1: depth control 0x76 (ALWAYS, written) once, never 0x72", regWrites(gMine, first, 0x2200, 0x76), 1);
      expect(draws(gMine, first, XENOS_PRIM_TRILIST, 6) == 2 && draws(gMine, first, XENOS_PRIM_RECTLIST, 3) == 0,
             "submission 1: two draws (the clear, the near box), no resolve's", draws(gMine, first, XENOS_PRIM_TRILIST, 6), 2);
      n = 0;
      for (t = 0; t < first; t++) n += gMine[t] == ((4u << 16) | (XENOS_REG_RB_COPY_CONTROL - 0x2000));
      expect(n == 0, "submission 1: no resolve target set", n, 0);
    }
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_depth_first(&cmd, &plan, &s, 0);
    firstNo = cmd.count;
    snprintf(what, sizeof what, "0x%08x: d2's submission 1 accepted, fits (reason, words)", buffers[b]);
    reason = check(gMine, firstNo, readBytes);
    expect(reason == kXenosCheckOK && firstNo <= kWords, what, reason, firstNo);
    if (b == 0)
      expect(regWrites(gMine, firstNo, 0x2200, 0x76) == 1 && regWrites(gMine, firstNo, 0x2200, 0x72) == 1,
             "d2's submission 1: 0x76 for the clear, then 0x72 (ALWAYS, not written)", regWrites(gMine, firstNo, 0x2200, 0x72), 1);
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_depth_second(&cmd, &plan, &s, &dst, &readback);
    second = cmd.count;
    snprintf(what, sizeof what, "0x%08x: submission 2 accepted, fits (reason, words)", buffers[b]);
    reason = check(gMine, second, readBytes);
    expect(reason == kXenosCheckOK && second <= kWords, what, reason, second);
    if (b == 0) {
      expect(occurs(gMine, second, target, 4) == 1 && regWrites(gMine, second, kDepthHiZ, 0) == 1,
             "submission 2: the depth target and HiZ control 0 again", occurs(gMine, second, target, 4), 1);
      expect(regWrites(gMine, second, 0x2200, 0x16) == 1 && regWrites(gMine, second, 0x2200, 0x76) == 0,
             "submission 2: depth control 0x16 (LESS, written), no clear's 0x76", regWrites(gMine, second, 0x2200, 0x16), 1);
      expect(draws(gMine, second, XENOS_PRIM_TRILIST, 6) == 1 && draws(gMine, second, XENOS_PRIM_RECTLIST, 3) == 2,
             "submission 2: one draw (the far shape) and two resolves", draws(gMine, second, XENOS_PRIM_RECTLIST, 3), 2);
    }
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_depth_one(&cmd, &plan, &s, &dst, &readback);
    one = cmd.count;
    snprintf(what, sizeof what, "0x%08x: d1 (one submission) accepted, fits (reason, words)", buffers[b]);
    reason = check(gMine, one, readBytes);
    expect(reason == kXenosCheckOK && one <= kWords, what, reason, one);
    if (b == 0) {
      expect(draws(gMine, one, XENOS_PRIM_TRILIST, 6) == 3 && regWrites(gMine, one, 0x2200, 0x16) == 1,
             "d1: three draws, the far one with LESS", draws(gMine, one, XENOS_PRIM_TRILIST, 6), 3);
      printf("  words: submission 1 %u (d2's %u), submission 2 %u, d1 %u\n", first, firstNo, second, one);
    }
  }
  {
    /* The resolve into the read-back: the vertices, the display shaders, xenos_band_resolve, the band test's flush. */
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_depth_resolve_into(&cmd, &plan, &s, &readback);
    const uint32_t mine = cmd.count;
    xenos_cmd_init(&cmd, gPart, kWords);
    xenos_vertices(&cmd, s.gpu + kDepthRectAt, 48, s.gpu + kDepthRectAt + 0x40, 32);
    xenos_display_shaders(&cmd);
    xenos_band_resolve(&cmd, &plan, 0, readback.gpu);
    xenos_type3(&cmd, XENOS_OP_EVENT_WRITE, 1);
    xenos_put(&cmd, 6);
    xenos_reg(&cmd, XENOS_REG_COHER_DEST_BASE_1, 0);
    xenos_sync_memory(&cmd, readback.gpu, plan.destBytes, XENOS_COHER_RESOLVE);
    xenos_wait_idle(&cmd);
    expect(mine == cmd.count && memcmp(gMine, gPart, mine * 4) == 0,
           "the read-back's resolve = xenos_band_resolve's words + the band test's flush", mine, cmd.count);
  }
  {
    uint32_t i, j, inside = 0, inBox = 0, near = 0;
    for (j = 0; j < kDepthSamplesY; j++) {
      for (i = 0; i < kSpanSamplesX; i++) {
        const uint32_t x = fs_span_x(i), y = fs_depth_y(j);
        inside += y < kDepthHeight && xenos_2d_word(&readback, x, y) < readBytes / 4;
        inBox += fs_depth_in_box(x, y);
        near += (x + 10 > kDepthBoxLeft && x < kDepthBoxLeft + 10) || (x + 10 > kDepthBoxRight && x < kDepthBoxRight + 10) ||
                (y + 10 > kDepthBoxTop && y < kDepthBoxTop + 10) || (y + 10 > kDepthBoxBottom && y < kDepthBoxBottom + 10);
      }
    }
    expect(inside == kDepthSamples, "the 735 sample points lie in the band and the surface", inside, kDepthSamples);
    expect(inBox == 17 * 7, "of them in the box: 17 columns x 7 rows", inBox, 17 * 7);
    expect(near == 0, "no sample point within 10 pixels of the box's edges", near, 0);
  }
  printf("test-fs-depth: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
