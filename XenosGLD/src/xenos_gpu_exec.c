/*
 * xenos_gpu_exec.c: see xenos_gpu_exec.h. As xenos_gld_check.c does it (GPU plan step 4.3, g1d), but for other sizes.
 */
#include "xenos_gpu_exec.h"
#include "xenos_compose_op.h"
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"
#include "xenos_2d.h"
#include "xenos_client.h"
#include "xenos_tile_read.h"
#include "xenos_texture_cache.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

enum { kArena = 24 << 20, kCommands = 0x10000, kReadback = 9 << 20 };   /* kReadback: a tiled 1920 x 1088 picture */
static XenosClient client;
static XenosBuffer arena;
static XenosBuffer readback;            /* h6: the cached-readback target (read-only for us), if XenosGPU gives it */
static int readbackState;               /* 0 not tried, 1 ours, 2 refused: the uncached path as before */
int xenos_gpu_exec_cached;              /* 1 if the last xenos_gpu_exec read back through the cached target */
static int state;                       /* 0 not tried, 1 open, 2 unusable */
static int scanoutLeased;
double xenos_gpu_exec_seconds[3];

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec * 1e-6;
}

static int openOnce(void) {
  if (state == 0) {
    state = 2;
    if (xenos_open(&client) == KERN_SUCCESS) {
      if (xenos_alloc(&client, kArena, &arena) == KERN_SUCCESS) {
        state = 1;
        /* h6: XenosGPU gives it only with its opt-in key (h5); refused, everything stays as before */
        readbackState = xenos_alloc_readback(&client, kReadback, 1, &readback) == KERN_SUCCESS ? 1 : 2;
      } else {
        xenos_close(&client);
      }
    }
    xenos_2d_allow_fade = 1;
  }
  return state == 1;
}

/* B-06, first form (2026-12-04, work-ahead): the direct path's copies come from GPU copies kept between updates
   (xenos_texture_cache.h), each a heap allocation of this client; off unless xenos_gpu_exec_screen_cache turns it on. */
static XenosTextureCache texCache;
static int texCacheOn;
static int cacheAlloc(void *context, uint32_t bytes, XtcStorage *out) {
  XenosBuffer *b = malloc(sizeof *b);
  (void)context;
  if (!b) return 0;
  if (xenos_alloc(&client, bytes, b) != KERN_SUCCESS) { free(b); return 0; }
  out->gpu = b->gpu;
  out->cpu = b->cpu;
  out->bytes = bytes;
  out->handle = b;
  return 1;
}
static int cacheRelease(void *context, XtcStorage *storage) {
  XenosBuffer *b = storage->handle;
  const kern_return_t kr = xenos_free(&client, b);
  (void)context;
  free(b);
  return kr == KERN_SUCCESS;
}

static int stageTimeOn;   /* "stagetime": staging's parts per update into xenos_gpu_exec_pace (xenos_gpu_exec.h) */
void xenos_gpu_exec_screen_cache(int on, uint32_t budgetBytes) {
  static const XtcHooks hooks = {cacheAlloc, cacheRelease, NULL, NULL};
  if (texCacheOn) xtc_drop_all(&texCache);
  texCacheOn = on != 0;
  if (texCacheOn) xtc_init(&texCache, &hooks, budgetBytes);
  if (texCacheOn) texCache.hooks.clock = stageTimeOn ? now : NULL;
}
void xenos_gpu_exec_stagetime(int on) {
  stageTimeOn = on != 0;
  if (texCacheOn) texCache.hooks.clock = stageTimeOn ? now : NULL;
  xenos_alloc_clock = stageTimeOn ? now : NULL;
}
void xenos_gpu_exec_reuse(int on) {
  if (texCacheOn) xtc_set_reuse(&texCache, on);
}
const XtcCounts *xenos_gpu_exec_cache_counts(void) {
  if (!texCacheOn) return NULL;
  texCache.counts.allocCallSeconds = xenos_alloc_split[0];
  texCache.counts.allocMapSeconds = xenos_alloc_split[1];
  return &texCache.counts;
}

/* Route 3's log (see xenos_gpu_exec.h): the last revision per copy source, by the cache's key words; 512 sources, the oldest
   replaced. Logging only: nothing staged or drawn depends on it. */
enum { TEXLOG_SOURCES = 512 };
typedef struct { uint32_t key[11], revision, used, hash[2]; } TexLogSource;   /* r22: hash of the texels at the last use */
static int texLogOn;
static XenosTexLogCounts texLog;
static TexLogSource texLogSource[TEXLOG_SOURCES];
static uint32_t texLogClock;
enum { TEXLOG_SEEN = 1024 };
static uint32_t texLogSeen[TEXLOG_SEEN][5], texLogSeenCount, texLogSeenNext;
void xenos_gpu_exec_texlog(int on) {
  texLogOn = on != 0;
  memset(&texLog, 0, sizeof texLog);
  memset(texLogSource, 0, sizeof texLogSource);
  texLogClock = 0;
  texLogSeenCount = texLogSeenNext = 0;     /* r15: "seen before" means in this log */
}
const XenosTexLogCounts *xenos_gpu_exec_texlog_counts(void) { return texLogOn ? &texLog : NULL; }
/* r14: a miss, by what it staged (XenosTexLogCounts) */
static void texLogMiss(const uint32_t key[11], int fromPicture, uint32_t bytes) {
  uint32_t i, k;
  if (fromPicture) { texLog.missPicture++; texLog.missPictureBytes += bytes; return; }
  for (i = 0; i < XTC_MAX_ENTRIES; i++) {
    const XtcEntry *e = &texCache.entry[i];
    int part = 0;
    if (!e->used || e->key.word[0] != key[0] || e->key.word[1] != key[1] || e->key.word[2] != key[2] || e->key.word[9] != key[9] ||
        e->key.word[10] != key[10])
      continue;
    for (k = 3; k <= 8; k++) part |= e->key.word[k] != key[k];
    if (part) { texLog.missHeld++; texLog.missHeldBytes += bytes; return; }
  }
  texLog.missOther++;
  texLog.missOtherBytes += bytes;
  /* r15: "other" split: a texture (name, picture, row, format, type) seen before in this log (all its entries gone since:
     evicted or replaced), or never */
  {
    for (i = 0; i < texLogSeenCount; i++)
      if (texLogSeen[i][0] == key[0] && texLogSeen[i][1] == key[1] && texLogSeen[i][2] == key[2] && texLogSeen[i][3] == key[9] && texLogSeen[i][4] == key[10]) {
        texLog.missOtherSeen++; texLog.missOtherSeenBytes += bytes; return;
      }
    texLogSeen[texLogSeenNext][0] = key[0]; texLogSeen[texLogSeenNext][1] = key[1]; texLogSeen[texLogSeenNext][2] = key[2]; texLogSeen[texLogSeenNext][3] = key[9]; texLogSeen[texLogSeenNext][4] = key[10];
    texLogSeenNext = (texLogSeenNext + 1) % TEXLOG_SEEN;
    if (texLogSeenCount < TEXLOG_SEEN) texLogSeenCount++;
  }
}

