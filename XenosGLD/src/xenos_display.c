/*
 * xenos_display.c: see xenos_display.h.
 */
#include "xenos_display.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

const char *xenos_attach_name(XenosAttachReason reason) {
  static const char *names[XD_ATTACH_REASONS] = {"taken", "mode", "limit of updates", "too many pixels", "no shape", "no screen", "off the screen",
                                                 "the GPU was lost before", "no memory", "the stock renderer refused", "given up before",
                                                 "the CPU path was too slow before", "a region the CPU path was too slow for before"};
  return (unsigned)reason < XD_ATTACH_REASONS ? names[reason] : "?";
}

const char *xenos_why_name(XenosShownWhy why) {
  static const char *names[XD_WHY_REASONS] = {"ok", "no drawing", "the shape is gone", "the shape has changed", "not understood", "the GPU refused", "the GPU was lost", "check mode", "given up: a drawing nobody here can draw"};
  return (unsigned)why < XD_WHY_REASONS ? names[why] : "?";
}

void xenos_display_init(XenosDisplay *d, const XenosDisplayHooks *hooks, XenosDisplayMode mode, uint32_t limitUpdates,
                        uint32_t limitPixels) {
  memset(d, 0, sizeof *d);
  d->hooks = *hooks;
  d->mode = mode;
  d->limitUpdates = limitUpdates;
  d->limitPixels = limitPixels;
}

static void freeLayer(XenosDisplayLayer *l) {
  free(l->texels);
  l->texels = NULL;
  if (l->wholeOwn) free(l->whole);
  l->whole = NULL;
  l->wholeOwn = 0;
}

static void dropLayers(XenosDisplay *d) {
  uint32_t i;
  for (i = 0; i < d->layerCount; i++) freeLayer(&d->layers[i]);
  d->layerCount = 0;
}

void xenos_display_end(XenosDisplay *d) {
  dropLayers(d);
  if (d->map) munmap(d->map, d->mapBytes);
  d->map = NULL;
  d->picture = d->before = d->gpuPicture = NULL;
  d->capacity = 0;
  d->attached = 0;
}

/* Three pictures of that many pixels, each between pages that nothing may touch. The first page after a picture is out of
   bounds right behind it when it is as large as it can be; for smaller ones the rest of the last page is a margin. */
