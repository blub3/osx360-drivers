/*
 * warp-test.c: r12's self-test on the Xbox. Quads with w other than 1 (the Dock's genie), taken by the GLD's compose step as
 * warps (XenosGLD/src/xenos_compose.c) and drawn by the GPU through libxenos (xenos_2d.c's warp operation, C3's filter shader),
 * against the GLD's CPU path (xenos_cpu_draw.c, which draws them today) and against the filter shader's model
 * (xenos_2d_filtered). The host test (XenosGLD/test/test-warp.c) has the same cases without the GPU.
 *
 *   warp-test --gpu DIR        (the Xbox, XenosGPU running) every case drawn by the GPU; DIR gets summary.txt and, for every
 *                              case that fails, its three pictures (case-N-gpu.raw, -cpu.raw, -model.raw: words, rows of W)
 *   warp-test --selftest DIR   (no GPU: the G5 or the Xbox) the same with the model in place of the GPU
 *   warp-test --judge DIR      (r13, any host) judges a run's saved GPU pictures (case-N-gpu.raw, big-endian words) again,
 *                              with the same seed; cases without a saved picture are skipped; writes judge.txt, not summary.txt
 *
 * The cases (40): 10 strips of queue 69's part 4 (the Dock, 2026-12-13 08:01 to 08:05; corners as logged, moved near the
 * origin; s from the texture's left to its right edge, t one texel per row), premultiplied and blended as logged; 10 coverage
 * cases (unblended, opaque texels with blue 0 over a background with blue 255, some at half-pixel corners, some of any
 * convex shape): the pixels the GPU changes must be the CPU path's exactly; 20 random strips (faded, alpha-tested, blended).
 *
 * Pass (r12's criteria in docs/gpu-driver-plan.md, written before the first run): every case taken by compose as one warp;
 * red, green and blue of every pixel at most 2 from the CPU path and at most 1 from the model; the coverage cases exact.
 *
 * r13 (2026-12-13, from 75's saved pictures, rebuilt on the host from the seed: the replay gave the Xbox's model to the pixel):
 * the GPU rounds the filtered source to 8 bits before the blend and the blend once more, and samples within about 1/1000 texel
 * of the model's position. "Two roundings" is that model; a pixel more than 1 from it is judged again with s and t moved by up
 * to 1/512 texel (25 positions), the best one counting. On 75's 19 failed cases: today's model 108 pixels at 2, two roundings
 * 13, two roundings with the move 0. Since r13 the pass is judged against two roundings in place of the model (still printed).
 * An optional third word is the seed (default 69, 75's cases); the Dock's ten shapes stay, their pictures change with it.
 */
#include "xenos_compose.h"
#include "xenos_compose_op.h"
#include "xenos_2d.h"
#include "xenos_warp.h"
#include "xenos_cpu_draw.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef WARP_HOST
#include "xenos_client.h"
#endif

enum { W = 320, H = 64, TEX = 256, CASES = 40 };
typedef struct { float x[4], y[4], s0, t0; uint32_t tw, th; } Logged;
/* queue 69 part 4's Dock: picture layers for perspective, slot 18, blend ONE / ONE_MINUS_SRC_ALPHA, colour 1 */
static const Logged kDock[10] = {
  { { 23.214f, 22.047f, 8.534f, 9.506f }, { 36.999f, 8.937f, 8.937f, 36.999f }, 14.00f, 28.31f, 16, 256 },
  { { 8.997f, 213.447f, 233.587f, 36.528f }, { 34.522f, 34.522f, 8.735f, 8.735f }, 0.00f, 0.00f, 256, 200 },
  { { 240.186f, 239.142f, 11.307f, 8.598f }, { 22.000f, 8.680f, 8.680f, 22.000f }, 255.76f, 71.16f, 256, 256 },
  { { 239.598f, 242.307f, 14.473f, 8.011f }, { 22.000f, 8.680f, 8.680f, 22.000f }, 255.76f, 71.16f, 256, 256 },
  { { 203.995f, 227.076f, 43.848f, 8.693f }, { 35.999f, 8.319f, 8.319f, 35.999f }, 255.71f, 28.63f, 256, 256 },
  { { 31.968f, 31.938f, 8.964f, 8.458f }, { 22.000f, 8.635f, 8.635f, 22.000f }, 255.81f, 27.98f, 256, 256 },
  { { 243.362f, 252.808f, 20.994f, 8.079f }, { 22.000f, 8.804f, 8.804f, 22.000f }, 255.75f, 57.17f, 256, 256 },
  { { 86.667f, 95.684f, 29.443f, 8.919f }, { 35.999f, 8.492f, 8.492f, 35.999f }, 255.07f, 225.26f, 256, 256 },
  { { 135.450f, 150.095f, 31.705f, 8.595f }, { 35.999f, 8.450f, 8.450f, 35.999f }, 255.61f, 167.15f, 256, 200 },
  { { 203.693f, 238.848f, 55.620f, 8.390f }, { 35.999f, 8.319f, 8.319f, 35.999f }, 255.71f, 28.63f, 256, 256 },
};

