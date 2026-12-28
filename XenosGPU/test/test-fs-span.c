/*
 * test-fs-span.c (2026-12-27, gpusys; queue row 216): fs-test span's words (fs-span.h) on the host, against libxenos' own
 * recorder and through XenosGPU's check. No Xbox needed.
 *   cc -std=gnu99 -Wall -I XenosGPU/src -I libxenos -I XenosGPU/test -o /tmp/test-fs-span XenosGPU/test/test-fs-span.c \
 *      XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *      libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -lm && /tmp/test-fs-span
 * Checks: xenos_2d_record's fill of the whole frame is one chunk; span's scratch is the recorder's, byte for byte; the
 * control (fs_span_one) is the recorder's words unchanged followed by one more resolve; submission 1 (fs_span_draw) is the
 * recorder's words up to the fill's wait, unchanged; submission 2 (fs_span_resolve) is the recorder's set-up and its resolve,
 * unchanged, followed by the read-back's resolve; the read-back's resolve differs from the frame's only in its target and
 * format; the check accepts every submission (into either buffer) with the client's regions, and refuses submission 2
 * without the read-back's; every submission fits in 4,096 words; the sample points are pixels of the frame.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "XenosCommandCheck.h"
#include "fs-span.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) failures++;
  printf("  %s %-74s %ld %ld\n", ok ? "ok:  " : "FAIL:", what, a, b);
}

enum { kWords = 4096, kScratchGpu = 0x09000000, kScratchBytes = XENOS_2D_SCRATCH, kSecond = 0x0F800000, kDesktop = 0x1F800000,
       kReadGpu = 0x0B000000 };
static uint32_t gRec[kWords], gMine[kWords], gPart[kWords], gScratchA[kScratchBytes / 4], gScratchB[kScratchBytes / 4];

static uint32_t check(const uint32_t *words, uint32_t count, uint32_t readBytes, int withRead) {
  XenosCheckRegion regions[4] = { { kScratchGpu, kScratchBytes }, { kSecond, 0x800000 }, { kDesktop, 0x800000 },
                                  { kReadGpu, readBytes } };
  uint8_t used[4];
  XenosCheckContext context = { 1920, 1080, regions, withRead ? 4u : 3u, used };
  XenosCheckResult result;
  memset(&result, 0, sizeof result);
  return xenosCheckCommands(words, count, &context, &result);
}

static int same(const uint32_t *a, const uint32_t *b, uint32_t n) { return memcmp(a, b, n * 4) == 0; }

int main(void) {
  const uint32_t buffers[2] = { kSecond, kDesktop }, color = fs_color(7);
  Xenos2DSurface readback;
  const uint32_t readBytes = xenos_2d_surface_init(&readback, kReadGpu, kFsWidth, kFsHeight);
  uint32_t b;
  printf("  the read-back surface: %u x %u, pitch %u, rows %u, %u bytes\n", kFsWidth, kFsHeight, readback.pitch,
         readback.rows, readBytes);
  for (b = 0; b < 2; b++) {
    Xenos2DSurface dst;
    Xenos2DScratch a = { kScratchGpu, gScratchA }, m = { kScratchGpu, gScratchB };
    Xenos2DOp op;
    XenosCmd cmd;
    uint32_t rec, one, draw, setup, tail, resolve, extra, n;
    char what[128];
    XenosState base;
    fs_surface(&dst, buffers[b]);
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_FILL;
    op.mode = XENOS_2D_REPLACE;
    op.dst = dst;
    op.rect.right = kFsWidth;
    op.rect.bottom = kFsHeight;
    op.color = color;
    if (b == 0) expect(xenos_2d_chunks(&op) == 1, "the recorder's fill of the whole frame: one chunk", xenos_2d_chunks(&op), 1);
    memset(gScratchA, 0, sizeof gScratchA);
    memset(gScratchB, 0, sizeof gScratchB);
    xenos_cmd_init(&cmd, gRec, kWords);
    xenos_2d_record(&cmd, &op, 0, &a);
    rec = cmd.count;
    fs_span_scratch(&m, 0, kFsWidth, color);
    snprintf(what, sizeof what, "0x%08x: the scratch is the recorder's (4 KiB, differing bytes)", buffers[b]);
    {
      uint32_t i, differ = 0;
      for (i = 0; i < XENOS_2D_SCRATCH_CHUNK / 4; i++) differ += gScratchA[i] != gScratchB[i];
      expect(differ == 0, what, differ, 0);
    }
    /* The parts alone. */
    xenos_cmd_init(&cmd, gPart, kWords);
    fs_span_setup(&cmd, &dst, &m, &base);
    setup = cmd.count;
    xenos_cmd_init(&cmd, gPart, kWords);
    fs_span_resolve_into(&cmd, &dst, &m);
    tail = cmd.count;
    snprintf(what, sizeof what, "0x%08x: the recorder's words end with span's resolve (words, resolve's)", buffers[b]);
    expect(rec > tail && same(gRec + rec - tail, gPart, tail), what, rec, tail);
    xenos_cmd_init(&cmd, gPart, kWords);
    fs_span_resolve_into(&cmd, &readback, &m);
    extra = cmd.count;
    /* The control. */
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_span_one(&cmd, &dst, &readback, &m);
    one = cmd.count;
    snprintf(what, sizeof what, "0x%08x: the control = the recorder's words + the read-back's resolve", buffers[b]);
    expect(one == rec + extra && same(gMine, gRec, rec) && same(gMine + rec, gPart, extra), what, one, rec + extra);
    snprintf(what, sizeof what, "0x%08x: the control accepted, fits (reason, words)", buffers[b]);
    n = check(gMine, one, readBytes, 1);
    expect(n == kXenosCheckOK && one <= kWords, what, n, one);
    /* Submission 1. */
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_span_draw(&cmd, &dst, &m, 0, kFsWidth);
    draw = cmd.count;
    snprintf(what, sizeof what, "0x%08x: submission 1 = the recorder's first words, unchanged", buffers[b]);
    expect(draw > setup && draw < rec - tail && same(gMine, gRec, draw), what, draw, rec - tail);
    snprintf(what, sizeof what, "0x%08x: submission 1 has no resolve (RB_COPY_CONTROL's set constant absent)", buffers[b]);
    {
      uint32_t i, copies = 0;
      for (i = 0; i < draw; i++) copies += gMine[i] == ((4u << 16) | (XENOS_REG_RB_COPY_CONTROL - 0x2000));
      expect(copies == 0, what, copies, 0);
    }
    snprintf(what, sizeof what, "0x%08x: submission 1 accepted, fits (reason, words)", buffers[b]);
    n = check(gMine, draw, readBytes, 1);
    expect(n == kXenosCheckOK && draw <= kWords, what, n, draw);
    /* Submission 2. */
    xenos_cmd_init(&cmd, gMine, kWords);
    fs_span_resolve(&cmd, &dst, &readback, &m);
    resolve = cmd.count;
    snprintf(what, sizeof what, "0x%08x: submission 2 = the set-up + the recorder's resolve + the read-back's", buffers[b]);
    expect(resolve == setup + tail + extra && same(gMine, gRec, setup) && same(gMine + setup, gRec + rec - tail, tail) &&
           same(gMine + setup + tail, gPart, extra), what, resolve, setup + tail + extra);
    snprintf(what, sizeof what, "0x%08x: submission 2 accepted, fits (reason, words)", buffers[b]);
    n = check(gMine, resolve, readBytes, 1);
    expect(n == kXenosCheckOK && resolve <= kWords, what, n, resolve);
    snprintf(what, sizeof what, "0x%08x: submission 2 without the read-back's region: refused", buffers[b]);
    n = check(gMine, resolve, readBytes, 0);
    expect(n != kXenosCheckOK, what, n, 0);
    /* c2's overwrite of the left half. */
    xenos_cmd_init(&cmd, gMine, kWords);
    {
      Xenos2DScratch second = { kScratchGpu + XENOS_2D_SCRATCH_CHUNK, gScratchB + XENOS_2D_SCRATCH_CHUNK / 4 };
      fs_span_scratch(&second, 0, kFsWidth / 2, fs_span_other(7));
      fs_span_draw(&cmd, &dst, &second, 0, kFsWidth / 2);
    }
    snprintf(what, sizeof what, "0x%08x: c2's overwrite of the left half accepted, fits (reason, words)", buffers[b]);
    n = check(gMine, cmd.count, readBytes, 1);
    expect(n == kXenosCheckOK && cmd.count <= kWords, what, n, cmd.count);
    if (b == 0) {
      /* The read-back's resolve differs from the frame's in the target's words only: the address, the format, the sync. */
      uint32_t i, differ = 0;
      xenos_cmd_init(&cmd, gMine, kWords);
      fs_span_resolve_into(&cmd, &dst, &m);
      for (i = 0; i < extra && i < cmd.count; i++) differ += gMine[i] != gPart[i];
      expect(cmd.count == extra && differ >= 2 && differ <= 4, "the read-back's resolve: the frame's but 2 to 4 words", differ,
             extra);
      printf("  words: the recorder's frame %u (set-up %u, fill %u, state back %u, resolve %u); control %u; submission 1 %u, "
             "submission 2 %u\n", rec, setup, draw - setup, rec - draw - tail, tail, one, draw, resolve);
    }
  }
  {
    /* The sample points: pixels of the frame, words of the surface. */
    uint32_t i, j, inside = 0, left = 0, maxWord = 0;
    for (j = 0; j < kSpanSamplesY; j++) {
      for (i = 0; i < kSpanSamplesX; i++) {
        const uint32_t x = fs_span_x(i), y = fs_span_y(j), w = xenos_2d_word(&readback, x, y);
        inside += x < kFsWidth && y < kFsHeight && w < readBytes / 4;
        left += x < kFsWidth / 2;
        if (w > maxWord) maxWord = w;
      }
    }
    expect(inside == kSpanSamples, "the 1,372 sample points: pixels of the frame, words of the surface", inside, kSpanSamples);
    expect(left == 24 * kSpanSamplesY, "of them in the left half (x < 960): 24 columns", left, 24 * kSpanSamplesY);
  }
  {
    uint32_t n, bad = 0, o, distinct = 0;
    for (n = 0; n < 1000000; n++) bad += fs_span_other(n) == fs_color(n) || fs_span_other(n) == fs_color(n - 1);
    expect(bad == 0, "c2's colour differs from the frame's and the frame before's, n < 1,000,000", bad, 0);
    for (o = 1; o < 4; o++) distinct += fs_span_order(0xFF203040u, o) != fs_span_order(0xFF203040u, 0);
    expect(distinct == 3, "the four byte orders of 0xff203040 differ", distinct, 3);
  }
  printf("test-fs-span: %u checks, %u failures: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
