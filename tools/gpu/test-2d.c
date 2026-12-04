/*
 * test-2d: host test of the 2D operations (libxenos/xenos_2d.c, GPU plan step 2.5). The GPU model (gpu-model.h) runs
 * the command words; after every operation the surfaces must equal a CPU implementation, the pixels outside the rectangle
 * and the memory around the surfaces included.
 *
 *   gcc -std=c99 -Wall -I libxenos -I XenosGPU/src -I tools/gpu -o test-2d tools/gpu/test-2d.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c \
 *       libxenos/xenos_2d_tests.c libxenos/xenos_2d_catalog.c libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c \
 *       libxenos/xenos_edram.c XenosGPU/src/XenosCommandCheck.c -lm
 */
#include <stdio.h>
#include "gpu-model.h"
#include "xenos_2d_probe.h"
#include "xenos_2d_tests.h"
#include "xenos_2d_catalog.h"
#include "XenosCommandCheck.h"
#include "xenos_shader.h"
#include "xenos_sample.h"

static unsigned gChecks, gFailures;

static void expect(int ok, const char *what, uint32_t a, uint32_t b) {
  gChecks++;
  if (!ok) {
    if (gFailures < 20) printf("FAIL: %s (%u, %u)\n", what, a, b);
    gFailures++;
  }
}

enum { kGpu = 0x08210000, kGuard = 4096, kCommands = 0x10000, kScratch = 0x20000, kWords = 8192 };

/* The allocation: commands, scratch, then two surfaces with a guard page before, between and after. */
typedef struct {
  uint32_t *memory, *copy, words;
  Xenos2DSurface surface[2];
  uint32_t offset[2];                /* of the surfaces, bytes */
  uint32_t *pixels[2];               /* what the surfaces should hold, by word index */
  uint32_t count[2];                 /* their words */
  Xenos2DScratch scratch;
  uint8_t dirty[8192];               /* the model's cache state, kept between batches */
} World;

