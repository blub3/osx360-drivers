/*
 * test-bands: host test of drawing in bands (libxenos/xenos_bands.c, xenos_band_tests.c, GPU plan step 2.4).
 * The GPU model (gpu-model.h) executes the command words. Its picture is compared with the rectangles and with the picture drawn without bands.
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -o test-bands tools/gpu/test-bands.c libxenos/xenos_bands.c \
 *       libxenos/xenos_band_tests.c libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c \
 *       libxenos/xenos_vertex_tests.c libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_band_tests.h"
#include "xenos_edram.h"
#include "XenosCommandCheck.h"

static unsigned gChecks, gFailures;

static void expect(int ok, const char *what, uint32_t a, uint32_t b) {
  gChecks++;
  if (!ok) {
    if (gFailures < 20) printf("FAIL: %s (%u, %u)\n", what, a, b);
    gFailures++;
  }
}

#include "gpu-model.h"

/* ---- Tests ---- */

enum { kRectOffset = 0x1000, kVertexOffset = 0x2000, kCommandOffset = 0x12000, kDestOffset = 0x40000 };
enum { kMaxWords = 4096 };

static void planTests(void) {
  XenosBands p;
  for (uint32_t w = 1; w <= 2048; w = w < 100 ? w + 13 : w + 61)
    for (uint32_t h = 1; h <= 2048; h = h < 100 ? h + 11 : h + 53)
      for (int depth = 0; depth < 2; depth++) {
        uint32_t covered = 0, tilesPerRow = (w + 79) / 80;
        if (!xenos_bands_plan(&p, w, h, depth)) {
          expect(0, "plan refused", w, h);
          continue;
        }
        for (uint32_t b = 0; b < p.bands; b++) {
          expect(xenos_band_top(&p, b) == covered && xenos_band_top(&p, b) % 32 == 0, "band start", w, h);
          expect(xenos_band_height(&p, b) > 0 && xenos_band_height(&p, b) <= p.bandRows, "band height", w, h);
          covered += xenos_band_height(&p, b);
        }
        expect(covered == h, "every row once", w, h);
        expect(p.bandRows % 32 == 0 && p.tilesPerBand == tilesPerRow * (p.bandRows / 16), "tiles of a band", w, h);
        expect((depth ? 2 : 1) * p.tilesPerBand <= XENOS_EDRAM_TILES, "fits in EDRAM", w, h);
        expect(!depth || (p.depthTile >= p.colorTile + p.tilesPerBand), "colour and depth apart", w, h);
        expect(p.destPitch % 32 == 0 && p.destPitch >= w && p.destRows >= h && p.destBytes == p.destPitch * p.destRows * 4, "picture", w, h);
      }
  expect(xenos_bands_plan(&p, 1920, 1080, 1) && p.bands == 2 && p.bandRows == 544 && p.edramPitch == 1920 &&
         xenos_band_height(&p, 1) == 536, "1080p with depth in two bands", p.bands, p.bandRows);
  expect(xenos_bands_plan(&p, 1920, 1080, 0) && p.bands == 1, "1080p colour in one band", p.bands, p.bandRows);
  expect(xenos_bands_plan(&p, 1280, 720, 1) && p.bands == 1, "720p with depth in one band", p.bands, p.bandRows);
  expect(!xenos_bands_plan(&p, 0, 100, 1) && !xenos_bands_plan(&p, 100, 0, 1), "a size of 0", 0, 0);
  expect(!xenos_bands_plan(&p, 8193, 100, 1) && !xenos_bands_plan(&p, 100, 8193, 1), "larger than 8,192", 0, 0);
  expect(xenos_bands_plan(&p, 8192, 8192, 0), "8,192 x 8,192 colour", p.bands, 0);
  expect(!xenos_bands_plan_forced(&p, 160, 200, 1, 0), "no bands", 0, 0);
  expect(xenos_bands_plan_forced(&p, 1920, 1080, 1, 4) && p.bands == 4 && p.bandRows == 288 && p.depthTile == p.tilesPerBand, "four bands of 1080p", p.bands, p.bandRows);
  expect(!xenos_bands_plan_forced(&p, 1920, 1080, 1, 1) && xenos_bands_plan_forced(&p, 1920, 1080, 0, 1), "one band of 1080p only without depth", p.bands, 0);
}

static uint32_t gMemoryWords;

