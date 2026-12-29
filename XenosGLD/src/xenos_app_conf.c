/* xenos_app_conf.c: the pure parts of the app variant's hooks (xenos_gld_app_gpu.h): the configuration and the copy. */
#include <pthread.h>
#include <errno.h>
#include "xenos_gld_app_gpu.h"
#include "xenos_band_tests.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *xenos_app_conf_name(XenosAppConfReason reason) {
  static const char *names[XAC_REASONS] = {"ok", "no file", "an unsafe file", "a wrong line", "no rows line", "program not named",
                                           "depth other than off or shadow"};
  return (unsigned)reason < XAC_REASONS ? names[reason] : "?";
}

static int number(const char *text, uint32_t *out) {
  char *end;
  unsigned long v;
  if (*text < '0' || *text > '9') return 0;
  v = strtoul(text, &end, 10);
  if (*end != 0 || v == 0 || v > 1000000) return 0;
  *out = (uint32_t)v;
  return 1;
}

XenosAppConfReason xenos_app_conf_parse(const char *text, const char *program, XenosAppConf *out) {
  char line[1024];
  int named = 0, rows = 0;
  uint32_t n = 0;
  memset(out, 0, sizeof *out);
  out->enter = 2; out->backoff = 256; out->forgive = 64;
  out->textures = 0; out->nearest = 0; out->zscale = 1; out->homogeneous = 0; out->depthFree = 0; out->fsHoldMs = 0; out->fsHoldMost = 20; out->census = 0; out->record = 0; out->fullScreen = 0; out->presentThread = 0; out->rasterThread = 0; out->queueSame = 0; out->hideWindow = 0; out->beginDraw = 0; out->depthPart = 0; out->sharedStreams = 0; out->acceleratedBit = 0; out->fsFormatBit = 0; out->fsDrop = 0; out->fsDropCap = 0; out->splitWords = 0; out->background = 0; out->mipmaps = 0; out->lodGpu = 0; out->times = 0; out->border = 0; out->rgbShared = 0; out->keepConstants = 0; out->uploadsOnce = 0; out->convertTile = 0; out->copyBlock = 0; out->depthGpu = 0; out->cacheMiB = 0; out->captures = 0; out->margin = 64; out->backgroundLast = 0; out->copiers = 1; out->count = 0; out->submitKernel = 0;
  while (*text) {
    const char *end = strchr(text, '\n');
    size_t len = end ? (size_t)(end - text) : strlen(text);
    char word[32], value[1000], extra[2];
    int got;
    n++;
    if (len >= sizeof line) { out->badLine = n; return XAC_BAD_LINE; }
    memcpy(line, text, len); line[len] = 0;
    text += len + (end ? 1 : 0);
    if (strchr(line, '#')) *strchr(line, '#') = 0;
    got = sscanf(line, "%31s %999s %1s", word, value, extra);
    if (got >= 2 && !strcmp(word, "program") && value[0] == '"') {
      /* r33 (2026-12-14, Quake 3 in "/Applications/Quake 3"): a program path in double quotes may hold spaces; nothing but
         spaces after the closing quote, no quote inside */
      const char *open = strchr(line, '"'), *close = strchr(open + 1, '"');
      size_t k;
      if (close == NULL || (size_t)(close - open - 1) >= sizeof value) { out->badLine = n; return XAC_BAD_LINE; }
      for (k = 1; close[k]; k++) if (close[k] != ' ' && close[k] != '\t' && close[k] != '\r') { out->badLine = n; return XAC_BAD_LINE; }
      memcpy(value, open + 1, (size_t)(close - open - 1)); value[close - open - 1] = 0;
      got = 2;
    }
    if (got <= 0) continue;                                 /* empty */
    if (got != 2) { out->badLine = n; return XAC_BAD_LINE; }
    if (!strcmp(word, "program")) {
      if (value[0] != '/') { out->badLine = n; return XAC_BAD_LINE; }
      named |= program != NULL && !strcmp(value, program);
    } else if (!strcmp(word, "rows")) {
      if (!strcmp(value, "top")) out->rowsTop = 1;
      else if (!strcmp(value, "bottom")) out->rowsTop = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
      rows = 1;
    } else if (!strcmp(word, "depth")) {
      if (!strcmp(value, "shadow")) { out->depthShadow = 1; out->depthGpu = 0; }   /* r20 */
      else if (!strcmp(value, "gpu")) { out->depthShadow = 0; out->depthGpu = 1; }  /* r46 (G-2) */
      else if (!strcmp(value, "off")) out->depthShadow = out->depthGpu = 0;
      else if (!strcmp(value, "part")) out->depthPart = 1;                         /* r49 */
      else if (!strcmp(value, "whole")) out->depthPart = 0;
      else return XAC_DEPTH;
    } else if (!strcmp(word, "accelerated")) {          /* r50e: one candidate bit (0x2, 0x100, 0x2000) or off */
      if (!strcmp(value, "off")) out->acceleratedBit = 0;
      else if (!strcmp(value, "0x2")) out->acceleratedBit = 0x2;
      else if (!strcmp(value, "0x100")) out->acceleratedBit = 0x100;
      else if (!strcmp(value, "0x2000")) out->acceleratedBit = 0x2000;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "fsdrop")) {               /* r53: dropped frames count toward the attach; N: and the words capped at N before it */
      uint32_t cap = 0;
      if (!strcmp(value, "on")) { out->fsDrop = 1; out->fsDropCap = 0; }
      else if (!strcmp(value, "off")) { out->fsDrop = 0; out->fsDropCap = 0; }
      else if (number(value, &cap) && cap >= 1000 && cap <= 15360) { out->fsDrop = 1; out->fsDropCap = cap; }
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "fshold")) {               /* r54 (decision 114): the last picture shown again after N ms without a present */
      uint32_t ms = 0;
      if (!strcmp(value, "off")) out->fsHoldMs = 0;
      else if (number(value, &ms) && ms >= 250 && ms <= 2500) out->fsHoldMs = ms;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "fsholdmax")) {            /* r54: the bound of one hold, in seconds */
      uint32_t t = 0;
      if (number(value, &t) && t >= 1 && t <= 60) out->fsHoldMost = t;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "fsformat")) {             /* r50i: one candidate full-screen bit (0x1 to 0x80000000) or off */
      if (!strcmp(value, "off")) out->fsFormatBit = 0;
      else {
        char *end;
        unsigned long v = (value[0] == '0' && value[1] == 'x') ? strtoul(value + 2, &end, 16) : 0;
        if (!v || *end != 0 || value[2] == 0 || (v & (v - 1)) || v > 0x80000000UL) { out->fsFormatBit = 0; out->badLine = n; return XAC_BAD_LINE; }
        out->fsFormatBit = (uint32_t)v;
      }
    } else if (!strcmp(word, "split")) {                /* r50f: a band over N words split over submissions (off: 0) */
      if (!strcmp(value, "off")) out->splitWords = 0;
      else if (!number(value, &out->splitWords) || out->splitWords < 500) { out->splitWords = 0; out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "streams")) {              /* r50d */
      if (!strcmp(value, "shared")) out->sharedStreams = 1;
      else if (!strcmp(value, "own")) out->sharedStreams = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "enter")) {
      if (!number(value, &out->enter)) { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "backoff")) {
      if (!number(value, &out->backoff)) { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "nearest")) {              /* A1b */
      char *end;
      const long v = strtol(value, &end, 10);
      if (*value == 0 || *end != 0 || v < -65536 || v > 65536) { out->badLine = n; return XAC_BAD_LINE; }
      out->nearest = (int32_t)v;
    } else if (!strcmp(word, "zscale")) {               /* r25: window z in depth-buffer units, divided by N */
      char *end;                                         /* its own parse: number() stops at 1000000 (queue 112 run 2) */
      unsigned long v = 0;
      errno = 0;
      if (*value >= '0' && *value <= '9') v = strtoul(value, &end, 10);
      if (v == 0 || errno == ERANGE || *end != 0 || v > 0xffffffffUL) { out->badLine = n; return XAC_BAD_LINE; }
      out->zscale = (uint32_t)v;
    } else if (!strcmp(word, "census")) {               /* r29 */
      if (!number(value, &out->census)) { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "record")) {               /* r46s */
      if (!number(value, &out->record)) { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "background")) {           /* r36 */
      if (!strcmp(value, "on")) out->background = 1, out->backgroundLast = 0;
      else if (!strcmp(value, "last")) out->background = 1, out->backgroundLast = 1;   /* r46 (G-2) */
      else if (!strcmp(value, "off")) out->background = 0, out->backgroundLast = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "begin")) {                /* r49 */
      if (!strcmp(value, "draw")) out->beginDraw = 1;
      else if (!strcmp(value, "clear")) out->beginDraw = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "hide")) {                 /* r47a */
      if (!strcmp(value, "window")) out->hideWindow = 1;
      else if (!strcmp(value, "none")) out->hideWindow = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "raster")) {               /* r48 */
      if (!strcmp(value, "thread")) out->rasterThread = 1;
      else if (!strcmp(value, "pipeline")) out->rasterThread = 2;
      else if (!strcmp(value, "pair")) out->rasterThread = 3;   /* r48f: two raster threads on alternate frames */   /* r48c: the whole frame on the thread, one frame ahead */
      else if (!strcmp(value, "inline")) out->rasterThread = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "queue")) {                /* r51a */
      if (!strcmp(value, "same")) out->queueSame = 1;
      else if (!strcmp(value, "full")) out->queueSame = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "present")) {              /* r46z */
      if (!strcmp(value, "thread")) out->presentThread = 1;
      else if (!strcmp(value, "inline")) out->presentThread = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "fullscreen")) {           /* r46v */
      uint32_t at = 0;
      if (!strcmp(value, "on")) out->fullScreen = 1;
      else if (!strcmp(value, "off")) out->fullScreen = 0;
      else if (number(value, &at) && at >= 1 && at <= 1000000) out->fullScreen = (int)at;   /* attach at GPU frame N */
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "times")) {                /* r40 */
      if (!strcmp(value, "on")) out->times = 1;
      else if (!strcmp(value, "off")) out->times = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "border")) {               /* r42 */
      if (!strcmp(value, "cpu")) out->border = 0;
      else if (!strcmp(value, "gpu")) out->border = 1;
      else if (!strcmp(value, "gpu-opaque")) out->border = 2;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "constants")) {            /* r45 (decision 48 b) */
      if (!strcmp(value, "send")) out->keepConstants = 0;
      else if (!strcmp(value, "keep")) out->keepConstants = 1;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "uploads")) {              /* r46 (G-2) */
      if (!strcmp(value, "again")) out->uploadsOnce = 0;
      else if (!strcmp(value, "once")) out->uploadsOnce = 1;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "capture")) {              /* r46: a frame whose drawable is written out (up to 4) */
      if (out->captures == 4 || !number(value, &out->capture[out->captures])) { out->badLine = n; return XAC_BAD_LINE; }
      out->captures++;
    } else if (!strcmp(word, "margin")) {               /* r46 (G-2): C's margin per strip, words (2 to 64) */
      if (!number(value, &out->margin) || out->margin < 2 || out->margin > 64) { out->margin = 64; out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "cache")) {                /* r46 (G-2): the texture area kept between frames, MiB (1 to 96) */
      if (!number(value, &out->cacheMiB) || out->cacheMiB > 96) { out->cacheMiB = 0; out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "copy")) {                 /* r46 (G-2) */
      if (!strcmp(value, "pixel")) out->copyBlock = 0;
      else if (!strcmp(value, "block")) out->copyBlock = 1;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "copiers")) {              /* r46k (G-2): threads that copy the picture with `copy block` (1 to 3) */
      if (!number(value, &out->copiers) || out->copiers < 1 || out->copiers > 3) { out->copiers = 1; out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "submit")) {               /* r46p (A2): one submission's words from the kernel, or 4,096 */
      if (!strcmp(value, "kernel")) out->submitKernel = 1;
      else if (!strcmp(value, "fixed")) out->submitKernel = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "count")) {                /* r46n: bands counted to the frame's end, never refused as too long */
      if (!strcmp(value, "on")) out->count = 1;
      else if (!strcmp(value, "off")) out->count = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "convert")) {              /* r46 (G-2) */
      if (!strcmp(value, "texel")) out->convertTile = 0;
      else if (!strcmp(value, "tile")) out->convertTile = 1;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "programs")) {             /* r45 (decision 48 b) */
      if (!strcmp(value, "rgb")) out->rgbShared = 0;
      else if (!strcmp(value, "shared")) out->rgbShared = 1;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "mipmaps")) {              /* r39 */
      if (!strcmp(value, "gpu")) out->mipmaps = 1;
      else if (!strcmp(value, "cpu")) out->mipmaps = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "lod")) {                  /* r46y (decision 61) */
      if (!strcmp(value, "gpu")) out->lodGpu = 1;
      else if (!strcmp(value, "cpu")) out->lodGpu = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "depthfree")) {            /* r53e */
      if (!strcmp(value, "on")) out->depthFree = 1;
      else if (!strcmp(value, "off")) out->depthFree = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "homogeneous")) {          /* r28 */
      if (!strcmp(value, "on")) out->homogeneous = 1;
      else if (!strcmp(value, "off")) out->homogeneous = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "textures")) {             /* A1b */
      if (!strcmp(value, "on")) out->textures = 1;
      else if (!strcmp(value, "off")) out->textures = 0;
      else { out->badLine = n; return XAC_BAD_LINE; }
    } else if (!strcmp(word, "forgive")) {
      if (!number(value, &out->forgive)) { out->badLine = n; return XAC_BAD_LINE; }
    } else {
      out->badLine = n;
      return XAC_BAD_LINE;
    }
  }
  if (!rows) return XAC_NO_ROWS;
  return named ? XAC_OK : XAC_NOT_NAMED;
}