static uint32_t rnd(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

/* Surface 1 is linear in the given format, with a pitch of extra whole rows of 256 bytes, or tiled. */
static void worldInitFormat(World *w, uint32_t w0, uint32_t h0, uint32_t w1, uint32_t h1, uint32_t seed, Xenos2DFormat format, uint32_t extra) {
  uint32_t bytes[2], at = kScratch + XENOS_2D_SCRATCH + kGuard, state = seed;
  bytes[0] = xenos_2d_surface_init(&w->surface[0], 0, w0, h0);
  w->offset[0] = at;
  at += bytes[0] + kGuard;
  if (format == XENOS_2D_TILED) {
    bytes[1] = xenos_2d_surface_init(&w->surface[1], 0, w1, h1);
  } else {
    uint32_t unit = 256 / xenos_2d_pixel_bytes(format);
    bytes[1] = xenos_2d_linear_init(&w->surface[1], 0, w1, h1, ((w1 + unit - 1) / unit + extra) * unit, format);
  }
  w->count[0] = bytes[0] / 4;
  w->count[1] = bytes[1] / 4;
  w->offset[1] = at;
  at += bytes[1] + kGuard;
  w->words = at / 4;
  w->memory = malloc(at);
  w->copy = malloc(at);
  for (int i = 0; i < 2; i++) w->surface[i].gpu = kGpu + w->offset[i];
  memset(w->dirty, 0, sizeof w->dirty);
  w->scratch.gpu = kGpu + kScratch;
  w->scratch.cpu = w->memory + kScratch / 4;
  for (uint32_t i = 0; i < w->words; i++) w->memory[i] = 0xD0D0D0D0u ^ i;      /* guards and padding: not plain values */
  for (int i = 0; i < 2; i++) {
    w->pixels[i] = malloc(w->count[i] * 4);
    for (uint32_t k = 0; k < w->count[i]; k++) {
      uint32_t value = rnd(&state) ^ rnd(&state) << 16;
      w->memory[w->offset[i] / 4 + k] = w->pixels[i][k] = value;
    }
  }
}

static void worldInit(World *w, uint32_t w0, uint32_t h0, uint32_t w1, uint32_t h1, uint32_t seed) {
  worldInitFormat(w, w0, h0, w1, h1, seed, XENOS_2D_TILED, 0);
}

static void worldFree(World *w) {
  free(w->memory);
  free(w->copy);
  free(w->pixels[0]);
  free(w->pixels[1]);
}

static void cpuApply(World *w, const Xenos2DOp *op, int dst, int src) {
  xenos_2d_cpu(op, w->pixels[dst], w->pixels[src]);
}

static uint32_t gPsConst;                     /* SQ_PS_CONST before the next batch, and after it */

/* Records and runs the operation: all chunks in one batch, or one batch per chunk. Returns a problem or NULL. */
static const char *gpuApply(World *w, const Xenos2DOp *op, int separate) {
  static Model m;
  static uint32_t (*edram)[kTilePixels];
  uint32_t total = xenos_2d_chunks(op);
  if (edram == NULL) edram = malloc(XENOS_EDRAM_TILES * sizeof *edram);
  if (total == 0) return "no chunks";
  for (uint32_t first = 0; first < total;) {
    uint32_t last = separate ? first + 1 : total;
    XenosCmd cmd;
    uint32_t *commands = w->memory + kCommands / 4;
    xenos_cmd_init(&cmd, commands, kWords);
    for (uint32_t c = first; c < last; c++) {
      if (!xenos_2d_record(&cmd, op, c, &w->scratch)) return "record";
      if (cmd.overflow) return "overflow";
    }
    XenosCheckRegion region = { kGpu, w->words * 4 };
    XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
    XenosCheckResult check;
    if (xenosCheckCommands(commands, cmd.count > 4096 ? 4096 : cmd.count, &context, &check) != kXenosCheckOK || cmd.count > 4096)
      return "address check";
    memset(&m, 0, sizeof m);
    memset(edram, 0xA5, XENOS_EDRAM_TILES * sizeof *edram);
    m.memory = w->memory;
    m.gpu = kGpu;
    m.words = w->words;
    m.edram = edram;
    memcpy(m.dirty, w->dirty, sizeof m.dirty);
    m.regs[0x2308] = gPsConst;
    m.exactPositions = 1;
    if (op->alphaTest) m.regs[0x210e] = 0x3f800000u;       /* stale reference, the operation must write zero */
    runModel(&m, commands, cmd.count);
    if (gPsConst || xenos_2d_probe) gPsConst = m.regs[0x2308];
    memcpy(w->dirty, m.dirty, sizeof m.dirty);
    if (m.error) return m.error;
    if (op->alphaTest && (m.regs[0x210e] != 0 || (m.regs[0x2202] & 8))) return "alpha test state was not reset";
    first = last;
  }
  return NULL;
}

/* Compares the memory of the surfaces and the guards (everything outside commands and scratch). */
static int sameMemory(World *w) {
  for (uint32_t i = (kScratch + XENOS_2D_SCRATCH) / 4; i < w->words; i++) {
    uint32_t want = 0xD0D0D0D0u ^ i;
    for (int s = 0; s < 2; s++) {
      uint32_t first = w->offset[s] / 4, count = w->count[s];
      if (i >= first && i < first + count) want = w->pixels[s][i - first];
    }
    if (w->memory[i] != want) return 0;
  }
  return 1;
}

static void randomTests(uint32_t seeds, uint32_t operations) {
  for (uint32_t seed = 1; seed <= seeds; seed++) {
    World w;
    uint32_t state = seed * 2654435761u + 7;
    worldInit(&w, 8 + rnd(&state) % 693, 8 + rnd(&state) % 300, 8 + rnd(&state) % 300, 8 + rnd(&state) % 400, seed);
    for (uint32_t n = 0; n < operations; n++) {
      int dst, src;
      Xenos2DOp op;
      xenos_2d_random_op(w.surface, &state, n < 4 ? n + 1 : n == 4 ? XENOS_2D_SCROLLS : XENOS_2D_ANY, &op, &dst, &src);
      cpuApply(&w, &op, dst, src);
      const char *problem = gpuApply(&w, &op, n & 1);
      if (problem) {
        printf("  seed %u operation %u kind %d mode %d rect %u,%u,%u,%u: %s\n", seed, n, op.kind, op.mode, op.rect.left, op.rect.top,
               op.rect.right, op.rect.bottom, problem);
        expect(0, "operation", seed, n);
        break;
      }
      int same = sameMemory(&w);
      expect(same, "surfaces differ from the CPU", seed, n);
      if (!same) break;
    }
    worldFree(&w);
  }
}

static void formatTests(uint32_t seeds) {
  for (uint32_t seed = 1; seed <= seeds; seed++)
    for (uint32_t format = XENOS_2D_ARGB; format <= XENOS_2D_XRGB1555; format++) {
      World w;
      uint32_t state = seed * 2654435761u + format * 97;
      worldInitFormat(&w, 8 + rnd(&state) % 693, 8 + rnd(&state) % 300, 8 + rnd(&state) % 300, 8 + rnd(&state) % 400, seed, (Xenos2DFormat)format, rnd(&state) % 3);
      for (uint32_t n = 0; n < 8; n++) {
        Xenos2DOp op;
        int dst, src;
        uint32_t which = n % 2 && format <= XENOS_2D_BGRA ? XENOS_2D_BLENDED_COPIES : XENOS_2D_COPIES;
        do xenos_2d_random_op(w.surface, &state, which, &op, &dst, &src); while (dst != 0 || src != 1);
        cpuApply(&w, &op, dst, src);
        const char *problem = gpuApply(&w, &op, n & 1);
        expect(problem == NULL && sameMemory(&w), problem ? problem : "a linear source differs from the CPU", seed, format);
        if (problem || gFailures > 10) break;
      }
      worldFree(&w);
    }
}

/* Faded copies (step 4.3 g1b): tiled and both 8888 linear sources. The model rounds once at the end, as the reference. */
static void fadedTests(uint32_t seeds) {
  for (uint32_t seed = 1; seed <= seeds; seed++)
    for (uint32_t format = XENOS_2D_TILED; format <= XENOS_2D_BGRA; format++) {
      World w;
      uint32_t state = seed * 2654435761u + format * 89;
      worldInitFormat(&w, 8 + rnd(&state) % 693, 8 + rnd(&state) % 300, 8 + rnd(&state) % 300, 8 + rnd(&state) % 400, seed, (Xenos2DFormat)format, rnd(&state) % 3);
      for (uint32_t n = 0; n < 8; n++) {
        Xenos2DOp op;
        int dst, src;
        do xenos_2d_random_op(w.surface, &state, XENOS_2D_FADED, &op, &dst, &src); while (dst != 0 || src != 1);
        cpuApply(&w, &op, dst, src);
        gPsConst = 0x000E0120;
        const char *problem = gpuApply(&w, &op, n & 1);
        expect(gPsConst == 0x000E0120, "a faded copy leaves SQ_PS_CONST changed", seed, n);
        gPsConst = 0;
        expect(problem == NULL && sameMemory(&w), problem ? problem : "a faded copy differs from the CPU", seed, n);
        if (problem || gFailures > 10) break;
      }
      worldFree(&w);
    }
}

/* C2: stretched copies from a linear ARGB source, nearest and bilinear, clamped to src's width x height (which may be less than
   its pitch), magnified, shrunk, mirrored, off the edges; blended, faded or alpha-tested. The model samples from the
   interpolated texture coordinates as the hardware would (GL's rule, see gpu-model.h), the CPU reference by xenos_2d_sample
   from the op's mapping. Everything outside the rectangle exactly as before; inside: nearest exact (pixels whose sample lies
   within 1/1000 of a texel edge are left out: there float rounding picks a side), bilinear at most 1 off per channel. */
static unsigned compared, skipped, linearOff;
/* One stretched copy on the model and the CPU, compared as above; returns 0 when it could not be run. */
static int scaledOne(World *w, Xenos2DOp *op, int separate, uint32_t seed, uint32_t n) {
  const char *problem;
  cpuApply(w, op, 0, 1);
  problem = gpuApply(w, op, separate);
  expect(problem == NULL, problem ? problem : "", seed, n);
  if (problem) return 0;
  for (uint32_t y = op->rect.top; y < op->rect.bottom; y++)
    for (uint32_t x = op->rect.left; x < op->rect.right; x++) {
      const uint32_t word = xenos_2d_word(&op->dst, x, y), a = w->memory[w->offset[0] / 4 + word], b = w->pixels[0][word];
      const double s = op->s0 + (x + 0.5 - op->rect.left) * (double)op->ds, t = op->t0 + (y + 0.5 - op->rect.top) * (double)op->dt;
      unsigned worst = 0;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        const int d = (int)(a >> shift & 255) - (int)(b >> shift & 255);
        if ((unsigned)abs(d) > worst) worst = (unsigned)abs(d);
      }
      w->pixels[0][word] = a;              /* go on from the GPU's picture */
      if (!op->linear && (fabs(s - floor(s + 0.5)) < 1e-3 || fabs(t - floor(t + 0.5)) < 1e-3)) { skipped++; continue; }
      compared++;
      if (worst) linearOff++;
      expect(worst <= (op->linear ? 1u : 0u), op->linear ? "a bilinear pixel more than 1 off" : "a nearest pixel differs", seed, worst);
    }
  expect(sameMemory(w), "a stretched copy changed memory outside its rectangle", seed, n);
  return 1;
}