/* Draws the scene with a given number of bands (0: as planned); returns the model's error or the picture's problem. */
static const char *drawScene(uint32_t width, uint32_t height, int depth, uint32_t seed, uint32_t bands, uint32_t *memory,
                             uint32_t *draws) {
  static Model m;
  static uint32_t (*edram)[kTilePixels];
  XenosBands plan;
  XenosBandScene scene;
  XenosCmd cmd;
  if (edram == NULL) edram = malloc(XENOS_EDRAM_TILES * sizeof *edram);
  if (bands == 0 ? !xenos_bands_plan(&plan, width, height, depth) : !xenos_bands_plan_forced(&plan, width, height, depth, bands))
    return bands == 0 ? "plan" : NULL;                    /* a division that does not fit: nothing to compare */
  XenosBandMemory bm = { 0x08210000, memory, kRectOffset, kVertexOffset, kDestOffset };
  xenos_band_scene(&scene, &plan, seed);
  memset(memory, 0, gMemoryWords * 4);
  xenos_cmd_init(&cmd, memory + kCommandOffset / 4, kMaxWords);
  uint32_t count = xenos_band_build(&bm, &plan, &scene, &cmd);
  XenosCheckRegion region = { bm.gpu, gMemoryWords * 4 };
  XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
  XenosCheckResult check;
  if (count == 0) return "overflow";
  if (xenosCheckCommands(memory + kCommandOffset / 4, count, &context, &check) != kXenosCheckOK) return "address check";
  if (check.resolves != plan.bands) return "resolves";
  memset(&m, 0, sizeof m);
  memset(edram, 0xA5, XENOS_EDRAM_TILES * sizeof *edram);
  m.memory = memory;
  m.gpu = bm.gpu;
  m.words = gMemoryWords;
  m.edram = edram;
  runModel(&m, memory + kCommandOffset / 4, count);
  if (m.error) return m.error;
  *draws = m.draws;
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++)
      if (memory[kDestOffset / 4 + xenos_band_word(&plan, x, y)] != xenos_band_expected(&plan, &scene, x, y)) return "wrong pixel";
  return NULL;
}

int main(int argc, char **argv) {
  static const uint32_t sizes[][2] = { { 64, 64 }, { 100, 90 }, { 160, 200 }, { 320, 240 }, { 333, 271 } };
  uint32_t *memory, draws = 0;
  (void)argc;
  (void)argv;
  planTests();
  gMemoryWords = (kDestOffset + 4 * 1920 * 1088) / 4;
  memory = malloc(gMemoryWords * 4);
  for (uint32_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++)
    for (uint32_t seed = 1; seed <= 40; seed++)
      for (int depth = 0; depth < 2; depth++)
        for (uint32_t bands = 0; bands <= 5; bands++) {
          const char *problem = drawScene(sizes[s][0], sizes[s][1], depth, seed, bands, memory, &draws);
          if (problem) printf("  %ux%u depth %d seed %u bands %u: %s\n", sizes[s][0], sizes[s][1], depth, seed, bands, problem);
          expect(problem == NULL, "the scene in bands", seed, bands);
        }
  /* The sizes of the real thing. */
  for (uint32_t seed = 1; seed <= 3; seed++) {
    expect(drawScene(1920, 1080, 1, seed, 0, memory, &draws) == NULL && draws == 2 * 3, "1080p with depth", seed, draws);
    expect(drawScene(1280, 720, 1, seed, 2, memory, &draws) == NULL, "720p with depth in two bands", seed, draws);
    expect(drawScene(1920, 1080, 0, seed, 0, memory, &draws) == NULL, "1080p without depth", seed, draws);
  }
  /* The address check refuses a band whose destination starts one block row too far (the end of the memory). */
  {
    XenosBands plan;
    XenosBandScene scene;
    XenosCmd cmd;
    XenosBandMemory bm = { 0x08210000, memory, kRectOffset, kVertexOffset, kDestOffset };
    xenos_bands_plan(&plan, 1920, 1080, 1);
    xenos_band_scene(&scene, &plan, 1);
    xenos_cmd_init(&cmd, memory + kCommandOffset / 4, kMaxWords);
    uint32_t count = xenos_band_build(&bm, &plan, &scene, &cmd);
    XenosCheckRegion region = { bm.gpu, kDestOffset + plan.destBytes };
    XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
    XenosCheckResult check;
    expect(xenosCheckCommands(memory + kCommandOffset / 4, count, &context, &check) == kXenosCheckOK, "exactly enough memory", check.reason, check.word);
    region.size -= 4096;
    expect(xenosCheckCommands(memory + kCommandOffset / 4, count, &context, &check) == kXenosCheckResolveTarget, "one page too little", check.reason, check.word);
  }
  printf("test-bands: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