void xenos_app_copy_picture(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                            int rowsTop) {
  uint32_t x, y;
  for (y = 0; y < plan->height; y++) {
    uint32_t *row = (uint32_t *)(void *)(drawable + (size_t)(rowsTop ? y : plan->height - 1 - y) * rowBytes);
    for (x = 0; x < plan->width; x++) row[x] = picture[xenos_band_word(plan, x, y)];
  }
}

/* r46 (conf `copy block`): as xenos_app_copy_picture, each 32 x 32 block read in address order with 8-byte loads into cached
   memory, then placed in the drawable's rows */
static uint16_t where[1024];
static int made;

void xenos_app_copy_blocks_prepare(void) {
  uint32_t x, y;
  if (made) return;
  for (y = 0; y < 32; y++)
    for (x = 0; x < 32; x++) where[y * 32 + x] = (uint16_t)xenos_tile_word(x, y);
  made = 1;
}

void xenos_app_copy_picture_blocks(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                   int rowsTop) {
  xenos_app_copy_blocks_prepare();
  xenos_app_copy_picture_blocks_part(plan, picture, drawable, rowBytes, rowsTop, 0, 1);
}

/* r46k: the block rows part, part + parts, part + 2 parts, ... (rows of 32 blocks); xenos_app_copy_blocks_prepare first */
void xenos_app_copy_picture_blocks_part(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                        int rowsTop, uint32_t part, uint32_t parts) {
  union { double d[512]; uint32_t w[1024]; } block;
  uint32_t bx, by, x, y, i;
  for (by = part * 32; by < plan->height; by += parts * 32)
    for (bx = 0; bx < plan->width; bx += 32) {
      const volatile double *from = (const volatile double *)(picture + ((by / 32) * (plan->destPitch / 32) + bx / 32) * 1024);
      const uint32_t w = plan->width - bx < 32 ? plan->width - bx : 32, h = plan->height - by < 32 ? plan->height - by : 32;
      for (i = 0; i < 512; i++) block.d[i] = from[i];
      for (y = 0; y < h; y++) {
        const uint32_t at = by + y;
        uint32_t *row = (uint32_t *)(void *)(drawable + (size_t)(rowsTop ? at : plan->height - 1 - at) * rowBytes) + bx;
        const uint16_t *map = where + y * 32;
        for (x = 0; x < w; x++) row[x] = block.w[map[x]];
      }
    }
}