static void scaledTests(uint32_t seeds) {
  xenos_2d_allow_fade = 1;
  for (uint32_t seed = 1; seed <= seeds; seed++) {
    World w;
    uint32_t state = seed * 2654435761u + 0xC2;
    worldInitFormat(&w, 8 + rnd(&state) % 400, 8 + rnd(&state) % 200, 1 + rnd(&state) % 120, 1 + rnd(&state) % 90, seed, XENOS_2D_ARGB, rnd(&state) % 2);
    for (uint32_t n = 0; n < 8; n++) {
      Xenos2DOp op;
      memset(&op, 0, sizeof op);
      op.kind = XENOS_2D_COPY;
      op.dst = w.surface[0];
      op.src = w.surface[1];
      op.src.width = 1 + rnd(&state) % w.surface[1].width;
      op.src.height = 1 + rnd(&state) % w.surface[1].height;
      op.rect.left = rnd(&state) % w.surface[0].width;
      op.rect.top = rnd(&state) % w.surface[0].height;
      op.rect.right = op.rect.left + 1 + rnd(&state) % (w.surface[0].width - op.rect.left);
      op.rect.bottom = op.rect.top + 1 + rnd(&state) % (w.surface[0].height - op.rect.top);
      op.scaled = 1;
      op.linear = rnd(&state) % 2;
      op.mode = rnd(&state) % 2 ? XENOS_2D_PREMULTIPLIED : XENOS_2D_REPLACE;
      {
        const uint32_t how = rnd(&state) % 4;              /* stretched, shrunk, 1:1 at a fraction, mirrored */
        const double scale = how == 0 ? 1 + (rnd(&state) % 1000) / 100.0 : how == 1 ? (1 + rnd(&state) % 1000) / 1000.0 : 1;
        op.ds = (float)((how == 3 && rnd(&state) % 2 ? -1 : 1) * (how == 2 ? 1 : (double)op.src.width / (op.rect.right - op.rect.left) * scale));
        op.dt = (float)((how == 3 ? -1 : 1) * (how == 2 ? 1 : (double)op.src.height / (op.rect.bottom - op.rect.top) * (rnd(&state) % 2 ? scale : 1)));
        op.s0 = (float)(((double)(rnd(&state) % 2000) - 600) / 1000.0 * op.src.width);
        op.t0 = (float)(((double)(rnd(&state) % 2000) - 600) / 1000.0 * op.src.height);
        if (how == 2) { op.s0 = (float)(rnd(&state) % op.src.width) + 0.5f * (rnd(&state) % 2) + 0.25f; op.t0 = (float)(rnd(&state) % op.src.height) + 0.375f; }
      }
      if (rnd(&state) % 4 == 0) op.fade = 1 + rnd(&state) % 254;
      else if (!op.linear && rnd(&state) % 3 == 0) op.alphaTest = 1;
      if (!scaledOne(&w, &op, n & 1, seed, n) || gFailures > 10) break;
    }
    worldFree(&w);
  }
  {                                      /* big enough to need two chunks (1,260 rows, 2,042 wide: the EDRAM holds 1,248 such rows) */
    World w;
    Xenos2DOp op;
    worldInitFormat(&w, 2048, 1400, 64, 48, 99, XENOS_2D_ARGB, 0);
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = w.surface[0];
    op.src = w.surface[1];
    op.rect.left = 3; op.rect.top = 40; op.rect.right = 2045; op.rect.bottom = 1300;
    op.scaled = 1;
    op.s0 = 0.37f; op.ds = 64.0f / 2042 * 1.1f; op.t0 = -0.6f; op.dt = 48.0f / 1260 * 1.05f;
    expect(xenos_2d_chunks(&op) == 2, "C2: the wide stretched copy takes two chunks", xenos_2d_chunks(&op), 2);
    for (int k = 0; k < 4; k++) {
      op.linear = k & 1;
      if (!scaledOne(&w, &op, k >> 1, 0, k)) break;
    }
    worldFree(&w);
  }
  expect(compared > 100000 && skipped * 100 < compared, "C2: too few stretched pixels compared", compared, skipped);
  printf("scaled: %u pixels compared, %u at texel edges left out, %u bilinear 1 off\n", compared, skipped, linearOff);
}