static int makeRoom(XenosDisplay *d, uint32_t pixels) {
  const uint32_t page = (uint32_t)getpagesize(), size = (pixels * 4 + page - 1) / page * page, each = size + page;
  uint32_t i;
  uint8_t *map;
  if (d->capacity >= pixels && d->map) return 1;
  if (d->map) munmap(d->map, d->mapBytes);
  d->map = NULL;
  d->capacity = 0;
  d->picture = d->before = d->gpuPicture = NULL;
  map = mmap(NULL, 3 * each + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (map == (uint8_t *)MAP_FAILED) return 0;
  for (i = 0; i < 4; i++) mprotect(map + i * each, page, PROT_NONE);
  d->map = map;
  d->mapBytes = 3 * each + page;
  d->picture = (uint32_t *)(void *)(map + page + 0 * each);
  d->before = (uint32_t *)(void *)(map + page + 1 * each);
  d->gpuPicture = (uint32_t *)(void *)(map + page + 2 * each);
  d->capacity = pixels;
  return 1;
}

static int insideSlowRegion(XenosDisplay *d, const XenosRect *b);

static XenosAttachReason decideAttach(XenosDisplay *d, uint32_t id) {
  const XenosScreen *screen;
  const XenosRect *b = &d->shape.bounds;
  uint64_t pixels;
  if (d->mode == XD_REFUSE || d->liveFinished || (d->mode == XD_DIRECT && !d->hooks.direct)) return XD_MODE;
  if (d->latched) return XD_LATCHED;
  if (d->givenUp) return XD_GAVE_UP;
  d->slowTrying = 0;
  if (d->slowLatched) return XD_SLOW;
  if (d->done >= d->limitUpdates && (d->mode != XD_SHOW || d->limitUpdates != XD_UNLIMITED_UPDATES)) return XD_LIMIT;
  if (!d->hooks.query(d->hooks.context, id, &d->shape)) return XD_QUERY;
  if (b->w < 1 || b->h < 1) return XD_QUERY;
  if (insideSlowRegion(d, b)) return XD_SLOW_REGION;
  pixels = (uint64_t)(uint32_t)b->w * (uint32_t)b->h;
  if (pixels > d->limitPixels || b->w > 2048 || b->h > 2048) return XD_PIXELS;
  screen = d->hooks.screen(d->hooks.context);
  if (screen == NULL || screen->base == NULL) return XD_SCREEN;
  if (b->x >= (int32_t)screen->width || b->y >= (int32_t)screen->height || b->x + b->w <= 0 || b->y + b->h <= 0) return XD_OFFSCREEN;
  if (!makeRoom(d, (uint32_t)pixels)) return XD_MEMORY;
  return XD_TAKEN;
}

/* The lazy CPU path applies (see cpuBehind in xenos_display.h). */
static int lazyCpu(const XenosDisplay *d) {
  return d->deferCpu && d->cpuPaint != NULL && (d->mode == XD_SHOW || (d->mode == XD_DIRECT && d->directLazy));
}

/* XD_DIRECT: an update this GLD does not draw is drawn by WindowServer into Tiger's framebuffer only; the screen surface would
   miss it. So the surface is given up (the kernel shows the framebuffer's desktop at once), and the next update drawn here
   attaches it anew, seeded from that desktop. Not for a shape that is off the screen. */
static void directDetach(XenosDisplay *d) {
  if (d->mode == XD_DIRECT && d->stale) {
    /* directLazy: the framebuffer lacks what the GPU drew; WindowServer is about to draw into it, and it is shown next */
    if (d->hooks.writeBack && d->hooks.writeBack(d->hooks.context) == XD_GPU_OK) { d->counts.writeBacks++; d->stale = 0; }
    else d->counts.writeBackFailures++;
  }
  /* b17 (b21-ws2 and ws3: a stale check asked just before a give-up stayed asked: checkNext keeps every later update from going
     without a CPU picture, so the framebuffer never fell behind again and the check never ran; the share of updates without a
     CPU picture then hung on when in the run that happened, 17.6 % and 65 %). With the framebuffer whole again there is
     nothing stale to check: the request is dropped and counted (the glue checks the whole framebuffer in its place). */
  if (d->checkNext && !d->stale) { d->checkNext = 0; d->counts.checksLost++; }
  if (d->mode == XD_DIRECT && d->hooks.direct &&
      d->hooks.direct(d->hooks.context, XD_DIRECT_DETACH, NULL, 0, &d->shape) == XD_GPU_OK) d->counts.directDetaches++;
  d->staleAgreed = 0;
  d->surfaceUp = 0;
}

/* directLazy: the surface's pixels in this update's bounds, if the picture has not been read yet (into is d->picture or
   d->before). On failure nothing of the update can be drawn by the CPU (broken). */
static void readUnread(XenosDisplay *d, uint32_t *into) {
  if (!d->pictureUnread) return;
  d->pictureUnread = 0;
  d->counts.surfaceReads++;
  memset(into, 0, (size_t)d->width * d->height * 4);
  if (!d->hooks.surfaceRead || d->hooks.surfaceRead(d->hooks.context, &d->shape.bounds, into) != XD_GPU_OK) {
    d->counts.surfaceReadFailures++;
    d->broken = 1;
  }
}

XenosAttachReason xenos_display_attach(XenosDisplay *d, uint32_t id) {
  XenosAttachReason reason;
  dropLayers(d);
  d->attached = d->drew = d->broken = 0;
  reason = decideAttach(d, id);
  d->counts.attach[reason]++;
  d->counts.updates++;
  if (reason != XD_TAKEN && reason != XD_OFFSCREEN) directDetach(d);
  if (reason != XD_TAKEN) return reason;
  d->counts.taken++;
  d->id = id;
  d->width = (uint32_t)d->shape.bounds.w;
  d->height = (uint32_t)d->shape.bounds.h;
  memset(d->picture, 0, (size_t)d->width * d->height * 4);
  d->pictureUnread = 0;
  if (d->fromScreen && d->mode == XD_DIRECT && d->stale) {
    d->pictureUnread = 1;                /* directLazy: the framebuffer is behind; read the surface only if the CPU draws */
  } else if (d->fromScreen) {                   /* what the software path would draw over: the screen as it is (uncached reads) */
    const XenosScreen *screen = d->hooks.screen(d->hooks.context);
    const XenosRect *b = &d->shape.bounds;
    int32_t x, y;
    /* b06-4's fix: IOFramebuffer's drawn pointer taken out first, so its image is not read into the picture */
    const int held = screen->pointer != NULL && screen->pointer(b, 1);
    for (y = b->y < 0 ? 0 : b->y; y < b->y + b->h && y < (int32_t)screen->height; y++)
      for (x = b->x < 0 ? 0 : b->x; x < b->x + b->w && x < (int32_t)screen->width; x++)
        d->picture[(uint32_t)(y - b->y) * d->width + (uint32_t)(x - b->x)] = screen->base[(uint32_t)y * (screen->rowBytes / 4) + (uint32_t)x];
    if (held) screen->pointer(NULL, 0);
  }
  d->tooBig = d->stockFailed = 0;
  d->cpuBehind = lazyCpu(d);
  d->paintedLayers = 0;
  d->attached = 1;
  return XD_TAKEN;
}

int xenos_display_stock(XenosDisplay *d, uint32_t answer) {
  if (!d->attached) return 0;
  if (answer > 4) {
    d->attached = 0;
    d->counts.attach[XD_STOCK]++;
    directDetach(d);
    return 0;
  }
  return 1;
}

/* The picture as it was before the first drawing of the update: what the software renderer starts from. */
static void firstDrawing(XenosDisplay *d) {
  if (d->drew) return;
  if (!d->pictureUnread) memcpy(d->before, d->picture, (size_t)d->width * d->height * 4);   /* else read when needed */
  xenos_compose_begin(&d->compose, d->width, d->height);
  d->pending = 0;
  d->drew = 1;
}

/* The lazy CPU path: the CPU picture made up to date from the GPU part's layers (all drawings so far are layers then). */
static void catchUpTo(XenosDisplay *d, uint32_t layers) {
  if (!d->cpuBehind) return;
  d->cpuBehind = 0;
  if (!d->drew) { readUnread(d, d->picture); return; }   /* nothing drawn: the picture is as it was */
  readUnread(d, d->before);
  if (d->broken) return;
  d->counts.cpuCatchUps++;
  if (layers > d->layerCount) layers = d->layerCount;
  if (d->paintedLayers > 0 && layers >= d->paintedLayers) {     /* B-05: the picture holds the first paintedLayers already */
    if (!d->cpuPaint || d->cpuPaint(d->layers + d->paintedLayers, layers - d->paintedLayers, d->picture, d->width, d->height,
                                    d->picture) != XD_GPU_OK) d->broken = 1;
  } else if (!d->cpuPaint || d->cpuPaint(d->layers, layers, d->before, d->width, d->height, d->picture) != XD_GPU_OK) {
    d->broken = 1;
  }
}
static void catchUp(XenosDisplay *d) { catchUpTo(d, d->layerCount); }

int xenos_display_cpu_time(XenosDisplay *d, double seconds) {
  const uint32_t trying = d->slowTrying;
  uint32_t i;
  d->slowTrying = 0;
  if (d->cpuLimitSeconds <= 0 || d->slowLatched) return 0;
  if (trying != 0 && trying <= d->slowRegions) {          /* directLazy: a slow region tried again */
    i = trying - 1;
    d->slowTried = d->slowRegion[i];
    d->slowTriedAfter = d->slowWait[i];
    if (seconds > d->cpuLimitSeconds) {
      d->slowWait[i] = d->slowWait[i] >= XD_SLOW_WAIT_MOST / 2 ? XD_SLOW_WAIT_MOST : 2 * d->slowWait[i];
      if (d->slowWait[i] < XD_SLOW_WAIT_FIRST) d->slowWait[i] = XD_SLOW_WAIT_FIRST;    /* "quick": after a first wait of 0 */
      d->slowLeft[i] = d->slowWait[i];
      return 4;
    }
    for (d->slowRegions--; i < d->slowRegions; i++) {
      d->slowRegion[i] = d->slowRegion[i + 1];
      d->slowWait[i] = d->slowWait[i + 1];
      d->slowLeft[i] = d->slowLeft[i + 1];
    }
    return 3;
  }
  if (!(seconds > d->cpuLimitSeconds)) return 0;
  if (d->slowFirstFree && d->counts.taken == 1) return 5;   /* r11: the first update, the whole screen as a rule */
  if (d->slowRegions == XD_SLOW_REGIONS) { d->slowLatched = 1; return 2; }
  i = d->slowRegions++;
  d->slowRegion[i] = d->shape.bounds;
  d->slowWait[i] = d->slowLeft[i] = d->slowQuick && d->directLazy ? 0 : XD_SLOW_WAIT_FIRST;
  return 1;
}

/* Refused if inside a slow region; directLazy: inside regions whose wait is over only, the update tries one again. */
static int insideSlowRegion(XenosDisplay *d, const XenosRect *b) {
  uint32_t i, trying = 0;
  int refused = 0;
  for (i = 0; i < d->slowRegions; i++) {
    const XenosRect *r = &d->slowRegion[i];
    if (!(b->x >= r->x && b->y >= r->y && b->x + b->w <= r->x + r->w && b->y + b->h <= r->y + r->h)) continue;
    if (!d->directLazy) return 1;
    if (d->slowLeft[i] > 0) { d->slowLeft[i]--; refused = 1; }
    else if (trying == 0) trying = i + 1;
  }
  if (refused) return 1;
  d->slowTrying = trying;
  return 0;
}

int xenos_display_cpu_needed(XenosDisplay *d, uint32_t layersBefore) {
  if (!d->attached) return 0;
  if (d->cpuBehind && d->compose.reason == XC_OK && !d->tooBig && !d->pending) { d->counts.cpuDeferred++; return 0; }
  /* The CPU path draws the whole call; the layers this call may have added already are left to it, not painted twice. */
  catchUpTo(d, layersBefore);
  return 1;
}

/* r15: the whole texture's texels for to (its own texels taken): an earlier layer's copy of the same texture if it holds
   to's texels unchanged, else a new copy (at most XC_WHOLE_MAX_TAKES per texture and update); without one, to stays a part. */
static void takeWhole(XenosDisplay *d, XenosDisplayLayer *to) {
  const XenosComposeLayer *l = &to->layer;
  const uint32_t tw = l->texture.width, th = l->texture.height;
  uint32_t w, h, j, y, takes = 0;
  xenos_compose_source_size(l, &w, &h);
  for (j = 0; j < d->layerCount; j++) {
    const XenosDisplayLayer *o = &d->layers[j];
    const XenosComposeLayer *k = &o->layer;
    if (!o->whole || k->texture.name != l->texture.name || k->texture.picture != l->texture.picture ||
        k->texture.row != l->texture.row || k->texture.width != tw || k->texture.height != th ||
        k->texture.format != l->texture.format || k->texture.type != l->texture.type || k->source != l->source) continue;
    if (o->wholeGen + 1 > takes) takes = o->wholeGen + 1;
    for (y = 0; y < h; y++)
      if (memcmp(o->whole + (size_t)(l->srcY + y) * tw + l->srcX, to->texels + (size_t)y * w, (size_t)w * 4) != 0) break;
    if (y == h) { to->whole = o->whole; to->wholeGen = o->wholeGen; d->counts.wholeShared++; return; }
  }
  if (takes >= XC_WHOLE_MAX_TAKES || (to->whole = malloc((size_t)tw * th * 4)) == NULL) { d->counts.wholeNot++; return; }
  xenos_compose_copy_whole(l, to->whole);
  to->wholeGen = takes;
  to->wholeOwn = 1;
  d->counts.wholeTaken++;
}

static int takeTexels(XenosDisplay *d, XenosDisplayLayer *to, const XenosComposeLayer *l) {
  uint32_t w, h, y;
  xenos_compose_source_size(l, &w, &h);
  to->layer = *l;
  to->texels = NULL;
  to->whole = NULL;
  to->wholeGen = 0;
  to->wholeOwn = 0;
  if (l->kind != XC_COPY) return 1;
  to->texels = malloc((size_t)w * h * 4);
  if (to->texels == NULL) return 0;
  for (y = 0; y < h; y++) xenos_compose_copy_row(l, y, to->texels + (size_t)y * w);
  if (xenos_compose_whole_wanted(l)) takeWhole(d, to);
  return 1;
}

int xenos_display_picture_layers = 0;

/* B-05: a drawing's bounds in the picture (y from the top), one pixel more on each side, clipped; the whole picture if its
   vertices say nothing usable. */
static XenosRect drawingBounds(const XenosDisplay *d, const XenosGLDVertex *v, uint32_t count) {
  XenosRect r = { 0, 0, (int32_t)d->width, (int32_t)d->height };
  double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30;
  uint32_t i;
  if (v == NULL || count != 4) return r;
  for (i = 0; i < 4; i++) {
    const double x = v[i].x, y = (double)d->height - v[i].y;
    if (!(x > -1e6 && x < 1e6 && y > -1e6 && y < 1e6)) return r;
    if (x < x0) x0 = x;
    if (x > x1) x1 = x;
    if (y < y0) y0 = y;
    if (y > y1) y1 = y;
  }
  x0 = floor(x0) - 1; y0 = floor(y0) - 1; x1 = ceil(x1) + 1; y1 = ceil(y1) + 1;
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > d->width) x1 = d->width;
  if (y1 > d->height) y1 = d->height;
  r.x = (int32_t)x0; r.y = (int32_t)y0;
  r.w = x1 > x0 ? (int32_t)(x1 - x0) : 0;
  r.h = y1 > y0 ? (int32_t)(y1 - y0) : 0;
  return r;
}