/* r46k (conf `copiers N`): copy threads, started once; each copy is shared by block rows between the calling thread (part 0)
   and them (parts 1 to N - 1), all done before xenos_app_copy_picture_shared returns. A job is a new generation; each thread
   copies its part and counts itself finished. */
static pthread_mutex_t copyLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t copyGo = PTHREAD_COND_INITIALIZER, copyDone = PTHREAD_COND_INITIALIZER;
static uint32_t copyThreads, copyStarted, copyGeneration, copyFinished, copyStart[3];
static struct {
  XenosBands plan;
  const volatile uint32_t *picture;
  uint8_t *drawable;
  uint32_t rowBytes, parts;
  int rowsTop;
} copyJob;

static void *copier(void *arg) {
  const uint32_t part = (uint32_t)(uintptr_t)arg;
  uint32_t seen;
  pthread_mutex_lock(&copyLock);
  seen = copyStart[part];                  /* the generation when it was started: only later jobs are its */
  for (;;) {
    while (copyGeneration == seen) pthread_cond_wait(&copyGo, &copyLock);
    seen = copyGeneration;
    {
      const XenosBands plan = copyJob.plan;
      const volatile uint32_t *from = copyJob.picture;
      uint8_t *to = copyJob.drawable;
      const uint32_t rowBytes = copyJob.rowBytes, parts = copyJob.parts;
      const int rowsTop = copyJob.rowsTop;
      pthread_mutex_unlock(&copyLock);
      if (part < parts) xenos_app_copy_picture_blocks_part(&plan, from, to, rowBytes, rowsTop, part, parts);
      pthread_mutex_lock(&copyLock);
    }
    copyFinished++;
    pthread_cond_signal(&copyDone);
  }
  return NULL;
}