/* C3: the encoder rebuilds XenosGPU's four shaders word for word from their instructions; the filter shaders pass the check. */
static int sameWords(const uint32_t *a, const XenosShader *b, uint32_t count) {
  return b->count == count && memcmp(a, b->words, count * 4) == 0;
}

static void ucodeTests(void) {
  const uint32_t id = XENOS_XYZW;
  const XenosOperand r0 = xenos_operand_reg(0, id, 0), r1 = xenos_operand_reg(1, id, 0), r2 = xenos_operand_reg(2, id, 0);
  uint32_t w[21];
  xenos_cf_pair(w, xenos_cf_exec(3, 2, 3, 2, 0), xenos_cf_alloc(XENOS_ALLOC_POSITION));
  xenos_cf_pair(w + 3, xenos_cf_exec(5, 1, 0, 0, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
  xenos_cf_pair(w + 6, xenos_cf_exec(6, 1, 0, 0, 1), xenos_cf_nop());
  xenos_vfetch(w + 9, 2, 61, 0xB48, 37, 2, 1, 0);
  xenos_vfetch(w + 12, 1, 60, 0xA88, 57, 3, 0, 1);
  xenos_alu(w + 15, XENOS_ALU_MAX, XENOS_EXPORT_POSITION, 0xF, 1, r1, r1, r0);
  xenos_alu(w + 18, XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, r2, r2, r0);
  expect(sameWords(w, &xenos_shader_display_vs, 21), "C3: the encoder rebuilds the display vertex shader", w[0], w[20]);
  for (int k = 0; k < 3; k++) {
    const XenosShader *want = k == 0 ? &xenos_shader_texture_ps : k == 1 ? &xenos_shader_texture_explicit_ps : &xenos_shader_faded_ps;
    xenos_cf_pair(w, xenos_cf_exec(2, 1, 1, 1, 0), xenos_cf_alloc(XENOS_ALLOC_COLORS));
    xenos_cf_pair(w + 3, xenos_cf_exec(3, 1, 0, 0, 1), xenos_cf_nop());
    xenos_tfetch(w + 6, 0, 0, XENOS_SWIZZLE(0, 1, 0, 0), 0, k != 0);
    if (k == 2) xenos_alu(w + 9, XENOS_ALU_MUL, XENOS_EXPORT_COLOR, 0xF, 1, r0, xenos_operand_const(0, id), r0);
    else xenos_alu(w + 9, XENOS_ALU_MAX, XENOS_EXPORT_COLOR, 0xF, 1, r0, r0, r0);
    expect(sameWords(w, want, 12), "C3: the encoder rebuilds a pixel shader", (uint32_t)k, w[11]);
  }
  for (int faded = 0; faded <= 1; faded++) {
    const XenosShader *f = xenos_shader_filter_ps(faded);
    expect(f->kind == XENOS_SHADER_PIXEL && f->count == 57 && xenos_shader_valid(f), "C3: the filter shader passes XenosGPU's check", (uint32_t)faded, f->count);
  }
  expect(memcmp(xenos_shader_filter_ps(0)->words, xenos_shader_filter_ps(1)->words, 54 * 4) == 0 &&
         memcmp(xenos_shader_filter_ps(0)->words + 54, xenos_shader_filter_ps(1)->words + 54, 12) != 0,
         "C3: the faded filter differs only in its export", 0, 0);
}

/* C3: linear stretched copies through the filter shader, on the model (which runs the shader's microcode), against GL in doubles
   (the unrounded bilinear colour, alpha tested unrounded, faded and blended, one rounding: GLRendererFloat's way) within the
   owner's limits (1 for an opaque unfaded copy, 2 for a faded or blended one), and against xenos_2d_filtered (the shader's
   arithmetic in C) within 1. Alpha-tested pixels whose sample lies within 1/1000 of a texel centre are left out: a weight of 0
   in GL can be a sliver above 0 in the interpolated sample, which passes the test with a colour of alpha 0. */
static unsigned filterCompared, filterLeftOut, filterOffGL[2][3], filterOffModel;   /* [opaque unfaded or not][by 0, 1, 2+] */

static uint32_t glFiltered(const Xenos2DOp *op, const uint32_t *texels, uint32_t row, uint32_t x, uint32_t y, uint32_t d, int *nearCentre) {
  const double s = op->s0 + (x + 0.5 - op->rect.left) * (double)op->ds, t = op->t0 + (y + 0.5 - op->rect.top) * (double)op->dt;
  const double u = s - 0.5, v = t - 0.5, a = u - floor(u), b = v - floor(v);
  const uint32_t i0 = (uint32_t)xenos_sample_index(u, op->src.width), i1 = (uint32_t)xenos_sample_index(floor(u) + 1, op->src.width);
  const uint32_t j0 = (uint32_t)xenos_sample_index(v, op->src.height), j1 = (uint32_t)xenos_sample_index(floor(v) + 1, op->src.height);
  const uint32_t c00 = texels[j0 * row + i0], c10 = texels[j0 * row + i1], c01 = texels[j1 * row + i0], c11 = texels[j1 * row + i1];
  double c[4];
  uint32_t out = 0;
  *nearCentre = a < 1e-3 || a > 1 - 1e-3 || b < 1e-3 || b > 1 - 1e-3;
  for (unsigned k = 0; k < 4; k++) {
    c[k] = (1 - a) * (1 - b) * (c00 >> (8 * k) & 255) + a * (1 - b) * (c10 >> (8 * k) & 255) + (1 - a) * b * (c01 >> (8 * k) & 255) + a * b * (c11 >> (8 * k) & 255);
    c[k] *= (255.0 - op->fade) / 255;
  }
  if (op->alphaTest && !(c[3] > 0)) return d;
  for (unsigned k = 0; k < 4; k++) {
    const double value = op->mode == XENOS_2D_REPLACE ? c[k] : c[k] + (255 - c[3]) * (d >> (8 * k) & 255) / 255;
    out |= (uint32_t)floor(fmin(value, 255) + 0.5) << (8 * k);
  }
  return out;
}

static unsigned channelsOff(uint32_t a, uint32_t b) {
  unsigned worst = 0;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    const int d = (int)(a >> shift & 255) - (int)(b >> shift & 255);
    if ((unsigned)abs(d) > worst) worst = (unsigned)abs(d);
  }
  return worst;
}

static int filterOne(World *w, Xenos2DOp *op, int separate, uint32_t seed, uint32_t n) {
  uint32_t *before = malloc(w->count[0] * 4);
  const char *problem;
  memcpy(before, w->pixels[0], w->count[0] * 4);
  gPsConst = 0x000E0120;
  problem = gpuApply(w, op, separate);
  expect(problem != NULL || gPsConst == 0x000E0120, "C3: a filtered copy leaves SQ_PS_CONST changed", seed, n);
  gPsConst = 0;
  expect(problem == NULL, problem ? problem : "", seed, n);
  if (problem) { free(before); return 0; }
  for (uint32_t y = op->rect.top; y < op->rect.bottom; y++)
    for (uint32_t x = op->rect.left; x < op->rect.right; x++) {
      const uint32_t word = xenos_2d_word(&op->dst, x, y), a = w->memory[w->offset[0] / 4 + word];
      int near;
      const uint32_t gl = glFiltered(op, w->pixels[1], op->src.pitch, x, y, before[word], &near);
      const uint32_t mine = xenos_2d_filtered(op, w->pixels[1], op->src.pitch, x, y, before[word]);
      const unsigned offGL = channelsOff(a, gl), offModel = channelsOff(a, mine), limit = op->mode == XENOS_2D_REPLACE && !op->fade ? 1 : 2;
      w->pixels[0][word] = a;
      if (op->alphaTest && near) { filterLeftOut++; continue; }
      filterCompared++;
      filterOffGL[limit == 1 ? 0 : 1][offGL < 2 ? offGL : 2]++;
      filterOffModel += offModel != 0;
      expect(offGL <= limit, "C3: a filtered pixel beyond its limit against GL", seed, offGL);
      expect(offModel <= 1, "C3: the model's shader and xenos_2d_filtered more than 1 apart", seed, offModel);
    }
  expect(sameMemory(w), "C3: a filtered copy changed memory outside its rectangle", seed, n);
  free(before);
  return 1;
}

static void filterTests(uint32_t seeds) {
  xenos_2d_allow_fade = 1;
  xenos_2d_shader_filter = 1;
  for (uint32_t seed = 1; seed <= seeds; seed++) {
    World w;
    uint32_t state = seed * 2654435761u + 0xC3;
    worldInitFormat(&w, 8 + rnd(&state) % 400, 8 + rnd(&state) % 200, 1 + rnd(&state) % 120, 1 + rnd(&state) % 90, seed, XENOS_2D_ARGB, rnd(&state) % 2);
    for (uint32_t n = 0; n < 8; n++) {
      Xenos2DOp op;
      memset(&op, 0, sizeof op);
      op.kind = XENOS_2D_COPY;
      op.dst = w.surface[0];
      op.src = w.surface[1];
      op.src.width = 1 + rnd(&state) % w.surface[1].width;
      op.src.height = 1 + rnd(&state) % w.surface[1].height;
      op.rect.left = rnd(&state) % w.surface[0].width;
      op.rect.top = rnd(&state) % w.surface[0].height;
      op.rect.right = op.rect.left + 1 + rnd(&state) % (w.surface[0].width - op.rect.left);
      op.rect.bottom = op.rect.top + 1 + rnd(&state) % (w.surface[0].height - op.rect.top);
      op.scaled = op.linear = 1;
      op.mode = rnd(&state) % 2 ? XENOS_2D_PREMULTIPLIED : XENOS_2D_REPLACE;
      {
        const uint32_t how = rnd(&state) % 4;              /* stretched, shrunk, 1:1 at a fraction, mirrored */
        const double scale = how == 0 ? 1 + (rnd(&state) % 1000) / 100.0 : how == 1 ? (1 + rnd(&state) % 1000) / 1000.0 : 1;
        op.ds = (float)((how == 3 && rnd(&state) % 2 ? -1 : 1) * (how == 2 ? 1 : (double)op.src.width / (op.rect.right - op.rect.left) * scale));
        op.dt = (float)((how == 3 ? -1 : 1) * (how == 2 ? 1 : (double)op.src.height / (op.rect.bottom - op.rect.top) * (rnd(&state) % 2 ? scale : 1)));
        op.s0 = (float)(((double)(rnd(&state) % 2000) - 600) / 1000.0 * op.src.width);
        op.t0 = (float)(((double)(rnd(&state) % 2000) - 600) / 1000.0 * op.src.height);
        if (how == 2) { op.s0 = (float)(rnd(&state) % op.src.width) + 0.5f * (rnd(&state) % 2) + 0.25f; op.t0 = (float)(rnd(&state) % op.src.height) + 0.375f; }
      }
      if (rnd(&state) % 4 == 0) op.fade = 1 + rnd(&state) % 254;
      else if (rnd(&state) % 3 == 0) op.alphaTest = 1;
      if (!filterOne(&w, &op, n & 1, seed, n) || gFailures > 10) break;
    }
    worldFree(&w);
  }
  {                                      /* two chunks, as in scaledTests */
    World w;
    Xenos2DOp op;
    worldInitFormat(&w, 2048, 1400, 64, 48, 98, XENOS_2D_ARGB, 0);
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = w.surface[0];
    op.src = w.surface[1];
    op.rect.left = 3; op.rect.top = 40; op.rect.right = 2045; op.rect.bottom = 1300;
    op.scaled = op.linear = 1;
    op.s0 = 0.37f; op.ds = 64.0f / 2042 * 1.1f; op.t0 = -0.6f; op.dt = 48.0f / 1260 * 1.05f;
    expect(xenos_2d_chunks(&op) == 2, "C3: the wide filtered copy takes two chunks", xenos_2d_chunks(&op), 2);
    for (int k = 0; k < 2; k++) if (!filterOne(&w, &op, k, 0, (uint32_t)k)) break;
    op.mode = XENOS_2D_STRAIGHT;
    expect(xenos_2d_chunks(&op) == 0, "C3: no filtered copy in STRAIGHT mode", 0, 0);
    xenos_2d_shader_filter = 0;
    expect(xenos_2d_chunks(&op) == 2, "C3: off, STRAIGHT as before", 0, 0);
    worldFree(&w);
  }
  xenos_2d_shader_filter = 0;
  expect(filterCompared > 100000 && filterLeftOut * 100 < filterCompared, "C3: too few filtered pixels compared", filterCompared, filterLeftOut);
  printf("filtered: %u pixels compared, %u alpha-tested near texel centres left out; against GL: opaque unfaded %u exact, %u by 1, "
         "%u by 2 or more; faded or blended %u exact, %u by 1, %u by 2 or more; %u off xenos_2d_filtered (by 1)\n",
         filterCompared, filterLeftOut, filterOffGL[0][0], filterOffGL[0][1], filterOffGL[0][2], filterOffGL[1][0], filterOffGL[1][1],
         filterOffGL[1][2], filterOffModel);
}

/* The probes for the hang: every batch passes the check and gives the result the probe says; afterwards the register is back. */
static void probeTests(void) {
  for (uint32_t n = 0; n < XENOS_2D_PROBES; n++) {
    const Xenos2DProbe *p = &xenos_2d_probes[n];
    World w;
    Xenos2DOp op;
    worldInit(&w, 64, 64, 64, 64, 77 + n);
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = w.surface[0];
    op.src = w.surface[1];
    op.rect.right = op.rect.bottom = 64;
    for (uint32_t i = 0; i < w.count[0]; i++) w.pixels[0][i] = xenos_2d_probe_pixel(p, w.pixels[1][i]);
    if (p->exact) {
      xenos_2d_probe = p;
      gPsConst = p->psConst ? 0 : 0x000E0120;
      const char *problem = gpuApply(&w, &op, 0);
      xenos_2d_probe = NULL;
      expect(problem == NULL && sameMemory(&w), problem ? problem : "a probe's result", n, 0);
      expect(p->psConst == 0 || gPsConst == 0x000E0120, "SQ_PS_CONST is not put back", n, gPsConst);
      gPsConst = 0;
    } else {
      /* Nothing writes the constant: the check must pass, the model has no value to compare. */
      XenosCmd cmd;
      XenosCheckRegion region = { kGpu, w.words * 4 };
      XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
      XenosCheckResult check;
      xenos_cmd_init(&cmd, w.memory + kCommands / 4, kWords);
      xenos_2d_probe = p;
      expect(xenos_2d_record(&cmd, &op, 0, &w.scratch) && !cmd.overflow, "record a probe", n, 0);
      xenos_2d_probe = NULL;
      expect(xenosCheckCommands(w.memory + kCommands / 4, cmd.count, &context, &check) == kXenosCheckOK, "the check of a probe", n, 0);
    }
    worldFree(&w);
  }
}

/* The catalog tests copy and scroll, and (C-07) the compositor group: build, address check, model, verification; wrong
   pictures are rejected. */
static unsigned gCompositor, gCompositorEither, gCompositorSame;
static void catalogTests(uint32_t seeds) {
  static const struct {
    uint32_t (*build)(const XenosTestMemory *, uint32_t, XenosCmd *);
    int (*verify)(const XenosTestMemory *, uint32_t, XenosTestReport *);
  } tests[] = { { xenos_build_Copy2D, xenos_verify_Copy2D }, { xenos_build_Scroll2D, xenos_verify_Scroll2D },
                { xenos_build_Fill2D, xenos_verify_Fill2D }, { xenos_build_BlendFill2D, xenos_verify_BlendFill2D },
                { xenos_build_BlendCopy2D, xenos_verify_BlendCopy2D }, { xenos_build_Fade2D, xenos_verify_Fade2D },
                { xenos_build_Stretch2D, xenos_verify_Stretch2D }, { xenos_build_Formats2D, xenos_verify_Formats2D } };
  static uint32_t memory[XENOS_TEST_MEMORY / 4], saved[XENOS_TEST_MEMORY / 4];
  static Model model;
  static uint32_t (*edram)[kTilePixels];
  static XenosTestReport r;
  if (edram == NULL) edram = malloc(XENOS_EDRAM_TILES * sizeof *edram);
  for (int which = 0; which < (int)(sizeof tests / sizeof tests[0]); which++)
    for (uint32_t seed = 0; seed < (which < 2 ? seeds : 1000); seed++) {   /* C-07: 1,000 seeds a test */
      const int scroll = which == 1;
      XenosTestMemory m = { kGpu, memory };
      uint32_t (*build)(const XenosTestMemory *, uint32_t, XenosCmd *) = tests[which].build;
      int (*verify)(const XenosTestMemory *, uint32_t, XenosTestReport *) = tests[which].verify;
      XenosCmd cmd;
      memset(memory, 0xA5, sizeof memory);
      xenos_cmd_init(&cmd, memory + XENOS_TEST_COMMANDS / 4, XENOS_TEST_COMMAND_WORDS);
      uint32_t count = build(&m, seed, &cmd);
      XenosCheckRegion region = { kGpu, XENOS_TEST_MEMORY };
      XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
      XenosCheckResult check;
      expect(count != 0 && xenosCheckCommands(memory + XENOS_TEST_COMMANDS / 4, count, &context, &check) == kXenosCheckOK, "catalog batch", scroll, seed);
      /* Before the GPU ran: the destination unchanged must not pass. */
      memcpy(saved, memory, sizeof memory);
      /* (the compositor group: an operation may leave the picture within its tolerance, a fill of alpha 0 for one: counted) */
      if (which < 2) expect(!verify(&m, seed, &r), "the picture without the copy passes", scroll, seed);
      else if (verify(&m, seed, &r)) gCompositorSame++;
      memset(&model, 0, sizeof model);
      model.memory = memory;
      model.gpu = kGpu;
      model.words = XENOS_TEST_MEMORY / 4;
      model.edram = edram;
      runModel(&model, memory + XENOS_TEST_COMMANDS / 4, count);
      expect(model.error == NULL && verify(&m, seed, &r), model.error ? model.error : "the model's picture is rejected", scroll, seed);
      for (int area = 0; area < (scroll ? 1 : 2); area++) {
        /* one step of red off (more than a tolerance for the compositor group: 16) */
        const uint32_t flip = which < 2 ? 0x00010000u : 0x00100000u;
        uint32_t at = (area ? 0x5000 : XENOS_TEST_READBACK) / 4 + xenos_tile_word((seed * 7) % 32, (seed * 11) % 32);
        memory[at] ^= flip;
        expect(!verify(&m, seed, &r), "a wrong pixel passes", area, seed);
        memory[at] ^= flip;
      }
      if (which >= 2) {
        for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) gCompositorEither += r.mask[i] == XENOS_PIXEL_EITHER;
        gCompositor++;
      }
      expect(verify(&m, seed, &r), "restored", scroll, seed);
    }
}