static void texLogUse(const uint32_t key[11], uint32_t revision, uint32_t bandsWrittenBefore, uint32_t bandsKeptBefore, uint32_t bytes,
                      const uint32_t *texels, uint32_t width, uint32_t height) {
  TexLogSource *found = NULL, *oldest = &texLogSource[0];
  const uint32_t written = texCache.counts.bandsWritten - bandsWrittenBefore, kept = texCache.counts.bandsKept - bandsKeptBefore;
  uint32_t i, hash[2];
  if (written == 0 && kept == 0) return;      /* not staged through the cache (refused) */
  xtc_hash_band(texels, width, height, hash);   /* r22: the whole source's texels, as the cache read them */
  texLog.uses++;
  texLogClock++;
  for (i = 0; i < TEXLOG_SOURCES && !found; i++) {
    if (texLogSource[i].used && memcmp(texLogSource[i].key, key, sizeof texLogSource[i].key) == 0) found = &texLogSource[i];
    else if (texLogSource[i].used < oldest->used) oldest = &texLogSource[i];
  }
  if (!found) {
    texLog.first++;
    memcpy(oldest->key, key, sizeof oldest->key);
    oldest->revision = revision;
    oldest->used = texLogClock;
    oldest->hash[0] = hash[0]; oldest->hash[1] = hash[1];
    return;
  }
  {   /* r22 */
    const int same = found->revision == revision, changed = found->hash[0] != hash[0] || found->hash[1] != hash[1];
    if (changed && same) {
      texLog.hashChangedSame++;
      texLog.hashLastName = key[0]; texLog.hashLastPicture = key[1]; texLog.hashLastRevision = revision;
    } else if (changed) texLog.hashChangedNew++;
    else if (same) texLog.hashKeptSame++;
    else texLog.hashKeptNew++;
    found->hash[0] = hash[0]; found->hash[1] = hash[1];
  }
  if (written && found->revision == revision) {
    texLog.changedSame++;
    texLog.lastName = key[0]; texLog.lastPicture = key[1]; texLog.lastRevision = revision; texLog.lastWas = found->revision;
    texLog.lastBands = written;
  } else if (written) texLog.changedNew++;
  else if (found->revision == revision) { texLog.keptSame++; texLog.keptSameBytes += bytes; }
  else texLog.keptNew++;
  found->revision = revision;
  found->used = texLogClock;
}

static XenosBuffer screenBuf, standInBuf;     /* E-03 / B-03: the kept composite surface, and the present's stand-in */
/* b14 (b13's dock-burst: with every upload first, a Dock update still took 45 ms from the wait to its fence): the private
   surface. An update of the attached screen surface is drawn into this one first (its rectangles copied in from the screen,
   then its layers), and after the paced wait only one copy per rectangle goes to the screen: the update reaches what is shown
   whole. Off by default (xenos_gpu_exec_screen_private). Same size and byte order as the screen surface. */
static XenosBuffer privateBuf;
static Xenos2DSurface privateSurface;
static int screenPrivate, privateOpen;
static Xenos2DSurface screenSurface, standInSurface;
static int screenOpen, standInOpen;
static int screenKernel;                      /* B-03: screenSurface is XenosGPU's screen surface (B-01), attached */

void xenos_gpu_exec_end(void) {
  if (state == 1) {
    if (texCacheOn) xtc_drop_all(&texCache);
    texCacheOn = 0;
    if (privateOpen) { xenos_free(&client, &privateBuf); privateOpen = 0; }
    if (screenKernel) xenos_screen(&client, kXenosGPUScreenDetach, 0, NULL);
    if (standInOpen) xenos_free(&client, &standInBuf);
    if (screenOpen && !screenKernel) xenos_free(&client, &screenBuf);
    if (readbackState == 1) xenos_free(&client, &readback);
    xenos_free(&client, &arena);
    xenos_close(&client);
  }
  readbackState = 0;
  scanoutLeased = 0;
  screenOpen = standInOpen = screenKernel = privateOpen = 0;
  state = 2;
}

/* Submitting (A, after h8b-2): an update's chunks are recorded one after another into the command area and submitted in
   batches of at most 4,096 words, without waiting between them; the GPU runs batches in order. Only the end waits (finish),
   and a full vertex scratch (64 chunks of 1 KiB, each read by the GPU later) or command area. Before, every chunk was
   submitted and waited for on its own: the Dock's 40-layer updates took 85 to 94 ms that way (h8b-2). XenosGPU copies the
   words of a submission at once, so the command area can be reused after it; the scratch cannot until the GPU is done. */
enum { kBatchWords = 4096 };
static uint32_t slotsUsed, cmdAt, batchFrom, pending;     /* scratch slots taken; command words: next, first not submitted; fence */
static uint32_t batches;                                   /* submissions, for the tests */
static int screenPaced;                                    /* B-09: xenos_gpu_exec_screen_pace */
static int screenLazy;                                     /* b06: xenos_gpu_exec_screen_lazy */

static void batchReset(void) { slotsUsed = cmdAt = batchFrom = pending = 0; }

/* A refusal halfway: what is recorded but not submitted is dropped; what is submitted may still be running, so it is waited
   for before the arena and the scratch are used again. */
static int refuse(void) {
  uint32_t completed = 0, elapsed = 0;
  if (pending) xenos_wait(&client, pending, 1000, &completed, &elapsed);
  batchReset();
  return XD_GPU_REFUSED;
}

/* B-09, simplest form (b05): an armed wait goes before the update's first batch (xenos_gpu_exec_screen_pace). */
static uint32_t paceSpan;
static double paceReturned;
XenosPaceReport xenos_gpu_exec_pace;

static int submitBatch(uint32_t what) {
  uint32_t sequence = 0, reason = 0, word = 0;
  kern_return_t kr;
  double t0;
  if (cmdAt == batchFrom) return XD_GPU_OK;
  if (paceSpan) {
    uint32_t line = 0;
    t0 = now();
    xenos_gpu_exec_pace.result = (int)xenos_screen(&client, kXenosGPUScreenWait, paceSpan, &line);
    paceReturned = now();
    xenos_gpu_exec_pace.waitUS = (uint32_t)((paceReturned - t0) * 1e6);
    xenos_gpu_exec_pace.line = line & kXenosGPUWaitLineMask;
    xenos_gpu_exec_pace.notShown = (line & kXenosGPUWaitNotShown) != 0;
    xenos_gpu_exec_pace.still = (line & kXenosGPUWaitStill) != 0;
    xenos_gpu_exec_pace.window = XENOS_GPU_WAIT_WINDOW(1080u, paceSpan >> 16, paceSpan & 0xffffu);
    xenos_gpu_exec_pace.waited = 1;
    paceSpan = 0;
  } else if (xenos_gpu_exec_pace.waited) {
    xenos_gpu_exec_pace.laterBatches++;
  }
  t0 = now();
  kr = xenos_submit(&client, &arena, batchFrom * 4, cmdAt - batchFrom, &sequence, &reason, &word);
  xenos_gpu_exec_seconds[1] += now() - t0;
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: layer %u refused: 0x%08x (reason %u)\n", (unsigned)what, kr, (unsigned)reason);
    batchReset();
    return kr == kIOReturnBadArgument ? XD_GPU_REFUSED : XD_GPU_LOST;
  }
  batches++;
  pending = sequence;
  batchFrom = cmdAt;
  return XD_GPU_OK;
}