uint32_t xenos_app_copiers_start(uint32_t copiers) {
  uint32_t k;
  if (copyStarted) return copyThreads + 1;
  copyStarted = 1;
  xenos_app_copy_blocks_prepare();
  pthread_mutex_lock(&copyLock);
  for (k = 1; k < copiers && k < 3; k++) {
    pthread_t thread;
    copyStart[k] = copyGeneration;
    if (pthread_create(&thread, NULL, copier, (void *)(uintptr_t)k) != 0) break;
    pthread_detach(thread);
    copyThreads++;
  }
  pthread_mutex_unlock(&copyLock);
  return copyThreads + 1;
}

void xenos_app_copy_picture_shared(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                   int rowsTop) {
  if (copyThreads == 0) { xenos_app_copy_picture_blocks(plan, picture, drawable, rowBytes, rowsTop); return; }
  pthread_mutex_lock(&copyLock);
  copyJob.plan = *plan; copyJob.picture = picture; copyJob.drawable = drawable; copyJob.rowBytes = rowBytes; copyJob.rowsTop = rowsTop;
  copyJob.parts = copyThreads + 1;
  copyFinished = 0;
  copyGeneration++;
  pthread_cond_broadcast(&copyGo);
  pthread_mutex_unlock(&copyLock);
  xenos_app_copy_picture_blocks_part(plan, picture, drawable, rowBytes, rowsTop, 0, copyThreads + 1);
  pthread_mutex_lock(&copyLock);
  while (copyFinished < copyThreads) pthread_cond_wait(&copyDone, &copyLock);
  pthread_mutex_unlock(&copyLock);
}

