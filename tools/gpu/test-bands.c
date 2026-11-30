/*
 * test-bands: host test of drawing in bands (libxenos/xenos_bands.c, xenos_band_tests.c, GPU plan step 2.4).
 * A small model of the GPU executes the command words: viewport, scissor, EDRAM mapped by tiles, depth test,
 * resolve into a tiled picture. Its picture is compared with the rectangles and with the picture drawn without bands.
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

/* ---- The model ---- */

enum { kTilePixels = 80 * 16 };
typedef struct {
  uint32_t *memory, gpu, words;      /* the allocation */
  uint32_t regs[0x4000], fetch[192];
  uint32_t (*edram)[kTilePixels];
  uint8_t owner[XENOS_EDRAM_TILES];  /* 0 unused, 1 colour, 2 depth in the current picture */
  const char *error;
  uint32_t draws;
} Model;

static void fail(Model *m, const char *what) {
  if (!m->error) m->error = what;
}

static float asFloat(uint32_t v) {
  float f;
  memcpy(&f, &v, 4);
  return f;
}

static uint32_t *tilePixel(Model *m, uint32_t base, uint32_t pitch, uint32_t x, uint32_t y, int owner) {
  uint32_t tile = base + (y / 16) * (pitch / 80) + x / 80;
  if (tile >= XENOS_EDRAM_TILES) {
    fail(m, "EDRAM tile out of range");
    return NULL;
  }
  if (m->owner[tile] != 0 && m->owner[tile] != owner) fail(m, "colour and depth share an EDRAM tile");
  m->owner[tile] = (uint8_t)owner;
  return &m->edram[tile][(y % 16) * 80 + x % 80];
}

static uint32_t *vertexWord(Model *m, uint32_t pair, uint32_t byte) {
  uint32_t address = (m->fetch[2 * pair] & ~3U) + byte, size = (m->fetch[2 * pair + 1] >> 2 & 0xFFFFFF) * 4;
  if (byte >= size || address < m->gpu || (address - m->gpu) / 4 >= m->words) {
    fail(m, "vertex fetch outside");
    return NULL;
  }
  return &m->memory[(address - m->gpu) / 4];
}

typedef struct { float x, y, z; uint32_t color; } Vertex;

static Vertex vertexAt(Model *m, uint32_t pair, uint32_t stride, uint32_t index) {
  Vertex v = { 0, 0, 0, 0 };
  float p[8] = { 0 };
  uint32_t values = stride == 12 ? 3 : 8;
  for (uint32_t i = 0; i < values; i++) {
    uint32_t *w = vertexWord(m, pair, index * stride + 4 * i);
    if (w == NULL) return v;
    p[i] = asFloat(*w);
  }
  v.x = asFloat(m->regs[0x2110]) + asFloat(m->regs[0x210f]) * p[0];
  v.y = asFloat(m->regs[0x2112]) + asFloat(m->regs[0x2111]) * p[1];
  v.z = p[2];
  if (values == 8) {
    v.color = 0xff000000u;
    for (int i = 0; i < 3; i++) v.color |= (uint32_t)(p[4 + i] * 255.0f + 0.5f) << (16 - 8 * i);
  }
  return v;
}

static void rasterize(Model *m, const Vertex v[3], int copy) {
  uint32_t scissorL = m->regs[0x2081] & 0x7FFF, scissorT = m->regs[0x2081] >> 16 & 0x7FFF;
  uint32_t scissorR = m->regs[0x2082] & 0x7FFF, scissorB = m->regs[0x2082] >> 16 & 0x7FFF;
  uint32_t screenR = m->regs[0x200f] & 0x7FFF, screenB = m->regs[0x200f] >> 16 & 0x7FFF;
  uint32_t pitch = m->regs[0x2000] & 0x3FFF, colorBase = m->regs[0x2001] & 0xFFF, depthBase = m->regs[0x2002] & 0xFFF;
  uint32_t control = m->regs[0x2200];
  double area = (double)(v[1].x - v[0].x) * (v[2].y - v[0].y) - (double)(v[2].x - v[0].x) * (v[1].y - v[0].y);
  if (screenR < scissorR) scissorR = screenR;
  if (screenB < scissorB) scissorB = screenB;
  if (area == 0) return;
  for (uint32_t y = scissorT; y < scissorB; y++) {
    for (uint32_t x = scissorL; x < scissorR; x++) {
      double cx = x + 0.5, cy = y + 0.5, w[3];
      int inside = 1;
      for (int i = 0; i < 3 && inside; i++) {
        int j = (i + 1) % 3, k = (i + 2) % 3;
        w[i] = ((v[j].x - cx) * (v[k].y - cy) - (v[k].x - cx) * (v[j].y - cy)) / area;
        inside = w[i] >= 0;
      }
      if (!inside) continue;
      if (copy) {
        fail(m, "copy drawn as colour");
        return;
      }
      float z = (float)(w[0] * v[0].z + w[1] * v[1].z + w[2] * v[2].z);
      uint32_t zBits;
      memcpy(&zBits, &z, 4);
      if (control & 2) {
        uint32_t *depth = tilePixel(m, depthBase, pitch, x, y, 2);
        uint32_t func = control >> 4 & 7;
        if (depth == NULL) return;
        if (!(func == 7 || (func == 1 && z < asFloat(*depth)))) continue;
        if (control & 4) *depth = zBits;
      }
      uint32_t *pixel = tilePixel(m, colorBase, pitch, x, y, 1);
      if (pixel == NULL) return;
      *pixel = v[0].color;
    }
  }
}