/* Everything submitted, then one wait for the last fence. Afterwards the scratch and the command area are free again. */
static int finish(uint32_t *lastFence) {
  uint32_t completed = 0, elapsed = 0;
  kern_return_t kr;
  double t0;
  int result = submitBatch(0xfffffffeu);
  if (result != XD_GPU_OK) return result;
  if (pending) {
    t0 = now();
    kr = xenos_wait(&client, pending, 1000, &completed, &elapsed);
    xenos_gpu_exec_seconds[1] += now() - t0;
    if (kr != KERN_SUCCESS) {
      fprintf(stderr, "gpu: fence %u: 0x%08x\n", (unsigned)pending, kr);
      batchReset();
      if (texCacheOn) xtc_pool_drop(&texCache);   /* "reuse": nothing reused after a failed wait */
      return XD_GPU_LOST;
    }
    *lastFence = pending;
  }
  if (texCacheOn) xtc_completed(&texCache);      /* everything submitted so far has completed */
  batchReset();
  return XD_GPU_OK;
}

/* One 2D operation, chunk by chunk, recorded into the batch (`what` names it in messages). */
static int submitOp(const Xenos2DOp *op, uint32_t what, uint32_t *lastFence) {
  uint32_t chunk, chunks = xenos_2d_chunks(op);
  Xenos2DScratch scratch;
  if (chunks == 0 || chunks > XENOS_2D_MAX_CHUNKS) return refuse();
  if (slotsUsed + chunks > XENOS_2D_MAX_CHUNKS) {     /* the scratch is full: wait until the GPU has read it */
    const int r = finish(lastFence);
    if (r != XD_GPU_OK) return r;
  }
  /* chunk c of this operation uses scratch slot slotsUsed + c */
  scratch.gpu = arena.gpu + kCommands + slotsUsed * XENOS_2D_SCRATCH_CHUNK;
  scratch.cpu = arena.cpu + (kCommands + slotsUsed * XENOS_2D_SCRATCH_CHUNK) / 4;
  for (chunk = 0; chunk < chunks; chunk++) {
    XenosCmd cmd;
    if (cmdAt + kBatchWords > kCommands / 4) {        /* no room for a whole chunk: submit what is there, start at 0 */
      const int r = submitBatch(what);
      if (r != XD_GPU_OK) return r;
      cmdAt = batchFrom = 0;
    }
    xenos_cmd_init(&cmd, (uint32_t *)arena.cpu + cmdAt, kBatchWords);
    if (!xenos_2d_record(&cmd, op, chunk, &scratch) || cmd.overflow || cmd.count > kBatchWords) return refuse();
    if (cmdAt + cmd.count - batchFrom > kBatchWords) { /* this chunk would make the batch too long: submit the ones before */
      const int r = submitBatch(what);
      if (r != XD_GPU_OK) return r;
    }
    cmdAt += cmd.count;
  }
  slotsUsed += chunks;
  return XD_GPU_OK;
}

static int drawLayers(const XenosDisplayLayer *layers, uint32_t count, const Xenos2DSurface *target, uint32_t used,
                       uint32_t originX, uint32_t originY, uint32_t *lastFence) {
  Xenos2DOp op;
  uint32_t i, y;
  double t0;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    xenos_compose_op(l, &op);
    op.dst = *target;
    op.rect.left += originX; op.rect.top += originY;
    op.rect.right += originX; op.rect.bottom += originY;
    op.warpLeft = (int32_t)originX; op.warpTop = (int32_t)originY;      /* r12 */
    if (l->kind == XC_COPY) {
      uint32_t w, h, pitch, bytes;
      volatile uint32_t *to = arena.cpu + used / 4;
      xenos_compose_source_size(l, &w, &h);              /* C2: a stretched copy stages its source region */
      pitch = (w + 63) & ~63u;
      bytes = (pitch * 4 * h + 4095) & ~4095u;
      if (used + bytes > kArena || !xenos_2d_linear_init(&op.src, arena.gpu + used, w, h, pitch, XENOS_2D_ARGB)) return refuse();
      t0 = now();
      for (y = 0; y < h; y++) xtc_copy_row(to + y * pitch, layers[i].texels + y * w, w);
      xenos_gpu_exec_seconds[0] += now() - t0;
      used += bytes;
    }
    {
      const int r = submitOp(&op, i, lastFence);
      if (r != XD_GPU_OK) return r;
    }
  }
  return finish(lastFence);              /* everything drawn when this returns, as before */
}

/* B-03: as drawLayers, but every layer at (originX, originY) on the screen and only inside the clip rectangles (screen
   coordinates, disjoint, inside the target): a copy's texels are staged once and drawn once per rectangle.
   b12 (the Dock seen half drawn, b11-6): two passes. First every copy source the update needs is staged (texture cache or
   arena), with nothing submitted; then the operations are recorded and their batches submitted one after another. So the
   paced wait (submitBatch) comes after all the CPU's copying, and the shown surface gets the update in one burst of batches
   instead of batches with uploads between them (b11-6: Dock updates 35 to 126 ms). Same memory and cache use as before:
   the arena's staging grew over the whole update already, and copies used in this update are not evicted (xtc). */
static Xenos2DSurface stagedSrc[XC_MAX_LAYERS];
static unsigned char stagedWhole[XC_MAX_LAYERS];   /* r15: staged from the whole texture (xenos_compose_op_whole) */
static int clipCopies(const Xenos2DSurface *from, const Xenos2DSurface *to, const XenosRect *clips, uint32_t clipCount,
                      uint32_t *lastFence) {
  Xenos2DOp op;
  uint32_t c;
  for (c = 0; c < clipCount; c++) {
    int r;
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY; op.mode = XENOS_2D_REPLACE;
    op.dst = *to; op.src = *from;
    op.rect.left = (uint32_t)clips[c].x; op.rect.top = (uint32_t)clips[c].y;
    op.rect.right = op.rect.left + (uint32_t)clips[c].w; op.rect.bottom = op.rect.top + (uint32_t)clips[c].h;
    op.srcX = op.rect.left; op.srcY = op.rect.top;
    r = submitOp(&op, 0xfffffffdu, lastFence);
    if (r != XD_GPU_OK) return r;
  }
  return XD_GPU_OK;
}

