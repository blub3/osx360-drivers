/*
 * test-formats: host test of the pixel format probe (libxenos/xenos_formats.c, GPU plan step 2.5 part 2): every batch
 * passes XenosGPU's address check, the data writer and the CPU conversion are right.
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -o test-formats tools/gpu/test-formats.c libxenos/xenos_formats.c \
 *       libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c \
 *       XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_formats.h"
#include "XenosCommandCheck.h"

static unsigned gChecks, gFailures;

static void expect(int ok, const char *what, uint32_t a, uint32_t b) {
  gChecks++;
  if (!ok) {
    if (gFailures < 20) printf("FAIL: %s (%u, %u)\n", what, a, b);
    gFailures++;
  }
}

int main(void) {
  uint32_t *memory = calloc(1, XENOS_PROBE_BYTES);
  XenosProbeMemory m = { 0x08210000, memory };
  static uint8_t seen[65536];
  static const char *names[3] = { "8888", "565", "1555" };
  uint32_t batches = 0;
  for (uint32_t kind = 0; kind < XENOS_PROBE_KINDS; kind++)
    for (uint32_t order = 0; order < 3; order++) {
      /* 16-bit: every value once, and the words hold them in big-endian order. */
      memset(memory, 0xA5, XENOS_PROBE_BYTES);
      xenos_probe_write(&m, kind, order);
      memset(seen, 0, sizeof seen);
      uint32_t distinct = 0;
      for (uint32_t i = 0; i < XENOS_PROBE_PIXELS; i++) {
        uint32_t value = xenos_probe_value(kind, order, i), word = memory[(0x10000 + (kind ? 2 * i : 4 * i)) / 4];
        uint32_t stored = kind == 0 ? word : (i & 1 ? word & 0xffff : word >> 16);
        if (stored != value) expect(0, "data", kind, i);
        if (kind && !seen[value]) { seen[value] = 1; distinct++; }
      }
      expect(kind == 0 || distinct == 65536, "every value once", order, distinct);
      expect(memory[(0x10000 + (kind ? 131072 : 262144)) / 4] == 0xA5A5A5A5u, "data ends where the texture ends", kind, order);
    }
  /* The conversion against a plain program: floating point and the other bit formula. */
  for (uint32_t v = 0; v < 65536; v++) {
    uint32_t r5 = v >> 11, g6 = v >> 5 & 63, b5 = v & 31, c565 = xenos_probe_convert(XENOS_PROBE_565, v, 0);
    uint32_t want = 0xff000000u | (uint32_t)(r5 * 255.0 / 31.0 + 0.5) << 16 | (uint32_t)(g6 * 255.0 / 63.0 + 0.5) << 8 | (uint32_t)(b5 * 255.0 / 31.0 + 0.5);
    if (c565 != want) expect(0, "565 rounded", v, c565);
    uint32_t rep = xenos_probe_convert(XENOS_PROBE_565, v, 1);
    if (rep != (0xff000000u | (r5 * 33 >> 2) << 16 | (g6 * 65 >> 4) << 8 | (b5 * 33 >> 2))) expect(0, "565 repeated", v, rep);
    uint32_t c = xenos_probe_convert(XENOS_PROBE_1555, v, 0);
    want = 0xff000000u | (uint32_t)((v >> 10 & 31) * 255.0 / 31.0 + 0.5) << 16 | (uint32_t)((v >> 5 & 31) * 255.0 / 31.0 + 0.5) << 8 | (uint32_t)((v & 31) * 255.0 / 31.0 + 0.5);
    if (c != want) expect(0, "1555 rounded", v, c);
  }
  expect(gFailures == 0, "conversions", 0, 0);
  /* The batches. */
  for (uint32_t kind = 0; kind < XENOS_PROBE_KINDS; kind++)
    for (uint32_t endian = 0; endian < 4; endian++)
      for (uint32_t r = 0; r < 4; r++)
        for (uint32_t g = 0; g < 4; g++)
          for (uint32_t b = 0; b < 4; b++) {
            if (r == g || g == b || r == b) continue;
            uint32_t swizzle[4] = { r, g, b, kind == 0 ? 6 - r - g - b : 5 };
            XenosCmd cmd;
            xenos_cmd_init(&cmd, memory + XENOS_PROBE_COMMANDS / 4, XENOS_PROBE_COMMAND_WORDS);
            uint32_t count = xenos_probe_build(&m, kind, endian, swizzle, &cmd);
            XenosCheckRegion region = { m.gpu, XENOS_PROBE_BYTES };
            XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
            XenosCheckResult check;
            uint32_t reason = xenosCheckCommands(memory + XENOS_PROBE_COMMANDS / 4, count, &context, &check);
            expect(count != 0 && reason == kXenosCheckOK && check.resolves == 1 && check.draws == 2, names[kind], reason, check.word);
            region.size = 0x60000 + (kind ? 0x20000 : 0x40000) - 4096;     /* the picture would not fit, the texture also at its end */
            expect(xenosCheckCommands(memory + XENOS_PROBE_COMMANDS / 4, count, &context, &check) != kXenosCheckOK, "a picture one page too long", kind, endian);
            batches++;
          }
  free(memory);
  printf("test-formats: %s (%u checks, %u failures, %u batches)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures, batches);
  return gFailures != 0;
}