static void joinPending(XenosDisplay *d, XenosRect r, XenosComposeReason reason) {
  d->pendingDrawings++;
  d->lastPendingReason = reason;
  if (!d->pending) { d->pending = 1; d->pendingBounds = r; d->pendingReason = reason; return; }
  {
    XenosRect *b = &d->pendingBounds;
    const int32_t l = r.x < b->x ? r.x : b->x, t = r.y < b->y ? r.y : b->y;
    const int32_t rr = r.x + r.w > b->x + b->w ? r.x + r.w : b->x + b->w, bb = r.y + r.h > b->y + b->h ? r.y + r.h : b->y + b->h;
    b->x = l; b->y = t; b->w = rr - l; b->h = bb - t;
  }
}

/* b07-6b: the picture is whole (caught up, and the CPU path drew the call) and equals before plus the layers (a picture layer
   holds the call's own pixels): the CPU path falls behind again, and the later drawings the GPU part understands cost it
   nothing. */
static void behindAgain(XenosDisplay *d) {
  if (d->cpuBehind || !lazyCpu(d)) return;
  d->cpuBehind = 1;
  d->paintedLayers = d->layerCount;
}

void xenos_display_drawn(XenosDisplay *d) {
  XenosDisplayLayer *to;
  const XenosRect b = d->pendingBounds;
  uint32_t y;
  if (!d->attached || !d->pending) return;
  d->pending = 0;
  if (d->broken || d->compose.reason != XC_OK) return;
  if (b.w <= 0 || b.h <= 0) { behindAgain(d); return; }   /* nothing of it in the picture: whole, and before plus layers */
  if (d->cpuBehind) {                    /* the CPU path did not draw it: cannot happen while pending; refuse to be safe */
    d->compose.reason = d->pendingReason;
    d->compose.count = 0;
    return;
  }
  if (xenos_compose_add_picture(&d->compose, (uint32_t)b.x, (uint32_t)b.y, (uint32_t)(b.x + b.w), (uint32_t)(b.y + b.h)) != XC_OK) return;
  if (d->layerCount >= xenos_compose_max_layers || d->layerCount >= XC_MAX_LAYERS) { d->tooBig = 1; return; }
  to = &d->layers[d->layerCount];
  to->layer = d->compose.layer[d->compose.count - 1];
  to->whole = NULL; to->wholeGen = 0; to->wholeOwn = 0;
  to->texels = malloc((size_t)b.w * (size_t)b.h * 4);
  if (to->texels == NULL) { d->tooBig = 1; return; }
  for (y = 0; y < (uint32_t)b.h; y++)
    memcpy(to->texels + (size_t)y * (size_t)b.w, d->picture + (size_t)(b.y + (int32_t)y) * d->width + (size_t)b.x, (size_t)b.w * 4);
  d->layerCount++;
  d->counts.pictureLayers++;
  d->counts.picturePixels += (uint32_t)b.w * (uint32_t)b.h;
  behindAgain(d);
}