/* shown: NULL as before; else the private surface's way (b14): target is the private surface, shown the screen surface. */
static int drawLayersClipped(const XenosDisplayLayer *layers, uint32_t count, const Xenos2DSurface *target, uint32_t used,
                             int32_t originX, int32_t originY, const XenosRect *clips, uint32_t clipCount, uint32_t *lastFence,
                             const Xenos2DSurface *shown) {
  Xenos2DOp op;
  uint32_t i, c, y, span = 0;
  double t0, stageStart = now(), arenaSeconds = 0;
  const XtcCounts partsBefore = texCache.counts;
  if (count > xenos_compose_max_layers || count > XC_MAX_LAYERS) return refuse();
  for (i = 0; i < count; i++) {                     /* pass 1: stage */
    const XenosComposeLayer *l = &layers[i].layer;
    Xenos2DSurface *src = &stagedSrc[i];
    int needed = 0, staged = 0;
    /* r15: the whole texture's texels if the display took them (whole-texture keys on), once per copy in the update */
    const int whole = xenos_compose_whole_textures && layers[i].whole != NULL;
    const uint32_t *texels = whole ? layers[i].whole : layers[i].texels;
    memset(src, 0, sizeof *src);
    stagedWhole[i] = 0;
    if (l->kind != XC_COPY) continue;
    for (c = 0; c < clipCount && !needed; c++)
      needed = xenos_compose_op_clipped(l, originX, originY, clips[c].x, clips[c].y, clips[c].x + clips[c].w,
                                        clips[c].y + clips[c].h, &op);
    if (!needed) continue;
    if (whole) {
      uint32_t j;
      for (j = 0; j < i; j++)
        if (stagedWhole[j] && layers[j].whole == layers[i].whole) break;
      if (j < i) { *src = stagedSrc[j]; stagedWhole[i] = 1; continue; }
    }
    if (texCacheOn) {
      uint32_t w, h, gpu = 0, pitch = 0;
      XtcKey key;
      memset(&key, 0, sizeof key);
      key.word[0] = l->texture.name; key.word[1] = l->texture.picture; key.word[2] = l->texture.row;
      key.word[3] = l->srcX; key.word[4] = l->srcY; key.word[5] = (uint32_t)l->source; key.word[6] = (uint32_t)l->scaled;
      key.word[7] = l->srcW; key.word[8] = l->srcH; key.word[9] = l->texture.format; key.word[10] = l->texture.type;
      xenos_compose_source_size(l, &w, &h);
      if (whole) {                    /* r15: one key per texture and copy in the update; no part in it */
        w = l->texture.width; h = l->texture.height;
        key.word[3] = 0xfffff000u | layers[i].wholeGen; key.word[4] = 0xffffffffu; key.word[6] = 0;
        key.word[7] = w; key.word[8] = h;
      }
      {
        const uint32_t writtenBefore = texCache.counts.bandsWritten, keptBefore = texCache.counts.bandsKept, missesBefore = texCache.counts.misses;
        t0 = now();
        if (xtc_use(&texCache, &key, texels, w, h, &gpu, &pitch) && xenos_2d_linear_init(src, gpu, w, h, pitch, XENOS_2D_ARGB))
          staged = 1;
        xenos_gpu_exec_seconds[0] += now() - t0;
        if (texLogOn && !l->fromPicture) texLogUse(key.word, l->texture.revision, writtenBefore, keptBefore, w * h * 4, texels, w, h);
        if (texLogOn && texCache.counts.misses != missesBefore) texLogMiss(key.word, l->fromPicture, w * h * 4);
      }
    }
    if (!staged) {
      uint32_t w, h, pitch, bytes;
      volatile uint32_t *to = arena.cpu + used / 4;
      xenos_compose_source_size(l, &w, &h);
      if (whole) { w = l->texture.width; h = l->texture.height; }
      pitch = (w + 63) & ~63u;
      bytes = (pitch * 4 * h + 4095) & ~4095u;
      if (used + bytes > kArena || !xenos_2d_linear_init(src, arena.gpu + used, w, h, pitch, XENOS_2D_ARGB)) return refuse();
      t0 = now();
      for (y = 0; y < h; y++) xtc_copy_row(to + y * pitch, texels + y * w, w);
      arenaSeconds += now() - t0;
      xenos_gpu_exec_seconds[0] += now() - t0;
      used += bytes;
    }
    stagedWhole[i] = (unsigned char)whole;
  }
  xenos_gpu_exec_pace.stagedUS = (uint32_t)((now() - stageStart) * 1e6);
  if (stageTimeOn) {
    const XtcCounts *a = &texCache.counts;
    xenos_gpu_exec_pace.hashUS = (uint32_t)((a->hashSeconds - partsBefore.hashSeconds) * 1e6);
    xenos_gpu_exec_pace.writeUS = (uint32_t)((a->writeSeconds - partsBefore.writeSeconds) * 1e6);
    xenos_gpu_exec_pace.allocUS = (uint32_t)((a->allocSeconds - partsBefore.allocSeconds) * 1e6);
    xenos_gpu_exec_pace.releaseUS = (uint32_t)((a->releaseSeconds - partsBefore.releaseSeconds) * 1e6);
    xenos_gpu_exec_pace.arenaUS = (uint32_t)(arenaSeconds * 1e6);
    xenos_gpu_exec_pace.timed = 1;
  }
  xenos_gpu_exec_pace.batches = batches;
  if (shown) {                                      /* b14: the screen's rectangles into the private surface, no wait yet */
    int r;
    span = paceSpan;
    paceSpan = 0;
    r = clipCopies(shown, target, clips, clipCount, lastFence);
    if (r != XD_GPU_OK) return r;
  }
  for (i = 0; i < count; i++) {                     /* pass 2: record and submit */
    const XenosComposeLayer *l = &layers[i].layer;
    for (c = 0; c < clipCount; c++) {
      if (!xenos_compose_op_clipped(l, originX, originY, clips[c].x, clips[c].y, clips[c].x + clips[c].w,
                                    clips[c].y + clips[c].h, &op)) continue;
      if (op.rect.right > target->width || op.rect.bottom > target->height) return refuse();
      op.dst = *target;
      if (l->kind == XC_COPY) {
        op.src = stagedSrc[i];
        if (stagedWhole[i]) xenos_compose_op_whole(l, &op);
      }
      {
        const int r = submitOp(&op, i, lastFence);
        if (r != XD_GPU_OK) return r;
      }
    }
  }
  if (shown) {                                      /* b14: drawn in private; then the paced wait and one copy per rectangle */
    int r = finish(lastFence);
    if (r != XD_GPU_OK) return r;
    xenos_gpu_exec_pace.privateUS = (uint32_t)((now() - stageStart) * 1e6) - xenos_gpu_exec_pace.stagedUS;
    paceSpan = span;
    r = clipCopies(target, shown, clips, clipCount, lastFence);
    if (r != XD_GPU_OK) return r;
  }
  {
    const int r = finish(lastFence);
    xenos_gpu_exec_pace.batches = batches - xenos_gpu_exec_pace.batches;
    return r;
  }
}

