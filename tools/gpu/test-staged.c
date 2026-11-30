/*
 * test-staged: host test of the staged tests (libxenos/xenos_staged_tests.c, GPU plan step 2.2): the
 * commands pass XenosGPU's address check, verification accepts the reference and rejects a wrong pixel,
 * "dump NAME SEED" prints a batch's words, and "hash NAME COUNT" prints the reference hashes in ChatGPT's form, for a comparison with its programs.
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -o test-staged tools/gpu/test-staged.c libxenos/xenos_cmd.c \
 *       libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_staged_tests.c libxenos/xenos_tests.c \
 *       XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_staged_tests.h"
#include "XenosCommandCheck.h"

static uint32_t memory[XENOS_TEST_MEMORY / 4];

static uint32_t chatHash(uint32_t hash, uint8_t value) { return (hash ^ value) * 16777619u; }

int main(int argc, char **argv) {
  XenosTestMemory m = { 0x08400000, memory };
  static XenosTestReport r;
  if (argc == 4 && !strcmp(argv[1], "hash")) {
    for (uint32_t t = 0; t < xenos_staged_test_count; t++) {
      if (strcmp(xenos_staged_tests[t].name, argv[2])) continue;
      for (uint32_t seed = 1; seed <= (uint32_t)atoi(argv[3]); seed++) {
        memset(&r, 0, sizeof r);
        memset(memory, 0, sizeof memory);
        xenos_staged_tests[t].verify(&m, seed, &r);      /* fills the reference; the memory is zero */
        uint32_t hash = 2166136261u;
        for (int y = 0; y < 32; y++)
          for (int x = 0; x < 32; x++) {
            /* ChatGPT hashes the RGB of the pixels either quad covers. */
            if (!((x >= 2 && x < 18 && y >= 3 && y < 19) || (x >= 11 && x < 29 && y >= 9 && y < 29))) continue;
            uint32_t c = r.reference[y * 32 + x];
            /* Its programs skip a pixel covered by neither quad after clipping. */
            int back = x >= 2 && x < 18 && y >= 3 && y < 19;
            if (!back && c == 0xff4cb237u) { continue; }
            hash = chatHash(chatHash(chatHash(hash, c >> 16), c >> 8), c);
          }
        printf("%u %08x\n", seed, hash);
      }
      return 0;
    }
    return 2;
  }
  if (argc == 4 && !strcmp(argv[1], "dump")) {           /* for tools/gpu/pm4-decode.py */
    for (uint32_t t = 0; t < xenos_staged_test_count; t++) {
      static uint32_t words[XENOS_TEST_COMMAND_WORDS];
      XenosCmd cmd;
      if (strcmp(xenos_staged_tests[t].name, argv[2])) continue;
      xenos_cmd_init(&cmd, words, XENOS_TEST_COMMAND_WORDS);
      uint32_t count = xenos_staged_tests[t].build(&m, (uint32_t)atoi(argv[3]), &cmd);
      for (uint32_t i = 0; i < count; i++) printf("%08x\n", words[i]);
      return 0;
    }
    return 2;
  }
  unsigned failures = 0;
  for (uint32_t t = 0; t < xenos_staged_test_count; t++) {
    for (uint32_t seed = 0; seed < 200; seed++) {
      static uint32_t words[XENOS_TEST_COMMAND_WORDS];
      XenosCmd cmd;
      memset(memory, 0, sizeof memory);
      xenos_cmd_init(&cmd, words, XENOS_TEST_COMMAND_WORDS);
      uint32_t count = xenos_staged_tests[t].build(&m, seed, &cmd);
      XenosCheckRegion region = { m.gpu, XENOS_TEST_MEMORY };
      uint8_t used = 0;
      XenosCheckContext context = { 1920, 1080, &region, 1, &used };
      XenosCheckResult result;
      uint32_t reason = xenosCheckCommands(words, count, &context, &result);
      if (count == 0 || reason != kXenosCheckOK) {
        printf("FAIL %s seed %u: %u words, check reason %u at %u, detail 0x%08x\n", xenos_staged_tests[t].name, seed,
               count, reason, result.word, result.detail);
        failures++;
        break;
      }
      if (seed == 0) printf("%-15s %u words, %u draws, %u resolves\n", xenos_staged_tests[t].name, count, result.draws,
                            result.resolves);
      /* Verification: the reference written into the readback passes; any one wrong pixel fails. */
      /* The two-pass tests: the first picture is the depth test's reference, then the second follows from it. */
      int twoPass = !strcmp(xenos_staged_tests[t].name, "rendertexture") || !strcmp(xenos_staged_tests[t].name, "bilinear");
      const XenosTest *one = twoPass ? &xenos_staged_tests[4] : &xenos_staged_tests[t];
      one->verify(&m, seed, &r);
      for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
          memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = r.reference[y * 32 + x];
      if (twoPass) {
        xenos_staged_tests[t].verify(&m, seed, &r);
        for (int y = 0; y < 32; y++)
          for (int x = 0; x < 32; x++)
            memory[0x7000 / 4 + xenos_tile_word(x, y)] = r.reference[y * 32 + x];
      }
      if (!xenos_staged_tests[t].verify(&m, seed, &r)) failures++;
      uint32_t at = (twoPass ? 0x7000 : XENOS_TEST_READBACK) / 4 + xenos_tile_word((seed * 7) % 32, (seed * 11) % 32), keep = memory[at];
      memory[at] ^= 0x00040000;
      if (xenos_staged_tests[t].verify(&m, seed, &r) || r.mismatches != 1) failures++;
      memory[at] = keep;
    }
  }
  printf("test-staged: %s (%u failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}