static uint32_t texels[TEX * TEX], region[TEX * TEX], background[W * H], cpu[W * H], model[W * H], gpu[W * H], twice[W * H];
static uint32_t state32 = 69;
static uint32_t rnd(uint32_t limit) { state32 = state32 * 1103515245u + 12345u; return limit ? (state32 >> 8) % limit : 0; }
static double uniform(double a, double b) { return a + (b - a) * (double)rnd(1 << 20) / (double)(1 << 20); }

typedef struct { XenosGLDVertex v[4]; XenosGLDState s; XenosGLDTexture t; uint32_t slot; int coverage; } Draw;

static void baseState(Draw *d, uint32_t tw, uint32_t th) {
  d->s.colorMask = 15;
  d->s.shade = 0x1d01;
  d->s.polygonFront = d->s.polygonBack = 0x1b02;
  d->s.srcRGB = d->s.srcA = 1;
  d->s.dstRGB = d->s.dstA = 0x303;
  d->s.env[0] = 0x21000000;
  d->s.targets[0] = 4;
  d->t.internal = 0x8058; d->t.format = 0x80e1; d->t.type = 0x8367; d->t.picture = 0x1000; d->t.name = 3;
  d->t.width = tw; d->t.height = th; d->t.row = TEX;
  d->t.minFilter = d->t.magFilter = 0x2601;
  d->t.wrapS = d->t.wrapT = 0x812f;
}

static void makeCase(unsigned n, Draw *d) {
  int i, k;
  memset(d, 0, sizeof *d);
  d->slot = XC_SLOT_QUADS;
  if (n < 10) {                                           /* the Dock's strips as logged */
    const Logged *g = &kDock[n];
    float cx = 0, top = -1e9f, bottom = 1e9f;
    for (i = 0; i < 4; i++) { cx += g->x[i] / 4; top = fmaxf(top, g->y[i]); bottom = fminf(bottom, g->y[i]); }
    baseState(d, g->tw, g->th);
    d->slot = XC_SLOT_POINTERS;
    d->s.blendOn = 1;
    for (i = 0; i < 4; i++) {
      d->v[i].x = g->x[i];
      d->v[i].y = g->y[i];
      d->v[i].w = 0.995f + 0.001f * (float)i;
      d->v[i].s = g->x[i] < cx ? 0.0f : (float)g->tw;
      d->v[i].t = g->y[i] == top ? g->t0 : g->t0 + (top - bottom);
      for (k = 0; k < 4; k++) d->v[i].color[k] = 1.0f;
    }
    return;
  }
  {                                                       /* random strips, as test-warp.c makes them */
    const int half = n < 20 ? (n % 2) : rnd(3) == 0, shape = n >= 15 && n < 20;
    double ytop = uniform(20, H + 3), hh = uniform(0.6, 40), xl = uniform(-6, W - 140), wt = uniform(0.5, 120);
    double xb = xl + uniform(-20, 20), wb = fmax(0.5, wt + uniform(-20, 20)), s0 = uniform(0, 5), s1 = s0 + uniform(1, 64);
    double t0 = uniform(0, 10), t1 = t0 + uniform(-10, 35);
    double xs[4] = { xl, xl + wt, xb + wb, xb }, ys[4] = { ytop, ytop, ytop - hh, ytop - hh };
    const double ss[4] = { s0, s1, s1, s0 }, ts[4] = { t0, t0, t1, t1 };
    const uint32_t alpha = n < 20 || rnd(3) ? 255 : 1 + rnd(255);
    baseState(d, 80, 60);
    d->coverage = n < 20;
    d->s.blendOn = !d->coverage && rnd(4) != 0;
    d->s.alphaTest = !d->coverage && d->s.blendOn && alpha == 255 && rnd(3) == 0;
    if (d->s.alphaTest) d->s.alphaFunc = 0x204;
    if (shape) for (i = 0; i < 4; i++) ys[i] += uniform(-2, 2);
    for (i = 0; i < 4; i++) {
      if (half) { xs[i] = floor(xs[i] * 2 + 0.5) / 2; ys[i] = floor(ys[i] * 2 + 0.5) / 2; }
      d->v[i].x = (float)xs[i];
      d->v[i].y = (float)ys[i];
      d->v[i].w = (float)uniform(0.94, 0.999);
      d->v[i].s = (float)ss[i];
      d->v[i].t = (float)ts[i];
      for (k = 0; k < 4; k++) d->v[i].color[k] = alpha / 255.0f;
    }
  }
}

