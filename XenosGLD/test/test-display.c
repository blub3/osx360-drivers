/*
 * test-display: host test of xenos_display.c, which it includes (XENOS_DISPLAY_C is its name), so that mmap and malloc can fail, with stand-ins for the query, the GPU and the screen (GPU plan step 4.3, g2c).
 *   gcc -std=gnu99 -Wall -I XenosGLD/src -I include -DXENOS_DISPLAY_C='"../src/xenos_display.c"' -o test-display XenosGLD/test/test-display.c \
 *       XenosGLD/src/xenos_compose.c XenosGLD/src/xenos_present.c -lm
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
static int failMap, failMalloc;
static void *testMap(void *a, size_t n, int p, int f, int d, off_t o) { return failMap ? MAP_FAILED : mmap(a, n, p, f, d, o); }
static void *testMalloc(size_t n) { return failMalloc ? NULL : malloc(n); }
#define mmap testMap
#define malloc testMalloc
#include XENOS_DISPLAY_C
#undef mmap
#undef malloc
#include <stdio.h>
#include <sys/mman.h>
#ifndef MAP_ANON
#define MAP_ANON MAP_ANONYMOUS
#endif
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "xenos_compose_op.h"
#include "../../tools/gpu/settle-band.h"

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}
static uint32_t state = 11;
static uint32_t rnd(uint32_t limit) {
  state = state * 1664525u + 1013904223u;
  return (state >> 8) % limit;
}

enum { SW = 200, SH = 150, ROW = 210 };
static uint32_t screenMemory[ROW * SH], screenWant[ROW * SH];
static XenosScreen theScreen = { screenMemory, ROW * 4, SW, SH, NULL };
static XenosShape shapeNow;              /* what the query says */
static int queryWorks, screenWorks, gpuAnswer, gpuError, queries, gpuCalls;
static uint32_t gpuOffset;               /* added to the picture's blue by a GPU that is wrong */

static int query(void *c, uint32_t id, XenosShape *shape) {
  (void)c;
  queries++;
  if (!queryWorks || id != 1) return 0;
  *shape = shapeNow;
  return 1;
}

static const XenosScreen *screenHook(void *c) {
  (void)c;
  return screenWorks ? &theScreen : NULL;
}

/* A GPU that draws fills and copies exactly: the test's software picture is made by the same code. */
static void paint(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  uint32_t i, x, y;
  if (out != before) memcpy(out, before, (size_t)width * height * 4);   /* in place too, as xenos_cpu_paint (b07-6b) */
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++)
        out[y * width + x] = l->kind == XC_FILL ? l->color : xenos_compose_texel(l, layers[i].texels, x, y);
  }
}

static int gpu(void *c, const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  uint32_t i;
  (void)c;
  gpuCalls++;
  if (gpuAnswer != XD_GPU_OK) { for (i = 0; i < width * height; i++) out[i] = 0xdead0000u; return gpuAnswer; }
  paint(layers, count, before, width, height, out);
  if (gpuError) for (i = 0; i < width * height; i++) out[i] ^= gpuOffset;
  return XD_GPU_OK;
}
static const XenosDisplayHooks hooks = { NULL, query, gpu, screenHook, NULL, NULL, NULL };

static void plainState(XenosGLDState *s) {
  memset(s, 0, sizeof *s);
  s->colorMask = 15; s->shade = 0x1d01; s->polygonFront = s->polygonBack = 0x1b02;
  s->srcRGB = s->srcA = 1; s->dstRGB = s->dstA = 0x303; s->env[0] = 0x21000000;
}

static void setShape(int x, int y, int w, int h, uint32_t sequence) {
  memset(&shapeNow, 0, sizeof shapeNow);
  shapeNow.sequence = sequence;
  shapeNow.options = 5;
  shapeNow.bounds.x = x; shapeNow.bounds.y = y; shapeNow.bounds.w = w; shapeNow.bounds.h = h;
  shapeNow.count = 1;
  shapeNow.rect[0] = shapeNow.bounds;
}

static void clearScreen(void) {
  for (uint32_t i = 0; i < ROW * SH; i++) screenMemory[i] = screenWant[i] = 0x00100000u + i;
}

/* Opaque fills of whole pixels; the software renderer's picture is painted by paint() into d->picture afterwards. */
static void drawFill(XenosDisplay *d, int x, int y, int w, int h, uint32_t color, uint32_t slot) {
  XenosGLDVertex v[4];
  XenosGLDState s;
  int i, k;
  plainState(&s);
  for (i = 0; i < 4; i++) {
    v[i].x = (float)(x + ((i == 1 || i == 2) ? w : 0));
    v[i].y = (float)((int)d->height - (y + (i >= 2 ? h : 0)));
    v[i].w = 1; v[i].s = v[i].t = 0;
    for (k = 0; k < 4; k++) v[i].color[k] = (float)(color >> (k == 3 ? 24 : 16 - 8 * k) & 255) / 255.0f;
  }
  xenos_display_draw(d, slot, v, 4, &s, NULL);
}

/* What the software renderer does after each drawing: it draws the newest layer over its picture. */
static void softwareLast(XenosDisplay *d, uint32_t had) {
  uint32_t x, y;
  if (d->layerCount <= had) return;
  {
    const XenosDisplayLayer *q = &d->layers[d->layerCount - 1];
    const XenosComposeLayer *l = &q->layer;
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++)
        d->picture[y * d->width + x] = l->kind == XC_FILL ? l->color : xenos_compose_texel(l, q->texels, x, y);
  }
}

static void software(XenosDisplay *d) {
  uint32_t *copy = malloc((size_t)d->width * d->height * 4);
  paint(d->layers, d->layerCount, d->before, d->width, d->height, copy);
  memcpy(d->picture, copy, (size_t)d->width * d->height * 4);
  free(copy);
}

static uint32_t stockOf(uint32_t answer) { return answer; }

/* Everything that refuses an attach, in order of precedence. */
static void attachReasons(void) {
  XenosDisplay d;
  int i;
  XenosAttachReason reason;
  setShape(10, 10, 60, 40, 1);
  queryWorks = screenWorks = 1;
  for (i = 0; i < 21; i++) {
    XenosAttachReason want = XD_TAKEN;
    uint32_t limit = 5, pixels = 5000;
    XenosDisplayMode mode = XD_CHECK;
    setShape(10, 10, 60, 40, 1);
    queryWorks = screenWorks = 1;
    uint32_t id = 1;
    int latch = 0;
    switch (i) {
      case 0: break;
      case 1: mode = XD_REFUSE; want = XD_MODE; break;
      case 2: limit = 0; want = XD_LIMIT; break;
      case 3: pixels = 2399; want = XD_PIXELS; break;
      case 4: pixels = 2400; break;
      case 5: queryWorks = 0; want = XD_QUERY; break;
      case 6: id = 2; want = XD_QUERY; break;
      case 7: screenWorks = 0; want = XD_SCREEN; break;
      case 8: setShape(SW, 0, 10, 10, 1); want = XD_OFFSCREEN; break;
      case 9: setShape(0, SH, 10, 10, 1); want = XD_OFFSCREEN; break;
      case 10: setShape(-10, 0, 10, 10, 1); want = XD_OFFSCREEN; break;
      case 11: setShape(0, -10, 10, 10, 1); want = XD_OFFSCREEN; break;
      case 12: setShape(SW - 1, SH - 1, 10, 10, 1); break;
      case 13: setShape(-9, -9, 10, 10, 1); break;
      case 14: latch = 1; want = XD_LATCHED; break;
      case 15: setShape(0, 0, 0, 10, 1); want = XD_QUERY; break;
      case 16: setShape(0, 0, 2049, 1, 1); pixels = 1000000; want = XD_PIXELS; break;
      case 17: setShape(0, 0, 1, 2049, 1); pixels = 1000000; want = XD_PIXELS; break;
      /* the settle bands (settle-band.h) are refused at the caps of the runs that use them (decision 22) */
      case 18: setShape(kBandLeft, kBandTop, kBandRight - kBandLeft, kBandBottom - kBandTop, 1); pixels = 300000; want = XD_PIXELS; break;
      case 19: setShape(kWideBandLeft, kWideBandTop, kWideBandRight - kWideBandLeft, kWideBandBottom - kWideBandTop, 1);
        pixels = 1500000; want = XD_PIXELS; break;
      case 20: setShape(kWideBandLeft, kWideBandTop, kWideBandRight - kWideBandLeft, kWideBandBottom - kWideBandTop, 1);
        pixels = SETTLE_WIDE_BAND_PIXELS - 1; want = XD_PIXELS; break;
    }
    xenos_display_init(&d, &hooks, mode, limit, pixels);
    d.latched = latch;
    reason = xenos_display_attach(&d, id);
    expect(reason == want, xenos_attach_name(reason), i, reason);
    expect(d.attached == (want == XD_TAKEN), "attached", i, 0);
    expect(d.counts.attach[want] == 1 && d.counts.updates == 1 && d.counts.taken == (want == XD_TAKEN), "counted", i, 0);
    xenos_display_end(&d);
  }
  setShape(10, 10, 60, 40, 1);
  queryWorks = 1;
  xenos_display_init(&d, &hooks, XD_CHECK, 5, 5000);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN, "attach", 0, 0);
  queryWorks = 0;
  expect(xenos_display_attach(&d, 1) == XD_QUERY && !d.attached, "the old shape is used", 0, 0);
  queryWorks = 1;
  xenos_display_end(&d);
  xenos_display_init(&d, &hooks, XD_CHECK, 5, 5000);
  failMap = 1;
  expect(xenos_display_attach(&d, 1) == XD_MEMORY && !d.attached, "no memory", 0, 0);
  failMap = 0;
  expect(xenos_display_attach(&d, 1) == XD_TAKEN, "memory again", 0, 0);
  xenos_display_stock(&d, 2);
  expect(d.before >= d.picture + d.capacity + 1024 && d.gpuPicture >= d.before + d.capacity + 1024, "the pictures are apart", 0, 0);
  {                                      /* the pages around each picture must not be touched */
    uint32_t *at[6];
    int g;
    const uint32_t page = (uint32_t)getpagesize() / 4, size = (d.capacity + page - 1) / page * page;
    at[0] = d.picture - 1; at[1] = d.picture + size; at[2] = d.before - 1; at[3] = d.before + size; at[4] = d.gpuPicture - 1; at[5] = d.gpuPicture + size;
    for (g = 0; g < 6; g++) {
      pid_t child = fork();
      int status;
      if (child == 0) { signal(SIGSEGV, SIG_DFL); signal(SIGBUS, SIG_DFL); *(volatile uint32_t *)at[g] = 1; _exit(0); }
      waitpid(child, &status, 0);
      expect(WIFSIGNALED(status), "a guard page can be written", g, 0);
    }
  }
  {                                      /* a larger picture after a smaller one, and back */
    uint32_t pixels, x;
    for (pixels = 1000; pixels <= 64000; pixels *= 4) {
      setShape(0, 0, 100, (int)pixels / 100, 1);
      d.limitPixels = 70000;
      expect(xenos_display_attach(&d, 1) == XD_TAKEN && d.capacity >= (uint32_t)pixels, "a larger picture", (long)pixels, (long)d.capacity);
      for (x = 0; x < (uint32_t)(pixels / 100) * 100; x++) if (d.picture[x]) { expect(0, "the larger picture is not black", (long)x, 0); break; }
      memset(d.picture, 0x5a, (size_t)pixels / 100 * 400);
      setShape(0, 0, 10, 10, 1);
      expect(xenos_display_attach(&d, 1) == XD_TAKEN && d.picture[0] == 0 && d.picture[99] == 0, "the smaller picture is not black", 0, 0);
    }
  }
  xenos_display_end(&d);
  setShape(10, 10, 60, 40, 1);
  for (i = 0; i < XD_ATTACH_REASONS; i++) expect(xenos_attach_name((XenosAttachReason)i)[0] != '?', "a reason without a name", i, 0);
  for (i = 0; i < XD_WHY_REASONS; i++) expect(xenos_why_name((XenosShownWhy)i)[0] != '?', "a why without a name", i, 0);
  expect(xenos_attach_name((XenosAttachReason)99)[0] == '?' && xenos_why_name((XenosShownWhy)99)[0] == '?', "unknown names", 0, 0);
  /* The stock renderer's answer. */
  setShape(10, 10, 60, 40, 1);
  for (i = 0; i < 8; i++) {
    xenos_display_init(&d, &hooks, XD_CHECK, 5, 5000);
    expect(xenos_display_attach(&d, 1) == XD_TAKEN, "attach", i, 0);
    expect(xenos_display_stock(&d, stockOf((uint32_t)i)) == (i <= 4), "the stock answer", i, 0);
    expect(d.attached == (i <= 4) && d.counts.attach[XD_STOCK] == (i > 4), "after the stock answer", i, 0);
    xenos_display_end(&d);
  }
}

/* A whole update, with one thing wrong. */
enum { GOOD, GONE, CHANGED, ODD, GPU_REFUSED, GPU_LOST, NO_DRAW, SCREEN_GONE, NOTHING_VISIBLE, KINDS };

