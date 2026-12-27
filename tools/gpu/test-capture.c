/*
 * test-capture: host test of capture files and relocation (libxenos/xenos_capture.c, GPU plan step 2.3).
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -o test-capture tools/gpu/test-capture.c libxenos/xenos_capture.c \
 *       libxenos/xenos_cmd.c libxenos/xenos_tests.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c \
 *       libxenos/xenos_quad_tests.c libxenos/xenos_state.c libxenos/xenos_shader.c XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_capture.h"
#include "xenos_tests.h"
#include "XenosCommandCheck.h"

static unsigned gChecks, gFailures;

static void expect(int ok, const char *what, uint32_t a, uint32_t b) {
  gChecks++;
  if (!ok) {
    if (gFailures < 20) printf("FAIL: %s (%u, %u)\n", what, a, b);
    gFailures++;
  }
}

static uint32_t memoryA[XENOS_TEST_MEMORY / 4], memoryB[XENOS_TEST_MEMORY / 4], moved[XENOS_TEST_COMMAND_WORDS];

static uint32_t buildAt(uint32_t test, uint32_t seed, uint32_t gpu, uint32_t *memory) {
  XenosTestMemory m = { gpu, memory };
  XenosCmd cmd;
  memset(memory, 0, XENOS_TEST_MEMORY);
  xenos_test_prepare(&m);
  xenos_cmd_init(&cmd, memory + XENOS_TEST_COMMANDS / 4, XENOS_TEST_COMMAND_WORDS);
  return xenos_tests[test].build(&m, seed, &cmd);
}

int main(void) {
  static const uint32_t from[] = { 0x08210000, 0x08213000 }, to[] = { 0x0A000000, 0x08212000, 0x09001000, 0x08400000 };
  static uint8_t file[XENOS_CAPTURE_HEADER_WORDS * 4 + 2 * XENOS_TEST_MEMORY + 8], copy[sizeof file];
  uint32_t bad, pairs = 0;
  /* Relocated batches equal the batches built at the other address, and the driver's check accepts them. */
  for (uint32_t t = 0; t < xenos_test_count; t++)
    for (uint32_t seed = 1; seed <= 50; seed++)
      for (uint32_t f = 0; f < 2; f++)
        for (uint32_t d = 0; d < 4; d++) {
          if ((to[d] - from[f]) % XENOS_CAPTURE_ALIGN != 0) continue;
          uint32_t count = buildAt(t, seed, from[f], memoryA), other = buildAt(t, seed, to[d], memoryB);
          memcpy(moved, memoryA + XENOS_TEST_COMMANDS / 4, count * 4);
          XenosCaptureResult result = xenos_capture_relocate(moved, count, from[f], XENOS_TEST_MEMORY, to[d], &bad);
          expect(count == other && result == XENOS_CAPTURE_OK, xenos_tests[t].name, result, bad);
          expect(!memcmp(moved, memoryB + XENOS_TEST_COMMANDS / 4, count * 4), "relocated words differ", t, seed);
          XenosCheckRegion region = { to[d], XENOS_TEST_MEMORY };
          XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
          XenosCheckResult check;
          expect(xenosCheckCommands(moved, count, &context, &check) == kXenosCheckOK, "relocated batch refused", t, check.reason);
          pairs++;
        }
  /* File round trip. */
  for (uint32_t t = 0; t < xenos_test_count; t += 5) {
    XenosCaptureInfo info = { "", 7, 0x08210000, XENOS_TEST_MEMORY, XENOS_TEST_COMMANDS, 0, 4096, 8192 }, back;
    info.commandWords = buildAt(t, 7, info.gpu, memoryA);
    snprintf(info.name, sizeof info.name, "%s", xenos_tests[t].name);
    for (uint32_t i = 0; i < XENOS_TEST_MEMORY / 4; i++) memoryB[i] = memoryA[i] ^ (i * 2654435761u);
    uint32_t length = xenos_capture_write(file, &info, memoryA, memoryB);
    expect(length == xenos_capture_file_bytes(XENOS_TEST_MEMORY), "file length", length, 0);
    expect(xenos_capture_check(file, length, &back) == XENOS_CAPTURE_OK, "file accepted", t, 0);
    expect(!strcmp(back.name, info.name) && back.seed == 7 && back.gpu == info.gpu && back.bytes == info.bytes &&
           back.commandOffset == info.commandOffset && back.commandWords == info.commandWords &&
           back.ignoreOffset == 4096 && back.ignoreBytes == 8192, "info", t, 0);
    uint32_t different = 0;
    for (uint32_t i = 0; i < XENOS_TEST_MEMORY / 4; i++)
      different += xenos_capture_word(file, &back, 0, i) != memoryA[i] || xenos_capture_word(file, &back, 1, i) != memoryB[i];
    expect(different == 0, "memory words", different, 0);
    /* Every length but the right one, and every byte of the header flipped. */
    for (uint32_t cut = 0; cut < length; cut += cut < 200 ? 1 : 997)
      expect(xenos_capture_check(file, cut, &back) == XENOS_CAPTURE_SHORT, "shorter file", cut, xenos_capture_check(file, cut, &back));
    expect(xenos_capture_check(file, length + 1, &back) == XENOS_CAPTURE_SHORT, "longer file", length, 0);
    memcpy(copy, file, length);
    for (uint32_t at = 0; at < length; at += at < 4 * XENOS_CAPTURE_HEADER_WORDS ? 1 : 4099)
      for (int bit = 0; bit < 8; bit++) {
        copy[at] ^= (uint8_t)(1 << bit);
        XenosCaptureResult result = xenos_capture_check(copy, length, &back);
        expect(result != XENOS_CAPTURE_OK, "flipped bit accepted", at, bit);
        if (at < 8) expect(result == XENOS_CAPTURE_MAGIC, "flipped bit in the magic", at, result);
        if (at == 4 * 8 + 31) expect(result == XENOS_CAPTURE_HEADER, "name without its end", at, result);
        copy[at] ^= (uint8_t)(1 << bit);
      }
  }
  /* Infos that do not fit together. */
  {
    const XenosCaptureInfo good = { "x", 1, 0x08210000, 8192, 4096, 10, 0, 4096 };
    XenosCaptureInfo bads[14];
    for (int i = 0; i < 14; i++) bads[i] = good;
    bads[0].bytes = 0; bads[1].bytes = 8193; bads[2].gpu = 0x08210004; bads[3].commandOffset = 8192; bads[4].commandOffset = 2;
    bads[5].commandWords = 0; bads[6].commandWords = 1025; bads[7].bytes = XENOS_CAPTURE_MAX_BYTES + 4096;
    bads[8].gpu = 0xFFFFF000; bads[9].commandOffset = 0xFFFFFFFC;
    bads[10].ignoreOffset = 8196; bads[11].ignoreBytes = 8196; bads[12].ignoreBytes = 2; bads[13].ignoreOffset = 4096;
    bads[13].ignoreBytes = 4100;
    static uint32_t some[2048];
    expect(xenos_capture_write(file, &good, some, some) != 0, "a good info", 0, 0);
    for (int i = 0; i < 14; i++) expect(xenos_capture_write(file, &bads[i], some, some) == 0, "bad info written", i, 0);
  }
  /* Relocation refuses what it cannot move. */
  {
    uint32_t resolve[] = { 0xC0042D00, 0x00040318, 0x00100100, 0x0A000000, 0x00200020, 0x01000302 };
    expect(xenos_capture_relocate(resolve, 6, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "outside resolve target", 0, 0);
    uint32_t edge[] = { 0x00002319, 0x08211000 };          /* RB_COPY_DEST_BASE one past the end of the capture */
    expect(xenos_capture_relocate(edge, 2, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "address at the end", 0, 0);
    edge[1] = 0x08210FFC;
    expect(xenos_capture_relocate(edge, 2, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_OK && edge[1] == 0x08310FFC, "last word", edge[1], 0);
    uint32_t same[] = { 0x0001A319, 0x08210000, 0x08210100 };   /* two values into one register */
    expect(xenos_capture_relocate(same, 3, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_OK && same[1] == 0x08310000 &&
           same[2] == 0x08310100, "one-register write", same[1], same[2]);
    uint32_t half[] = { 0xC0032D00, (1u << 16) | 1, 0x08210003, 50, 0 };
    expect(xenos_capture_relocate(half, 5, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "partial fetch group", 0, 0);
    uint32_t vertex[] = { 0xC0062D00, (1u << 16) | 0x78, 0x09000003, 50, 0, 0, 0, 0 };
    expect(xenos_capture_relocate(vertex, 8, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "outside vertices", 0, 0);
    uint32_t texture[] = { 0xC0062D00, 1u << 16, 0, 0x09000006, 0, 0, 0, 0 };
    expect(xenos_capture_relocate(texture, 8, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "outside texture", 0, 0);
    uint32_t index[] = { 0xC0032200, 0, (6u << 16) | 4, 0x09000000, 6 | (1u << 30) };
    expect(xenos_capture_relocate(index, 5, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "outside index buffer", 0, 0);
    uint32_t sync[] = { 0x00010A2F, 0x2000, 0x09000000 };
    expect(xenos_capture_relocate(sync, 3, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "outside cache sync", 0, 0);
    uint32_t cut[] = { 0xC0062D00, 1 };
    expect(xenos_capture_relocate(cut, 2, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "truncated packet", 0, 0);
    uint32_t one[] = { 0x40000000, 0, 0, 0 };
    expect(xenos_capture_relocate(one, 4, 0x08210000, 4096, 0x08310000, &bad) == XENOS_CAPTURE_COMMANDS, "type 1 packet", 0, 0);
    uint32_t odd[] = { 0x80000000 };
    expect(xenos_capture_relocate(odd, 1, 0x08210000, 4096, 0x08311000, &bad) == XENOS_CAPTURE_HEADER, "a move that is not 8 KiB", 0, 0);
    expect(xenos_capture_relocate(odd, 1, 0x08210000, 4096, 0x08312000, &bad) == XENOS_CAPTURE_OK, "a move by 8 KiB", 0, 0);
  }
  printf("test-capture: %s (%u checks, %u failures, %u relocated batches)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures, pairs);
  return gFailures != 0;
}