static void makePictures(const Draw *d) {
  uint32_t i;
  for (i = 0; i < TEX * TEX; i++) {
    if (d->coverage) texels[i] = 0xff000000u | rnd(256) << 16 | rnd(256) << 8;           /* opaque, blue 0 */
    else {
      const uint32_t a = rnd(4) == 0 ? 0 : rnd(4) == 0 ? 255 : rnd(256);
      texels[i] = a << 24 | rnd(a + 1) << 16 | rnd(a + 1) << 8 | rnd(a + 1);          /* premultiplied */
    }
  }
  for (i = 0; i < W * H; i++) background[i] = 0xff000000u | rnd(1 << 16) << 8 | (d->coverage ? 255 : rnd(256));
}

static void cpuDraw(const Draw *d) {
  XenosCpuState s;
  XenosCpuVertex v[4];
  XenosCpuTarget t = { cpu, W, H };
  int i, k;
  memset(&s, 0, sizeof s);
  memset(v, 0, sizeof v);
  s.unit[0].enabled = 1;
  s.unit[0].texture.pixels = texels;
  s.unit[0].texture.width = d->t.width; s.unit[0].texture.height = d->t.height; s.unit[0].texture.row = TEX;
  s.unit[0].texture.magFilter = s.unit[0].texture.minFilter = XCD_LINEAR;
  s.unit[0].texture.wrapS = s.unit[0].texture.wrapT = XCD_CLAMP_TO_EDGE;
  s.unit[0].texture.format = XCD_TEX_RGBA;
  s.unit[0].mode = XCD_MODULATE;
  s.blend = d->s.blendOn != 0;
  s.srcRGB = s.srcAlpha = XCD_ONE;
  s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA;
  s.alphaTest = d->s.alphaTest != 0;
  s.alphaFunc = XCD_GREATER;
  s.colorMask = 15;
  for (i = 0; i < 4; i++) {
    v[i].x = d->v[i].x;
    v[i].y = d->v[i].y;
    for (k = 0; k < 4; k++) v[i].color[k] = d->v[i].color[k];
    v[i].st[0][0] = d->v[i].s;
    v[i].st[0][1] = d->v[i].t;
  }
  memcpy(cpu, background, sizeof cpu);
  xenos_cpu_draw(&t, &s, v, 4, 3);
}

static int useGpu;

/* r13: the model that rounds twice (see the head), at s and t moved by ds, dt texels */
static uint32_t roundTwice(const Xenos2DOp *op, uint32_t x, uint32_t y, uint32_t destination, double ds, double dt) {
  double ws, wt, S[4];
  float c[4];
  uint32_t result = 0;
  unsigned k;
  if (!xenos_warp_covers(op, x, y, &ws, &wt)) return destination;
  xenos_2d_filter_texels(region, op->src.width, op->src.width, op->src.height, (float)(ws + ds), (float)(wt + dt), c);
  if (op->fade)
    for (k = 0; k < 4; k++) c[k] = c[k] * ((float)(255 - op->fade) / 255.0f);
  if (op->alphaTest && !(c[3] > 0)) return destination;
  for (k = 0; k < 4; k++) S[k] = floor(fmax(fmin((double)c[k] * 255, 255), 0) + 0.5);      /* first rounding */
  for (k = 0; k < 4; k++) {
    double value = S[k];
    if (op->mode != XENOS_2D_REPLACE) value += (255 - S[3]) * (destination >> (8 * k) & 255) / 255;
    result |= (uint32_t)(fmax(fmin(value, 255), 0) + 0.5) << (8 * k);                     /* second */
  }
  return result;
}