/* The cache lines of the cached target, flushed before reading: the GPU writes past the CPU's cache, and a line that is
   still there would give old pixels. The target is read-only for us, so nothing dirty is written back. (G4b.) */
static void invalidate(const volatile uint32_t *buffer, uint32_t bytes) {
#if defined(__ppc__) || defined(__POWERPC__)
  const volatile uint8_t *base = (const volatile uint8_t *)buffer;
  uint32_t offset;
  __asm__ volatile("sync" ::: "memory");
  for (offset = 0; offset < bytes; offset += 32) __asm__ volatile("dcbf 0,%0" :: "r"(base + offset) : "memory");
  __asm__ volatile("sync" ::: "memory");
#else
  (void)buffer; (void)bytes;
#endif
}

/* h6: before goes in as plain rows (linear staging in the arena), the GPU copies it into the cached tiled target, draws the
   layers there, and we read the target back in the GPU's own order after flushing its lines. */
static int execCached(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                      uint32_t *out) {
  Xenos2DSurface target, staging;
  Xenos2DOp op;
  const uint32_t base = kCommands + XENOS_2D_SCRATCH, pitch = (width + 63) & ~63u, stagingBytes = (pitch * 4 * height + 4095) & ~4095u;
  uint32_t targetBytes, x, y, fence = 0;
  volatile uint32_t *to;
  double t0 = now();
  int result;
  targetBytes = xenos_2d_surface_init(&target, readback.gpu, width, height);
  if (targetBytes == 0 || targetBytes > kReadback || base + stagingBytes > kArena ||
      !xenos_2d_linear_init(&staging, arena.gpu + base, width, height, pitch, XENOS_2D_ARGB)) return XD_GPU_REFUSED;
  to = arena.cpu + base / 4;
  for (y = 0; y < height; y++, to += pitch)
    for (x = 0; x < width; x++) to[x] = before[y * width + x];
  xenos_gpu_exec_seconds[0] += now() - t0;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.dst = target;
  op.src = staging;
  op.rect.right = width;
  op.rect.bottom = height;
  result = submitOp(&op, 0xffffffffu, &fence);
  if (result != XD_GPU_OK) return result;
  result = drawLayers(layers, count, &target, base + stagingBytes, 0, 0, &fence);
  if (result != XD_GPU_OK) return result;
  t0 = now();
  invalidate(readback.cpu, targetBytes);
  xenos_tile_read(&target, readback.cpu, out, width);
  xenos_gpu_exec_seconds[2] += now() - t0;
  xenos_gpu_exec_cached = 1;
  return XD_GPU_OK;
}

int xenos_gpu_exec(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out) {
  Xenos2DSurface target;
  const uint32_t base = kCommands + XENOS_2D_SCRATCH;
  volatile uint32_t *cpu;
  uint32_t bytes, x, y, lost = 0, frames = 0, completed = 0, fence = 0;
  double t0 = now();
  int result;
  xenos_gpu_exec_cached = 0;
  if (!openOnce()) return XD_GPU_REFUSED;
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) return XD_GPU_LOST;
  if (readbackState == 1) return execCached(layers, count, before, width, height, out);
  bytes = xenos_2d_surface_init(&target, arena.gpu + base, width, height);
  if (bytes == 0 || base + bytes > kArena) return XD_GPU_REFUSED;
  cpu = arena.cpu + base / 4;
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) cpu[xenos_2d_word(&target, x, y)] = before[y * width + x];
  xenos_gpu_exec_seconds[0] += now() - t0;
  result = drawLayers(layers, count, &target, base + ((bytes + 4095) & ~4095u), 0, 0, &fence);
  if (result != XD_GPU_OK) return result;
  t0 = now();
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) out[y * width + x] = cpu[xenos_2d_word(&target, x, y)];
  xenos_gpu_exec_seconds[2] += now() - t0;
  return XD_GPU_OK;
}

int xenos_gpu_exec_scanout(const XenosDisplayLayer *layers, uint32_t count, uint32_t *fence) {
  Xenos2DSurface target;
  uint32_t i;
  int result;
  kern_return_t kr;
  *fence = 0;
  if (!layers || count == 0 || count > xenos_compose_max_layers || count > XC_MAX_LAYERS || scanoutLeased) return XD_GPU_REFUSED;
  /* The first layer initializes the whole visible surface on the GPU. */
  const XenosComposeLayer *first = &layers[0].layer;
  if (first->kind != XC_FILL || first->mode != XC_REPLACE || first->alphaTest || first->fade ||
      first->left != 0 || first->top != 0 || first->right != kXenosGPUTiledTestWidth ||
      first->bottom != kXenosGPUTiledTestHeight || (first->color >> 24) != 255) return XD_GPU_REFUSED;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    if ((unsigned)l->kind > XC_COPY || (unsigned)l->mode > XC_PREMULTIPLIED || l->right > kXenosGPUTiledTestWidth ||
        l->bottom > kXenosGPUTiledTestHeight || l->left >= l->right || l->top >= l->bottom ||
        (l->kind == XC_COPY && !layers[i].texels)) return XD_GPU_REFUSED;
  }
  if (!openOnce()) return XD_GPU_REFUSED;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutAcquire, 0);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: scanout reservation failed: 0x%08x\n", kr);
    return XD_GPU_REFUSED;
  }
  scanoutLeased = 1;
  xenos_2d_surface_init(&target, kXenosGPUTiledTestScanout, kXenosGPUTiledTestWidth, kXenosGPUTiledTestHeight);
  target.format = XENOS_2D_SCANOUT;
  result = drawLayers(layers, count, &target, kCommands + XENOS_2D_SCRATCH, 0, 0, fence);
  if (result != XD_GPU_OK) return result;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutShow, *fence);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: scanout display request for fence %u failed: 0x%08x\n", *fence, kr);
    return XD_GPU_REFUSED;
  }
  return XD_GPU_OK;
}

int xenos_gpu_exec_scanout_release(void) {
  if (scanoutLeased && xenos_scanout_test(&client, kXenosGPUScanoutRelease, 0) != KERN_SUCCESS) return 0;
  scanoutLeased = 0;
  return 1;
}

int xenos_gpu_exec_live_second_armed(void) {
  return state == 1 && !scanoutLeased && xenos_scanout_test(&client, kXenosGPUScanoutSecondArmed, 0) == KERN_SUCCESS;
}

int xenos_gpu_exec_live_seed(void) {
  kern_return_t kr;
  if (scanoutLeased || !openOnce()) return XD_GPU_REFUSED;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutAcquireLive, 0);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: live scanout reservation failed: 0x%08x\n", kr);
    return XD_GPU_REFUSED;
  }
  scanoutLeased = 1;
  return XD_GPU_OK;
}

