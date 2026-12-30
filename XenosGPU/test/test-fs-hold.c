/*
 * test-fs-hold.c: fs-test's hold (fs-hold.h, row 315) on the host, through XenosGPU's own check. No Xbox needed.
 *   cc -std=gnu99 -Wall -Wextra -I XenosGPU/src -I libxenos -o /tmp/test-fs-hold XenosGPU/test/test-fs-hold.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -lm && /tmp/test-fs-hold
 * Checks: the hold's frame into either buffer fits in 4,096 words and is accepted by the check with the full-screen
 * regions; its words and scratch equal fs_record_frame's one-colour frame of the same colour (the frame row 216 and the
 * compare ran on the Xbox); the vertices carry green 1 and red and blue 0; fs_hold_refusal's limits against the watchdogs 3,000 (the
 * default), 25,000 (dc2's) and 30,000 (the most); fs_hold_shown's cases; the HOLD line's spelling.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "XenosFullScreen.h"
#include "fs-hold.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-72s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum { kWords = 4096, kScratchGpu = 0x09000000, kScratchBytes = XENOS_2D_SCRATCH, kSecond = 0x0F800000, kDesktop = 0x1F800000 };
static uint32_t gWords[kWords], gScratch[kScratchBytes / 4], gWords2[kWords], gScratch2[kScratchBytes / 4];

int main(void) {
  const uint32_t buffers[2] = { kSecond, kDesktop };
  uint32_t b, shown = 7;
  char line[32];
  for (b = 0; b < 2; b++) {
    Xenos2DSurface dst;
    Xenos2DScratch scratch = { kScratchGpu, gScratch }, scratch2 = { kScratchGpu, gScratch2 };
    XenosCmd cmd, cmd2;
    XenosCheckResult result;
    XenosCheckRegion regions[3] = { { kScratchGpu, kScratchBytes }, { kSecond, 0x800000 }, { kDesktop, 0x800000 } };
    uint8_t used[3];
    XenosCheckContext context = { 1920, 1080, regions, 3, used };
    uint32_t reason, i, colourWords = 0, frame;
    int fits, fits2;
    char what[112];
    fs_surface(&dst, buffers[b]);
    memset(gScratch, 0, sizeof gScratch);
    xenos_cmd_init(&cmd, gWords, kWords);
    fits = fs_record_fill(&cmd, &dst, &scratch, kFsHoldColor);
    memset(&result, 0, sizeof result);
    reason = fits ? xenosCheckCommands(gWords, cmd.count, &context, &result) : 0xFFFFFFFF;
    snprintf(what, sizeof what, "the hold's frame into 0x%08x: accepted (reason, words)", buffers[b]);
    expect(fits && reason == kXenosCheckOK && cmd.count > 0 && cmd.count <= kWords, what, reason, cmd.count);
    snprintf(what, sizeof what, "the hold's frame into 0x%08x: resolves (at least 1)", buffers[b]);
    expect(result.resolves >= 1, what, result.resolves, 1);
    /* The vertices' colour, floats red, green, blue, alpha (xenos_2d.c's putColorQuad): 0, 1, 0, 1 at each of 6. */
    for (i = 0; i + 3 < kScratchBytes / 4; i++)
      colourWords += gScratch[i] == xenos_float(0.0f) && gScratch[i + 1] == xenos_float(1.0f) &&
                     gScratch[i + 2] == xenos_float(0.0f) && gScratch[i + 3] == xenos_float(1.0f);
    snprintf(what, sizeof what, "0x%08x: the vertices' colour red 0, green 1, blue 0, alpha 1 (6 at least)", buffers[b]);
    expect(colourWords >= 6, what, colourWords, 6);
    reason = fits ? xenosCheckCommands(gWords, cmd.count, &(XenosCheckContext){ 1920, 1080, regions, 1, used }, &result) : 0;
    snprintf(what, sizeof what, "0x%08x without its region: refused", buffers[b]);
    expect(reason != kXenosCheckOK, what, reason, 0);
    /* The same as fs_record_frame's frame of one colour (bar 0) with that colour: frames whose fs_color is the colour. */
    for (frame = 0; frame < 3; frame++) {
      const uint32_t colour = fs_color(frame);
      memset(gScratch, 0, sizeof gScratch);
      memset(gScratch2, 0, sizeof gScratch2);
      xenos_cmd_init(&cmd, gWords, kWords);
      xenos_cmd_init(&cmd2, gWords2, kWords);
      fits = fs_record_fill(&cmd, &dst, &scratch, colour);
      fits2 = fs_record_frame(&cmd2, &dst, &scratch2, frame, 0);
      snprintf(what, sizeof what, "0x%08x, colour 0x%08x: words and scratch as fs_record_frame's", buffers[b], colour);
      expect(fits && fits2 && cmd.count == cmd2.count && memcmp(gWords, gWords2, cmd.count * 4) == 0 &&
             memcmp(gScratch, gScratch2, sizeof gScratch) == 0, what, cmd.count, cmd2.count);
    }
  }
  {
    const struct { uint32_t seconds, watchdog; int ok; } c[] = {
      { 0, 25000, 0 }, { 1, 25000, 1 }, { 20, 25000, 1 }, { 23, 25000, 1 }, { 24, 25000, 0 }, { 60, 25000, 0 },
      { 61, 30000, 0 }, { 28, 30000, 1 }, { 29, 30000, 0 }, { 1, 3000, 1 }, { 2, 3000, 0 }, { 20, 3000, 0 },
      { 0xFFFFFFFFu, 30000, 0 } };
    uint32_t i;
    for (i = 0; i < sizeof c / sizeof c[0]; i++) {
      char what[96];
      const char *r = fs_hold_refusal(c[i].seconds, c[i].watchdog);
      snprintf(what, sizeof what, "fs_hold_refusal(%u s, watchdog %u ms): %s", c[i].seconds, c[i].watchdog,
               c[i].ok ? "held" : "refused");
      expect((r == NULL) == c[i].ok, what, r == NULL, c[i].ok);
    }
  }
  expect(fs_hold_shown(1, 2, kSecond, kDesktop, &shown) && shown == kSecond, "shown: present ok, status 2, next the desktop's",
         (long)shown, kSecond);
  expect(!fs_hold_shown(0, 2, kSecond, kDesktop, &shown) && shown == 0, "not shown: the present failed", (long)shown, 0);
  expect(!fs_hold_shown(1, 1, kSecond, kDesktop, &shown) && shown == 0, "not shown: status 1 (attached, not shown)",
         (long)shown, 0);
  expect(!fs_hold_shown(1, 9, kSecond, kDesktop, &shown), "not shown: status 9 (the status call failed)", 0, 0);
  expect(!fs_hold_shown(1, 2, kSecond, kSecond, &shown), "not shown: the next buffer is the same", 0, 0);
  expect(!fs_hold_shown(1, 2, kSecond, 0, &shown), "not shown: no next buffer", 0, 0);
  expect(!fs_hold_shown(1, 2, 0, kDesktop, &shown), "not shown: no first buffer", 0, 0);
  expect(fs_hold_shown(1, 2, kDesktop, kSecond, &shown) && shown == kDesktop,
         "the other buffer shown: its own address (platform's script then stops)", (long)shown, kDesktop);
  snprintf(line, sizeof line, "HOLD 0x%08x", (uint32_t)kSecond);
  expect(strcmp(line, "HOLD 0x0f800000") == 0, "the line: HOLD 0x0f800000", (long)strlen(line), 15);
  printf("test-fs-hold: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures != 0;
}