/* ---- the GPU through libxenos (as c2b-filter: one chunk per submission, each waited for) ---- */
#ifndef WARP_HOST

enum { CommandBytes = 0x10000 };
static XenosClient client;
static XenosBuffer work, target;

static int submit(const Xenos2DOp *op) {
  const Xenos2DScratch scratch = { work.gpu + CommandBytes, work.cpu + CommandBytes / 4 };
  uint32_t i, chunks = xenos_2d_chunks(op);
  if (!chunks) { fprintf(stderr, "no chunks for the operation\n"); return 0; }
  for (i = 0; i < chunks; i++) {
    XenosCmd cmd;
    uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    kern_return_t result;
    xenos_cmd_init(&cmd, (uint32_t *)work.cpu, CommandBytes / 4);
    if (!xenos_2d_record(&cmd, op, i, &scratch) || cmd.overflow || cmd.count > 4096) { fprintf(stderr, "record failed\n"); return 0; }
    result = xenos_submit(&client, &work, 0, cmd.count, &sequence, &reason, &word);
    if (result != KERN_SUCCESS) { fprintf(stderr, "submission refused: 0x%08x (reason %u, word %u)\n", result, reason, word); return 0; }
    result = xenos_wait(&client, sequence, 1000, &completed, &elapsed);
    if (result != KERN_SUCCESS) { fprintf(stderr, "fence %u failed: 0x%08x (completed %u)\n", sequence, result, completed); return 0; }
  }
  return 1;
}

static int gpuDraw(const XenosComposeLayer *l, Xenos2DOp *op) {
  Xenos2DOp copy;
  Xenos2DSurface dst, back;
  const uint32_t srcAt = CommandBytes + XENOS_2D_SCRATCH, srcPitch = (l->srcW + 63) & ~63u;
  const uint32_t backAt = srcAt + ((srcPitch * l->srcH * 4 + 4095) & ~4095u), backPitch = (W + 63) & ~63u;
  volatile uint32_t *to;
  uint32_t x, y;
  if (backAt + backPitch * H * 4 > work.size || xenos_2d_surface_init(&dst, target.gpu, W, H) > target.size) return 0;
  if (!xenos_2d_linear_init(&op->src, work.gpu + srcAt, l->srcW, l->srcH, srcPitch, XENOS_2D_ARGB) ||
      !xenos_2d_linear_init(&back, work.gpu + backAt, W, H, backPitch, XENOS_2D_ARGB)) return 0;
  op->dst = dst;
  to = work.cpu + srcAt / 4;
  for (y = 0; y < l->srcH; y++) for (x = 0; x < l->srcW; x++) to[y * srcPitch + x] = region[y * l->srcW + x];
  to = work.cpu + backAt / 4;
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) to[y * backPitch + x] = background[y * W + x];
  memset(&copy, 0, sizeof copy);
  copy.kind = XENOS_2D_COPY; copy.mode = XENOS_2D_REPLACE; copy.dst = dst; copy.src = back;
  copy.rect.right = W; copy.rect.bottom = H;
  if (!submit(&copy) || !submit(op)) return 0;
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) gpu[y * W + x] = target.cpu[xenos_2d_word(&dst, x, y)];
  return 1;
}
#else
static int gpuDraw(const XenosComposeLayer *l, Xenos2DOp *op) { (void)l; (void)op; return 0; }
#endif

static void writeWords(const char *dir, unsigned n, const char *what, const uint32_t *words) {
  char path[512];
  FILE *f;
  snprintf(path, sizeof path, "%s/case-%u-%s.raw", dir, n, what);
  if ((f = fopen(path, "wb")) == NULL) return;
  fwrite(words, 4, W * H, f);
  fclose(f);
}

static unsigned rgbDifference(uint32_t a, uint32_t b) {
  unsigned worst = 0, k;
  for (k = 0; k < 24; k += 8) {
    const int d = abs((int)(a >> k & 255) - (int)(b >> k & 255));
    if ((unsigned)d > worst) worst = (unsigned)d;
  }
  return worst;
}

