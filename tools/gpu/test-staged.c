/*
 * test-staged: host test of the staged tests (libxenos/xenos_staged_tests.c, GPU plan step 2.2): the
 * commands pass XenosGPU's address check, verification accepts the reference and rejects a wrong pixel,
 * "dump NAME SEED" prints a batch's words, and "hash NAME COUNT" prints the reference hashes in ChatGPT's form, for a comparison with its programs.
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -o test-staged tools/gpu/test-staged.c libxenos/xenos_cmd.c \
 *       libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c libxenos/xenos_quad_tests.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_2d_tests.c libxenos/xenos_2d_catalog.c libxenos/xenos_tests.c \
 *       XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_staged_tests.h"
#include "XenosCommandCheck.h"

static uint32_t memory[XENOS_TEST_MEMORY / 4];

static uint32_t chatHash(uint32_t hash, uint8_t value) { return (hash ^ value) * 16777619u; }

/* The vertex tests: the main picture at the readback, the control picture at 0x7000 (if there is one). */
static unsigned vertexTest(XenosTestMemory *m, uint32_t t, uint32_t seed, unsigned *accepted, unsigned *tried) {
  static XenosTestReport r, wrong;
  const XenosTest *test = &xenos_staged_tests[t];
  const int indexed = !strcmp(test->name, "indexedquad");
  const int two = strcmp(test->source, "gpu-color-triangle") != 0 && !indexed;
  static uint32_t control[1024], first[1024];
  unsigned failures = 0;
  memset(memory + XENOS_TEST_READBACK / 4, 0, 4096);
  memset(memory + 0x7000 / 4, 0, 4096);
  if (!test->verify(m, seed, &r) && r.mismatches == 0) failures++;
  /* The report holds the main reference while the main picture is wrong, and the control's once the main is right. */
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++)
      memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = first[y * 32 + x] = r.reference[y * 32 + x];
  if (two) {
    test->verify(m, seed, &r);
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        control[y * 32 + x] = r.reference[y * 32 + x];
        memory[0x7000 / 4 + xenos_tile_word(x, y)] = control[y * 32 + x];
      }
  }
  if (!test->verify(m, seed, &r)) {
    printf("FAIL %s seed %u: its own reference is rejected (%u mismatches)\n", test->name, seed, r.mismatches);
    failures++;
  }
  for (int area = 0; area < (two ? 2 : 1); area++) {
    uint32_t at = (area ? 0x7000 : XENOS_TEST_READBACK) / 4 + xenos_tile_word((seed * 7) % 32, (seed * 11) % 32);
    uint32_t keep = memory[at];
    memory[at] ^= 0x00800000;
    if (test->verify(m, seed, &wrong)) {
      printf("FAIL %s seed %u: a wrong pixel is accepted (area %d)\n", test->name, seed, area);
      failures++;
    }
    memory[at] = keep;
  }
  /* Without the feature: the control's picture instead (no depth test, no blending), or the flat first colour. */
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++) {
      uint32_t *pixel = &memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)];
      if (two) *pixel = control[y * 32 + x];
      else if (*pixel != 0xff4cb237u) *pixel = r.reference[4 * 32 + 4];
    }
  *accepted += test->verify(m, seed, &wrong);
  (*tried)++;
  if (indexed) {                                         /* as if the GPU ignored the indices: vertices 0, 1, 2 */
    static uint32_t words[XENOS_TEST_COMMAND_WORDS];
    XenosCmd cmd;
    xenos_cmd_init(&cmd, words, XENOS_TEST_COMMAND_WORDS);
    test->build(m, seed, &cmd);
    float v[3][8];
    for (int i = 0; i < 3; i++)
      for (int k = 0; k < 8; k++) {
        uint32_t word = memory[(0x3000 + 32 * i + 4 * k) / 4];
        memcpy(&v[i][k], &word, 4);
      }
    float px[3], py[3];
    for (int i = 0; i < 3; i++) { px[i] = 16 + 16 * v[i][0]; py[i] = 16 - 16 * v[i][1]; }
    float area = (px[1] - px[0]) * (py[2] - py[0]) - (px[2] - px[0]) * (py[1] - py[0]);
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        float cx = x + 0.5f, cy = y + 0.5f, w[3];
        uint32_t color = 0xff4cb237u;
        for (int i = 0; i < 3 && area != 0; i++) {
          int j = (i + 1) % 3, k = (i + 2) % 3;
          w[i] = ((px[j] - cx) * (py[k] - cy) - (px[k] - cx) * (py[j] - cy)) / area;
        }
        if (area != 0 && w[0] >= 0 && w[1] >= 0 && w[2] >= 0) {
          color = 0xff000000u;
          for (int c = 0; c < 3; c++) {
            float value = (w[0] * v[0][4 + c] + w[1] * v[1][4 + c] + w[2] * v[2][4 + c]) * 255 + 0.5f;
            color |= (uint32_t)value << (16 - 8 * c);
          }
        }
        memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = color;
      }
    *accepted += test->verify(m, seed, &wrong);
    (*tried)++;
  }
  if (!strcmp(test->name, "texturepass")) {              /* the source unmirrored instead of the sampled picture */
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = first[y * 32 + x];
        memory[0x7000 / 4 + xenos_tile_word(x, y)] = first[y * 32 + x] == 0xff4cb237u ? 0xff213447u : first[y * 32 + x];
      }
    *accepted += test->verify(m, seed, &wrong);
    (*tried)++;
  }
  return failures;
}