static void whole(unsigned rounds) {
  for (unsigned round = 0; round < rounds; round++) {
    XenosDisplay d;
    const int mode = rnd(2) ? XD_SHOW : XD_CHECK, kind = (int)rnd(KINDS), bx = (int)rnd(SW) - 20, by = (int)rnd(SH) - 20;
    const int w = 8 + (int)rnd(60), h = 8 + (int)rnd(40), drawings = 1 + (int)rnd(5);
    XenosShownWhy why = XD_WHY_OK;
    XenosShown shown, want;
    const uint32_t *expected = NULL;
    uint32_t *soft, *gpuWant;
    clearScreen();
    setShape(bx, by, w, h, 5);
    if (rnd(3) == 0) {                    /* several rectangles of the shape */
      shapeNow.count = 1 + rnd(5);
      for (uint32_t i = 0; i < shapeNow.count; i++) {
        shapeNow.rect[i].x = bx + (int)rnd((uint32_t)w); shapeNow.rect[i].y = by + (int)rnd((uint32_t)h);
        shapeNow.rect[i].w = 1 + (int)rnd((uint32_t)w); shapeNow.rect[i].h = 1 + (int)rnd((uint32_t)h);
      }
    }
    queryWorks = screenWorks = 1;
    gpuAnswer = XD_GPU_OK;
    gpuError = 0;
    xenos_display_init(&d, &hooks, (XenosDisplayMode)mode, 3, 100000);
    if (xenos_display_attach(&d, 1) != XD_TAKEN) { xenos_display_end(&d); continue; }
    xenos_display_stock(&d, 2);
    for (int i = 0; i < w * h; i++) d.picture[i] = rnd(1 << 24);        /* what is there before the first drawing */
    if (kind != NO_DRAW)
      for (int i = 0; i < drawings; i++) { const uint32_t had = d.layerCount; drawFill(&d, (int)rnd((uint32_t)w), (int)rnd((uint32_t)h), 1 + (int)rnd((uint32_t)w), 1 + (int)rnd((uint32_t)h), 0xff000000u | rnd(1 << 24), XC_SLOT_QUADS); softwareLast(&d, had); }
    if (kind == ODD) {
      if (rnd(2)) xenos_display_refuse(&d, 12); else drawFill(&d, 1, 1, 3, 3, 0xff010203u, 12);
      drawFill(&d, 1, 1, 3, 3, 0xff010203u, XC_SLOT_QUADS);              /* a good one after it changes nothing */
    }
    if (kind == NOTHING_VISIBLE) {
      xenos_display_end(&d);
      xenos_display_init(&d, &hooks, (XenosDisplayMode)mode, 3, 100000);
      xenos_display_attach(&d, 1);
      xenos_display_stock(&d, 2);
      drawFill(&d, 5000, 5000, 3, 3, 0xffffffffu, XC_SLOT_QUADS);
    }
    if (kind == GOOD && d.layerCount == 0) { xenos_display_end(&d); continue; }
    soft = malloc((size_t)w * (size_t)h * 4);
    gpuWant = malloc((size_t)w * (size_t)h * 4);
    if (kind == NOTHING_VISIBLE) memcpy(d.picture, d.before, (size_t)w * (size_t)h * 4);
    memcpy(soft, d.picture, (size_t)w * (size_t)h * 4);
    if (kind == ODD) soft[0] = d.picture[0] = 0x0badf00du;      /* the software renderer drew what the GPU must not show */
    memcpy(gpuWant, soft, (size_t)w * (size_t)h * 4);
    queries = 0;
    gpuCalls = 0;
    want = mode == XD_SHOW ? XD_SHOWN_GPU : XD_SHOWN_SOFTWARE;
    expected = mode == XD_SHOW ? gpuWant : soft;
    switch (kind) {
      case GONE: queryWorks = 0; want = XD_SHOWN_NOTHING; break;
      case CHANGED: shapeNow.sequence++; want = XD_SHOWN_NOTHING; break;
      case ODD: want = XD_SHOWN_SOFTWARE; expected = soft; break;
      case GPU_REFUSED: gpuAnswer = XD_GPU_REFUSED; want = XD_SHOWN_SOFTWARE; expected = soft; break;
      case GPU_LOST: gpuAnswer = XD_GPU_LOST; want = XD_SHOWN_SOFTWARE; expected = soft; break;
      case NO_DRAW: want = XD_SHOWN_NOTHING; break;
      case SCREEN_GONE: screenWorks = 0; want = XD_SHOWN_NOTHING; break;
      case NOTHING_VISIBLE: want = XD_SHOWN_SOFTWARE; expected = soft; break;
    }
    if (want != XD_SHOWN_NOTHING) xenos_present(&shapeNow, expected, (uint32_t)w, &(XenosScreen){ screenWant, ROW * 4, SW, SH, NULL });
    shown = xenos_display_flush(&d, &why);
    {
      const int anything = memcmp(screenMemory, screenWant, sizeof screenMemory) == 0;
      XenosScreen probe = { NULL, 0, 0, 0, NULL };
      (void)probe;
      /* A shape of which nothing is on the screen shows nothing: what xenos_present copied then is 0 pixels. */
      if (want != XD_SHOWN_NOTHING && shown == XD_SHOWN_NOTHING) {
        uint32_t *z = malloc(sizeof screenMemory);
        memcpy(z, screenWant, sizeof screenMemory);
        expect(xenos_present(&shapeNow, expected, (uint32_t)w, &(XenosScreen){ z, ROW * 4, SW, SH, NULL }) == 0, "nothing was shown although there was something", kind, shown);
        free(z);
      } else {
        expect(shown == want, "what is shown", kind, shown);
      }
      expect(anything, "the screen", kind, shown);
    }
    switch (kind) {
      case GOOD: expect(why == (mode == XD_SHOW ? XD_WHY_OK : XD_WHY_CHECK), "why good", why, 0); expect(gpuCalls == 1, "gpu called", gpuCalls, 0); break;
      case GONE: expect(why == XD_WHY_QUERY && gpuCalls == 0, "why gone", why, gpuCalls); break;
      case CHANGED: expect(why == XD_WHY_CHANGED && gpuCalls == 0, "why changed", why, gpuCalls); break;
      case ODD: expect(why == XD_WHY_COMPOSE && gpuCalls == 0, "why odd", why, gpuCalls); break;
      case GPU_REFUSED: expect(why == XD_WHY_GPU_REFUSED && d.latched == 0, "why refused", why, d.latched); break;
      case GPU_LOST: expect(why == XD_WHY_GPU_LOST && d.latched == 1, "why lost", why, d.latched); break;
      case NO_DRAW: expect(why == XD_WHY_NO_DRAWING && queries == 0 && gpuCalls == 0, "why nothing", why, queries); break;
      case NOTHING_VISIBLE: expect(why == XD_WHY_OK && gpuCalls == 0, "why not visible", why, gpuCalls); break;
      case SCREEN_GONE: expect(gpuCalls == 1, "the GPU draws", gpuCalls, 0); break;
    }
    expect(d.counts.shown[0] + d.counts.shown[1] + d.counts.shown[2] == 1, "shown once", kind, 0);
    expect(d.counts.why[why] == 1, "why counted", kind, why);
    expect(d.done == (kind != NO_DRAW), "done", kind, d.done);
    expect(d.attached == 0 && d.layerCount == 0 && d.drew == 0, "the update is over", kind, 0);
    if (kind == GPU_LOST) expect(xenos_display_attach(&d, 1) == XD_LATCHED, "the latch holds", 0, 0);
    /* After a flush, a second one shows nothing again, and drawings without an attach do nothing. */
    drawFill(&d, 0, 0, 5, 5, 0xffffffffu, XC_SLOT_QUADS);
    expect(xenos_display_flush(&d, &why) == XD_SHOWN_NOTHING && why == XD_WHY_NO_DRAWING && d.layerCount == 0, "a flush without an update", kind, 0);
    xenos_display_end(&d);
    free(soft);
    free(gpuWant);
  }
}

/* A picture that must be left out: drawings after the 64th layer, limits of updates, differences by limit, a wrong GPU. */
static void rest(void) {
  XenosDisplay d;
  XenosShownWhy why;
  uint32_t i;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK;
  gpuError = 0;
  setShape(10, 10, 60, 40, 1);
  xenos_display_init(&d, &hooks, XD_CHECK, 100, 10000);
  clearScreen();
  for (i = 0; i < XC_MAX_LAYERS + 1; i++) {
    if (i == 0) xenos_display_attach(&d, 1);
    if (i == 0) xenos_display_stock(&d, 2);
    drawFill(&d, 1, 1, 5, 5, 0xff0000ffu, XC_SLOT_QUADS);
  }
  software(&d);
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_SOFTWARE && why == XD_WHY_COMPOSE, "more than XC_MAX_LAYERS layers", why, 0);
  xenos_display_end(&d);
  /* r14: 400 layers, refused at the default limit and taken with "layers" (xenos_compose_max_layers = XC_MAX_LAYERS) */
  {
    unsigned limit;
    for (limit = 0; limit < 2; limit++) {
      XenosShownWhy w2;
      XenosShown shown;
      xenos_compose_max_layers = limit ? XC_MAX_LAYERS : XC_DEFAULT_LAYERS;
      xenos_display_init(&d, &hooks, XD_CHECK, 100, 10000);
      clearScreen();
      for (i = 0; i < 400; i++) {
        if (i == 0) xenos_display_attach(&d, 1);
        if (i == 0) xenos_display_stock(&d, 2);
        drawFill(&d, 1, 1, 5, 5, 0xff0000ffu, XC_SLOT_QUADS);
      }
      software(&d);
      shown = xenos_display_flush(&d, &w2);
      if (!limit) expect(shown == XD_SHOWN_SOFTWARE && w2 == XD_WHY_COMPOSE, "r14: 400 layers refused at 320", shown, w2);
      else expect(w2 != XD_WHY_COMPOSE && shown != XD_SHOWN_NOTHING, "r14: 400 layers taken with layers (check mode shows software, why CHECK)", shown, w2);
      xenos_display_end(&d);
    }
    xenos_compose_max_layers = XC_DEFAULT_LAYERS;
  }
  /* the limit of updates: done counts only those that drew */
  xenos_display_init(&d, &hooks, XD_CHECK, 2, 10000);
  for (i = 0; i < 5; i++) {
    const XenosAttachReason r = xenos_display_attach(&d, 1);
    expect(r == (i < 2 ? XD_TAKEN : XD_LIMIT), "the limit of updates", i, r);
    if (r == XD_TAKEN) { xenos_display_stock(&d, 2); drawFill(&d, 1, 1, 5, 5, 0xff0000ffu, XC_SLOT_QUADS); software(&d); xenos_display_flush(&d, &why); }
  }
  expect(d.counts.updates == 5 && d.counts.taken == 2 && d.counts.attach[XD_LIMIT] == 3, "the counts of the limit", d.counts.taken, 0);
  xenos_display_end(&d);
  /* A wrong GPU is counted: opaque pixels, outside pixels. */
  for (i = 0; i < 4; i++) {
    static const uint32_t offsets[4] = { 0x00030000u, 0x00000300u, 0x00000003u, 0x03000000u };
    xenos_display_init(&d, &hooks, XD_SHOW, 10, 10000);
    clearScreen();
    xenos_display_attach(&d, 1);
    xenos_display_stock(&d, 2);
    drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
    software(&d);
    gpuError = 1;
    gpuOffset = offsets[i];
    expect(xenos_display_flush(&d, &why) == XD_SHOWN_GPU, "shown", i, 0);
    expect(d.counts.wrongPixels == (i < 3 ? 100u : 0) && d.counts.outside == (i < 3 ? 60u * 40 - 100 : 0), "channels of the comparison", i, d.counts.wrongPixels);
    expect(screenMemory[(10 + 1) * ROW + 10 + 1] == (0xff203040u ^ offsets[i]), "the GPU's picture is shown", i, (long)screenMemory[11 * ROW + 11]);
    xenos_display_end(&d);
  }
  gpuError = 0;
  for (i = 0; i < 3; i++) {
    xenos_display_init(&d, &hooks, XD_SHOW, 10, 10000);
    xenos_display_attach(&d, 1);
    xenos_display_stock(&d, 2);
    drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
    software(&d);
    gpuError = i != 0;
    gpuOffset = i == 1 ? 1 : 2;
    xenos_display_flush(&d, &why);
    expect(d.counts.compared == 100, "compared", d.counts.compared, i);
    expect(d.counts.wrongPixels == (i ? 100u : 0), "wrong pixels", d.counts.wrongPixels, i);
    expect(d.counts.outside == (i ? 60u * 40 - 100 : 0), "outside", d.counts.outside, i);
    expect(d.counts.wrongUpdates == (i != 0), "wrong updates", d.counts.wrongUpdates, i);
    expect(d.counts.differences[0][i == 0 ? 0 : i == 1 ? 1 : 2] == 100, "the histogram", i, 0);
    xenos_display_end(&d);
  }
  gpuError = 0;
  /* Limits: a fill REPLACE starts anew, a blended one adds. */
  for (i = 0; i < 3; i++) {
    XenosGLDVertex v[4];
    XenosGLDState s;
    int k, c;
    xenos_display_init(&d, &hooks, XD_CHECK, 10, 10000);
    xenos_display_attach(&d, 1);
    xenos_display_stock(&d, 2);
    drawFill(&d, 0, 0, 60, 40, 0xff102030u, XC_SLOT_QUADS);
    plainState(&s);
    s.blendOn = 1;
    for (k = 0; k < (int)i; k++) {
      for (c = 0; c < 4; c++) {
        v[c].x = c == 1 || c == 2 ? 20.0f : 0.0f; v[c].y = (float)(d.height - (c >= 2 ? 10 : 0)); v[c].w = 1; v[c].s = v[c].t = 0;
        v[c].color[0] = v[c].color[1] = v[c].color[2] = 0; v[c].color[3] = 1;
      }
      xenos_display_draw(&d, XC_SLOT_QUADS, v, 4, &s, NULL);
    }
    software(&d);
    xenos_display_flush(&d, &why);
    expect(d.counts.differences[0][0] == (i ? 60 * 40 - 200 : 60 * 40), "limit 0", d.counts.differences[0][0], i);
    if (i) expect(d.counts.differences[i][0] == 200, "limit of the blended ones", d.counts.differences[i][0], i);
    xenos_display_end(&d);
  }
  /* Copies: the texels are taken when the drawing comes, a changed texture afterwards does not matter. */
  {
    uint32_t *texels = mmap((void *)0x20000000, 64 * 64 * 4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    uint64_t address = (uint64_t)(uintptr_t)texels;
    XenosGLDVertex v[4];
    XenosGLDState s;
    XenosGLDTexture t;
    int k, c;
    expect(address >> 32 == 0, "the texture's address must fit into 32 bits", 0, 0);
    if (address >> 32 == 0) {
      xenos_display_init(&d, &hooks, XD_CHECK, 10, 10000);
      xenos_display_attach(&d, 1);
      xenos_display_stock(&d, 2);
      for (k = 0; k < 64 * 64; k++) texels[k] = 0xff000000u | (uint32_t)k;
      plainState(&s);
      s.targets[0] = 4;
      memset(&t, 0, sizeof t);
      t.internal = 0x8058; t.format = 0x80e1; t.type = 0x8367; t.width = t.height = t.row = 64; t.picture = (uint32_t)address;
      for (c = 0; c < 4; c++) {
        v[c].x = c == 1 || c == 2 ? 20.0f : 5.0f; v[c].y = (float)d.height - (c >= 2 ? 16.0f : 6.0f); v[c].w = 1;
        v[c].s = v[c].x + 1; v[c].t = (float)d.height - v[c].y + 2;
        for (k = 0; k < 4; k++) v[c].color[k] = 1;
      }
      xenos_display_draw(&d, XC_SLOT_QUADS, v, 4, &s, &t);
      expect(d.layerCount == 1, "a copy", d.layerCount, 0);
      for (k = 0; k < 3; k++) {           /* faded: 2 for a blended one, 1 for a REPLACE, 0 after a plain one */
        XenosDisplay e;
        XenosGLDVertex f[4];
        XenosGLDState q = s;
        uint32_t want = k == 0 ? 2 : k == 1 ? 1 : 0;
        int z;
        memcpy(f, v, sizeof f);
        for (c = 0; c < 4; c++) for (z = 0; z < 4; z++) f[c].color[z] = k == 2 ? 1.0f : 100 / 255.0f;
        q.blendOn = k == 0;
        xenos_display_init(&e, &hooks, XD_CHECK, 10, 10000);
        xenos_display_attach(&e, 1);
        xenos_display_stock(&e, 2);
        xenos_display_draw(&e, XC_SLOT_QUADS, f, 4, &q, &t);
        expect(e.layerCount == 1, "a faded copy", e.layerCount, k);
        memcpy(e.picture, e.before, (size_t)e.width * e.height * 4);
        paint(e.layers, e.layerCount, e.before, e.width, e.height, e.picture);
        {
          XenosShownWhy w2;
          xenos_display_flush(&e, &w2);
        }
        expect(e.counts.differences[want][0] == 15 * 10, "the limit of a faded copy", e.counts.differences[want][0], k);
        xenos_display_end(&e);
      }
      {                                    /* r15: whole textures: one copy shared while the parts are unchanged, a second after a change */
        XenosDisplay e;
        XenosGLDVertex f[4];
        XenosShownWhy w2;
        int z;
        xenos_compose_whole_textures = 1;
        xenos_display_init(&e, &hooks, XD_CHECK, 10, 10000);
        xenos_display_attach(&e, 1);
        xenos_display_stock(&e, 2);
        xenos_display_draw(&e, XC_SLOT_QUADS, v, 4, &s, &t);
        memcpy(f, v, sizeof f);
        for (z = 0; z < 4; z++) f[z].s += 10;          /* another part of the same texture */
        xenos_display_draw(&e, XC_SLOT_QUADS, f, 4, &s, &t);
        texels[9 * 64 + 10] ^= 0x00010203u;            /* inside the first part */
        xenos_display_draw(&e, XC_SLOT_QUADS, v, 4, &s, &t);
        expect(e.layerCount == 3 && e.layers[0].whole && e.layers[0].wholeOwn && e.layers[0].wholeGen == 0,
               "r15: the first part's whole copy", e.layerCount, e.layers[0].wholeOwn);
        expect(e.layers[1].whole == e.layers[0].whole && !e.layers[1].wholeOwn && e.layers[1].layer.srcX == e.layers[0].layer.srcX + 10,
               "r15: another part shares it", e.layers[1].wholeOwn, (long)e.layers[1].layer.srcX);
        expect(e.layers[2].whole && e.layers[2].whole != e.layers[0].whole && e.layers[2].wholeOwn && e.layers[2].wholeGen == 1,
               "r15: a changed part gets a second copy", e.layers[2].wholeOwn, e.layers[2].wholeGen);
        expect(e.layers[0].whole[9 * 64 + 10] != texels[9 * 64 + 10] && e.layers[2].whole[9 * 64 + 10] == texels[9 * 64 + 10] &&
               e.layers[2].whole[63 * 64 + 63] == texels[63 * 64 + 63] && e.counts.wholeTaken == 2 && e.counts.wholeShared == 1,
               "r15: the copies hold the texture as it was", (long)e.counts.wholeTaken, (long)e.counts.wholeShared);
        texels[9 * 64 + 10] ^= 0x00010203u;
        xenos_display_flush(&e, &w2);
        xenos_display_end(&e);
        xenos_compose_whole_textures = 0;
        xenos_display_init(&e, &hooks, XD_CHECK, 10, 10000);
        xenos_display_attach(&e, 1);
        xenos_display_stock(&e, 2);
        xenos_display_draw(&e, XC_SLOT_QUADS, v, 4, &s, &t);
        expect(e.layerCount == 1 && e.layers[0].whole == NULL && e.counts.wholeTaken == 0, "r15: off by default: no whole copy", e.layerCount, 0);
        xenos_display_flush(&e, &w2);
        xenos_display_end(&e);
      }
      failMalloc = 1;                      /* no memory for the texels: the update is software's */
      {
        XenosDisplay e;
        XenosShownWhy w2;
        xenos_display_init(&e, &hooks, XD_SHOW, 10, 10000);
        xenos_display_attach(&e, 1);
        xenos_display_stock(&e, 2);
        xenos_display_draw(&e, XC_SLOT_QUADS, v, 4, &s, &t);
        failMalloc = 0;
        expect(xenos_display_flush(&e, &w2) == XD_SHOWN_SOFTWARE && w2 == XD_WHY_COMPOSE, "texels without memory", w2, 0);
        xenos_display_end(&e);
      }
      memset(texels, 0, 64 * 64 * 4);
      expect(d.layers[0].texels[0] == (0xff000000u | (uint32_t)(8 * 64 + 6)), "the texel", (long)d.layers[0].texels[0], 0);
      expect(d.layers[0].texels[14 * 0 + 3] == (0xff000000u | (uint32_t)(8 * 64 + 9)), "the texel in the row", (long)d.layers[0].texels[3], 0);
      expect(d.layers[0].texels[15 * 9 + 2] == (0xff000000u | (uint32_t)(17 * 64 + 8)), "the texel in the last row", (long)d.layers[0].texels[137], 0);
      xenos_display_end(&d);
    }
  }
  /* A new attach forgets an unfinished one. */
  xenos_display_init(&d, &hooks, XD_CHECK, 10, 10000);
  xenos_display_attach(&d, 1);
  xenos_display_stock(&d, 2);
  drawFill(&d, 0, 0, 5, 5, 0xff0000ffu, XC_SLOT_QUADS);
  d.picture[0] = 0xff0000ffu;
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && d.layerCount == 0 && d.drew == 0, "a new attach", d.layerCount, 0);
  xenos_display_stock(&d, 2);
  expect(d.picture[0] == 0, "the picture starts black", (long)d.picture[0], 0);
  xenos_display_end(&d);
}