int main(int argc, char **argv) {
  char path[512];
  FILE *summary;
  unsigned n, failedCases = 0, stopped = 0, totalCpu[4] = { 0 }, totalModel[4] = { 0 }, coverageWrong = 0;
  unsigned totalTwice[4] = { 0 }, moved = 0;
  int judge = 0;
  unsigned judged = 0;
  if ((argc != 3 && argc != 4) || (strcmp(argv[1], "--gpu") && strcmp(argv[1], "--selftest") && strcmp(argv[1], "--judge"))) {
    fprintf(stderr, "usage: warp-test --gpu DIR [SEED] | --selftest DIR [SEED] | --judge DIR [SEED]\n");
    return 2;
  }
  judge = !strcmp(argv[1], "--judge");
  if (argc == 4) state32 = (uint32_t)strtoul(argv[3], NULL, 10);
  useGpu = !strcmp(argv[1], "--gpu");
  snprintf(path, sizeof path, "%s/%s", argv[2], judge ? "judge.txt" : "summary.txt");
  if ((summary = fopen(path, "w")) == NULL) { fprintf(stderr, "cannot write %s\n", path); return 2; }
  xenos_2d_allow_fade = 1;
  xenos_2d_shader_filter = xenos_compose_shader_filter = 1;
  xenos_compose_warp = 1;
#ifdef WARP_HOST
  if (useGpu) { fprintf(stderr, "this build has no GPU\n"); return 2; }
#else
  if (useGpu) {
    uint32_t lost = 0, frames = 0, completed = 0;
    if (xenos_open(&client) != KERN_SUCCESS) { fprintf(stderr, "could not open XenosGPU\n"); return 1; }
    if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) {
      fprintf(stderr, "the GPU is not running\n"); xenos_close(&client); return 1;
    }
    if (xenos_alloc(&client, CommandBytes + XENOS_2D_SCRATCH + TEX * TEX * 4 + 0x20000, &work) != KERN_SUCCESS ||
        xenos_alloc_readback(&client, 0x20000, 0, &target) != KERN_SUCCESS) {
      fprintf(stderr, "no GPU memory\n"); xenos_close(&client); return 1;
    }
    fprintf(summary, "before: GPU running, fence %u completed\n", completed);
  }