/* The App submission tests: the picture must be right to the pixel, and pictures without the quad or with
   the quad one pixel off must not pass. */
static unsigned quadTest(XenosTestMemory *m, uint32_t t, uint32_t seed, unsigned *accepted, unsigned *tried) {
  static XenosTestReport r, wrong;
  static uint32_t reference[1024];
  const XenosTest *test = &xenos_staged_tests[t];
  unsigned failures = 0;
  memset(memory + XENOS_TEST_READBACK / 4, 0, 4096);
  test->verify(m, seed, &r);
  for (int i = 0; i < 1024; i++) reference[i] = r.reference[i];
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 32; x++) memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = reference[y * 32 + x];
  if (!test->verify(m, seed, &r)) {
    printf("FAIL %s seed %u: its own reference is rejected\n", test->name, seed);
    failures++;
  }
  uint32_t at = XENOS_TEST_READBACK / 4 + xenos_tile_word((seed * 7) % 32, (seed * 11) % 32), keep = memory[at];
  memory[at] ^= 0x00800000;
  if (test->verify(m, seed, &wrong)) {
    printf("FAIL %s seed %u: a wrong pixel is accepted\n", test->name, seed);
    failures++;
  }
  memory[at] = keep;
  for (int variant = 0; variant < 2; variant++) {      /* clear colour only; everything one pixel to the right */
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] =
            variant == 0 ? 0xff4cb237u : (x == 0 ? 0xff4cb237u : reference[y * 32 + x - 1]);
    *accepted += test->verify(m, seed, &wrong);
    (*tried)++;
  }
  return failures;
}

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
  unsigned failures = 0, unfiltered = 0, tried = 0;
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
      if (!strcmp(xenos_staged_tests[t].group, "2D")) {   /* test-2d.c runs these on the GPU model */
        continue;
      }
      if (!strcmp(xenos_staged_tests[t].group, "App submission")) {
        failures += quadTest(&m, t, seed, &unfiltered, &tried);
        continue;
      }
      if (!strcmp(xenos_staged_tests[t].source, "gpu-color-triangle") || !strcmp(xenos_staged_tests[t].group, "Composition") ||
          !strcmp(xenos_staged_tests[t].group, "Presentation")) {
        failures += vertexTest(&m, t, seed, &unfiltered, &tried);
        continue;
      }
      /* Verification: the reference written into the readback passes; any one wrong pixel fails. */
      /* The later tests build on the depth test's picture, so its reference goes into the readback first. */
      const char *name = xenos_staged_tests[t].name;
      int later = t > 4, mip = !strcmp(name, "mipmap") || !strcmp(name, "trilinear"), aniso = !strcmp(name, "anisotropic");
      const XenosTest *one = later ? &xenos_staged_tests[4] : &xenos_staged_tests[t];
      one->verify(&m, seed, &r);
      for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
          memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(x, y)] = r.reference[y * 32 + x];
      if (mip) {
        for (int y = 0; y < 32; y++)
          for (int x = 0; x < 32; x++)
            memory[0x8000 / 4 + xenos_tile_word(x, y)] =
                x >= 16 && y < 16 ? memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(2 * (x - 16), 2 * y)] : 0xff213447u;
      }
      if (later) {
        /* A test's own expected picture, written back until it settles (trilinear's middle region follows
           from the two others). */
        for (int round = 0; round < 3; round++) {
          xenos_staged_tests[t].verify(&m, seed, &r);
          for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++)
              memory[0x7000 / 4 + xenos_tile_word(x, y)] = r.reference[y * 32 + x];
        }
      }
      if (!xenos_staged_tests[t].verify(&m, seed, &r)) {
        printf("FAIL %s seed %u: its own reference is rejected (%u mismatches)\n", name, seed, r.mismatches);
        failures++;
      }
      uint32_t at = (later ? 0x7000 : XENOS_TEST_READBACK) / 4 + xenos_tile_word((seed * 7) % 32, (seed * 11) % 32);
      uint32_t keep = memory[at];
      memory[at] ^= 0x00800000;      /* 128 in red: past every test's tolerance, the stripes' thresholds included */
      if (xenos_staged_tests[t].verify(&m, seed, &r)) {
        printf("FAIL %s seed %u: a wrong pixel is accepted\n", name, seed);
        failures++;
      }
      memory[at] = keep;
      /* A GPU without the feature must be rejected. */
      if (later) {
        static uint32_t saved[1024];
        for (int k = 0; k < 1024; k++) saved[k] = memory[0x7000 / 4 + k];
        if (aniso) {            /* no anisotropy: the second tilted quad is grey too */
          for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++)
              if (r.reference[y * 32 + x] == 0xff0060a0u + (16u << 16) || r.reference[y * 32 + x] == 0xff0060a0u + (240u << 16))
                memory[0x7000 / 4 + xenos_tile_word(x, y)] = 0xff0060a0u + (128u << 16);
        } else if (mip) {       /* no mips: every region samples level 0, point sampled */
          for (int y = 1; y < 17; y++)
            for (int x = 1; x < (strcmp(name, "mipmap") ? 29 : 17); x++) {
              int u = strcmp(name, "mipmap") ? 5 + (x < 9 ? x - 1 : x < 19 ? x - 11 : x - 21) : 31 - 2 * (x - 1);
              int v = strcmp(name, "mipmap") ? 6 + y - 1 : 2 * (y - 1);
              memory[0x7000 / 4 + xenos_tile_word(x, y)] = memory[XENOS_TEST_READBACK / 4 + xenos_tile_word(u & 31, v & 31)];
            }
        }
        if (mip || aniso) {
          unfiltered += xenos_staged_tests[t].verify(&m, seed, &r);
          tried++;
        }
        for (int k = 0; k < 1024; k++) memory[0x7000 / 4 + k] = saved[k];
      }
    }
    if (tried) printf("%-15s without the feature: %u of %u pictures accepted\n", xenos_staged_tests[t].name, unfiltered, tried);
    failures += unfiltered;
    unfiltered = tried = 0;
  }
  printf("test-staged: %s (%u failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}