static int liveCalls, liveResult;

static int liveHook(void *context, uint32_t id, const XenosShape *shape, const XenosDisplayLayer *layer) {
  (void)context;
  liveCalls++;
  expect(id == 1 && xenos_display_live_candidate(shape, layer, 1, shape->bounds.x), "live candidate passed to the hook", id, shape->sequence);
  return liveResult;
}

static void liveScanout(void) {
  enum { Width = XD_LIVE_RIGHT_X + XD_LIVE_W + 8, Height = XD_LIVE_Y + XD_LIVE_H + 8 };
  XenosScreen saved = theScreen;
  uint32_t *pixels = calloc(Width * Height, sizeof *pixels);
  unsigned i;
  expect(pixels != NULL, "live scanout test screen", 0, 0);
  if (!pixels) return;
  theScreen = (XenosScreen){pixels, Width * 4, Width, Height, NULL};
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_REFUSED;
  for (i = 0; i < 4; i++) {
    XenosDisplay d;
    XenosShownWhy why = XD_WHY_OK;
    const unsigned offset = XD_LIVE_Y * Width + XD_LIVE_X;
    const int attempted = i == 0 || i == 2;
    setShape(XD_LIVE_X, XD_LIVE_Y, XD_LIVE_W, XD_LIVE_H, 5);
    if (i == 1) shapeNow.rect[0].w--;   /* a covered edge */
    xenos_display_init(&d, &hooks, i == 3 ? XD_CHECK : XD_SHOW, 10, 4400);
    d.liveScanout = liveHook;
    expect(xenos_display_attach(&d, 1) == XD_TAKEN, "accepted live test shape", i, 0);
    d.drew = d.layerCount = 1;
    d.layers[0].layer.kind = XC_COPY;
    d.layers[0].layer.right = XD_LIVE_W;
    d.layers[0].layer.bottom = XD_LIVE_H;
    d.layers[0].texels = calloc(XD_LIVE_W * XD_LIVE_H, sizeof(uint32_t));
    expect(d.layers[0].texels != NULL, "live scanout test texels", 0, 0);
    d.picture[0] = 0xffc04020u;
    pixels[offset] = 0;
    gpuCalls = liveCalls = 0;
    liveResult = i == 2 ? -1 : 0;
    expect(xenos_display_flush(&d, &why) == (i == 2 ? XD_SHOWN_NOTHING : XD_SHOWN_SOFTWARE),
           "normal backing only for current shape", i, why);
    expect(liveCalls == attempted && gpuCalls == !attempted, "live scanout routing", liveCalls, gpuCalls);
    expect(pixels[offset] == (i == 2 ? 0 : 0xffc04020u) && pixels[offset - 1] == 0, "backing pixel or stale shape", i, 0);
    setShape(XD_LIVE_X - 1, XD_LIVE_Y - 1, XD_LIVE_W + 10, XD_LIVE_H + 2, 6);
    expect(xenos_display_attach(&d, 1) == (attempted ? XD_MODE : XD_TAKEN), "move falls back only after a live attempt", i, 0);
    xenos_display_end(&d);
  }
  {
    static const struct {
      int x;
      uint32_t color;
      int result;
      int calls;
    } steps[] = {
      {XD_LIVE_X,       0xffff0000u, XD_LIVE_DONE, 0}, /* the initial window */
      {XD_LIVE_RIGHT_X, 0xff0000ffu, XD_LIVE_DONE, 0}, /* right before left */
      {XD_LIVE_X,       0xff00ff00u, XD_LIVE_MORE, 1},
      {XD_LIVE_X,       0xff00ff00u, XD_LIVE_DONE, 1}, /* a duplicate first repaint */
      {XD_LIVE_RIGHT_X, 0xffff0000u, XD_LIVE_DONE, 1}, /* the wrong right repaint */
      {XD_LIVE_RIGHT_X, 0xff0000ffu, XD_LIVE_DONE, 2},
      {XD_LIVE_X,       0xff00ff00u, XD_LIVE_DONE, 2}, /* previous frame's colours */
      {XD_LIVE_X,       0xff0000ffu, XD_LIVE_MORE, 3},
      {XD_LIVE_RIGHT_X, 0xff0000ffu, XD_LIVE_DONE, 3},
      {XD_LIVE_RIGHT_X, 0xff808080u, XD_LIVE_DONE, 4}
    };
    XenosDisplay d;
    XenosShownWhy why = XD_WHY_OK;
    xenos_display_init(&d, &hooks, XD_SHOW, 10, 4400);
    d.liveScanout = liveHook;
    d.livePair = 1;
    liveCalls = 0;
    for (i = 0; i < sizeof steps / sizeof *steps; i++) {
      if (i == 6) {
        expect(xenos_display_attach(&d, 1) == XD_MODE, "WindowServer owns the desktop between flips", 0, 0);
        d.liveNext = 1;
        d.liveFinished = 0;
      }
      setShape(steps[i].x, XD_LIVE_Y, XD_LIVE_W, XD_LIVE_H, i + 1);
      expect(xenos_display_attach(&d, 1) == XD_TAKEN, "pair accepts updates until the flip", i, 0);
      d.drew = d.layerCount = 1;
      d.layers[0].layer.kind = XC_COPY;
      d.layers[0].layer.right = XD_LIVE_W;
      d.layers[0].layer.bottom = XD_LIVE_H;
      d.layers[0].texels = calloc(XD_LIVE_W * XD_LIVE_H, sizeof(uint32_t));
      expect(d.layers[0].texels != NULL, "pair test texels", i, 0);
      if (!d.layers[0].texels) break;
      d.layers[0].texels[0] = steps[i].color;
      d.picture[0] = steps[i].color;
      liveResult = steps[i].result;
      expect(xenos_display_flush(&d, &why) == XD_SHOWN_SOFTWARE, "pair keeps the software backing", i, 0);
      expect(liveCalls == steps[i].calls, "only the ordered live repaints are taken", i, liveCalls);
    }
    expect(xenos_display_attach(&d, 1) == XD_MODE, "both windows go back to WindowServer after the flip", 0, 0);
    xenos_display_end(&d);
  }
  theScreen = saved;
  free(pixels);
}

/* The lazy CPU path (step 4.3, after G4g): in show mode the CPU path draws only what the GPU part does not hold. */
static int paintCalls, paintCount, paintFail;
static int cpuPaintStub(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  paintCalls++;
  paintCount = (int)count;
  if (paintFail) return XD_GPU_REFUSED;
  paint(layers, count, before, width, height, out);
  return XD_GPU_OK;
}

static void lazyStart(XenosDisplay *d, XenosDisplayMode mode) {
  xenos_display_init(d, &hooks, mode, 10, 10000);
  d->cpuPaint = cpuPaintStub;
  d->deferCpu = 1;
  clearScreen();
  paintCalls = 0; paintCount = -1; paintFail = 0;
  expect(xenos_display_attach(d, 1) == XD_TAKEN && xenos_display_stock(d, 2), "lazy: taken", 0, 0);
}