void xenos_display_draw(XenosDisplay *d, uint32_t slot, const XenosGLDVertex *v, uint32_t count, const XenosGLDState *s,
                        const XenosGLDTexture *t) {
  uint32_t had;
  if (!d->attached) return;
  firstDrawing(d);
  if (d->compose.reason != XC_OK) return;
  had = d->compose.count;
  xenos_compose_draw(&d->compose, slot, v, count, s, t);
  if (d->compose.reason != XC_OK && d->compose.reason != XC_TOO_MANY && xenos_display_picture_layers && v != NULL) {
    /* B-05: not understood: the CPU path draws it, and xenos_display_drawn takes its bounds from the picture */
    joinPending(d, drawingBounds(d, v, count), d->compose.reason);
    d->compose.reason = XC_OK;
    d->compose.refusedAt = 0;
    d->compose.count = had;
    return;
  }
  if (d->compose.reason == XC_OK && d->compose.count == had + 1) {
    if (d->layerCount < xenos_compose_max_layers && d->layerCount < XC_MAX_LAYERS && takeTexels(d, &d->layers[d->layerCount], &d->compose.layer[had])) {
      if (d->compose.layer[had].alphaZero) {
        /* decision 16, route 1: the test may be dropped only if every texel of alpha 0 has colour 0; else as before the
           route: a picture layer the CPU path draws (with "pictures"), or the update refused */
        if (!xenos_compose_alpha_zero_holds(&d->compose.layer[had], d->layers[d->layerCount].texels)) {
          freeLayer(&d->layers[d->layerCount]);
          d->counts.alphaZeroCpu++;
          d->compose.count = had;
          if (xenos_display_picture_layers && v != NULL) {
            joinPending(d, drawingBounds(d, v, count), XC_ALPHA_TEST);
          } else {
            d->compose.reason = XC_ALPHA_TEST;
            d->compose.refusedAt = d->compose.drawn;
            d->compose.count = 0;
          }
          return;
        }
        d->counts.alphaZeroTaken++;
      }
      if (xenos_compose_texels_taken(&d->compose, d->layers[d->layerCount].texels)) d->layerCount++;
      else freeLayer(&d->layers[d->layerCount]);   /* C3: the update refused */
    } else d->tooBig = 1;
  }
}

