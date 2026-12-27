/*
 * test-fs-frame.c: fs-test's frames (fs-frame.h) on the host, through XenosGPU's own check. No Xbox needed.
 *   cc -std=gnu99 -Wall -I XenosGPU/src -I libxenos -o /tmp/test-fs-frame XenosGPU/test/test-fs-frame.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -lm && /tmp/test-fs-frame
 * Checks: a frame with the bar, and a frame of one colour, into either buffer (the second scanout buffer 0x0F800000 and the
 * desktop's 0x1F800000, as the Xbox logs it) fit in 4,096 words (any kernel's submission limit) and the scratch's slots; the
 * check accepts each with the scratch and the two buffers as the caller's regions (as XenosGPU_Submit.cpp gives them while
 * the full-screen test is attached), and refuses a frame into the desktop's buffer without that region (the key off); each
 * word the kernel's compare reads (XenosFullScreen.h) is a pixel of the frame's 1,080 rows; the colours of frames n and
 * n - 2 always differ.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "XenosFullScreen.h"
#include "fs-frame.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-66s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum { kWords = 4096, kScratchGpu = 0x09000000, kScratchBytes = XENOS_2D_SCRATCH, kSecond = 0x0F800000, kDesktop = 0x1F800000 };
static uint32_t gWords[kWords], gScratch[kScratchBytes / 4];

static uint32_t checkFrame(uint32_t buffer, int bar, uint32_t regionCount, uint32_t *words, uint32_t *resolves) {
  Xenos2DSurface dst;
  Xenos2DScratch scratch = { kScratchGpu, gScratch };
  XenosCmd cmd;
  XenosCheckResult result;
  XenosCheckRegion regions[3] = { { kScratchGpu, kScratchBytes }, { kSecond, 0x800000 }, { kDesktop, 0x800000 } };
  uint8_t used[3];
  XenosCheckContext context = { 1920, 1080, regions, regionCount, used };
  fs_surface(&dst, buffer);
  xenos_cmd_init(&cmd, gWords, kWords);
  if (!fs_record_frame(&cmd, &dst, &scratch, 7, bar)) {
    *words = 0;
    return 0xFFFFFFFF;
  }
  *words = cmd.count;
  memset(&result, 0, sizeof result);
  const uint32_t reason = xenosCheckCommands(gWords, cmd.count, &context, &result);
  *resolves = result.resolves;
  return reason;
}

int main(void) {
  uint32_t words = 0, resolves = 0, reason, b, bar;
  const uint32_t buffers[2] = { kSecond, kDesktop };
  for (b = 0; b < 2; b++) {
    for (bar = 0; bar < 2; bar++) {
      char what[96];
      reason = checkFrame(buffers[b], (int)bar, 3, &words, &resolves);
      snprintf(what, sizeof what, "0x%08x, %s: accepted (reason, words)", buffers[b], bar ? "bar" : "one colour");
      expect(reason == kXenosCheckOK && words > 0 && words <= kWords, what, reason, words);
      snprintf(what, sizeof what, "0x%08x, %s: resolves", buffers[b], bar ? "bar" : "one colour");
      expect(resolves >= 1 + bar, what, resolves, 1 + bar);
    }
  }
  reason = checkFrame(kDesktop, 1, 2, &words, &resolves);
  expect(reason != kXenosCheckOK, "the desktop's buffer without its region (key off): refused", reason, words);
  reason = checkFrame(kSecond, 1, 2, &words, &resolves);
  expect(reason == kXenosCheckOK, "the second buffer with its region only (B-01's): accepted", reason, words);

  /* fs2: a frame the CPU drew (linear ARGB in the client's allocation), copied by the GPU; full size and stretched. */
  {
    enum { kSourceGpu = 0x0A000000 };
    const uint32_t sizes[2][2] = { { kFsWidth, kFsHeight }, { 960, 540 } };
    uint32_t s;
    for (s = 0; s < 2; s++) {
      for (b = 0; b < 2; b++) {
        Xenos2DSurface dst, src;
        Xenos2DScratch scratch = { kScratchGpu, gScratch };
        XenosCmd cmd;
        XenosCheckResult result;
        uint32_t srcBytes, n;
        char what[112];
        fs_surface(&dst, buffers[b]);
        srcBytes = xenos_2d_linear_init(&src, kSourceGpu, sizes[s][0], sizes[s][1], (sizes[s][0] + 63) & ~63u, XENOS_2D_ARGB);
        for (n = 0; n < 2; n++) {           /* with the source's region, then without it */
          XenosCheckRegion regions[4] = { { kScratchGpu, kScratchBytes }, { kSecond, 0x800000 }, { kDesktop, 0x800000 },
                                          { kSourceGpu, srcBytes } };
          uint8_t used[4];
          XenosCheckContext context = { 1920, 1080, regions, n == 0 ? 4u : 3u, used };
          xenos_cmd_init(&cmd, gWords, kWords);
          const int fits = srcBytes != 0 && fs_record_copy(&cmd, &dst, &src, &scratch);
          memset(&result, 0, sizeof result);
          reason = fits ? xenosCheckCommands(gWords, cmd.count, &context, &result) : 0xFFFFFFFF;
          snprintf(what, sizeof what, "copy %ux%u into 0x%08x, %s: %s (reason, words)", sizes[s][0], sizes[s][1], buffers[b],
                   n == 0 ? "the source's region" : "no source region", n == 0 ? "accepted" : "refused");
          expect(fits && (n == 0 ? reason == kXenosCheckOK : reason != kXenosCheckOK) && cmd.count <= kWords, what, reason,
                 cmd.count);
        }
      }
    }
  }
  {
    static uint32_t pixels[960 * 540];
    uint32_t x, y, bad = 0;
    fs_draw_linear(pixels, 960, 540, 960, 7);
    for (y = 0; y < 540; y += 17) {
      for (x = 0; x < 960; x++) {
        const int inBar = x >= fs_bar_x(7) / 2 && x < fs_bar_x(7) / 2 + kFsBar / 2;
        bad += pixels[y * 960 + x] != (inBar ? kFsBarColor : kFsBackground);
      }
    }
    expect(bad == 0, "fs_draw_linear 960x540: the bar at half the place and width (wrong pixels, 0)", bad, 0);
  }

  /* The compare's places against libxenos' tiled layout: which pixel each word is. */
  {
    Xenos2DSurface surface;
    const uint32_t bytes = xenos_2d_surface_init(&surface, kSecond, kFsWidth, kFsHeight);
    int16_t *row = malloc(bytes / 4 * sizeof *row);
    uint32_t x, y, p, w, inFrame = 0, unmapped = 0, maxRow = 0;
    for (x = 0; x < bytes / 4; x++) row[x] = -1;
    for (y = 0; y < surface.rows; y++) {
      for (x = 0; x < surface.pitch; x++) {
        const uint32_t word = xenos_2d_word(&surface, x, y);
        if (word < bytes / 4) row[word] = x < kFsWidth ? (int16_t)y : (int16_t)-2;
      }
    }
    for (p = 0; p < kXenosFullScreenPlaces; p++) {
      for (w = 0; w < kXenosFullScreenPlaceWords; w++) {
        const int16_t r = row[xenosFullScreenPlace(p) / 4 + w];
        if (r < 0) unmapped++;
        else if (r < kFsHeight) inFrame++;
        if (r > (int16_t)maxRow) maxRow = (uint32_t)r;
      }
    }
    printf("  surface %u x %u (pitch %u, rows %u), %u bytes; the compare's words lie in rows up to %u\n", kFsWidth, kFsHeight,
           surface.pitch, surface.rows, bytes, maxRow);
    expect(inFrame == 16 && unmapped == 0, "the compare's 16 words: pixels of the 1,080 rows (in, outside)", inFrame,
           unmapped);
    free(row);
  }
  {
    uint32_t n, equal = 0;
    for (n = 2; n < 1000000; n++) equal += fs_color(n) == fs_color(n - 2);
    expect(equal == 0, "fs_color(n) differs from fs_color(n - 2), n < 1,000,000", equal, 0);
  }
  printf("test-fs-frame: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