static void lazy(void) {
  XenosDisplay d;
  XenosShownWhy why;
  uint32_t had, i;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK;
  gpuError = 0;
  setShape(10, 10, 60, 40, 1);
  /* every drawing understood: the CPU path never draws, the GPU's picture is shown, nothing compared */
  lazyStart(&d, XD_SHOW);
  expect(d.cpuBehind == 1, "lazy: behind after the attach", d.cpuBehind, 0);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  expect(xenos_display_cpu_needed(&d, 0) == 0, "lazy: the first fill drawn by the CPU", 0, 0);
  drawFill(&d, 5, 5, 10, 10, 0xff506070u, XC_SLOT_QUADS);
  expect(xenos_display_cpu_needed(&d, 1) == 0, "lazy: the second fill drawn by the CPU", 0, 0);
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_GPU && why == XD_WHY_OK, "lazy: the GPU shown", why, 0);
  expect(paintCalls == 0 && d.counts.cpuDeferred == 2 && d.counts.gpuOnly == 1 && d.counts.compared == 0 && d.counts.cpuCatchUps == 0,
         "lazy: counts when all is understood", paintCalls, d.counts.compared);
  expect(screenMemory[(10 + 1) * ROW + 10 + 1] == 0xff203040u && screenMemory[(10 + 6) * ROW + 10 + 6] == 0xff506070u, "lazy: the screen", 0, 0);
  /* the next update is behind again */
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2) && d.cpuBehind == 1, "lazy: behind at the next attach", d.cpuBehind, 0);
  xenos_display_end(&d);
  /* the GPU refuses: the CPU picture is painted from the layers at the flush and shown */
  lazyStart(&d, XD_SHOW);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  xenos_display_cpu_needed(&d, 0);
  drawFill(&d, 5, 5, 10, 10, 0xff506070u, XC_SLOT_QUADS);
  xenos_display_cpu_needed(&d, 1);
  gpuAnswer = XD_GPU_REFUSED;
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_SOFTWARE && why == XD_WHY_GPU_REFUSED, "lazy: refused GPU, software shown", why, 0);
  expect(paintCalls == 1 && paintCount == 2 && d.counts.cpuCatchUps == 1, "lazy: one catch-up with both layers", paintCalls, paintCount);
  expect(screenMemory[(10 + 1) * ROW + 10 + 1] == 0xff203040u && screenMemory[(10 + 6) * ROW + 10 + 6] == 0xff506070u, "lazy: the caught-up picture", 0, 0);
  gpuAnswer = XD_GPU_OK;
  xenos_display_end(&d);
  /* a drawing the GPU part does not understand: the CPU picture is brought up to date with the layers before that call */
  lazyStart(&d, XD_SHOW);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  xenos_display_cpu_needed(&d, 0);
  had = d.layerCount;
  drawFill(&d, 5, 5, 10, 10, 0xff506070u, XC_SLOT_QUADS);    /* one call with two quads: the second is not understood */
  drawFill(&d, 7, 7, 4, 4, 0xff112233u, 3);
  expect(d.compose.reason != XC_OK, "lazy: slot 3 not understood", d.compose.reason, 0);
  expect(xenos_display_cpu_needed(&d, had) == 1, "lazy: the CPU must draw that call", 0, 0);
  expect(paintCalls == 1 && paintCount == 1 && d.cpuBehind == 0, "lazy: caught up with the layers before the call only", paintCalls, paintCount);
  expect(d.picture[1 * d.width + 1] == 0xff203040u && d.picture[5 * d.width + 5] != 0xff506070u, "lazy: the call's own layer left to the CPU path", 0, 0);
  softwareLast(&d, had);                 /* the CPU path draws the call (here: what the stand-in does) */
  expect(xenos_display_cpu_needed(&d, d.layerCount) == 1 && paintCalls == 1, "lazy: later drawings drawn by the CPU, no second catch-up", paintCalls, 0);
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_SOFTWARE && why == XD_WHY_COMPOSE && paintCalls == 1, "lazy: software shown after it", why, paintCalls);
  xenos_display_end(&d);
  /* check mode is never lazy: the CPU path draws everything and the GPU is compared with it */
  lazyStart(&d, XD_CHECK);
  expect(d.cpuBehind == 0, "lazy: not in check mode", d.cpuBehind, 0);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  expect(xenos_display_cpu_needed(&d, 0) == 1, "lazy: check mode draws", 0, 0);
  software(&d);
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_SOFTWARE && d.counts.compared == 100 && paintCalls == 0 && d.counts.gpuOnly == 0, "lazy: check mode compares", d.counts.compared, paintCalls);
  xenos_display_end(&d);
  /* a catch-up that fails gives the update up: nothing shown, nothing more taken */
  lazyStart(&d, XD_SHOW);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  xenos_display_cpu_needed(&d, 0);
  paintFail = 1;
  gpuAnswer = XD_GPU_REFUSED;            /* refused, not lost: a lost GPU latches, which would refuse the next attach anyway */
  expect(xenos_display_flush(&d, &why) == XD_SHOWN_NOTHING && why == XD_WHY_GAVE_UP && d.givenUp, "lazy: a failed catch-up", why, d.givenUp);
  expect(screenMemory[(10 + 1) * ROW + 10 + 1] != 0xff203040u, "lazy: nothing written after a failed catch-up", 0, 0);
  expect(xenos_display_attach(&d, 1) == XD_GAVE_UP, "lazy: nothing taken after it", 0, 0);
  gpuAnswer = XD_GPU_OK;
  paintFail = 0;
  xenos_display_end(&d);
  /* the slow-CPU limit (h6; B after h8b-2): off at 0; an update over it makes its bounds a slow region, and later updates
     inside that region are refused; outside it they are taken; after 8 regions nothing more is taken */
  xenos_display_init(&d, &hooks, XD_SHOW, 100, 10000);
  setShape(10, 10, 60, 40, 1);
  expect(!xenos_display_cpu_time(&d, 5.0) && !d.slowLatched && !d.slowRegions, "slow: off by default", d.slowRegions, 0);
  d.cpuLimitSeconds = 0.1;
  expect(!xenos_display_cpu_time(&d, 0.05) && !xenos_display_cpu_time(&d, 0.1) && !d.slowRegions, "slow: not at or under the limit", d.slowRegions, 0);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "slow: taken before", 0, 0);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  software(&d);
  xenos_display_flush(&d, &why);
  expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowRegions == 1 && !d.slowLatched, "slow: a region over the limit", d.slowRegions, d.slowLatched);
  expect(d.slowRegion[0].x == 10 && d.slowRegion[0].y == 10 && d.slowRegion[0].w == 60 && d.slowRegion[0].h == 40, "slow: the region is the update's bounds", d.slowRegion[0].x, d.slowRegion[0].w);
  expect(xenos_display_attach(&d, 1) == XD_SLOW_REGION && d.counts.attach[XD_SLOW_REGION] == 1, "slow: the same bounds refused", d.counts.attach[XD_SLOW_REGION], 0);
  setShape(20, 20, 5, 5, 2);
  expect(xenos_display_attach(&d, 1) == XD_SLOW_REGION, "slow: bounds inside the region refused", 0, 0);
  setShape(9, 10, 60, 40, 3);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "slow: bounds partly outside taken", 0, 0);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  software(&d);
  xenos_display_flush(&d, &why);
  setShape(100, 70, 20, 10, 4);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "slow: elsewhere taken", 0, 0);
  drawFill(&d, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
  software(&d);
  xenos_display_flush(&d, &why);
  for (i = 1; i < XD_SLOW_REGIONS; i++) {          /* seven more regions, each its own update */
    setShape(100 + (int)i, 70, 20, 10, 10 + i);
    expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "slow: taken before its region", i, 0);
    drawFill(&d, 1, 1, 5, 5, 0xff203040u, XC_SLOT_QUADS);
    software(&d);
    xenos_display_flush(&d, &why);
    expect(xenos_display_cpu_time(&d, 0.2) == 1 && d.slowRegions == i + 1, "slow: another region", i, d.slowRegions);
  }
  setShape(0, 70, 20, 10, 30);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "slow: taken before the ninth", 0, 0);
  drawFill(&d, 1, 1, 5, 5, 0xff203040u, XC_SLOT_QUADS);
  software(&d);
  xenos_display_flush(&d, &why);
  expect(xenos_display_cpu_time(&d, 0.2) == 2 && d.slowLatched && d.slowRegions == XD_SLOW_REGIONS, "slow: one region too many latches", d.slowLatched, d.slowRegions);
  expect(xenos_display_cpu_time(&d, 0.5) == 0, "slow: only once", 0, 0);
  /* r11 (E2): slowFirstFree, the first taken update over the limit makes no region; the second does */
  {
    XenosDisplay f;
    xenos_display_init(&f, &hooks, XD_SHOW, 100, 10000);
    f.cpuLimitSeconds = 0.1;
    f.slowFirstFree = 1;
    setShape(0, 0, 100, 80, 40);
    expect(xenos_display_attach(&f, 1) == XD_TAKEN && xenos_display_stock(&f, 2), "r11: the first update taken", 0, 0);
    drawFill(&f, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
    software(&f);
    xenos_display_flush(&f, &why);
    expect(xenos_display_cpu_time(&f, 7.3) == 5 && f.slowRegions == 0 && !f.slowLatched, "r11: the first update makes no slow region", f.slowRegions, 0);
    setShape(0, 0, 100, 80, 41);
    expect(xenos_display_attach(&f, 1) == XD_TAKEN && xenos_display_stock(&f, 2), "r11: the same bounds taken after it", 0, 0);
    drawFill(&f, 1, 1, 10, 10, 0xff203040u, XC_SLOT_QUADS);
    software(&f);
    xenos_display_flush(&f, &why);
    expect(xenos_display_cpu_time(&f, 0.3) == 1 && f.slowRegions == 1, "r11: the second update over the limit makes its region", f.slowRegions, 0);
    xenos_display_end(&f);
  }
  setShape(300, 100, 10, 10, 31);
  expect(xenos_display_attach(&d, 1) == XD_SLOW, "slow: after the latch nothing is taken", 0, 0);
  expect(strcmp(xenos_attach_name(XD_SLOW), "the CPU path was too slow before") == 0 &&
         strcmp(xenos_attach_name(XD_SLOW_REGION), "a region the CPU path was too slow for before") == 0, "slow: the reasons' names", 0, 0);
  xenos_display_end(&d);
  /* directLazy (2026-12-05, after b09-6): a slow region is tried again after 16 refusals inside it; slow again: kept, the wait
     doubled up to 1,024; under the limit: dropped. Without directLazy a region refuses for good (as above). */
  {
    uint32_t k, seq = 200, waits[8], n;
    xenos_display_init(&d, &hooks, XD_SHOW, 1000000, 10000);
    d.cpuLimitSeconds = 0.1;
#define SLOW_TAKE(X, Y, W, H) (setShape((X), (Y), (W), (H), seq++), xenos_display_attach(&d, 1))
#define SLOW_DRAW() (expect(xenos_display_stock(&d, 2), "slow retry: stock", 0, 0), drawFill(&d, 1, 1, 5, 5, 0xff203040u, XC_SLOT_QUADS), \
                     software(&d), xenos_display_flush(&d, &why))
    expect(SLOW_TAKE(10, 10, 60, 40) == XD_TAKEN, "slow retry: plain, taken before", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowRegions == 1, "slow retry: plain, a region", d.slowRegions, 0);
    for (k = 0; k < 100; k++) {
      const XenosAttachReason r = SLOW_TAKE(20, 20, 5, 5);
      if (r != XD_SLOW_REGION) { expect(0, "slow retry: plain, refused for good", k, r); break; }
    }
    expect(d.slowTrying == 0, "slow retry: plain, never tried again", d.slowTrying, 0);
    xenos_display_end(&d);

    xenos_display_init(&d, &hooks, XD_SHOW, 1000000, 10000);
    d.cpuLimitSeconds = 0.1;
    d.directLazy = 1;
    expect(SLOW_TAKE(10, 10, 60, 40) == XD_TAKEN, "slow retry: taken before", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowRegions == 1 && d.slowWait[0] == XD_SLOW_WAIT_FIRST,
           "slow retry: a region, first wait", d.slowRegions, d.slowWait[0]);
    /* slow again, each time: the waits 16, 32, ..., 1024, 1024 */
    for (n = 0; n < 8; n++) {
      const uint32_t wait = d.slowWait[0];
      waits[n] = wait;
      for (k = 0; k < wait; k++)
        if (SLOW_TAKE(20 + (int)(k % 7), 20, 5, 5) != XD_SLOW_REGION) { expect(0, "slow retry: refused while waiting", n, k); break; }
      expect(SLOW_TAKE(20, 20, 5, 5) == XD_TAKEN && d.slowTrying == 1, "slow retry: taken after the wait", n, d.slowTrying);
      SLOW_DRAW();
      expect(xenos_display_cpu_time(&d, 0.3) == 4 && d.slowRegions == 1 && d.slowTriedAfter == wait &&
             d.slowTried.x == 10 && d.slowTried.w == 60 && d.slowTrying == 0, "slow retry: slow again, kept", n, d.slowTriedAfter);
    }
    expect(waits[0] == 16 && waits[1] == 32 && waits[5] == 512 && waits[6] == 1024 && waits[7] == 1024 && d.slowWait[0] == 1024,
           "slow retry: waits double up to 1,024", waits[1], waits[7]);
    /* fast this time: dropped; the next update inside is taken without a try */
    d.slowLeft[0] = 0;
    expect(SLOW_TAKE(30, 30, 5, 5) == XD_TAKEN && d.slowTrying == 1, "slow retry: tried", 0, d.slowTrying);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.05) == 3 && d.slowRegions == 0, "slow retry: under the limit, dropped", d.slowRegions, 0);
    expect(SLOW_TAKE(30, 30, 5, 5) == XD_TAKEN && d.slowTrying == 0, "slow retry: taken plainly after the drop", 0, d.slowTrying);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.05) == 0, "slow retry: nothing after the drop", 0, 0);
    /* three regions; the middle one dropped: the others keep their places, waits and counts */
    for (k = 0; k < 3; k++) {
      expect(SLOW_TAKE(40 * (int)k, 100, 30, 30) == XD_TAKEN, "slow retry: three regions", k, 0);
      SLOW_DRAW();
      expect(xenos_display_cpu_time(&d, 0.2) == 1, "slow retry: three regions", k, d.slowRegions);
    }
    expect(SLOW_TAKE(5, 105, 5, 5) == XD_SLOW_REGION && d.slowLeft[0] == 15, "slow retry: the first counts down", d.slowLeft[0], 0);
    d.slowLeft[1] = 0;
    expect(SLOW_TAKE(45, 105, 5, 5) == XD_TAKEN && d.slowTrying == 2, "slow retry: the middle one tried", d.slowTrying, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.01) == 3 && d.slowRegions == 2 && d.slowRegion[0].x == 0 && d.slowRegion[1].x == 80 &&
           d.slowLeft[0] == 15 && d.slowLeft[1] == XD_SLOW_WAIT_FIRST, "slow retry: the middle one dropped, the others kept",
           d.slowRegions, d.slowRegion[1].x);
    /* a try whose update is not drawn: the next attach forgets it, and a slow update elsewhere is a new region */
    d.slowLeft[0] = 0;
    expect(SLOW_TAKE(5, 105, 5, 5) == XD_TAKEN && d.slowTrying == 1, "slow retry: tried, not drawn", d.slowTrying, 0);
    expect(SLOW_TAKE(150, 20, 5, 5) == XD_TAKEN && d.slowTrying == 0, "slow retry: forgotten at the next attach", d.slowTrying, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.2) == 1 && d.slowRegions == 3 && d.slowRegion[2].x == 150 && d.slowLeft[0] == 0,
           "slow retry: a new region, the old one still due", d.slowRegions, d.slowLeft[0]);
    /* inside two regions: refused while either waits (the waiting one counted down, the due one not); taken when both are due,
       trying the first */
    expect(SLOW_TAKE(0, 90, 120, 60) == XD_TAKEN, "slow retry: a big one", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.2) == 1 && d.slowRegions == 4, "slow retry: a big region", d.slowRegions, 0);
    d.slowLeft[0] = 3;                      /* (0, 100) 30 x 30 waits, (0, 90) 120 x 60 is due */
    d.slowLeft[3] = 0;
    expect(SLOW_TAKE(10, 105, 5, 5) == XD_SLOW_REGION && d.slowLeft[0] == 2 && d.slowLeft[3] == 0 && d.slowTrying == 0,
           "slow retry: inside two, one waiting", d.slowLeft[0], d.slowLeft[3]);
    d.slowLeft[0] = 0;
    expect(SLOW_TAKE(10, 105, 5, 5) == XD_TAKEN && d.slowTrying == 1, "slow retry: inside two, both due", d.slowTrying, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.01) == 3 && d.slowRegions == 3 && d.slowRegion[2].x == 0 && d.slowRegion[2].w == 120,
           "slow retry: the first dropped, the big one kept", d.slowRegions, d.slowRegion[2].w);
    expect(SLOW_TAKE(10, 105, 5, 5) == XD_TAKEN && d.slowTrying == 3, "slow retry: then the big one tried", d.slowTrying, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.3) == 4 && d.slowRegions == 3 && d.slowLeft[2] == 32, "slow retry: the big one kept",
           d.slowRegions, d.slowLeft[2]);
    xenos_display_end(&d);

    /* decision 24, "quick": a new region's next update inside it is its try (nothing refused); under the limit, dropped;
       slow again, kept with XD_SLOW_WAIT_FIRST, then doubled as before. Without directLazy the word changes nothing. */
    xenos_display_init(&d, &hooks, XD_SHOW, 1000000, 10000);
    d.cpuLimitSeconds = 0.1;
    d.directLazy = 1;
    d.slowQuick = 1;
    expect(SLOW_TAKE(10, 10, 60, 40) == XD_TAKEN, "quick: taken before", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowRegions == 1 && d.slowWait[0] == 0 && d.slowLeft[0] == 0,
           "quick: a region, first wait 0", d.slowRegions, d.slowWait[0]);
    expect(SLOW_TAKE(20, 20, 5, 5) == XD_TAKEN && d.slowTrying == 1, "quick: the next update inside is the try", 0, d.slowTrying);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.05) == 3 && d.slowRegions == 0, "quick: under the limit, dropped", d.slowRegions, 0);
    expect(SLOW_TAKE(20, 20, 5, 5) == XD_TAKEN && d.slowTrying == 0, "quick: taken plainly after the drop", 0, d.slowTrying);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.05) == 0, "quick: nothing after the drop", 0, 0);
    expect(SLOW_TAKE(10, 10, 60, 40) == XD_TAKEN, "quick: slow twice", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowWait[0] == 0, "quick: slow twice, a region", d.slowRegions, d.slowWait[0]);
    for (n = 0; n < 4; n++) {
      const uint32_t wait = d.slowWait[0];
      waits[n] = wait;
      for (k = 0; k < wait; k++)
        if (SLOW_TAKE(20 + (int)(k % 7), 20, 5, 5) != XD_SLOW_REGION) { expect(0, "quick: refused while waiting", n, k); break; }
      expect(SLOW_TAKE(20, 20, 5, 5) == XD_TAKEN && d.slowTrying == 1, "quick: taken after the wait", n, d.slowTrying);
      SLOW_DRAW();
      expect(xenos_display_cpu_time(&d, 0.3) == 4 && d.slowRegions == 1 && d.slowTriedAfter == wait, "quick: slow again, kept", n,
             d.slowTriedAfter);
    }
    expect(waits[0] == 0 && waits[1] == XD_SLOW_WAIT_FIRST && waits[2] == 32 && waits[3] == 64 && d.slowWait[0] == 128,
           "quick: waits 0, 16, 32, 64, 128", waits[1], d.slowWait[0]);
    xenos_display_end(&d);
    /* the queue 44 case: a slow big region, then small windows inside it are tried, not refused */
    xenos_display_init(&d, &hooks, XD_SHOW, 1000000, 10000);
    d.cpuLimitSeconds = 0.1;
    d.directLazy = 1;
    d.slowQuick = 1;
    expect(SLOW_TAKE(0, 0, 100, 90) == XD_TAKEN, "quick: a big window", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.14) == 1, "quick: the big window slow", d.slowRegions, 0);
    expect(SLOW_TAKE(30, 50, 5, 4) == XD_TAKEN && d.slowTrying == 1, "quick: a small window inside, tried", 0, d.slowTrying);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.001) == 3 && d.slowRegions == 0, "quick: the small one fast, the region dropped",
           d.slowRegions, 0);
    xenos_display_end(&d);
    /* without directLazy: as before, refused for good */
    xenos_display_init(&d, &hooks, XD_SHOW, 1000000, 10000);
    d.cpuLimitSeconds = 0.1;
    d.slowQuick = 1;
    expect(SLOW_TAKE(10, 10, 60, 40) == XD_TAKEN, "quick, not lazy: taken before", 0, 0);
    SLOW_DRAW();
    expect(xenos_display_cpu_time(&d, 0.25) == 1 && d.slowWait[0] == XD_SLOW_WAIT_FIRST, "quick, not lazy: first wait as before",
           d.slowWait[0], 0);
    expect(SLOW_TAKE(20, 20, 5, 5) == XD_SLOW_REGION, "quick, not lazy: refused", 0, 0);
    xenos_display_end(&d);