static void bigTests(void) {
  static const uint32_t shifts[] = { 1, 7, 33, 500 };
  for (int size = 0; size < 2; size++) {
    World w;
    uint32_t width = size ? 2048 : 1920, height = size ? 2048 : 1080;
    worldInit(&w, width, height, 64, 64, 5);
    Xenos2DOp op;
    memset(&op, 0, sizeof op);
    op.dst = op.src = w.surface[0];
    op.color = 0x80336699u;
    for (int mode = 0; mode < 3; mode++)
      for (int separate = 0; separate < 2; separate++) {
        op.kind = XENOS_2D_FILL;
        op.mode = (Xenos2DMode)mode;
        op.rect.left = 5; op.rect.top = 3; op.rect.right = width - 2; op.rect.bottom = height - 1;
        cpuApply(&w, &op, 0, 0);
        const char *problem = gpuApply(&w, &op, separate);
        expect(problem == NULL && sameMemory(&w), problem ? problem : "big fill", width, mode);
      }
    for (uint32_t i = 0; i < 4; i++)
      for (int down = 0; down < 2; down++)
        for (int separate = 0; separate < 2; separate++) {
          op.kind = XENOS_2D_COPY;
          op.mode = XENOS_2D_REPLACE;
          op.srcX = op.rect.left = 0;
          op.rect.right = width;
          op.rect.top = down ? shifts[i] : 0;
          op.rect.bottom = down ? height : height - shifts[i];
          op.srcY = down ? 0 : shifts[i];
          cpuApply(&w, &op, 0, 0);
          const char *problem = gpuApply(&w, &op, separate);
          expect(problem == NULL && sameMemory(&w), problem ? problem : "scroll", shifts[i], down);
        }
    worldFree(&w);
  }
}

