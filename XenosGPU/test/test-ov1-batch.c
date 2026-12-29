/*
 * test-ov1-batch.c: ov1-overlap's batches (ov1-batch.h) on the host, through XenosGPU's own check. No Xbox needed.
 *   cc -std=gnu99 -Wall -I XenosGPU/src -I libxenos -I XenosGPU/test -o /tmp/test-ov1-batch XenosGPU/test/test-ov1-batch.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -lm && /tmp/test-ov1-batch
 * Checks, with the regions XenosGPU_Submit.cpp gives an attached full-screen client (its allocations, the second scanout
 * buffer 0x0F800000 and the desktop's 0x1F800000):
 *   - the long batch of 8 fills (ov1-overlap's default) and of the most fills that fit 4,096 words is accepted, its words
 *     are fills x one fill's words, and a fill's scratch part is what ov1_fill_part says;
 *   - the copy into either buffer is accepted and resolves into that buffer only;
 *   - the small batch (2 fills of 640 x 360, the default) is accepted and fits 4,096 words;
 *   - the long batch is refused without its surface's region, and the copy into the desktop's buffer without that region
 *     (the check sees the addresses).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "ov1-batch.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-66s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum {
  kWords = 4096, kSecond = 0x0F800000, kDesktop = 0x1F800000,
  kSurfaceGpu = 0x08400000, kSmallGpu = 0x09400000, kSourceGpu = 0x09800000,
  kFillScratchGpu = 0x0A000000, kSmallScratchGpu = 0x0A800000, kCopyScratchGpu = 0x0AC00000,
  kScratchBytes = 4 << 20
};
static uint32_t gWords[kWords], gScratch[kScratchBytes / 4];

static uint32_t check(XenosCmd *cmd, const XenosCheckRegion *regions, uint32_t count, XenosCheckResult *result) {
  uint8_t used[8];
  XenosCheckContext context = { 1920, 1080, regions, count, used };
  memset(result, 0, sizeof *result);
  return xenosCheckCommands(cmd->words, cmd->count, &context, result);
}

int main(void) {
  Xenos2DSurface surface, small, src;
  Xenos2DScratch fillScratch = { kFillScratchGpu, gScratch }, smallScratch = { kSmallScratchGpu, gScratch },
                 copyScratch = { kCopyScratchGpu, gScratch };
  XenosCmd cmd;
  XenosCheckResult result;
  uint32_t surfaceBytes, smallBytes, sourceBytes, part, smallPart, one, fills, reason, b;
  char what[96];
  surfaceBytes = xenos_2d_surface_init(&surface, kSurfaceGpu, kFsWidth, kFsHeight);
  smallBytes = xenos_2d_surface_init(&small, kSmallGpu, 640, 360);
  sourceBytes = ov1_source(&src, kSourceGpu);
  part = ov1_fill_part(&surface);
  smallPart = ov1_fill_part(&small);
  printf("  surface %u bytes, small %u bytes, source %u bytes; a fill's scratch: %u (1920 x 1080), %u (640 x 360)\n",
         surfaceBytes, smallBytes, sourceBytes, part, smallPart);
  expect(surfaceBytes > 0 && smallBytes > 0 && sourceBytes > 0 && part > 0 && smallPart > 0, "the surfaces and parts",
         (long)part, (long)smallPart);
  {
    const XenosCheckRegion regions[5] = { { kSurfaceGpu, surfaceBytes }, { kFillScratchGpu, kScratchBytes / 4 },
                                          { kSecond, 0x800000 }, { kDesktop, 0x800000 }, { 0, 0 } };
    int ok;
    xenos_cmd_init(&cmd, gWords, kWords);
    ok = ov1_fills(&cmd, &surface, &fillScratch, kScratchBytes / 4, 1, 0xFF102030u);
    one = cmd.count;
    expect(ok && one > 0, "one fill recorded (words)", (long)one, 0);
    xenos_cmd_init(&cmd, gWords, kWords);
    ok = ov1_fills(&cmd, &surface, &fillScratch, kScratchBytes / 4, 8, 0xFF102030u);
    expect(ok && cmd.count == 8 * one, "8 fills: 8 x one fill's words", (long)cmd.count, (long)(8 * one));
    reason = check(&cmd, regions, 4, &result);
    expect(reason == kXenosCheckOK, "8 fills accepted (reason, resolves)", (long)reason, (long)result.resolves);
    fills = kWords / one;
    if ((uint64_t)fills * part > kScratchBytes / 4) fills = (kScratchBytes / 4) / part;
    xenos_cmd_init(&cmd, gWords, kWords);
    ok = ov1_fills(&cmd, &surface, &fillScratch, kScratchBytes / 4, fills, 0xFF102030u);
    expect(ok, "the most fills in 4,096 words (fills, words)", (long)fills, (long)cmd.count);
    reason = check(&cmd, regions, 4, &result);
    expect(reason == kXenosCheckOK, "the most fills accepted (reason, words)", (long)reason, (long)cmd.count);
    xenos_cmd_init(&cmd, gWords, kWords);
    ov1_fills(&cmd, &surface, &fillScratch, kScratchBytes / 4, 8, 0xFF102030u);
    reason = check(&cmd, regions + 1, 3, &result);
    expect(reason != kXenosCheckOK, "8 fills refused without the surface's region (reason)", (long)reason, 0);
    xenos_cmd_init(&cmd, gWords, kWords);
    expect(!ov1_fills(&cmd, &surface, &fillScratch, 8 * part - 1, 8, 0xFF102030u), "8 fills refused by a short scratch", 0, 0);
  }
  for (b = 0; b < 2; b++) {
    const uint32_t buffer = b ? kDesktop : kSecond;
    const XenosCheckRegion regions[4] = { { kSourceGpu, sourceBytes }, { kCopyScratchGpu, XENOS_2D_SCRATCH },
                                          { kSecond, 0x800000 }, { kDesktop, 0x800000 } };
    xenos_cmd_init(&cmd, gWords, kWords);
    {
      const int ok = ov1_copy(&cmd, buffer, &src, &copyScratch);
      expect(ok && cmd.count > 0, "the copy recorded (words)", (long)cmd.count, 0);
    }
    reason = check(&cmd, regions, 4, &result);
    snprintf(what, sizeof what, "the copy into 0x%08x accepted (reason, words)", buffer);
    expect(reason == kXenosCheckOK && cmd.count <= kWords, what, (long)reason, (long)cmd.count);
    snprintf(what, sizeof what, "the copy into 0x%08x resolves (count)", buffer);
    expect(result.resolves > 0, what, (long)result.resolves, 0);
    if (b) {
      reason = check(&cmd, regions, 3, &result);
      expect(reason != kXenosCheckOK, "the copy into the desktop's buffer refused without its region", (long)reason, 0);
    }
  }
  {
    const XenosCheckRegion regions[2] = { { kSmallGpu, smallBytes }, { kSmallScratchGpu, XENOS_2D_SCRATCH } };
    xenos_cmd_init(&cmd, gWords, kWords);
    {
      const int ok = ov1_fills(&cmd, &small, &smallScratch, XENOS_2D_SCRATCH, 2, 0xFF405060u);
      expect(ok && cmd.count > 0, "the small batch recorded (words)", (long)cmd.count, 0);
    }
    reason = check(&cmd, regions, 2, &result);
    expect(reason == kXenosCheckOK && cmd.count <= kWords, "the small batch accepted (reason, words)", (long)reason,
           (long)cmd.count);
  }
  printf("test-ov1-batch: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