int xenos_gpu_exec_live_draw(const XenosDisplayLayer *layer, uint32_t x, uint32_t *fence) {
  Xenos2DSurface target;
  *fence = 0;
  if (!scanoutLeased || (x != XD_LIVE_X && x != XD_LIVE_RIGHT_X)) return XD_GPU_REFUSED;
  xenos_2d_surface_init(&target, kXenosGPUTiledTestScanout, kXenosGPUTiledTestWidth, kXenosGPUTiledTestHeight);
  target.format = XENOS_2D_SCANOUT;
  return drawLayers(layer, 1, &target, kCommands + XENOS_2D_SCRATCH, x, XD_LIVE_Y, fence);
}

int xenos_gpu_exec_live_show(uint32_t fence) {
  if (!scanoutLeased || xenos_scanout_test(&client, kXenosGPUScanoutShow, fence) != KERN_SUCCESS) return 0;
  scanoutLeased = 0;  /* the kernel timer now owns restoration and release */
  return 1;
}

/* E-03 and B-03 (roadmap): direct composition into a kept surface. The surface keeps what earlier updates drew; an update
   draws only its own layers at its place (originX, originY), with no picture from before and no readback. */
int xenos_gpu_exec_screen_open(uint32_t width, uint32_t height, int standIn) {
  uint32_t bytes;
  if (screenOpen) return XD_GPU_OK;
  if (!openOnce()) return XD_GPU_REFUSED;
  bytes = xenos_2d_surface_init(&screenSurface, 0, width, height);
  if (bytes == 0 || xenos_alloc(&client, bytes, &screenBuf) != KERN_SUCCESS) return XD_GPU_REFUSED;
  screenSurface.gpu = screenBuf.gpu;
  screenOpen = 1;
  if (standIn) {
    if (xenos_alloc(&client, bytes, &standInBuf) != KERN_SUCCESS) return XD_GPU_REFUSED;
    xenos_2d_surface_init(&standInSurface, standInBuf.gpu, width, height);
    standInSurface.format = XENOS_2D_SCANOUT;
    standInOpen = 1;
  }
  return XD_GPU_OK;
}

int xenos_gpu_exec_screen_compose(const XenosDisplayLayer *layers, uint32_t count, uint32_t originX, uint32_t originY,
                                  uint32_t *fence) {
  uint32_t i;
  *fence = 0;
  if (!screenOpen || !layers || count == 0 || count > xenos_compose_max_layers || count > XC_MAX_LAYERS) return XD_GPU_REFUSED;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    if (l->left >= l->right || l->top >= l->bottom || originX + l->right > screenSurface.width ||
        originY + l->bottom > screenSurface.height || (l->kind == XC_COPY && !layers[i].texels)) return XD_GPU_REFUSED;
  }
  return drawLayers(layers, count, &screenSurface, kCommands + XENOS_2D_SCRATCH, originX, originY, fence);
}

/* The rectangle grown to whole blocks of 8 x 8 and clipped to the surface, as a present copies it (resolves are 8 x 8). */
void xenos_gpu_exec_present_rect(uint32_t r[4], uint32_t width, uint32_t height) {
  r[0] &= ~7u; r[1] &= ~7u;
  r[2] = (r[2] + 7) & ~7u; r[3] = (r[3] + 7) & ~7u;
  if (r[2] > width) r[2] = width;
  if (r[3] > height) r[3] = height;
}

/* E-03: what the kernel's present will do, done by this client: copy the damaged rectangle (grown to 8 x 8 blocks) from the
   composite surface into a second surface in the scanout's byte order. */
int xenos_gpu_exec_screen_present_standin(const uint32_t rect[4], uint32_t *fence) {
  Xenos2DOp op;
  Xenos2DRect damage;
  uint32_t r[4];
  int result;
  *fence = 0;
  if (!screenOpen || !standInOpen) return XD_GPU_REFUSED;
  memcpy(r, rect, sizeof r);
  xenos_gpu_exec_present_rect(r, screenSurface.width, screenSurface.height);
  if (r[0] >= r[2] || r[1] >= r[3]) return XD_GPU_REFUSED;
  damage.left = r[0]; damage.top = r[1]; damage.right = r[2]; damage.bottom = r[3];
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.dst = standInSurface;
  op.src = screenSurface;
  op.rect = damage;
  op.srcX = damage.left;
  op.srcY = damage.top;
  result = submitOp(&op, 0xfffffffdu, fence);
  return result == XD_GPU_OK ? finish(fence) : result;
}

/* Checks only: reads a rectangle of the composite surface (or the stand-in) back through the uncached mapping. */
int xenos_gpu_exec_screen_read(int standIn, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t *out) {
  const Xenos2DSurface *surface = standIn ? &standInSurface : &screenSurface;
  const volatile uint32_t *cpu = standIn ? standInBuf.cpu : screenBuf.cpu;
  uint32_t i, j;
  if (!screenOpen || (standIn && !standInOpen) || x + width > surface->width || y + height > surface->height) return 0;
  for (j = 0; j < height; j++)
    for (i = 0; i < width; i++) out[j * width + i] = cpu[xenos_2d_word(surface, x + i, y + j)];
  return 1;
}

/* B-03: XenosGPU's screen surface (B-01). Attach: the kernel seeds it with the desktop; this waits for that. */
int xenos_gpu_exec_screen_attach(void) {
  uint32_t seed = 0, completed = 0, elapsed = 0;
  kern_return_t kr;
  if (screenKernel) return XD_GPU_OK;
  if (screenOpen || scanoutLeased || !openOnce()) return XD_GPU_REFUSED;
  kr = xenos_screen(&client, kXenosGPUScreenAttach, 0, &seed);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: screen surface attach: 0x%08x\n", kr);
    return XD_GPU_REFUSED;
  }
  screenKernel = screenOpen = 1;
  xenos_2d_surface_init(&screenSurface, kXenosGPUScreenAddress, kXenosGPUTiledTestWidth, kXenosGPUTiledTestHeight);
  screenSurface.format = XENOS_2D_SCANOUT;
  kr = xenos_wait(&client, seed, 1000, &completed, &elapsed);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: screen surface seed fence %u: 0x%08x\n", (unsigned)seed, kr);
    return XD_GPU_LOST;
  }
  return XD_GPU_OK;
}