void xenos_display_give_up(XenosDisplay *d) {
  if (!d->attached) return;
  firstDrawing(d);
  d->broken = 1;
}

void xenos_display_refuse(XenosDisplay *d, uint32_t slot) {
  if (!d->attached) return;
  firstDrawing(d);
  if (d->compose.reason == XC_OK) xenos_compose_draw(&d->compose, slot, NULL, 0, NULL, NULL);
}

static void compare(XenosDisplay *d) {
  uint32_t x, y, i, wrong = 0;
  d->counts.wrongBox[0] = d->counts.wrongBox[1] = INT32_MAX; d->counts.wrongBox[2] = d->counts.wrongBox[3] = -1;
  for (y = 0; y < d->height; y++)
    for (x = 0; x < d->width; x++) {
      const uint32_t a = d->gpuPicture[y * d->width + x], b = d->picture[y * d->width + x];
      uint32_t cover = 0, limit = 0, worst = 0;
      unsigned shift;
      for (i = 0; i < d->layerCount; i++) {
        const XenosComposeLayer *l = &d->layers[i].layer;
        if (x < l->left || x >= l->right || y < l->top || y >= l->bottom) continue;
        if (l->warp && !xenos_compose_covers(l, x, y)) continue;      /* r12 */
        if (l->alphaTest) {
          const uint32_t source = l->kind == XC_FILL ? l->color : xenos_compose_texel(l, d->layers[i].texels, x, y);
          if (!(source >> 24)) continue;
        }
        cover++;
        if (l->mode == XC_REPLACE) limit = l->fade ? 1 : 0;
        else limit += l->fade ? 2 : 1;
      }
      for (shift = 0; shift < 24; shift += 8) {
        const int difference = (int)(a >> shift & 255) - (int)(b >> shift & 255);
        const uint32_t m = (uint32_t)(difference < 0 ? -difference : difference);
        if (m > worst) worst = m;
      }
      if (cover == 0) {
        if (worst) { d->counts.outside++; wrong++; }
        continue;
      }
      d->counts.compared++;
      d->counts.differences[limit > XD_LIMITS - 1 ? XD_LIMITS - 1 : limit][worst > XD_DIFFERENCES - 1 ? XD_DIFFERENCES - 1 : worst]++;
      if (worst > limit) {
        int32_t *box = d->counts.wrongBox;
        if (!wrong) {
          uint32_t *f = d->counts.wrongFirst;
          f[0] = x; f[1] = y; f[2] = a; f[3] = b; f[4] = limit; f[5] = cover;
        }
        if ((int32_t)x < box[0]) box[0] = (int32_t)x;
        if ((int32_t)y < box[1]) box[1] = (int32_t)y;
        if ((int32_t)x > box[2]) box[2] = (int32_t)x;
        if ((int32_t)y > box[3]) box[3] = (int32_t)y;
        d->counts.wrongPixels++; wrong++;
      }
    }
  if (wrong) d->counts.wrongUpdates++;
}

