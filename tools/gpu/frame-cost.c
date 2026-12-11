/*
 * frame-cost.c: roadmap task E-03 (docs/GPU-DRIVER-ROADMAP.md). The cost of one composed update on the direct path (draw into
 * a kept 1080p composite surface, then copy the damaged area into a surface in the scanout's byte order, as the kernel's
 * present will) against check mode (the readback path of step 4.3: the picture from before goes up, the GPU draws, the result
 * is read back through the cached target).
 *
 *   frame-cost --selftest              anywhere (G5): the scenes against the CPU reference, the 8 x 8 present rule
 *   sudo frame-cost [--repeat N]       on the Xbox with XenosGPU loaded (root: the cached readback needs an administrator)
 *
 * Three updates shaped like recorded ones (the c3d and h9 logs): "menu" 247 x 495 at (93, 14), three layers; "window move"
 * an 800 x 600 window moved 16 pixels right, 816 x 600 at (400, 300), three layers; "full screen" 1920 x 1080, six layers.
 * Every copy's texels are uploaded each time, as the executor does today; the table also gives the time without the upload
 * (what a texture cache, B-06, would leave). Times are wall-clock in ms: median, 95th percentile.
 * After the timing each scene is drawn once more on both paths and the two pictures are compared pixel by pixel (they must be
 * equal: the same GPU operations), and the stand-in's copy of the damaged area is compared with the composite surface.
 *
 * Build: XenosGLD/make-gld.sh ("frame-cost"). Nothing here touches the display: no scanout, no flip, no register write.
 */
#include "xenos_compose_op.h"
#include "xenos_gpu_exec.h"
#include "xenos_2d.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

enum { ScreenW = 1920, ScreenH = 1080, MaxLayers = 6, MaxRepeat = 500, SceneCount = 3 };

typedef struct {
  const char *name;
  uint32_t x, y, w, h;                       /* the update's place on the screen */
  uint32_t count;
  XenosDisplayLayer layers[MaxLayers];       /* in the update's own coordinates */
} Scene;