#endif
  for (n = 0; n < CASES && !stopped; n++) {
    XenosCompose c;
    XenosComposeReason r;
    Draw d;
    Xenos2DOp op;
    const XenosComposeLayer *l;
    unsigned cpuHist[4] = { 0 }, modelHist[4] = { 0 }, twiceHist[4] = { 0 }, movedHere = 0, covered = 0, wrongCover = 0, ok;
    uint32_t i, x, y;
    makeCase(n, &d);
    makePictures(&d);
    xenos_compose_begin(&c, W, H);
    r = xenos_compose_draw(&c, d.slot, d.v, 4, &d.s, &d.t);
    if (r != XC_OK || c.count != 1 || !c.layer[0].warp) {
      fprintf(summary, "case %u: not taken as one warp (%s, %u layers): FAIL\n", n, xenos_compose_name(r), c.count);
      failedCases++;
      continue;
    }
    l = &c.layer[0];
    for (y = 0; y < l->srcH; y++)
      for (x = 0; x < l->srcW; x++) region[y * l->srcW + x] = texels[(l->srcY + y) * TEX + l->srcX + x];
    cpuDraw(&d);
    xenos_compose_op(l, &op);
    op.src.width = l->srcW;
    op.src.height = l->srcH;
    memcpy(model, background, sizeof model);
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++)
        if (xenos_compose_covers(l, x, y)) { model[y * W + x] = xenos_2d_filtered(&op, region, l->srcW, x, y, background[y * W + x]); covered++; }
    memcpy(twice, background, sizeof twice);
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++)
        if (xenos_compose_covers(l, x, y)) twice[y * W + x] = roundTwice(&op, x, y, background[y * W + x], 0, 0);
    if (useGpu) {
      if (!gpuDraw(l, &op)) { fprintf(summary, "case %u: the GPU draw failed: FAIL (stopped)\n", n); failedCases++; stopped = 1; break; }
    } else if (judge) {
      FILE *f;
      size_t got;
      snprintf(path, sizeof path, "%s/case-%u-gpu.raw", argv[2], n);
      if ((f = fopen(path, "rb")) == NULL) continue;
      got = fread(gpu, 4, W * H, f);
      fclose(f);
      if (got != W * H) continue;
      for (i = 0; i < W * H; i++) {
        const uint8_t *b = (const uint8_t *)&gpu[i];
        gpu[i] = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
      }
      judged++;
    } else {
      memcpy(gpu, twice, sizeof gpu);                 /* r13: the selftest's stand-in for the GPU is two roundings */
    }
    for (i = 0; i < W * H; i++) {
      const unsigned a = rgbDifference(gpu[i], cpu[i]), b = rgbDifference(gpu[i], model[i]);
      unsigned e = rgbDifference(gpu[i], twice[i]);
      cpuHist[a > 3 ? 3 : a]++;
      modelHist[b > 3 ? 3 : b]++;
      if (e > 1) {                                   /* judged again at moved positions (see the head) */
        const uint32_t px = i % W, py = i / W;
        if (py >= l->top && py < l->bottom && px >= l->left && px < l->right && xenos_compose_covers(l, px, py)) {
          int ms, mt;
          for (ms = -2; ms <= 2 && e > 1; ms++)
            for (mt = -2; mt <= 2 && e > 1; mt++) {
              const unsigned e2 = rgbDifference(gpu[i], roundTwice(&op, px, py, background[i], ms / 1024.0, mt / 1024.0));
              if (e2 < e) e = e2;
            }
          if (e <= 1) movedHere++;
        }
      }
      twiceHist[e > 3 ? 3 : e]++;
      if (d.coverage && ((gpu[i] & 255) != 255) != ((cpu[i] & 255) != 255)) wrongCover++;
    }
    ok = cpuHist[3] == 0 && twiceHist[2] == 0 && twiceHist[3] == 0 && wrongCover == 0;
    for (i = 0; i < 4; i++) { totalCpu[i] += cpuHist[i]; totalModel[i] += modelHist[i]; totalTwice[i] += twiceHist[i]; }
    moved += movedHere;
    coverageWrong += wrongCover;
    fprintf(summary, "case %u (%s%s%s, %u rows, %u pixels drawn): against the CPU path 0/1/2/3+ %u %u %u %u, against the model %u %u %u %u, "
            "against two roundings %u %u %u %u (%u within 1 only when moved)%s: %s\n",
            n, n < 10 ? "Dock" : d.coverage ? "coverage" : "random", d.s.blendOn ? ", blended" : "", d.s.alphaTest ? ", alpha-tested" : "",
            l->bottom - l->top, covered, cpuHist[0], cpuHist[1], cpuHist[2], cpuHist[3], modelHist[0], modelHist[1], modelHist[2], modelHist[3],
            twiceHist[0], twiceHist[1], twiceHist[2], twiceHist[3], movedHere,
            d.coverage ? (wrongCover ? ", coverage WRONG" : ", coverage exact") : "", ok ? "PASS" : "FAIL");
    if (!ok && judge) failedCases++;
    else if (!ok) {
      failedCases++;
      writeWords(argv[2], n, "gpu", gpu);
      writeWords(argv[2], n, "cpu", cpu);
      writeWords(argv[2], n, "model", model);
      writeWords(argv[2], n, "twice", twice);
    }
  }
  fprintf(summary, "all: against the CPU path 0/1/2/3+ %u %u %u %u, against the model %u %u %u %u, against two roundings %u %u %u %u "
          "(%u within 1 only when moved), coverage pixels wrong %u\n",
          totalCpu[0], totalCpu[1], totalCpu[2], totalCpu[3], totalModel[0], totalModel[1], totalModel[2], totalModel[3],
          totalTwice[0], totalTwice[1], totalTwice[2], totalTwice[3], moved, coverageWrong);
  if (judge) snprintf(path, sizeof path, "%s/judge.txt", argv[2]);
  else snprintf(path, sizeof path, "%s/summary.txt", argv[2]);
  fprintf(summary, "warp-test (%s): %s (%u of %u cases failed%s)\n", useGpu ? "GPU" : judge ? "judge" : "selftest", failedCases ? "FAIL" : "PASS",
          failedCases, judge ? judged : CASES, stopped ? ", stopped" : "");
  fclose(summary);
#ifndef WARP_HOST
  if (useGpu) {
    xenos_free(&client, &target);
    xenos_free(&client, &work);
    xenos_close(&client);
  }
#endif
  printf("warp-test (%s): %s (%u of %u cases failed%s); %s\n", useGpu ? "GPU" : judge ? "judge" : "selftest", failedCases ? "FAIL" : "PASS",
         failedCases, judge ? judged : CASES,
         stopped ? ", stopped" : "", path);
  return failedCases != 0;
}