#undef SLOW_TAKE
#undef SLOW_DRAW
  }
  setShape(10, 10, 60, 40, 1);
  /* no painter: never lazy */
  xenos_display_init(&d, &hooks, XD_SHOW, 10, 10000);
  d.deferCpu = 1;
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && d.cpuBehind == 0, "lazy: not without a painter", d.cpuBehind, 0);
  xenos_display_end(&d);
}

/* B-03: XD_DIRECT against a model of the screen surface. The model attaches at the first draw (seeded from the framebuffer
   model, as the kernel seeds from the desktop), draws layers only inside the shape's clipped rectangles, and refuses blended
   layers over overlapping rectangles as the GLD's hook does. */
static uint32_t surfaceMemory[SW * SH];
static int surfaceAttached, surfaceAttaches, surfaceDetaches, directAnswer, directAnswerOnce, directCalls;
static int directHook(void *c, int operation, const XenosDisplayLayer *layers, uint32_t count, const XenosShape *shape) {
  XenosRect clips[XP_MAX_RECTS];
  int n, overlap, k;
  uint32_t i, x, y;
  (void)c;
  if (operation == XD_DIRECT_DETACH) {
    if (!surfaceAttached) return XD_GPU_REFUSED;
    surfaceAttached = 0;
    surfaceDetaches++;
    return XD_GPU_OK;
  }
  directCalls++;
  if (directAnswerOnce != XD_GPU_OK) { k = directAnswerOnce; directAnswerOnce = XD_GPU_OK; return k; }
  if (directAnswer != XD_GPU_OK) return directAnswer;
  n = xenos_shape_clips(shape, SW, SH, clips, &overlap);
  if (n < 0) return XD_GPU_REFUSED;
  for (i = 0; i < count; i++) if (overlap && layers[i].layer.mode != XC_REPLACE) return XD_GPU_REFUSED;
  if (!surfaceAttached) {
    for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) surfaceMemory[y * SW + x] = screenMemory[y * ROW + x];
    surfaceAttached = 1;
    surfaceAttaches++;
  }
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    for (k = 0; k < n; k++) {
      Xenos2DOp op;
      if (!xenos_compose_op_clipped(l, shape->bounds.x, shape->bounds.y, clips[k].x, clips[k].y, clips[k].x + clips[k].w,
                                    clips[k].y + clips[k].h, &op)) continue;
      /* as the GPU reads it: an unscaled copy's source at (srcX, srcY) of the clipped operation, in the staged texels */
      for (y = op.rect.top; y < op.rect.bottom; y++)
        for (x = op.rect.left; x < op.rect.right; x++)
          surfaceMemory[y * SW + x] = l->kind == XC_FILL ? l->color
              : !l->scaled ? layers[i].texels[(op.srcY + y - op.rect.top) * (l->right - l->left) + op.srcX + x - op.rect.left]
              : xenos_compose_texel(l, layers[i].texels, x - (uint32_t)shape->bounds.x, y - (uint32_t)shape->bounds.y);
    }
  }
  return XD_GPU_OK;
}
static const XenosDisplayHooks directHooks = { NULL, query, gpu, screenHook, directHook, NULL, NULL };

/* B-03's next form (directLazy): the model also answers "stale" (agreeStale), reads the surface and writes it back. */
static int sameAsScreen(void);
static void randomUpdate(XenosDisplay *d, uint32_t seed, XenosShownWhy *why, XenosShown *shown);
static int agreeStale = 1, staleAsked, readFails, writeBackFails, wrongPixelOnce;
/* b10: the model may answer "later" (laterOdds in 100: the kernel's "not shown yet" or "pointer moved"); drawsThisRound counts
   the round's draws, so that an agreement given before the round's own draw is seen (earlyYes) */
static int laterOdds, drawsThisRound, earlyYes;
static uint32_t laterState = 5;                 /* its own dice: the updates' generator must not move */
static uint32_t laterDice(void) { laterState = laterState * 1664525u + 1013904223u; return (laterState >> 8) % 100; }
static int lazyDirectHook(void *c, int operation, const XenosDisplayLayer *layers, uint32_t count, const XenosShape *shape) {
  if (operation == XD_DIRECT_STALE) {
    staleAsked++;
    if (!surfaceAttached) return XD_GPU_REFUSED;              /* as XenosGPU: not permitted without the surface */
    if (laterOdds && (int)laterDice() < laterOdds) return XD_GPU_AGAIN;
    if (agreeStale && drawsThisRound == 0) earlyYes = 1;
    return agreeStale ? XD_GPU_OK : XD_GPU_REFUSED;
  }
  if (operation == XD_DIRECT_DRAW) drawsThisRound++;
  {
    const int r = directHook(c, operation, layers, count, shape);
    if (r == XD_GPU_OK && operation == XD_DIRECT_DRAW && wrongPixelOnce && shape->count > 0) {
      const XenosRect *q = &shape->rect[0];         /* the model's GPU gets one pixel wrong, inside the first rectangle */
      if (q->x >= 0 && q->y >= 0 && q->x < SW && q->y < SH && q->w > 0 && q->h > 0 && q->x >= shape->bounds.x &&
          q->y >= shape->bounds.y && q->x < shape->bounds.x + shape->bounds.w && q->y < shape->bounds.y + shape->bounds.h) {
        surfaceMemory[q->y * SW + q->x] ^= 0x00808080u;
        wrongPixelOnce = 0;
      }
    }
    return r;
  }
}
static int surfaceReadHook(void *c, const XenosRect *b, uint32_t *out) {
  int32_t x, y;
  (void)c;
  if (readFails || !surfaceAttached) return XD_GPU_REFUSED;
  for (y = b->y < 0 ? 0 : b->y; y < b->y + b->h && y < SH; y++)
    for (x = b->x < 0 ? 0 : b->x; x < b->x + b->w && x < SW; x++)
      out[(uint32_t)(y - b->y) * (uint32_t)b->w + (uint32_t)(x - b->x)] = surfaceMemory[y * SW + x];
  return XD_GPU_OK;
}
static int writeBackHook(void *c) {
  uint32_t x, y;
  (void)c;
  if (writeBackFails || !surfaceAttached) return XD_GPU_REFUSED;
  for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) screenMemory[y * ROW + x] = surfaceMemory[y * SW + x];
  return XD_GPU_OK;
}
static const XenosDisplayHooks lazyDirectHooks = { NULL, query, gpu, screenHook, lazyDirectHook, surfaceReadHook, writeBackHook };

static void lazyDirectStart(XenosDisplay *d) {
  clearScreen();
  surfaceAttached = surfaceAttaches = surfaceDetaches = directCalls = staleAsked = 0;
  directAnswer = directAnswerOnce = XD_GPU_OK;
  xenos_display_init(d, &lazyDirectHooks, XD_DIRECT, 1000000, 100000);
  d->fromScreen = 1;
  d->directLazy = 1;
  d->deferCpu = 1;
  d->cpuPaint = cpuPaintStub;
  paintCalls = 0; paintFail = 0;
}