static void resolve(Model *m, uint32_t pixelsAcross, uint32_t rows) {
  uint32_t base = m->regs[0x2319], destPitch = m->regs[0x231a] & 0x3FFF, destRows = m->regs[0x231a] >> 16;
  uint32_t pitch = m->regs[0x2000] & 0x3FFF, colorBase = m->regs[0x2001] & 0xFFF;
  if (destPitch % 32 || destRows % 32) fail(m, "resolve destination not aligned");
  if (base % 4096) fail(m, "resolve base not aligned to 4 KiB");
  if (pixelsAcross % 8 || rows % 8) fail(m, "resolve not in blocks of 8 x 8");
  if (pixelsAcross > destPitch || rows > destRows) fail(m, "resolve larger than its destination");
  if (pixelsAcross > pitch) fail(m, "resolve wider than the EDRAM pitch");
  for (uint32_t y = 0; y < rows; y++)
    for (uint32_t x = 0; x < pixelsAcross; x++) {
      uint32_t block = (y / 32) * (destPitch / 32) + x / 32;
      uint32_t address = base + (block * 1024 + xenos_tile_word(x % 32, y % 32)) * 4;
      uint32_t *pixel = tilePixel(m, colorBase, pitch, x, y, 1);
      if (pixel == NULL) return;
      if (address < m->gpu || (address - m->gpu) / 4 >= m->words) {
        fail(m, "resolve outside the memory");
        return;
      }
      m->memory[(address - m->gpu) / 4] = *pixel;
    }
}

static void draw(Model *m, uint32_t prim, uint32_t count) {
  uint32_t mode = m->regs[0x2208] & 7;
  m->draws++;
  if (mode == XENOS_EDRAM_COPY) {
    Vertex a = vertexAt(m, 60, 12, 0), b = vertexAt(m, 60, 12, 1), c = vertexAt(m, 60, 12, 2);
    uint32_t right = m->regs[0x2082] & 0x7FFF, bottom = m->regs[0x2082] >> 16 & 0x7FFF;
    float l = a.x < b.x ? a.x : b.x, t = c.y < a.y ? c.y : a.y, r = a.x > b.x ? a.x : b.x, bottomEdge = c.y > a.y ? c.y : a.y;
    if (prim != XENOS_PRIM_RECTLIST) fail(m, "copy without a rectangle");
    if (l != 0 || t != 0 || r != right || bottomEdge != bottom) fail(m, "the resolve rectangle does not cover the band");
    resolve(m, right, bottom);
    return;
  }
  if (prim != XENOS_PRIM_TRILIST) {
    fail(m, "unexpected primitive");
    return;
  }
  for (uint32_t i = 0; i + 3 <= count; i += 3) {
    Vertex v[3];
    for (int k = 0; k < 3; k++) v[k] = vertexAt(m, 60, 32, i + k);
    if (m->error) return;
    rasterize(m, v, 0);
  }
}

static void setRegister(Model *m, uint32_t reg, uint32_t value) {
  if (reg < 0x4000) m->regs[reg] = value;
}

static void run(Model *m, const uint32_t *w, uint32_t count) {
  for (uint32_t i = 0; i < count && !m->error;) {
    uint32_t header = w[i], n = ((header >> 16) & 0x3FFF) + 1;
    const uint32_t *body = &w[i + 1];
    if (header >> 30 == 0) {
      for (uint32_t k = 0; k < n; k++) setRegister(m, (header & 0x7FFF) + ((header & 0x8000) ? 0 : k), body[k]);
    } else if (header >> 30 == 3) {
      uint32_t op = header >> 8 & 0xFF;
      if (op == XENOS_OP_SET_CONSTANT && body[0] >> 16 == 4)
        for (uint32_t k = 1; k < n; k++) setRegister(m, 0x2000 + (body[0] & 0xFFFF) + k - 1, body[k]);
      else if (op == XENOS_OP_SET_CONSTANT && body[0] >> 16 == 1)
        for (uint32_t k = 1; k < n; k++) m->fetch[(body[0] & 0xFFFF) + k - 1] = body[k];
      else if (op == XENOS_OP_DRAW_INDX)
        draw(m, body[1] & 0x3F, body[1] >> 16);
    }
    i += header >> 30 == 2 ? 1 : 1 + n;
  }
}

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
  run(&m, memory + kCommandOffset / 4, count);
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