static void refusals(void) {
  World w;
  uint32_t at;
  worldInit(&w, 100, 100, 64, 64, 9);
  Xenos2DOp op;
  memset(&op, 0, sizeof op);
  op.dst = w.surface[0];
  op.src = w.surface[1];
  op.rect.right = 10; op.rect.bottom = 10;
  expect(xenos_2d_chunks(&op) == 1, "a fill", 0, 0);
  op.rect.right = 101;
  expect(xenos_2d_chunks(&op) == 0, "right of the surface", 0, 0);
  op.rect.right = 10; op.rect.bottom = 101;
  expect(xenos_2d_chunks(&op) == 0, "below the surface", 0, 0);
  op.rect.bottom = 10; op.rect.left = 10;
  expect(xenos_2d_chunks(&op) == 0, "empty", 0, 0);
  op.rect.left = 0; op.kind = XENOS_2D_COPY; op.srcX = 55;
  expect(xenos_2d_chunks(&op) == 0, "source outside", 0, 0);
  op.srcX = 0;
  expect(xenos_2d_chunks(&op) == 1, "a copy", 0, 0);
  op.src = w.surface[1];
  op.mode = XENOS_2D_STRAIGHT;
  op.kind = XENOS_2D_COPY;
  op.src.format = XENOS_2D_RGB565;
  expect(xenos_2d_chunks(&op) == 0, "blending a 16-bit source", 0, 0);
  op.src.format = XENOS_2D_TILED;
  op.mode = XENOS_2D_REPLACE;
  op.dst.format = XENOS_2D_ARGB;
  expect(xenos_2d_chunks(&op) == 0, "a linear destination", 0, 0);
  op.dst.format = XENOS_2D_TILED;
  {
    Xenos2DSurface l;
    expect(xenos_2d_linear_init(&l, kGpu, 10, 10, 64, XENOS_2D_ARGB) == 64 * 32 * 4, "linear ARGB", 0, 0);
    expect(xenos_2d_linear_init(&l, kGpu, 10, 10, 32, XENOS_2D_ARGB) == 0, "a row of 128 bytes", 0, 0);
    expect(xenos_2d_linear_init(&l, kGpu, 10, 10, 64, XENOS_2D_RGB565) == 0 && xenos_2d_linear_init(&l, kGpu, 10, 10, 128, XENOS_2D_RGB565) != 0, "16-bit rows", 0, 0);
    expect(xenos_2d_linear_init(&l, kGpu, 200, 10, 128, XENOS_2D_ARGB) == 0 && xenos_2d_linear_init(&l, kGpu, 1, 1, 64, XENOS_2D_TILED) == 0, "pitch and format", 0, 0);
  }
  op.fade = 255;
  op.mode = XENOS_2D_PREMULTIPLIED;
  expect(xenos_2d_chunks(&op) == 0, "a faded copy without the permission", 0, 0);
  xenos_2d_allow_fade = 1;
  op.mode = XENOS_2D_PREMULTIPLIED;
  expect(xenos_2d_chunks(&op) == 1, "a faded copy", 0, 0);
  op.mode = XENOS_2D_STRAIGHT;
  expect(xenos_2d_chunks(&op) == 0, "a faded straight copy", 0, 0);
  op.mode = XENOS_2D_PREMULTIPLIED;
  op.fade = 256;
  expect(xenos_2d_chunks(&op) == 0, "a fade above 255", 0, 0);
  op.fade = 1;
  op.kind = XENOS_2D_FILL;
  expect(xenos_2d_chunks(&op) == 0, "a faded fill", 0, 0);
  op.fade = 0;
  op.mode = XENOS_2D_REPLACE;
  expect(xenos_2d_chunks(&op) == 1, "the fill without it", 0, 0);
  op.dst.pitch = 100;
  expect(xenos_2d_chunks(&op) == 0, "a pitch that is not a multiple of 32", 0, 0);
  expect(xenos_2d_surface_init(&op.dst, kGpu, 0, 5) == 0 && xenos_2d_surface_init(&op.dst, kGpu, 8193, 5) == 0, "surface sizes", 0, 0);
  /* A destination or a source outside the memory is refused by the driver's check. */
  for (int which = 0; which < 2; which++) {
    XenosCmd cmd;
    uint32_t *commands = w.memory + kCommands / 4;
    XenosCheckRegion region = { kGpu, w.words * 4 };
    XenosCheckContext context = { 1920, 1080, &region, 1, NULL };
    XenosCheckResult check;
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = w.surface[0];
    op.src = w.surface[1];
    op.rect.right = op.rect.bottom = 10;
    at = kGpu + w.words * 4 - 4096;
    if (which == 0) op.dst.gpu = at; else op.src.gpu = at;
    xenos_cmd_init(&cmd, commands, kWords);
    xenos_2d_record(&cmd, &op, 0, &w.scratch);
    uint32_t reason = xenosCheckCommands(commands, cmd.count, &context, &check);
    expect(reason == kXenosCheckResolveTarget || reason == kXenosCheckTextureFetch, "outside the memory", which, reason);
  }
  worldFree(&w);
}