int xenos_app_picture_matches(const XenosBands *plan, const volatile uint32_t *picture, const uint8_t *drawable, uint32_t rowBytes,
                              int rowsTop, uint32_t samples) {
  uint32_t k, seed = 0x9E3779B9u;
  for (k = 0; k < samples; k++) {
    uint32_t x, y;
    const uint32_t *row;
    if (k < 4) {                                         /* the four corners first */
      x = k & 1 ? plan->width - 1 : 0;
      y = k & 2 ? plan->height - 1 : 0;
    } else {
      seed = seed * 1664525u + 1013904223u; x = (seed >> 8) % plan->width;
      seed = seed * 1664525u + 1013904223u; y = (seed >> 8) % plan->height;
    }
    row = (const uint32_t *)(const void *)(drawable + (size_t)(rowsTop ? y : plan->height - 1 - y) * rowBytes);
    if (row[x] != picture[xenos_band_word(plan, x, y)]) return 0;
  }
  return 1;
}

/* r50k: see xenos_gld_app_gpu.h */
int xenos_app_fs_drawable(uint32_t width, uint32_t height, uint32_t rowBytes, uint32_t bitsPerPixel, uint32_t address,
                          uint32_t out[4]) {
  if (bitsPerPixel != 32 || width == 0 || height == 0 || width > 2048 || height > 2048 || address == 0 ||
      rowBytes < width * 4 || (address & 3) || (rowBytes & 3)) return 0;
  out[0] = width; out[1] = height; out[2] = rowBytes; out[3] = address;
  return 1;
}