int xenos_gpu_exec_screen_compose_clipped(const XenosDisplayLayer *layers, uint32_t count, int32_t originX, int32_t originY,
                                          const XenosRect *clips, uint32_t clipCount, uint32_t *fence) {
  uint32_t i, lost = 0, frames = 0, completed = 0;
  *fence = 0;
  if (!screenOpen || !layers || count == 0 || count > xenos_compose_max_layers || count > XC_MAX_LAYERS || clipCount > XP_MAX_RECTS) return XD_GPU_REFUSED;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    if (l->left >= l->right || l->top >= l->bottom || (l->kind == XC_COPY && !layers[i].texels)) return XD_GPU_REFUSED;
  }
  for (i = 0; i < clipCount; i++)
    if (clips[i].x < 0 || clips[i].y < 0 || clips[i].w < 1 || clips[i].h < 1 ||
        (uint32_t)(clips[i].x + clips[i].w) > screenSurface.width || (uint32_t)(clips[i].y + clips[i].h) > screenSurface.height)
      return XD_GPU_REFUSED;
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) {
    if (texCacheOn) xtc_pool_drop(&texCache);
    return XD_GPU_LOST;
  }
  {
    int r;
    paceSpan = 0;
    memset(&xenos_gpu_exec_pace, 0, sizeof xenos_gpu_exec_pace);
    if (texCacheOn) xtc_next_update(&texCache);
    if ((screenPaced || screenLazy) && screenKernel && clipCount > 0) {
      uint32_t top = 0xffffu, bottom = 0;
      for (i = 0; i < clipCount; i++) {
        if ((uint32_t)clips[i].y < top) top = (uint32_t)clips[i].y;
        if ((uint32_t)(clips[i].y + clips[i].h) > bottom) bottom = (uint32_t)(clips[i].y + clips[i].h);
      }
      if (screenLazy) xenos_gpu_exec_screen_lift(top, bottom);   /* b06: the drawn pointer out of these rows first */
      if (screenPaced) {
        xenos_gpu_exec_pace.top = top;
        xenos_gpu_exec_pace.bottom = bottom;
        paceSpan = top << 16 | bottom;
      }
    }
    if (screenPrivate && screenKernel && !privateOpen) {   /* b14: made at the first update that needs it */
      const uint32_t bytes = xenos_2d_surface_init(&privateSurface, 0, screenSurface.width, screenSurface.height);
      if (bytes != 0 && xenos_alloc(&client, bytes, &privateBuf) == KERN_SUCCESS) {
        privateSurface.gpu = privateBuf.gpu;
        privateSurface.format = XENOS_2D_SCANOUT;
        privateOpen = 1;
      } else {
        fprintf(stderr, "gpu: private surface: no memory, drawn straight into the screen surface\n");
        screenPrivate = 0;
      }
    }
    if (screenPrivate && privateOpen && screenKernel)
      r = drawLayersClipped(layers, count, &privateSurface, kCommands + XENOS_2D_SCRATCH, originX, originY, clips, clipCount, fence,
                            &screenSurface);
    else
      r = drawLayersClipped(layers, count, &screenSurface, kCommands + XENOS_2D_SCRATCH, originX, originY, clips, clipCount, fence, NULL);
    if (xenos_gpu_exec_pace.waited) xenos_gpu_exec_pace.drawnUS = (uint32_t)((now() - paceReturned) * 1e6);
    paceSpan = 0;
    return r;
  }
}

void xenos_gpu_exec_screen_pace(int on) { screenPaced = on != 0; }

void xenos_gpu_exec_screen_private(int on) {
  screenPrivate = on != 0;
  if (!screenPrivate && privateOpen) { xenos_free(&client, &privateBuf); privateOpen = 0; }
}

void xenos_gpu_exec_screen_lazy(int on) { screenLazy = on != 0; }

int xenos_gpu_exec_screen_stale(void) {
  uint32_t map = 0;
  kern_return_t kr;
  if (!screenKernel) return XD_GPU_REFUSED;
  kr = xenos_screen(&client, kXenosGPUScreenStale, 1, &map);
  if (kr == KERN_SUCCESS) {
    fprintf(stderr, "gpu: framebuffer stale, pointer drawn by XenosGPU (byte map 0x%04x)\n", (unsigned)map);
    return XD_GPU_OK;
  }
  if (kr == kIOReturnNotReady || kr == kIOReturnBusy) return XD_GPU_AGAIN;
  fprintf(stderr, "gpu: framebuffer stale refused: 0x%08x\n", kr);
  return XD_GPU_REFUSED;
}

int xenos_gpu_exec_screen_lift(uint32_t top, uint32_t bottom) {
  uint32_t lifted = 0;
  if (!screenKernel || top >= bottom || bottom > 0xffffu) return XD_GPU_REFUSED;
  return xenos_screen(&client, kXenosGPUScreenLift, top << 16 | bottom, &lifted) == KERN_SUCCESS ? XD_GPU_OK : XD_GPU_REFUSED;
}

static XenosPointerCounts pointerCounts;
static int pointerUnsupported;

int xenos_gpu_exec_pointer_hold(const XenosRect *area, int *taken) {
  uint32_t value = 0;
  int32_t x, y, w, h;
  kern_return_t kr;
  *taken = 0;
  if (pointerCounts.off || area == NULL || !openOnce()) return XD_GPU_REFUSED;
  x = area->x < -32768 ? -32768 : area->x > 32767 ? 32767 : area->x;
  y = area->y < -32768 ? -32768 : area->y > 32767 ? 32767 : area->y;
  w = area->w > 65535 ? 65535 : area->w;
  h = area->h > 65535 ? 65535 : area->h;
  if (w < 1 || h < 1) return XD_GPU_REFUSED;
  kr = xenos_pointer(&client, kXenosGPUPointerHold, (uint32_t)(uint16_t)x << 16 | (uint32_t)(uint16_t)y, (uint32_t)w << 16 | (uint32_t)h, &value);
  if (kr != KERN_SUCCESS) {
    pointerCounts.refused++;
    pointerCounts.lastRefusal = (uint32_t)kr;
    if (kr == kIOReturnBusy) pointerCounts.busy++;
    if (kr == kIOReturnUnsupported || kr == kIOReturnNotPermitted || kr == kIOReturnBadArgument) {
      if (++pointerUnsupported >= 2) {
        pointerCounts.off = 1;
        fprintf(stderr, "gpu: pointer hold refused 0x%08x twice: not asked again\n", kr);
      }
    } else {
      pointerUnsupported = 0;
    }
    return XD_GPU_REFUSED;
  }
  pointerUnsupported = 0;
  pointerCounts.holds++;
  if (value == 1) { pointerCounts.taken++; *taken = 1; }
  return XD_GPU_OK;
}

void xenos_gpu_exec_pointer_release(void) {
  uint32_t value = 0;
  if (xenos_pointer(&client, kXenosGPUPointerRelease, 0, 0, &value) != KERN_SUCCESS) { pointerCounts.releaseFailed++; return; }
  if (value & kXenosGPUPointerRaced) pointerCounts.raced++;
  switch (value & 0xff) {
    case kXenosGPUPointerDrawn: pointerCounts.drawn++; break;
    case kXenosGPUPointerNextMove: pointerCounts.nextMove++; break;
    case kXenosGPUPointerStillHidden: pointerCounts.stillHidden++; break;
    case kXenosGPUPointerOdd: pointerCounts.odd++; break;
    default: pointerCounts.notTaken++; break;
  }
}