static void alphaTests(void) {
  World w;
  Xenos2DOp op;
  const char *problem;
  worldInitFormat(&w, 32, 32, 32, 32, 17, XENOS_2D_ARGB, 0);
  memset(&op, 0, sizeof op);
  op.dst = w.surface[0];
  op.src = w.surface[1];
  op.rect.right = op.rect.bottom = 32;                  /* aligned REPLACE still needs the old destination */
  op.alphaTest = 1;
  op.color = 0x00a04010u;
  problem = gpuApply(&w, &op, 0);
  expect(problem == NULL && sameMemory(&w), problem ? problem : "zero-alpha fill leaves all pixels alone", 0, 0);
  op.color = 0x01a04010u;
  cpuApply(&w, &op, 0, 1);
  problem = gpuApply(&w, &op, 0);
  expect(problem == NULL && sameMemory(&w), problem ? problem : "alpha 1 passes", 0, 0);
  for (uint32_t i = 0; i < w.count[1]; i++) {
    const uint32_t texel = (i & 1 ? 0x01000000u : 0) | 0x00102030u;
    w.memory[w.offset[1] / 4 + i] = w.pixels[1][i] = texel;
  }
  op.kind = XENOS_2D_COPY;
  for (int blend = 0; blend <= 1; blend++) {
    op.mode = blend ? XENOS_2D_PREMULTIPLIED : XENOS_2D_REPLACE;
    cpuApply(&w, &op, 0, 1);
    problem = gpuApply(&w, &op, 0);
    expect(problem == NULL && sameMemory(&w), problem ? problem : "alpha-tested copy", blend, 0);
  }
  op.fade = 1;
  expect(xenos_2d_chunks(&op) == 0, "alpha test rejects fractional source alpha", 0, 0);
  worldFree(&w);
}

int main(int argc, char **argv) {
  uint32_t seeds = argc > 1 ? (uint32_t)atoi(argv[1]) : 300;
  refusals();
  alphaTests();
  randomTests(seeds, 12);
  formatTests(seeds / 4 ? seeds / 4 : 1);
  fadedTests(seeds / 2 ? seeds / 2 : 1);
  scaledTests(seeds / 2 ? seeds / 2 : 1);
  ucodeTests();
  filterTests(seeds / 2 ? seeds / 2 : 1);
  probeTests();
  catalogTests(200);
  printf("compositor group (C-07): %u runs, %u pixels within the tolerance but not equal, %u operations that change nothing beyond it\n",
         gCompositor, gCompositorEither, gCompositorSame);
  expect(gCompositor == 6000 && gCompositorSame * 20 < gCompositor, "the compositor group ran, and mostly changes its picture", gCompositor, gCompositorSame);
  if (argc <= 2) bigTests();
  printf("test-2d: %s (%u checks, %u failures)\n", gFailures ? "FAIL" : "PASS", gChecks, gFailures);
  return gFailures != 0;
}