static long surfaceDiffers(const uint32_t *picture) {
  uint32_t x, y;
  long n = 0;
  for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) if (surfaceMemory[y * SW + x] != picture[y * ROW + x]) {
    if (n++ == 0) fprintf(stderr, "lazy direct: first difference at %u,%u: surface %08x, reference %08x\n", (unsigned)x, (unsigned)y,
                          (unsigned)surfaceMemory[y * SW + x], (unsigned)picture[y * ROW + x]);
  }
  return n;
}
/* The desktop as the owner sees it: the surface while it is attached, else the framebuffer; a hash of it after each round. */
static uint32_t desktopHash(void) {
  uint32_t x, y, h = 2166136261u;
  for (y = 0; y < SH; y++)
    for (x = 0; x < SW; x++) h = (h ^ (surfaceAttached ? surfaceMemory[y * SW + x] : screenMemory[y * ROW + x])) * 16777619u;
  return h;
}
static int framebufferIs(const uint32_t *picture) { return memcmp(picture, screenMemory, sizeof screenMemory) == 0; }
static int surfaceIs(const uint32_t *picture) {
  uint32_t x, y;
  for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) if (surfaceMemory[y * SW + x] != picture[y * ROW + x]) return 0;
  return 1;
}

static void lazyDirect(unsigned rounds) {
  static uint32_t checkScreen[ROW * SH], checkHash[1000];
  XenosDisplay d;
  XenosShownWhy why;
  XenosShown shown;
  unsigned round, cpuPictures, firstWrong = ~0u;
  if (rounds > 1000) rounds = 1000;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK; gpuError = 0;
  /* the reference: the same updates in check mode */
  clearScreen();
  xenos_display_init(&d, &hooks, XD_CHECK, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < rounds; round++) {
    randomUpdate(&d, 3000 + round, &why, &shown);
    checkHash[round] = desktopHash();               /* (no surface in check mode: the framebuffer) */
  }
  xenos_display_end(&d);
  memcpy(checkScreen, screenMemory, sizeof checkScreen);

  /* 1. XenosGPU agrees: after the first update no CPU picture unless needed; the surface is the desktop all along, the
     framebuffer falls behind, and the write-back at the give-up makes it whole again. */
  lazyDirectStart(&d);
  agreeStale = 1;
  for (round = 0; round < rounds; round++) {
    if (round % 97 == 50) directAnswerOnce = XD_GPU_REFUSED;    /* the GPU refuses a GPU-only update: CPU picture after all */
    randomUpdate(&d, 3000 + round, &why, &shown);
    if (firstWrong == ~0u && desktopHash() != checkHash[round]) {
      firstWrong = round;
      fprintf(stderr, "lazy direct: round %u differs from check mode: shown %d why %d, attached %d stale %d agreed %d, "
              "%u layers, compose %d, cpuBehind %d\n", round, (int)shown, (int)why, surfaceAttached, d.stale, d.staleAgreed,
              (unsigned)d.layerCount, (int)d.compose.reason, d.cpuBehind);
    }
  }
  expect(firstWrong == ~0u, "lazy direct: the desktop as in check mode after every update", (long)firstWrong, 0);
  cpuPictures = (unsigned)paintCalls;
  expect(surfaceAttached && surfaceIs(checkScreen), "lazy direct: the surface is the desktop", surfaceAttached, surfaceDiffers(checkScreen));
  expect(d.stale == 1 && !framebufferIs(checkScreen), "lazy direct: the framebuffer behind", d.stale, 0);
  /* asked at most once per attach (a shape the model cannot clip gives the surface up, as in direct mode) */
  expect(staleAsked >= 1 && staleAsked <= surfaceAttaches && d.staleAgreed == 1 && d.counts.directGpuOnly > rounds / 4,
         "lazy direct: asked once per attach, GPU only", staleAsked, (long)d.counts.directGpuOnly);
  expect(d.counts.surfaceReads > 0 && d.counts.surfaceReadFailures == 0 && cpuPictures < rounds / 3 && cpuPictures > 0,
         "lazy direct: CPU pictures only when needed, from the surface", (long)d.counts.surfaceReads, cpuPictures);
  /* a check while stale: the CPU picture made and compared with the surface in the rectangles */
  d.checkNext = 1;
  for (round = 0; round < 20 && !d.lastCheckDone; round++) randomUpdate(&d, 9000 + round, &why, &shown);
  d.checkNext = 0;
  expect(d.lastCheckDone == 1 && d.lastCheckPixels == 0 && surfaceIs(screenMemory) == 0, "lazy direct: a check, 0 pixels",
         d.lastCheckDone, (long)d.lastCheckPixels);
  /* the model's GPU gets a pixel wrong: the check sees it */
  d.lastCheckDone = 0;
  d.checkNext = 1;
  wrongPixelOnce = 1;
  for (round = 0; round < 40 && (!d.lastCheckDone || wrongPixelOnce); round++) { d.lastCheckDone = 0; randomUpdate(&d, 9100 + round, &why, &shown); }
  d.checkNext = 0;
  expect(d.lastCheckDone == 1 && d.lastCheckOver2 >= 1 && d.lastCheckWorst == 0x80, "lazy direct: the check sees a wrong pixel",
         (long)d.lastCheckOver2, (long)d.lastCheckWorst);
  /* the give-up: written back first, then detached; the framebuffer is the surface */
  {
    static uint32_t surfaceThen[SW * SH];
    uint32_t x, y, same = 1, writeBacksThen = d.counts.writeBacks;
    int askedThen;
    memcpy(surfaceThen, surfaceMemory, sizeof surfaceThen);
    d.limitPixels = 1;
    randomUpdate(&d, 9500, &why, &shown);
    for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) if (screenMemory[y * ROW + x] != surfaceThen[y * SW + x]) same = 0;
    expect(surfaceAttached == 0 && d.stale == 0 && d.counts.writeBacks == writeBacksThen + 1 && same,
           "lazy direct: written back at the give-up", (long)(d.counts.writeBacks - writeBacksThen), (long)same);
    d.limitPixels = 100000;
    askedThen = staleAsked;
    for (round = 0; round < 20 && staleAsked == askedThen; round++) randomUpdate(&d, 9501 + round, &why, &shown);
    /* (b10: the yes may come before an update's own work, which is then already GPU-only: stale may be 1) */
    expect(surfaceAttached == 1 && staleAsked == askedThen + 1 && d.staleAgreed == 1,
           "lazy direct: attached again, asked again", staleAsked - askedThen, d.stale);
  }
  /* b17 (b21-ws2, ws3): a stale check asked, then a give-up before any GPU-drawn update: the write-back makes the framebuffer
     whole, the check is dropped and counted, and the updates go without a CPU picture again (before b17 checkNext stayed set
     and none did for the rest of the run) */
  {
    uint32_t gpuOnlyThen;
    for (round = 0; round < 20 && !d.stale; round++) randomUpdate(&d, 9600 + round, &why, &shown);
    expect(d.stale == 1, "check dropped: stale before", d.stale, 0);
    d.lastCheckDone = 0;
    d.checkNext = 1;                                           /* as the glue does when a check is asked while stale */
    d.limitPixels = 1;
    randomUpdate(&d, 9700, &why, &shown);
    d.limitPixels = 100000;
    expect(d.stale == 0 && d.checkNext == 0 && d.counts.checksLost == 1 && d.lastCheckDone == 0,
           "check dropped: written back, the request dropped and counted", d.checkNext, (long)d.counts.checksLost);
    gpuOnlyThen = d.counts.directGpuOnly;
    for (round = 0; round < 30; round++) randomUpdate(&d, 9701 + round, &why, &shown);
    expect(d.counts.directGpuOnly > gpuOnlyThen + 10 && d.stale == 1, "check dropped: without a CPU picture again afterwards",
           (long)(d.counts.directGpuOnly - gpuOnlyThen), d.stale);
  }
  xenos_display_end(&d);

  /* 2. XenosGPU refuses (b04, b05): every update keeps the framebuffer current, as without directLazy */
  lazyDirectStart(&d);
  agreeStale = 0;
  for (round = 0; round < rounds; round++) {
    randomUpdate(&d, 3000 + round, &why, &shown);
    if (surfaceAttached && !sameAsScreen()) { expect(0, "lazy direct refused: the surface as the framebuffer", (long)round, 0); break; }
  }
  expect(d.stale == 0 && d.counts.directGpuOnly == 0 && d.counts.staleRefused == 1 && staleAsked == 1,
         "lazy direct refused: never stale, asked once", (long)d.counts.directGpuOnly, staleAsked);
  agreeStale = 1;
  xenos_display_end(&d);

  /* 3. Failures: a surface read that fails gives the update up (written back, detached); a failed write-back is counted */
  lazyDirectStart(&d);
  for (round = 0; round < 30; round++) randomUpdate(&d, 4000 + round, &why, &shown);
  expect(d.stale == 1, "lazy direct: stale before the failures", d.stale, 0);
  readFails = 1;
  for (round = 0; round < 60 && surfaceAttached; round++) randomUpdate(&d, 4100 + round, &why, &shown);
  readFails = 0;
  expect(surfaceAttached == 0 && d.counts.surfaceReadFailures >= 1 && d.counts.writeBacks == 1 && d.stale == 0,
         "lazy direct: a failed read gives up, written back", (long)d.counts.surfaceReadFailures, (long)d.counts.writeBacks);
  xenos_display_end(&d);
  lazyDirectStart(&d);
  for (round = 0; round < 30; round++) randomUpdate(&d, 5000 + round, &why, &shown);
  writeBackFails = 1;
  d.limitPixels = 1;
  randomUpdate(&d, 5100, &why, &shown);
  writeBackFails = 0;
  expect(surfaceAttached == 0 && d.counts.writeBackFailures == 1 && d.stale == 1, "lazy direct: a failed write-back counted",
         (long)d.counts.writeBackFailures, d.stale);
  xenos_display_end(&d);
  /* the GPU lost while stale: the update's CPU picture is made from the surface and lands on the written-back framebuffer */
  clearScreen();
  xenos_display_init(&d, &hooks, XD_CHECK, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < 60; round++) { randomUpdate(&d, 6000 + round, &why, &shown); checkHash[round] = desktopHash(); }
  xenos_display_end(&d);
  lazyDirectStart(&d);
  for (round = 0; round < 30; round++) randomUpdate(&d, 6000 + round, &why, &shown);
  directAnswerOnce = XD_GPU_LOST;
  for (; round < 60 && !d.latched; round++) randomUpdate(&d, 6000 + round, &why, &shown);
  directAnswerOnce = XD_GPU_OK;
  expect(d.latched && surfaceAttached == 0 && d.stale == 0 && desktopHash() == checkHash[round - 1],
         "lazy direct: the GPU lost while stale, the update on the framebuffer", (long)round, d.stale);
  xenos_display_end(&d);
}

static int sameAsScreen(void) {
  uint32_t x, y;
  for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) if (surfaceMemory[y * SW + x] != screenMemory[y * ROW + x]) return 0;
  return 1;
}

/* One random update, the same for a given seed: shape (one rectangle, or up to five that may overlap and stick out), fills,
   sometimes a drawing the compose step does not take. */
static void randomUpdate(XenosDisplay *d, uint32_t seed, XenosShownWhy *why, XenosShown *shown) {
  const uint32_t keep = state;
  int bx, by, w, h, drawings, i;
  state = seed;
  bx = (int)rnd(SW) - 20; by = (int)rnd(SH) - 20; w = 8 + (int)rnd(60); h = 8 + (int)rnd(40); drawings = 1 + (int)rnd(5);
  setShape(bx, by, w, h, seed);
  if (rnd(3) == 0) {
    shapeNow.count = 1 + rnd(5);
    for (uint32_t k = 0; k < shapeNow.count; k++) {
      shapeNow.rect[k].x = bx + (int)rnd((uint32_t)w); shapeNow.rect[k].y = by + (int)rnd((uint32_t)h);
      shapeNow.rect[k].w = 1 + (int)rnd((uint32_t)w); shapeNow.rect[k].h = 1 + (int)rnd((uint32_t)h);
    }
  }
  *shown = XD_SHOWN_NOTHING;
  if (xenos_display_attach(d, 1) != XD_TAKEN) { state = keep; return; }
  xenos_display_stock(d, 2);
  for (i = 0; i < drawings; i++) {
    const uint32_t had = d->layerCount;
    drawFill(d, (int)rnd((uint32_t)w), (int)rnd((uint32_t)h), 1 + (int)rnd((uint32_t)w), 1 + (int)rnd((uint32_t)h),
             (rnd(4) ? 0xff000000u : 0x80000000u) | rnd(1 << 24), XC_SLOT_QUADS);
    if (xenos_display_cpu_needed(d, had)) softwareLast(d, had);   /* as the glue: the CPU draws only when asked to */
  }
  if (rnd(8) == 0) xenos_display_refuse(d, 12);     /* not understood: the CPU picture must go to the surface */
  *shown = xenos_display_flush(d, why);
  state = keep;
}