const XenosPointerCounts *xenos_gpu_exec_pointer_counts(void) { return &pointerCounts; }

int xenos_gpu_exec_screen_pointer_rect(XenosRect *r) {
  uint32_t a = 0, b = 0;
  r->x = r->y = r->w = r->h = 0;
  if (!openOnce() || xenos_screen(&client, kXenosGPUScreenPointerRect, 0, &a) != KERN_SUCCESS ||
      xenos_screen(&client, kXenosGPUScreenPointerRect, 1, &b) != KERN_SUCCESS) return XD_GPU_REFUSED;
  if (a == 0 && b == 0) return XD_GPU_OK;
  r->x = (int32_t)(a >> 16); r->y = (int32_t)(a & 0xffff);
  r->w = (int32_t)(b >> 16) - r->x; r->h = (int32_t)(b & 0xffff) - r->y;
  if (r->w <= 0 || r->h <= 0) r->x = r->y = r->w = r->h = 0;
  return XD_GPU_OK;
}

/* B-02 (2026-12-04): a rectangle of the screen surface, read back as the whole one (pointer checks need only its area). */
int xenos_gpu_exec_screen_read_rect(const XenosRect *rect, uint32_t *out) {
  static const uint32_t known = 0x11223344u;
  const uint32_t base = kCommands + XENOS_2D_SCRATCH;
  Xenos2DSurface calib, calibRead, target;
  Xenos2DOp op;
  uint32_t fence = 0, word, x, y, k, j, shift[4];
  int r;
  if (!screenKernel || rect == NULL || rect->x < 0 || rect->y < 0 || rect->w <= 0 || rect->h <= 0 ||
      (uint32_t)rect->x + (uint32_t)rect->w > screenSurface.width || (uint32_t)rect->y + (uint32_t)rect->h > screenSurface.height)
    return XD_GPU_REFUSED;
  uint32_t targetBytes;
  /* b06, lazy only: h6's cached target when XenosGPU gives it (27.9 ms a screen, not seconds); otherwise the arena as before */
  const int cached = readbackState == 1 && screenLazy;
  xenos_2d_surface_init(&calib, arena.gpu + base, 32, 32);
  calib.format = XENOS_2D_SCANOUT;
  xenos_2d_surface_init(&calibRead, arena.gpu + base + 4096, 32, 32);
  targetBytes = xenos_2d_surface_init(&target, cached ? readback.gpu : arena.gpu + base + 8192, (uint32_t)rect->w, (uint32_t)rect->h);
  if (targetBytes == 0 || (cached ? targetBytes > kReadback : base + 8192 + target.pitch * target.rows * 4 > kArena)) return XD_GPU_REFUSED;
  /* the calibration: known bytes filled in the scanout's format, copied as the surface will be */
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_FILL; op.mode = XENOS_2D_REPLACE; op.dst = calib; op.color = known;
  op.rect.right = 32; op.rect.bottom = 32;
  if ((r = submitOp(&op, 0xfffffffcu, &fence)) != XD_GPU_OK) return r;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY; op.mode = XENOS_2D_REPLACE; op.dst = calibRead; op.src = calib;
  op.rect.right = 32; op.rect.bottom = 32;
  if ((r = submitOp(&op, 0xfffffffbu, &fence)) != XD_GPU_OK) return r;
  op.dst = target; op.src = screenSurface;
  op.rect.right = (uint32_t)rect->w; op.rect.bottom = (uint32_t)rect->h;
  op.srcX = (uint32_t)rect->x; op.srcY = (uint32_t)rect->y;
  if ((r = submitOp(&op, 0xfffffffau, &fence)) != XD_GPU_OK) return r;
  if ((r = finish(&fence)) != XD_GPU_OK) return r;
  word = arena.cpu[(base + 4096) / 4 + xenos_2d_word(&calibRead, 5, 7)];
  for (k = 0; k < 4; k++) {                     /* where byte k of the known value went */
    const uint32_t b = known >> (8 * k) & 0xff;
    for (j = 0; j < 4 && (word >> (8 * j) & 0xff) != b; j++) {}
    if (j == 4) { fprintf(stderr, "gpu: screen read back: calibration 0x%08x\n", (unsigned)word); return XD_GPU_REFUSED; }
    shift[k] = j;
  }
  if (cached) {                          /* in the GPU's own order after flushing the lines, then the bytes put right */
    const uint32_t n = (uint32_t)rect->w * (uint32_t)rect->h;
    invalidate(readback.cpu, targetBytes);
    xenos_tile_read(&target, readback.cpu, out, (uint32_t)rect->w);
    for (x = 0; x < n; x++) {
      const uint32_t v = out[x];
      uint32_t a = 0;
      for (k = 0; k < 4; k++) a |= (v >> (8 * shift[k]) & 0xff) << (8 * k);
      out[x] = a;
    }
    return XD_GPU_OK;
  }
  for (y = 0; y < (uint32_t)rect->h; y++)
    for (x = 0; x < (uint32_t)rect->w; x++) {
      const uint32_t v = arena.cpu[(base + 8192) / 4 + xenos_2d_word(&target, x, y)];
      uint32_t a = 0;
      for (k = 0; k < 4; k++) a |= (v >> (8 * shift[k]) & 0xff) << (8 * k);
      out[y * (uint32_t)rect->w + x] = a;
    }
  return XD_GPU_OK;
}

int xenos_gpu_exec_screen_read_back(uint32_t *out) {
  XenosRect all;
  if (!screenKernel) return XD_GPU_REFUSED;
  all.x = all.y = 0; all.w = (int32_t)screenSurface.width; all.h = (int32_t)screenSurface.height;
  return xenos_gpu_exec_screen_read_rect(&all, out);
}

void xenos_gpu_exec_screen_detach(void) {
  if (privateOpen) { xenos_free(&client, &privateBuf); privateOpen = 0; }
  if (!screenKernel) return;
  if (xenos_screen(&client, kXenosGPUScreenDetach, 0, NULL) != KERN_SUCCESS) fprintf(stderr, "gpu: screen surface detach refused\n");
  screenKernel = screenOpen = 0;
}

/* B-03: the fence of an update drawn into the screen surface; the first one shows the surface (B-01). */
int xenos_gpu_exec_screen_present(uint32_t fence) {
  kern_return_t kr;
  if (!screenKernel) return XD_GPU_REFUSED;
  kr = xenos_screen(&client, kXenosGPUScreenPresent, fence, NULL);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: screen surface present of fence %u: 0x%08x\n", (unsigned)fence, kr);
    return kr == kIOReturnNotResponding ? XD_GPU_LOST : XD_GPU_REFUSED;
  }
  return XD_GPU_OK;
}