int xenos_display_live_candidate(const XenosShape *shape, const XenosDisplayLayer *layers, uint32_t count, int x) {
  const XenosRect *b = &shape->bounds, *r = &shape->rect[0];
  if (shape->count != 1 || b->x != x || b->y != XD_LIVE_Y || b->w != XD_LIVE_W || b->h != XD_LIVE_H ||
      r->x != b->x || r->y != b->y || r->w != b->w || r->h != b->h || count != 1 || !layers[0].texels) return 0;
  const XenosComposeLayer *l = &layers[0].layer;
  return l->kind == XC_COPY && !l->scaled && l->mode == XC_REPLACE && l->fade == 0 && l->left == 0 && l->top == 0 &&
         l->right == XD_LIVE_W && l->bottom == XD_LIVE_H;
}

static int liveCandidate(const XenosDisplay *d, const XenosShape *now) {
  static const uint32_t firstBar[2][2] = {{0x00ff00u, 0x0000ffu}, {0x0000ffu, 0x808080u}};
  const int x = d->liveDeferred ? XD_LIVE_RIGHT_X : XD_LIVE_X;
  if (!xenos_display_live_candidate(now, d->layers, d->layerCount, x)) return 0;
  /* Both windows start red. The first bar distinguishes each scene's two repaints from creation. */
  return !d->livePair || (d->layers[0].texels[0] & 0xffffffu) == firstBar[d->liveNext][d->liveDeferred];
}