static uint32_t rnd = 12345;
static uint32_t next(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

/* Texels of a copy layer (w x h). Opaque: alpha 255, a pattern. Premultiplied: alpha a, channels at most a. */
static uint32_t *texels(uint32_t w, uint32_t h, int premultiplied, uint32_t seed) {
  uint32_t *t = malloc((size_t)w * h * 4), i;
  rnd = seed;
  for (i = 0; i < w * h; i++) {
    uint32_t v = next();
    if (!premultiplied) t[i] = 0xff000000u | (v & 0xffffffu);
    else {
      uint32_t a = 0x40 + (v >> 24) % 0xc0, r = (v & 0xff) * a / 255, g = ((v >> 8) & 0xff) * a / 255, b = ((v >> 16) & 0xff) * a / 255;
      t[i] = a << 24 | r << 16 | g << 8 | b;
    }
  }
  return t;
}

static void copyLayer(XenosDisplayLayer *d, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom, int premultiplied,
                      uint32_t seed) {
  memset(d, 0, sizeof *d);
  d->layer.kind = XC_COPY;
  d->layer.mode = premultiplied ? XC_PREMULTIPLIED : XC_REPLACE;
  d->layer.left = left; d->layer.top = top; d->layer.right = right; d->layer.bottom = bottom;
  d->layer.source = premultiplied ? XC_SOURCE_ARGB : XC_SOURCE_OPAQUE;
  d->texels = texels(right - left, bottom - top, premultiplied, seed);
}

static void fillLayer(XenosDisplayLayer *d, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom, uint32_t color, int premultiplied) {
  memset(d, 0, sizeof *d);
  d->layer.kind = XC_FILL;
  d->layer.mode = premultiplied ? XC_PREMULTIPLIED : XC_REPLACE;
  d->layer.left = left; d->layer.top = top; d->layer.right = right; d->layer.bottom = bottom;
  d->layer.color = color;
}

static void scenes(Scene s[SceneCount]) {
  memset(s, 0, sizeof(Scene) * SceneCount);
  s[0].name = "menu"; s[0].x = 93; s[0].y = 14; s[0].w = 247; s[0].h = 495; s[0].count = 3;
  copyLayer(&s[0].layers[0], 0, 0, 247, 495, 0, 1);              /* what is under the menu */
  copyLayer(&s[0].layers[1], 0, 0, 247, 481, 1, 2);              /* the menu, premultiplied */
  fillLayer(&s[0].layers[2], 0, 481, 247, 495, 0x40000000u, 1);  /* its shadow strip */
  s[1].name = "window move"; s[1].x = 400; s[1].y = 300; s[1].w = 816; s[1].h = 600; s[1].count = 3;
  copyLayer(&s[1].layers[0], 0, 0, 816, 600, 0, 3);              /* the desktop under old and new place */
  copyLayer(&s[1].layers[1], 16, 0, 816, 600, 0, 4);             /* the window at its new place */
  copyLayer(&s[1].layers[2], 0, 576, 816, 600, 1, 5);            /* a shadow along the bottom */
  s[2].name = "full screen"; s[2].x = 0; s[2].y = 0; s[2].w = ScreenW; s[2].h = ScreenH; s[2].count = 6;
  copyLayer(&s[2].layers[0], 0, 0, ScreenW, ScreenH, 0, 6);      /* desktop picture */
  copyLayer(&s[2].layers[1], 100, 100, 900, 700, 0, 7);
  copyLayer(&s[2].layers[2], 500, 250, 1300, 850, 0, 8);
  copyLayer(&s[2].layers[3], 1000, 380, 1800, 980, 0, 9);
  copyLayer(&s[2].layers[4], 0, 0, ScreenW, 22, 1, 10);          /* menu bar */
  copyLayer(&s[2].layers[5], 460, 1000, 1460, 1080, 1, 11);      /* Dock */
}

/* The CPU reference of a scene's pixel (x, y in the update), over `under`. */
static uint32_t reference(const Scene *s, uint32_t x, uint32_t y, uint32_t under) {
  uint32_t pixel = under, j;
  for (j = 0; j < s->count; j++) {
    const XenosComposeLayer *l = &s->layers[j].layer;
    if (x >= l->left && x < l->right && y >= l->top && y < l->bottom) {
      Xenos2DOp op;
      uint32_t source = 0;
      xenos_compose_op(l, &op);
      if (s->layers[j].texels) source = xenos_compose_texel(l, s->layers[j].texels, x, y);
      pixel = xenos_2d_reference(&op, source, pixel);
    }
  }
  return pixel;
}

static int maxDiff(uint32_t a, uint32_t b) {
  int d = 0, k;
  for (k = 0; k < 24; k += 8) {
    int e = (int)((a >> k) & 255) - (int)((b >> k) & 255);
    if (e < 0) e = -e;
    if (e > d) d = e;
  }
  return d;
}

static int selftest(void) {
  static Scene s[SceneCount];
  int failures = 0, i;
  uint32_t r[4] = {93, 14, 340, 509};
  scenes(s);
  /* the first layer of every scene is opaque and covers it: the picture does not depend on what was there */
  for (i = 0; i < SceneCount; i++) {
    uint32_t k;
    for (k = 0; k < 2000; k++) {
      uint32_t x = next() % s[i].w, y = next() % s[i].h;
      if (reference(&s[i], x, y, 0xff123456u) != reference(&s[i], x, y, 0xff000000u)) { failures++; break; }
    }
    if (s[i].layers[0].layer.left || s[i].layers[0].layer.top || s[i].layers[0].layer.right != s[i].w ||
        s[i].layers[0].layer.bottom != s[i].h || s[i].layers[0].layer.mode != XC_REPLACE) failures++;
  }
  /* premultiplied texels: no channel above alpha */
  for (i = 0; i < 1000; i++) {
    uint32_t t = s[0].layers[1].texels[i], a = t >> 24;
    if (((t >> 16) & 255) > a || ((t >> 8) & 255) > a || (t & 255) > a) { failures++; break; }
  }
  /* blending changes the picture where the menu is (the reference is not just the top layer) */
  if (reference(&s[0], 10, 10, 0) == (s[0].layers[1].texels[10 * 247 + 10] | 0xff000000u)) failures++;
  xenos_gpu_exec_present_rect(r, ScreenW, ScreenH);
  if (r[0] != 88 || r[1] != 8 || r[2] != 344 || r[3] != 512) { printf("FAIL present rect %u %u %u %u\n", r[0], r[1], r[2], r[3]); failures++; }
  r[0] = 1915; r[1] = 1075; r[2] = 1920; r[3] = 1080;
  xenos_gpu_exec_present_rect(r, ScreenW, ScreenH);
  if (r[0] != 1912 || r[1] != 1072 || r[2] != 1920 || r[3] != 1080) { printf("FAIL present rect at the edge\n"); failures++; }
  if (maxDiff(0xff0000ffu, 0xff0000f0u) != 15 || maxDiff(0x00ffffffu, 0xffffffffu) != 0) failures++;
  printf("frame-cost selftest %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}

#ifndef FRAME_COST_HOST
static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec * 1e3 + t.tv_usec * 1e-3;
}

static int cmp(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

static void stat(double *t, int n, double *median, double *p95) {
  int k = (95 * n + 99) / 100 - 1;
  qsort(t, n, sizeof(double), cmp);
  *median = t[(n - 1) / 2];
  *p95 = t[k < 0 ? 0 : k];
}

enum { Parts = 5 };   /* check: upload, GPU, readback, total; direct: upload, GPU, present, total, total without upload */
static const char *partName[2][Parts] = {
  {"upload", "GPU", "readback", "total", ""},
  {"upload", "GPU", "present", "total", "no upload"}};

static int run(int repeat) {
  static Scene s[SceneCount];
  static double t[2][Parts][MaxRepeat];
  uint32_t *before = malloc(ScreenW * ScreenH * 4), *out = malloc(ScreenW * ScreenH * 4), *direct = malloc(ScreenW * ScreenH * 4);
  int i, r, p, ok = 1;
  scenes(s);
  if (!before || !out || !direct) return 2;
  for (i = 0; i < ScreenW * ScreenH; i++) before[i] = 0xff000000u | (i * 2654435761u >> 8);
  if (xenos_gpu_exec_screen_open(ScreenW, ScreenH, 1) != XD_GPU_OK) { fprintf(stderr, "no GPU client or memory\n"); return 2; }
  printf("%-12s %-6s %-9s %10s %10s\n", "update", "path", "part", "median ms", "p95 ms");
  for (i = 0; i < SceneCount && ok; i++) {
    const uint32_t damage[4] = {s[i].x, s[i].y, s[i].x + s[i].w, s[i].y + s[i].h};
    for (r = -1; r < repeat && ok; r++) {        /* r = -1: once untimed */
      double s0[3], a, b, c;
      uint32_t fence;
      memcpy(s0, xenos_gpu_exec_seconds, sizeof s0);
      a = now();
      if (xenos_gpu_exec(s[i].layers, s[i].count, before, s[i].w, s[i].h, out) != XD_GPU_OK || !xenos_gpu_exec_cached) {
        printf("FAIL %s: check mode refused, lost or not cached\n", s[i].name); ok = 0; break;
      }
      b = now();
      if (r >= 0) {
        t[0][0][r] = (xenos_gpu_exec_seconds[0] - s0[0]) * 1e3;
        t[0][1][r] = (xenos_gpu_exec_seconds[1] - s0[1]) * 1e3;
        t[0][2][r] = (xenos_gpu_exec_seconds[2] - s0[2]) * 1e3;
        t[0][3][r] = b - a;
      }
      memcpy(s0, xenos_gpu_exec_seconds, sizeof s0);
      a = now();
      if (xenos_gpu_exec_screen_compose(s[i].layers, s[i].count, s[i].x, s[i].y, &fence) != XD_GPU_OK) {
        printf("FAIL %s: direct compose refused or lost\n", s[i].name); ok = 0; break;
      }
      b = now();
      if (xenos_gpu_exec_screen_present_standin(damage, &fence) != XD_GPU_OK) {
        printf("FAIL %s: present stand-in refused or lost\n", s[i].name); ok = 0; break;
      }
      c = now();
      if (r >= 0) {
        t[1][0][r] = (xenos_gpu_exec_seconds[0] - s0[0]) * 1e3;
        t[1][1][r] = (b - a) - t[1][0][r];
        t[1][2][r] = c - b;
        t[1][3][r] = c - a;
        t[1][4][r] = c - a - t[1][0][r];
      }
    }
    if (!ok) break;
    for (p = 0; p < 2; p++) {
      int q;
      for (q = 0; q < Parts; q++) {
        double m, x;
        if (!*partName[p][q]) continue;
        stat(t[p][q], repeat, &m, &x);
        printf("%-12s %-6s %-9s %10.2f %10.2f\n", s[i].name, p ? "direct" : "check", partName[p][q], m, x);
      }
    }
    /* the pictures: check mode's out (from the last run) against the composite surface and the stand-in */
    {
      uint32_t n = s[i].w * s[i].h, k, wrong = 0, wrongStandIn = 0, refWorst = 0;
      if (!xenos_gpu_exec_screen_read(0, s[i].x, s[i].y, s[i].w, s[i].h, direct)) { printf("FAIL %s: read\n", s[i].name); ok = 0; break; }
      for (k = 0; k < n; k++) if ((out[k] & 0xffffffu) != (direct[k] & 0xffffffu)) wrong++;
      for (k = 0; k < 4096; k++) {
        uint32_t x = next() % s[i].w, y = next() % s[i].h, d = (uint32_t)maxDiff(reference(&s[i], x, y, 0), direct[y * s[i].w + x]);
        if (d > refWorst) refWorst = d;
      }
      if (!xenos_gpu_exec_screen_read(1, s[i].x, s[i].y, s[i].w, s[i].h, out)) { printf("FAIL %s: read stand-in\n", s[i].name); ok = 0; break; }
      for (k = 0; k < n; k++) {
        uint32_t v = out[k];   /* the scanout's byte order: compare as the same set of channel bytes */
        uint32_t asArgb = ((v & 0xff) << 24) | ((v >> 8) & 0xff) << 16 | ((v >> 16) & 0xff) << 8 | (v >> 24);
        if ((direct[k] & 0xffffffu) != (v & 0xffffffu) && (direct[k] & 0xffffffu) != (asArgb & 0xffffffu)) wrongStandIn++;
      }
      printf("%-12s pictures: direct against check %u of %u pixels differ; stand-in against direct %u differ; "
             "worst against the CPU reference %u (4,096 samples)\n", s[i].name, wrong, n, wrongStandIn, refWorst);
      if (wrong || wrongStandIn || refWorst > 2) ok = 0;
    }
  }
  xenos_gpu_exec_end();
  printf("%s\n", ok ? "DONE" : "FAIL");
  return ok ? 0 : 1;
}
#endif

int main(int argc, char **argv) {
  int repeat = 100;
  if (argc == 2 && !strcmp(argv[1], "--selftest")) return selftest();
#ifndef FRAME_COST_HOST
  if (argc == 3 && !strcmp(argv[1], "--repeat")) repeat = atoi(argv[2]);
  else if (argc != 1) { fprintf(stderr, "usage: frame-cost [--repeat N] | --selftest\n"); return 2; }
  if (repeat < 1 || repeat > MaxRepeat) return 2;
  return run(repeat);
#else
  (void)repeat;
  fprintf(stderr, "host build: --selftest only\n");
  return 2;
#endif
}