static void direct(unsigned rounds) {
  static uint32_t checkScreen[ROW * SH];
  XenosDisplay d;
  XenosShownWhy why;
  XenosShown shown;
  unsigned round, gpuShown = 0, uploads = 0, detaches = 0;
  /* 1. The same updates through check mode and direct mode: the framebuffers equal, and the surface equals them. */
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK; gpuError = 0;
  clearScreen();
  xenos_display_init(&d, &hooks, XD_CHECK, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < rounds; round++) randomUpdate(&d, 1000 + round, &why, &shown);
  xenos_display_end(&d);
  memcpy(checkScreen, screenMemory, sizeof checkScreen);
  clearScreen();
  surfaceAttached = surfaceAttaches = surfaceDetaches = directCalls = 0;
  directAnswer = directAnswerOnce = XD_GPU_OK;
  xenos_display_init(&d, &directHooks, XD_DIRECT, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < rounds; round++) {
    if (round % 97 == 50) directAnswerOnce = XD_GPU_REFUSED;     /* the GPU refuses: the CPU picture goes up instead */
    randomUpdate(&d, 1000 + round, &why, &shown);
    if (shown == XD_SHOWN_GPU) gpuShown++;
    if (surfaceAttached && !sameAsScreen()) { expect(0, "direct: the surface after an update", (long)round, shown); break; }
  }
  uploads = d.counts.directUploads;
  expect(memcmp(checkScreen, screenMemory, sizeof checkScreen) == 0, "direct: the framebuffer as in check mode", 0, 0);
  expect(surfaceAttached && sameAsScreen(), "direct: the surface as the framebuffer", surfaceAttached, 0);
  /* shown counts only updates with a pixel on the screen; an injected refusal that hits an upload gives the surface up, and
     the next drawn update attaches it again */
  expect(gpuShown > rounds / 4 && uploads > 0 && d.counts.direct >= gpuShown, "direct: drawn by the GPU, and uploads", gpuShown, uploads);
  expect(surfaceAttaches == surfaceDetaches + 1 && (unsigned)surfaceDetaches == d.counts.directDetaches && surfaceAttaches <= 1 + (int)rounds / 97 + 1,
         "direct: attached again only after a detach", surfaceAttaches, surfaceDetaches);
  xenos_display_end(&d);
  /* 2. Refusals that leave the surface behind give it up; the next drawn update attaches again, seeded. */
  clearScreen();
  surfaceAttached = surfaceAttaches = surfaceDetaches = 0;
  xenos_display_init(&d, &directHooks, XD_DIRECT, 1000000, 100000);
  d.fromScreen = 1;
  randomUpdate(&d, 7, &why, &shown);
  expect(surfaceAttached == 1, "direct: attached by the first update", shown, why);
  d.limitPixels = 1;                                   /* the next update is too big: WindowServer draws it */
  randomUpdate(&d, 8, &why, &shown);
  expect(surfaceAttached == 0 && d.counts.directDetaches == 1, "direct: refused attach gives the surface up", surfaceAttached, (long)d.counts.directDetaches);
  for (uint32_t i = 0; i < ROW * SH; i++) screenMemory[i] ^= 0x00010101u;   /* WindowServer drew into the framebuffer */
  d.limitPixels = 100000;
  randomUpdate(&d, 9, &why, &shown);
  expect(surfaceAttached == 1 && surfaceAttaches == 2 && sameAsScreen(), "direct: attached again, seeded", surfaceAttaches, 0);
  setShape(SW + 5, 0, 10, 10, 77);                     /* off the screen: nothing to miss, the surface stays */
  expect(xenos_display_attach(&d, 1) == XD_OFFSCREEN && surfaceAttached == 1, "direct: off the screen keeps it", 0, 0);
  setShape(10, 10, 20, 20, 78);
  expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 7) == 0 && surfaceAttached == 0,
         "direct: a stock failure gives it up", surfaceAttached, 0);
  randomUpdate(&d, 10, &why, &shown);
  directAnswer = XD_GPU_LOST;
  randomUpdate(&d, 11, &why, &shown);
  expect(d.latched == 1 && surfaceAttached == 0 && why == XD_WHY_GPU_LOST && shown == XD_SHOWN_SOFTWARE, "direct: a lost GPU", d.latched, surfaceAttached);
  directAnswer = XD_GPU_OK;
  randomUpdate(&d, 12, &why, &shown);
  expect(shown == XD_SHOWN_NOTHING && surfaceAttached == 0, "direct: latched, nothing more", shown, 0);
  detaches = d.counts.directDetaches;
  expect(detaches >= 2, "direct: detaches counted", detaches, 0);
  xenos_display_end(&d);
  /* 3. Both the draw and the upload refused: given up, and the framebuffer still gets the CPU picture. */
  clearScreen();
  surfaceAttached = 0;
  xenos_display_init(&d, &directHooks, XD_DIRECT, 1000000, 100000);
  d.fromScreen = 1;
  randomUpdate(&d, 20, &why, &shown);
  directAnswer = XD_GPU_REFUSED;
  randomUpdate(&d, 21, &why, &shown);
  expect(shown == XD_SHOWN_SOFTWARE && surfaceAttached == 0 && d.latched == 0, "direct: upload refused gives it up", shown, surfaceAttached);
  directAnswer = XD_GPU_OK;
  xenos_display_end(&d);
  /* 4. No direct hook: direct mode takes nothing. */
  xenos_display_init(&d, &hooks, XD_DIRECT, 10, 10000);
  setShape(10, 10, 20, 20, 1);
  expect(xenos_display_attach(&d, 1) == XD_MODE, "direct: not without a hook", 0, 0);
  xenos_display_end(&d);
  /* 5. Clipping: blended layers over overlapping rectangles are refused; the shape clips are right. */
  {
    XenosRect out[XP_MAX_RECTS];
    int overlap = 0;
    setShape(-5, -5, 30, 30, 1);
    shapeNow.count = 3;
    shapeNow.rect[0] = (XenosRect){ -10, -10, 12, 12 };
    shapeNow.rect[1] = (XenosRect){ 5, 5, 100, 3 };
    shapeNow.rect[2] = (XenosRect){ 40, 40, 5, 5 };
    expect(xenos_shape_clips(&shapeNow, SW, SH, out, &overlap) == 2 && !overlap && out[0].x == 0 && out[0].w == 2 &&
           out[1].x == 5 && out[1].w == 20 && out[1].h == 3, "clips: bounds, screen, empty left out", out[1].w, overlap);
    shapeNow.rect[2] = (XenosRect){ 1, 1, 5, 5 };
    expect(xenos_shape_clips(&shapeNow, SW, SH, out, &overlap) == 3 && overlap, "clips: an overlap is seen", 0, overlap);
    shapeNow.bounds.w = 0;
    expect(xenos_shape_clips(&shapeNow, SW, SH, out, &overlap) == -1, "clips: no bounds", 0, 0);
  }
}

/* B-05: updates of GL calls with one or two quads each, known fills and drawings the compose step does not understand (a colour
   mask), the latter drawn by this test's CPU path as a function of what is under them (like a blend: each pixel inverted)
   and taken as copies of the picture. Eager (the CPU path draws every call) and lazy (only when xenos_display_cpu_needed
   says so; the catch-up paints the layers before). With the switch every update is shown by the GPU and equals the CPU
   picture everywhere; without it an update with an unknown drawing is refused (software shown). */
static void pictureCall(XenosDisplay *d, int quads, const int unknown[2], int rect[2][4], const uint32_t color[2]) {
  const uint32_t layersBefore = d->layerCount;
  XenosGLDVertex v[4];
  XenosGLDState s;
  int q, i, k, x, y;
  for (q = 0; q < quads; q++) {
    plainState(&s);
    if (unknown[q]) s.colorMask = 7;   /* XC_MASK: not understood */
    for (i = 0; i < 4; i++) {
      v[i].x = (float)(rect[q][0] + ((i == 1 || i == 2) ? rect[q][2] : 0));
      v[i].y = (float)((int)d->height - (rect[q][1] + (i >= 2 ? rect[q][3] : 0)));
      v[i].w = 1; v[i].s = v[i].t = 0;
      for (k = 0; k < 4; k++) v[i].color[k] = (float)(color[q] >> (k == 3 ? 24 : 16 - 8 * k) & 255) / 255.0f;
    }
    xenos_display_draw(d, XC_SLOT_QUADS, v, 4, &s, NULL);
  }
  if (xenos_display_cpu_needed(d, layersBefore))
    for (q = 0; q < quads; q++)
      for (y = rect[q][1]; y < rect[q][1] + rect[q][3]; y++)
        for (x = rect[q][0]; x < rect[q][0] + rect[q][2]; x++) {
          uint32_t *p;
          if (x < 0 || y < 0 || x >= (int)d->width || y >= (int)d->height) continue;
          p = &d->picture[(uint32_t)y * d->width + (uint32_t)x];
          *p = unknown[q] ? *p ^ 0x00ffffffu : color[q];
        }
  xenos_display_drawn(d);
}

/* The same call on a plain picture, as the CPU path draws it alone (the reference of b07-6b's tests). */
static void applyCall(uint32_t *picture, uint32_t width, uint32_t height, int quads, const int unknown[2], int rect[2][4],
                      const uint32_t color[2]) {
  int q, x, y;
  for (q = 0; q < quads; q++)
    for (y = rect[q][1]; y < rect[q][1] + rect[q][3]; y++)
      for (x = rect[q][0]; x < rect[q][0] + rect[q][2]; x++) {
        uint32_t *p;
        if (x < 0 || y < 0 || x >= (int)width || y >= (int)height) continue;
        p = &picture[(uint32_t)y * width + (uint32_t)x];
        *p = unknown[q] ? *p ^ 0x00ffffffu : color[q];
      }
}

/* An update of one to six calls, a third of their quads not understood (b07-6b: B-05 with the lazy CPU path). Counts a call
   the GPU part understands, after a picture layer of the same update, that the CPU path had to draw (cpuAfterPicture). */
static unsigned cpuAfterPicture, cpuAfterRefused, picturesSeen;
static void randomPictureUpdate(XenosDisplay *d, uint32_t seed, XenosShownWhy *why, XenosShown *shown) {
  const uint32_t keep = state;
  int bx, by, w, h, calls, c, sawPicture = 0;
  state = seed;
  bx = (int)rnd(SW) - 20; by = (int)rnd(SH) - 20; w = 8 + (int)rnd(60); h = 8 + (int)rnd(40); calls = 1 + (int)rnd(6);
  setShape(bx, by, w, h, seed);
  *shown = XD_SHOWN_NOTHING;
  if (xenos_display_attach(d, 1) != XD_TAKEN) { state = keep; return; }
  xenos_display_stock(d, 2);
  for (c = 0; c < calls; c++) {
    const int quads = 1 + (rnd(4) == 0);
    const uint32_t picturesThen = d->counts.pictureLayers, deferredThen = d->counts.cpuDeferred;
    int unknown[2], rect[2][4], q;
    uint32_t color[2];
    for (q = 0; q < 2; q++) {
      unknown[q] = rnd(3) == 0;
      rect[q][0] = (int)rnd((uint32_t)w + 4) - 2; rect[q][1] = (int)rnd((uint32_t)h + 4) - 2;
      rect[q][2] = 1 + (int)rnd((uint32_t)w); rect[q][3] = 1 + (int)rnd((uint32_t)h);
      color[q] = 0xff000000u | rnd(1 << 24);
    }
    if (quads == 1) unknown[1] = 0;
    pictureCall(d, quads, unknown, rect, color);
    if (sawPicture && !unknown[0] && !unknown[1] && d->counts.cpuDeferred == deferredThen) {
      if (d->compose.reason == XC_OK && !d->tooBig) cpuAfterPicture++;   /* a refused update is the CPU's whole: not counted */
      else cpuAfterRefused++;
    }
    if (d->counts.pictureLayers > picturesThen) { sawPicture = 1; picturesSeen++; }
  }
  *shown = xenos_display_flush(d, why);
  state = keep;
}

static void pictures(unsigned rounds) {
  unsigned round, gpuShown = 0, refused = 0, withUnknown = 0, lazyRounds = 0, twoInOne = 0;
  uint32_t layers = 0;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK;
  gpuError = 0;
  for (round = 0; round < rounds; round++) {
    XenosDisplay d;
    const int on = round % 5 != 4, lazyPath = (int)rnd(2), w = 8 + (int)rnd(60), h = 8 + (int)rnd(40), calls = 1 + (int)rnd(6);
    int c, unknowns = 0;
    XenosShownWhy why = XD_WHY_OK;
    XenosShown shown;
    uint32_t *soft, *ref;
    clearScreen();
    setShape(10 + (int)rnd(SW - 80), 10 + (int)rnd(SH - 60), w, h, 5);
    xenos_display_picture_layers = on;
    xenos_display_init(&d, &hooks, XD_SHOW, 3, 100000);
    if (lazyPath) { d.cpuPaint = cpuPaintStub; d.deferCpu = 1; paintFail = 0; }
    expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "B-05: taken", round, 0);
    /* b07-6b: the reference, independent of the layers: the same calls applied in order to the starting picture */
    ref = malloc((size_t)d.width * d.height * 4);
    memcpy(ref, d.picture, (size_t)d.width * d.height * 4);
    for (c = 0; c < calls; c++) {
      const int quads = 1 + (rnd(4) == 0);
      int unknown[2], rect[2][4], q;
      uint32_t color[2];
      for (q = 0; q < 2; q++) {
        unknown[q] = rnd(3) == 0;
        rect[q][0] = (int)rnd((uint32_t)w + 4) - 2; rect[q][1] = (int)rnd((uint32_t)h + 4) - 2;
        rect[q][2] = 1 + (int)rnd((uint32_t)w); rect[q][3] = 1 + (int)rnd((uint32_t)h);
        color[q] = 0xff000000u | rnd(1 << 24);
      }
      if (quads == 1) unknown[1] = 0;
      unknowns += unknown[0] + unknown[1];
      twoInOne += quads == 2 && unknown[0] != unknown[1];
      pictureCall(&d, quads, unknown, rect, color);
      applyCall(ref, d.width, d.height, quads, unknown, rect, color);
    }
    withUnknown += unknowns > 0;
    lazyRounds += lazyPath;
    layers += d.counts.pictureLayers;
    if (lazyPath && d.cpuBehind) {       /* nothing made the CPU draw: its picture is painted from the layers, as at a flush */
      uint32_t *copy = malloc((size_t)d.width * d.height * 4);
      paint(d.layers, d.layerCount, d.before, d.width, d.height, copy);
      soft = copy;
    } else {
      soft = malloc((size_t)d.width * d.height * 4);
      memcpy(soft, d.picture, (size_t)d.width * d.height * 4);
    }
    expect(memcmp(soft, ref, (size_t)d.width * d.height * 4) == 0, "B-05: the CPU picture as the calls in order", round, lazyPath);
    free(ref);
    memcpy(screenWant, screenMemory, sizeof screenMemory);
    xenos_present(&shapeNow, soft, d.width, &(XenosScreen){ screenWant, ROW * 4, SW, SH, NULL });
    const uint32_t layersAtFlush = d.layerCount;
    shown = xenos_display_flush(&d, &why);
    if ((on || unknowns == 0) && layersAtFlush == 0) {
      expect(shown == XD_SHOWN_SOFTWARE && why == XD_WHY_OK, "B-05: nothing visible drawn, the picture shown", round, why);
    } else if (on || unknowns == 0) {
      expect(shown == XD_SHOWN_GPU && why == XD_WHY_OK, "B-05: shown by the GPU", round, why);
      gpuShown += shown == XD_SHOWN_GPU;
    } else {
      expect(shown == XD_SHOWN_SOFTWARE && why == XD_WHY_COMPOSE, "B-05 off: an unknown drawing refuses the update", round, why);
      refused += shown == XD_SHOWN_SOFTWARE;
    }
    expect(memcmp(screenMemory, screenWant, sizeof screenMemory) == 0, "B-05: the screen is the CPU picture", round, unknowns);
    expect(on || d.counts.pictureLayers == 0, "B-05 off: no picture layers", round, (long)d.counts.pictureLayers);
    expect(d.pending == 0 && d.layerCount == 0, "B-05: the update is over", round, d.pending);
    xenos_display_end(&d);
    free(soft);
  }
  xenos_display_picture_layers = 0;
  expect(withUnknown > rounds / 3 && refused > rounds / 20 && layers > rounds / 2 && lazyRounds > rounds / 3 && twoInOne > rounds / 20,
         "B-05: too few of each", (long)withUnknown, (long)layers);
  printf("pictures (B-05): %u updates (%u lazy), %u with drawings not understood; %u shown by the GPU, %u refused with the switch off; %u picture layers; %u calls mixing both\n",
         rounds, lazyRounds, withUnknown, gpuShown, refused, (unsigned)layers, twoInOne);
}