static XenosShown decideFlush(XenosDisplay *d, XenosShownWhy *why, const uint32_t **show) {
  XenosShape now;
  int gpu;
  *show = NULL;
  if (!d->drew) { *why = XD_WHY_NO_DRAWING; return XD_SHOWN_NOTHING; }
  if (d->broken) { d->givenUp = 1; *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
  /* The shape must still be the one that was attached. */
  if (!d->hooks.query(d->hooks.context, d->id, &now)) { *why = XD_WHY_QUERY; return XD_SHOWN_NOTHING; }
  if (now.sequence != d->shape.sequence) { *why = XD_WHY_CHANGED; return XD_SHOWN_NOTHING; }
  if (d->compose.reason != XC_OK || d->tooBig) { catchUp(d); if (d->broken) { d->givenUp = 1; *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; } *why = XD_WHY_COMPOSE; *show = d->picture; return XD_SHOWN_SOFTWARE; }
  if (d->layerCount == 0) { *why = XD_WHY_OK; *show = d->picture; return XD_SHOWN_SOFTWARE; }    /* nothing visible was drawn */
  if (d->mode == XD_SHOW && d->liveScanout && liveCandidate(d, &now)) {
    const int live = d->liveScanout(d->hooks.context, d->id, &now, d->layers);
    d->liveDeferred = live == XD_LIVE_MORE;
    /* Return later updates to WindowServer. A move can omit the window border from its GL layers. */
    d->liveFinished = !d->liveDeferred;
    if (live == XD_LIVE_STALE) {
      *why = XD_WHY_CHANGED;
      return XD_SHOWN_NOTHING;
    }
    catchUp(d);
    if (d->broken) { d->givenUp = 1; *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
    *why = XD_WHY_OK;
    *show = d->picture;
    return XD_SHOWN_SOFTWARE;
  }
  gpu = d->hooks.gpu(d->hooks.context, d->layers, d->layerCount, d->before, d->width, d->height, d->gpuPicture);
  if (gpu != XD_GPU_OK) {
    if (gpu != XD_GPU_REFUSED) d->latched = 1;
    catchUp(d);
    if (d->broken) { d->givenUp = 1; *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
    *why = gpu == XD_GPU_REFUSED ? XD_WHY_GPU_REFUSED : XD_WHY_GPU_LOST;
    *show = d->picture;
    return XD_SHOWN_SOFTWARE;
  }
  if (d->cpuBehind) d->counts.gpuOnly++;  /* no CPU picture to compare with: the lazy CPU path left it to the GPU */
  else compare(d);
  if (d->mode == XD_CHECK) { *why = XD_WHY_CHECK; *show = d->picture; return XD_SHOWN_SOFTWARE; }
  *why = XD_WHY_OK;
  *show = d->gpuPicture;
  return XD_SHOWN_GPU;
}

/* XD_DIRECT (B-03): the CPU picture is whole here (the lazy CPU path is for XD_SHOW only) and always goes to Tiger's
   framebuffer. The GPU draws the update's layers into the screen surface; if it cannot (not understood, refused), the CPU
   picture goes there instead as one copy; if that fails too, the surface is given up.
   directLazy (B-03's next form): once XenosGPU has agreed to show the surface without the framebuffer (XD_DIRECT_STALE,
   asked after the first update drawn into a newly attached surface), an update the GPU draws whole has no CPU picture at
   all and leaves the framebuffer behind (stale); an update that needs the CPU picture after all paints it from the
   surface's pixels and uploads it, and writes the framebuffer only while it is not stale. */
static int toFramebuffer(XenosDisplay *d) {
  const XenosScreen *screen;
  if (d->stale) return 1;                /* behind anyway: written back whole when the surface is given up */
  screen = d->hooks.screen(d->hooks.context);
  return screen != NULL && screen->base != NULL && xenos_present(&d->shape, d->picture, d->width, screen) != 0;
}

/* The referee while the framebuffer is stale: the surface inside the bounds against this update's CPU picture (RGB). */
static void lazyCheck(XenosDisplay *d) {
  uint32_t i, n = d->width * d->height, k;
  const XenosScreen *screen = d->hooks.screen(d->hooks.context);
  const XenosRect *b = &d->shape.bounds;
  d->lastCheckDone = 1;
  d->lastCheckPixels = d->lastCheckOver2 = d->lastCheckWorst = 0;
  memset(d->gpuPicture, 0, (size_t)n * 4);
  if (!d->hooks.surfaceRead || d->hooks.surfaceRead(d->hooks.context, b, d->gpuPicture) != XD_GPU_OK) { d->lastCheckDone = -1; return; }
  for (i = 0; i < n; i++) {
    const int32_t x = b->x + (int32_t)(i % d->width), y = b->y + (int32_t)(i / d->width);
    uint32_t worst = 0, r, inside = 0;
    if (x < 0 || y < 0 || (screen && (x >= (int32_t)screen->width || y >= (int32_t)screen->height))) continue;
    for (r = 0; r < d->shape.count && r < XP_MAX_RECTS && !inside; r++) {   /* only what the update may change */
      const XenosRect *q = &d->shape.rect[r];
      inside = x >= q->x && y >= q->y && x < q->x + q->w && y < q->y + q->h;
    }
    if (!inside) continue;
    for (k = 0; k < 24; k += 8) {
      const uint32_t p = d->picture[i] >> k & 255, q = d->gpuPicture[i] >> k & 255, e = p > q ? p - q : q - p;
      if (e > worst) worst = e;
    }
    if (worst == 0) continue;
    d->lastCheckPixels++;
    if (worst > 2) d->lastCheckOver2++;
    if (worst > d->lastCheckWorst) d->lastCheckWorst = worst;
  }
}

/* The surface given up after this update was drawn by the CPU (its picture is whole, or catchUp makes it so): while the
   framebuffer was stale the picture did not go there, so after the write-back it goes on top. */
static void directGiveUp(XenosDisplay *d) {
  const int wasStale = d->stale;
  catchUp(d);
  directDetach(d);
  if (wasStale && !d->stale && !d->broken) toFramebuffer(d);
}

/* directLazy: may the framebuffer fall behind from now on? (XenosGPU: yes, later, or no for this attach) */
static void askStale(XenosDisplay *d, XenosShape *now) {
  const int answer = d->hooks.direct(d->hooks.context, XD_DIRECT_STALE, NULL, 0, now);
  d->staleAgreed = answer == XD_GPU_OK ? 1 : answer == XD_GPU_AGAIN ? 0 : -1;
  if (d->staleAgreed < 0) d->counts.staleRefused++;
  if (answer == XD_GPU_AGAIN) d->counts.staleLater++;
}

static XenosShown decideDirect(XenosDisplay *d, XenosShownWhy *why, const uint32_t **show) {
  XenosShape now;
  XenosDisplayLayer whole;
  int r, gpuOnly;
  *show = NULL;
  if (!d->drew) { *why = XD_WHY_NO_DRAWING; return XD_SHOWN_NOTHING; }
  if (d->broken) { d->givenUp = 1; directDetach(d); *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
  if (!d->hooks.query(d->hooks.context, d->id, &now)) { *why = XD_WHY_QUERY; return XD_SHOWN_NOTHING; }
  if (now.sequence != d->shape.sequence) { *why = XD_WHY_CHANGED; return XD_SHOWN_NOTHING; }
  /* b10: asked again before this update's own work once the surface is up (b09-6: 35 "later" answers, each asked after an
     update, so the agreement came one update late in attaches that lasted about three updates): a yes now spares this
     update's CPU picture. Both pictures are whole up to the last update here, as after the last update's draw. */
  if (d->directLazy && d->deferCpu && d->cpuPaint && d->staleAgreed == 0 && d->surfaceUp && d->cpuBehind &&
      d->compose.reason == XC_OK && !d->tooBig && !d->checkNext) {
    askStale(d, &now);
    d->counts.staleEarly++;
  }
  gpuOnly = d->cpuBehind && d->staleAgreed == 1 && d->compose.reason == XC_OK && !d->tooBig && !d->checkNext;
  if (!gpuOnly) {
    catchUp(d);                          /* directLazy: the CPU picture after all (nothing to do otherwise) */
    if (d->broken) { d->givenUp = 1; directDetach(d); *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
    /* The CPU picture goes to Tiger's framebuffer first, before the GPU draws (B-02, b03): XenosGPU re-presents the
       framebuffer into the surface when the pointer moves, and a re-present the GPU runs after this point then reads the
       new picture, whatever the order of the GPU's work. The flush does not write it again (*show stays NULL). */
    if (!toFramebuffer(d)) { *why = XD_WHY_OK; return XD_SHOWN_NOTHING; }
  }
  if (d->compose.reason == XC_OK && !d->tooBig && d->layerCount == 0) { *why = XD_WHY_OK; return XD_SHOWN_SOFTWARE; }
  if (d->compose.reason == XC_OK && !d->tooBig) {
    r = d->hooks.direct(d->hooks.context, XD_DIRECT_DRAW, d->layers, d->layerCount, &now);
    if (r == XD_GPU_OK) {
      d->counts.direct++;
      d->surfaceUp = 1;
      if (d->checkNext && d->stale) lazyCheck(d);
      if (gpuOnly) { d->counts.directGpuOnly++; d->stale = 1; }
      else if (d->directLazy && d->deferCpu && d->cpuPaint && d->staleAgreed == 0) {
        askStale(d, &now);               /* the surface is attached now: may the framebuffer fall behind from the next update on? */
      }
      *why = XD_WHY_OK;
      return XD_SHOWN_GPU;
    }
    if (r == XD_GPU_LOST) { d->latched = 1; directGiveUp(d); *why = XD_WHY_GPU_LOST; return XD_SHOWN_SOFTWARE; }
    *why = XD_WHY_GPU_REFUSED;
  } else {
    *why = XD_WHY_COMPOSE;
  }
  if (gpuOnly) {                         /* the GPU refused what it was to draw alone: the CPU picture after all */
    catchUp(d);
    if (d->broken) { d->givenUp = 1; directDetach(d); *why = XD_WHY_GAVE_UP; return XD_SHOWN_NOTHING; }
    if (!toFramebuffer(d)) return XD_SHOWN_NOTHING;
  }
  memset(&whole, 0, sizeof whole);
  whole.layer.kind = XC_COPY;
  whole.layer.mode = XC_REPLACE;
  whole.layer.right = d->width;
  whole.layer.bottom = d->height;
  whole.layer.source = XC_SOURCE_ARGB;
  whole.texels = d->picture;
  r = d->hooks.direct(d->hooks.context, XD_DIRECT_DRAW, &whole, 1, &now);
  if (r == XD_GPU_OK) { d->counts.directUploads++; d->surfaceUp = 1; return XD_SHOWN_SOFTWARE; }
  if (r == XD_GPU_LOST) d->latched = 1;
  directGiveUp(d);
  return XD_SHOWN_SOFTWARE;
}

XenosShown xenos_display_flush(XenosDisplay *d, XenosShownWhy *why) {
  const uint32_t *show = NULL;
  const XenosScreen *screen;
  XenosShown shown;
  if (!d->attached) { *why = XD_WHY_NO_DRAWING; return XD_SHOWN_NOTHING; }
  if (d->pending) {                      /* B-05: a drawing never drawn by the CPU path afterwards: the update refused */
    d->pending = 0;
    if (d->compose.reason == XC_OK) { d->compose.reason = d->pendingReason; d->compose.count = 0; }
  }
  shown = d->mode == XD_DIRECT ? decideDirect(d, why, &show) : decideFlush(d, why, &show);
  if (show) {
    screen = d->hooks.screen(d->hooks.context);
    if (screen == NULL || screen->base == NULL || xenos_present(&d->shape, show, d->width, screen) == 0) shown = XD_SHOWN_NOTHING;
  }
  if (d->drew) d->done++;
  d->cpuBehind = 0;
  d->paintedLayers = 0;
  d->counts.shown[shown]++;
  d->counts.why[*why]++;
  d->drew = 0;
  d->attached = 0;
  dropLayers(d);
  return shown;
}
