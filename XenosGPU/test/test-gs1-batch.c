/*
 * test-gs1-batch.c: the slow batch of gs1's ring test (gs1-batch.h) on the host, through XenosGPU's own check.
 *   cc -std=gnu99 -Wall -I XenosGPU/src -I libxenos -o /tmp/test-gs1-batch XenosGPU/test/test-gs1-batch.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -lm && /tmp/test-gs1-batch
 * Checks: a 1920 x 1080 surface's fills fill a batch of exactly 7,680 words; the check accepts it with the surface and the
 * scratch as the caller's allocations and counts its draws and resolves; it refuses it without the surface (the
 * resolves' target); only the last fill's vertices carry the last colour.
 */
#include <stdio.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "gs1-batch.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-60s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum { kWords = kXenosCheckLimitWords, kSurfaceGpu = 0x09000000, kScratchGpu = 0x09900000, kScratchBytes = 1 << 20 };
static uint32_t gWords[kWords], gScratch[kScratchBytes / 4];

int main(void) {
  Xenos2DSurface surface;
  Xenos2DScratch scratch = { kScratchGpu, gScratch };
  XenosCmd cmd;
  XenosCheckResult result;
  uint32_t perFill = 0, chunks = 0, fills, bytes, reason, i, firstColour = 0, lastColour = 0, part;
  bytes = xenos_2d_surface_init(&surface, kSurfaceGpu, 1920, 1080);
  expect(bytes == 1920 * 1088 * 4, "surface 1920 x 1080: bytes", bytes, 1920 * 1088 * 4);
  xenos_cmd_init(&cmd, gWords, kWords);
  fills = gs1_fill_batch(&cmd, kWords, &surface, &scratch, kScratchBytes, 0xFF00FF00, 0xFF0000FF, &perFill, &chunks);
  part = chunks * XENOS_2D_SCRATCH_CHUNK;
  printf("  fills %u of %u words and %u chunks each, %u words of NOPs, scratch %u bytes\n", fills, perFill, chunks,
         kWords - fills * perFill, fills * part);
  expect(fills >= 2 && cmd.count == kWords, "at least two fills, exactly 7680 words", fills, cmd.count);
  {
    XenosCheckRegion regions[2] = { { kSurfaceGpu, bytes }, { kScratchGpu, kScratchBytes } };
    uint8_t used[2];
    XenosCheckContext context = { 1920, 1080, regions, 2, used };
    reason = xenosCheckCommands(gWords, kWords, &context, &result);
    expect(reason == kXenosCheckOK, "the check accepts it (reason, word)", reason, result.word);
    printf("  draws %u, resolves %u, surface used %u, scratch used %u\n", result.draws, result.resolves, used[0], used[1]);
    expect(result.resolves >= fills && used[0] && used[1], "a resolve per fill at least; both allocations used", result.resolves,
           fills);
    context.regionCount = 1;
    regions[0] = regions[1];
    reason = xenosCheckCommands(gWords, kWords, &context, &result);
    expect(reason != kXenosCheckOK, "without the surface it is refused (reason)", reason, result.word);
  }
  /* The colour is in each fill's own vertices (floats): every fill's part of the scratch equals the first's except the last. */
  for (i = 1; i + 1 < fills; i++) {
    if (memcmp(gScratch, gScratch + i * part / 4, part) == 0) firstColour++;
  }
  lastColour = fills >= 2 && memcmp(gScratch, gScratch + (fills - 1) * part / 4, part) != 0;
  expect(firstColour + 2 == fills && lastColour, "fills 1 to n-1 alike, the last one's vertices differ", firstColour + 2,
         lastColour);
  printf("test-gs1-batch: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