/* b07-6b: B-05's picture layers with B-03's next form. The same updates (a third of their quads not understood) through check
   mode without picture layers (the reference: every such update drawn by the CPU) and through lazy direct mode with them: the
   desktop the same after every update; after a picture layer the CPU path falls behind again, so the later drawings the GPU
   part understands cost it nothing. */
/* b10: XenosGPU answers "later" often (b09-6: 35 of 37 asks). The GLD asks again before an update's own work once the surface
   is up; an agreement given then spares that very update's CPU picture. The desktop stays as in check mode throughout. */
static void lazyDirectLater(unsigned rounds) {
  static uint32_t checkHash[1000];
  XenosDisplay d;
  XenosShownWhy why;
  XenosShown shown;
  unsigned round, firstWrong = ~0u, earlyRounds = 0, earlySpared = 0, earlyNotSpared = 0;
  const int picturesThen = xenos_display_picture_layers;
  if (rounds > 1000) rounds = 1000;
  xenos_display_picture_layers = 0;                            /* as lazyDirect (the pictures test leaves it on) */
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK; gpuError = 0;
  surfaceAttached = 0;                                         /* the reference hashes the framebuffer (desktopHash) */
  clearScreen();
  xenos_display_init(&d, &hooks, XD_CHECK, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < rounds; round++) {     /* the same refusals as below (refused updates are not modelled here) */
    if (round % 17 == 8) d.limitPixels = 1;
    randomUpdate(&d, 7000 + round, &why, &shown);
    d.limitPixels = 100000;
    checkHash[round] = desktopHash();
  }
  xenos_display_end(&d);
  lazyDirectStart(&d);
  agreeStale = 1;
  laterOdds = 70;
  for (round = 0; round < rounds; round++) {
    const uint32_t gpuOnlyBefore = d.counts.directGpuOnly;
    const int agreedBefore = d.staleAgreed;
    if (round % 17 == 8) d.limitPixels = 1;                    /* a give-up now and then: attached anew, asked anew */
    drawsThisRound = 0; earlyYes = 0;
    randomUpdate(&d, 7000 + round, &why, &shown);
    d.limitPixels = 100000;
    if (firstWrong == ~0u && desktopHash() != checkHash[round]) {
      firstWrong = round;
      fprintf(stderr, "lazy later: round %u differs from check mode (shown %d why %d, stale %d agreed %d)\n", round, (int)shown,
              (int)why, d.stale, d.staleAgreed);
    }
    if (earlyYes && agreedBefore == 0) {
      earlyRounds++;
      if (d.counts.directGpuOnly == gpuOnlyBefore + 1) earlySpared++;
      else if (d.compose.reason == XC_OK && !d.tooBig) earlyNotSpared++;   /* taken GPU-only, it should have been */
    }
  }
  laterOdds = 0;
  expect(firstWrong == ~0u, "lazy later: the desktop as in check mode after every update", (long)firstWrong, 0);
  expect(d.counts.staleLater > rounds / 20 && d.counts.staleEarly > 0 && earlyRounds > 0 && earlySpared > 0,
         "lazy later: later answers, early asks, agreements before the update's work", (long)d.counts.staleLater, (long)earlySpared);
  expect(earlyNotSpared == 0, "lazy later: an early yes spares that update's CPU picture", (long)earlyNotSpared, (long)earlyRounds);
  expect(d.counts.staleRefused == 0, "lazy later: never refused", (long)d.counts.staleRefused, 0);
  fprintf(stderr, "lazy later: %u rounds, %u later, %u asked early, %u agreed early (%u spared), %u GPU only, %u attaches\n", rounds,
          (unsigned)d.counts.staleLater, (unsigned)d.counts.staleEarly, earlyRounds, earlySpared, (unsigned)d.counts.directGpuOnly,
          (unsigned)surfaceAttaches);
  /* Decision 11 (2026-12-07, b21-ws3): XenosGPU answers "later" (not "refused") while fewer than 8 of the pointer's saved
     pixels can be compared. A pointer that stays so for every ask: the GLD asks again at each update, never takes the
     framebuffer as stale, never counts a refusal, and the desktop stays as in check mode. */
  xenos_display_end(&d);
  lazyDirectStart(&d);
  agreeStale = 1;
  laterOdds = 100;
  firstWrong = ~0u;
  {
    uint32_t staleSeen = 0;
    for (round = 0; round < rounds; round++) {
      if (round % 17 == 8) d.limitPixels = 1;
      drawsThisRound = 0; earlyYes = 0;
      randomUpdate(&d, 7000 + round, &why, &shown);
      d.limitPixels = 100000;
      if (d.stale || d.staleAgreed == 1) staleSeen++;
      if (firstWrong == ~0u && desktopHash() != checkHash[round]) firstWrong = round;
    }
    laterOdds = 0;
    expect(firstWrong == ~0u, "too few, always later: the desktop as in check mode after every update", (long)firstWrong, 0);
    expect(staleSeen == 0 && d.counts.directGpuOnly == 0, "too few, always later: never stale, no update without a CPU picture",
           (long)staleSeen, (long)d.counts.directGpuOnly);
    expect(d.counts.staleRefused == 0 && d.counts.staleLater >= rounds / 2, "too few, always later: never refused, asked again",
           (long)d.counts.staleRefused, (long)d.counts.staleLater);
    fprintf(stderr, "too few, always later: %u rounds, %u later, %u refused, %u GPU only\n", rounds, (unsigned)d.counts.staleLater,
            (unsigned)d.counts.staleRefused, (unsigned)d.counts.directGpuOnly);
  }
  xenos_display_end(&d);
  xenos_display_picture_layers = picturesThen;
}

static void lazyDirectPictures(unsigned rounds) {
  static uint32_t checkHash[1000];
  XenosDisplay d;
  XenosShownWhy why;
  XenosShown shown;
  unsigned round, firstWrong = ~0u, gpuShown = 0;
  if (rounds > 1000) rounds = 1000;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK; gpuError = 0;
  xenos_display_picture_layers = 0;
  clearScreen();
  xenos_display_init(&d, &hooks, XD_CHECK, 1000000, 100000);
  d.fromScreen = 1;
  for (round = 0; round < rounds; round++) {
    randomPictureUpdate(&d, 7000 + round, &why, &shown);
    checkHash[round] = desktopHash();
  }
  xenos_display_end(&d);
  xenos_display_picture_layers = 1;
  lazyDirectStart(&d);
  agreeStale = 1;
  cpuAfterPicture = cpuAfterRefused = picturesSeen = 0;
  for (round = 0; round < rounds; round++) {
    if (round % 97 == 50) directAnswerOnce = XD_GPU_REFUSED;
    randomPictureUpdate(&d, 7000 + round, &why, &shown);
    gpuShown += shown == XD_SHOWN_GPU;
    if (firstWrong == ~0u && desktopHash() != checkHash[round]) {
      firstWrong = round;
      fprintf(stderr, "lazy direct pictures: round %u differs from check mode: shown %d why %d, attached %d stale %d\n", round,
              (int)shown, (int)why, surfaceAttached, d.stale);
    }
  }
  expect(firstWrong == ~0u, "lazy direct pictures: the desktop as in check mode after every update", (long)firstWrong, 0);
  expect(picturesSeen > rounds / 4 && gpuShown > rounds / 2 && d.counts.directGpuOnly > rounds / 10,
         "lazy direct pictures: picture layers, shown by the GPU, GPU only", (long)picturesSeen, (long)d.counts.directGpuOnly);
  expect(cpuAfterPicture == 0, "lazy direct pictures: after a picture layer the CPU path is behind again", (long)cpuAfterPicture, 0);
  xenos_display_end(&d);
  xenos_display_picture_layers = 0;
  printf("lazy direct pictures (b07-6b): %u updates, %u picture layers, %u shown by the GPU, %u GPU only, %u catch-ups; %u calls "
         "after a picture in refused updates (drawn by the CPU, rightly)\n", rounds, picturesSeen, gpuShown,
         (unsigned)d.counts.directGpuOnly, (unsigned)d.counts.cpuCatchUps, cpuAfterRefused);
}

/* Decision 16, route 1: a linear one-to-one alpha-tested premultiplied copy with the switch on is a GPU layer when every
   texel of alpha 0 has colour 0; with one such texel coloured (or with the switch off) it becomes a picture layer the CPU
   path draws, and the update stays the GPU's (pictures on). Bookkeeping only; the pixels are test-compose's. */
static void alphaZeroDisplay(void) {
  uint32_t *texels = mmap((void *)0x24000000, 64 * 64 * 4, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  const uint64_t address = (uint64_t)(uintptr_t)texels;
  int round;
  expect(address >> 32 == 0, "route 1: the texture's address must fit into 32 bits", 0, 0);
  if (address >> 32 != 0) return;
  queryWorks = screenWorks = 1;
  gpuAnswer = XD_GPU_OK; gpuError = 0;
  for (round = 0; round < 3; round++) {    /* 0: clean texels, 1: one alpha-0 texel coloured, 2: switch off */
    XenosDisplay d;
    XenosGLDVertex v[4];
    XenosGLDState s;
    XenosGLDTexture t;
    XenosShownWhy why = XD_WHY_OK;
    XenosShown shown;
    int k, c;
    for (k = 0; k < 64 * 64; k++) {
      const uint32_t a = k % 3 ? (uint32_t)(k * 7) & 255 : 0;
      texels[k] = a << 24 | (a / 2) << 16 | (a / 3) << 8 | a / 4;
    }
    if (round == 1) texels[5 * 64 + 9] = 0x00000100u;
    clearScreen();
    setShape(10, 10, 60, 40, 9);
    xenos_display_picture_layers = 1;
    xenos_compose_alpha_zero = round != 2;
    xenos_display_init(&d, &hooks, XD_SHOW, 3, 100000);
    expect(xenos_display_attach(&d, 1) == XD_TAKEN && xenos_display_stock(&d, 2), "route 1: taken", round, 0);
    plainState(&s);
    s.targets[0] = 4; s.blendOn = 1; s.alphaTest = 1; s.alphaFunc = 0x204;
    memset(&t, 0, sizeof t);
    t.internal = 0x8058; t.format = 0x80e1; t.type = 0x8367; t.width = t.height = t.row = 64; t.picture = (uint32_t)address;
    t.minFilter = t.magFilter = 0x2601; t.wrapS = t.wrapT = 0x812f;
    for (c = 0; c < 4; c++) {
      v[c].x = c == 1 || c == 2 ? 30.0f : 4.0f; v[c].y = (float)d.height - (c >= 2 ? 24.0f : 3.0f); v[c].w = 1;
      v[c].s = v[c].x; v[c].t = (float)d.height - v[c].y;
      for (k = 0; k < 4; k++) v[c].color[k] = 1;
    }
    xenos_display_draw(&d, XC_SLOT_QUADS, v, 4, &s, &t);
    if (round == 0) {
      expect(d.layerCount == 1 && d.pending == 0 && d.counts.alphaZeroTaken == 1 && d.counts.alphaZeroCpu == 0,
             "route 1: clean texels: a GPU layer", d.layerCount, d.counts.alphaZeroTaken);
    } else {
      expect(d.layerCount == 0 && d.pending && d.counts.alphaZeroTaken == 0 && d.counts.alphaZeroCpu == (round == 1),
             "route 1: a coloured alpha-0 texel or the switch off: the CPU path draws it", d.layerCount, round);
      expect(d.compose.reason == XC_OK, "route 1: the update stays composable", d.compose.reason, round);
    }
    xenos_display_drawn(&d);
    expect(d.counts.pictureLayers == (round != 0), "route 1: a picture layer only when the CPU path drew it", d.counts.pictureLayers, round);
    shown = xenos_display_flush(&d, &why);
    expect(shown == XD_SHOWN_GPU && why == XD_WHY_OK, "route 1: shown by the GPU", shown, why);
    xenos_display_end(&d);
  }
  xenos_compose_alpha_zero = 0;
  xenos_display_picture_layers = 0;
  munmap(texels, 64 * 64 * 4);
  printf("alphazero (route 1): clean texels a GPU layer, a coloured alpha-0 texel and the switch off a picture layer\n");
}

int main(int argc, char **argv) {
  attachReasons();
  pictures(2000);
  whole(argc > 1 ? (unsigned)atoi(argv[1]) : 4000);
  rest();
  liveScanout();
  lazy();
  direct(argc > 2 ? (unsigned)atoi(argv[2]) : 600);
  lazyDirect(argc > 2 ? (unsigned)atoi(argv[2]) : 600);
  lazyDirectPictures(argc > 2 ? (unsigned)atoi(argv[2]) : 600);
  lazyDirectLater(argc > 2 ? (unsigned)atoi(argv[2]) : 600);
  alphaZeroDisplay();                    /* last: decision 16, route 1 */
  printf("test-display: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
