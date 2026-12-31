/* xenos_gld_app.c: the app variant's glue (xenos_gld_app.h). */
#include "xenos_gld_app.h"
#include "xenos_gld_slots.h"
#include "xenos_gld_state.h"
#include "xenos_texture.h"   /* r46x: the border settings in a recording */
#include "xenos_raster_queue.h"   /* r48: conf `raster thread` */
#include <libkern/OSAtomic.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { kStateBytes = 0x8000, kVertexBytes = 256, kMaxPointers = 4096 };

typedef struct {
  uint32_t context;
  int failed;                        /* a hook failed: Apple's renderer from then on */
  uint32_t clearThird;               /* the frame's clear: its third argument (constant in g03r; not known), for a depth redo */
  XenosAppPolicy policy;
  XenosRaster *frame;                /* G-03's recorder (large: allocated once per context) */
  XenosRaster *frames[2];            /* r48f (`raster pair`): the two sides' frames (frames[0] the one above); frame the current */
  int side;
  uint32_t shadowStock;              /* r20: Apple's function for the shadow call the stub jumps to next (shadowCall) */
  uint8_t *shadowMask;               /* r20: GLEngine's colour mask (4 bytes) for that call */
  uint32_t shadows;                  /* r20: shadow calls in the frame */
  uint32_t shadowChecks;             /* r20b: shadow calls checked against Apple's colour buffer (the first 4) */
  int queued;                        /* r48: drawings of this frame on the raster thread not yet settled */
  int late;                          /* r48: a refusal found when they were settled: the frame is skipped (decision 64) */
  volatile int lateAsync, failedAsync;   /* r48c: set on the queue's thread: a frame's end found a refusal; its build failed */
  int skipNext;                      /* r48c: a late refusal seen between frames: the next frame is skipped too */
} AppContext;

static XgaHooks hooks;
static AppContext contexts[XGA_CONTEXTS];

/* r29: the census of one frame (conf `census N`, the context's frame N; 0: none). Every clear and drawing call of that frame
   is put into a class by the state that decides stencil and depth (slot; stencil test, function, reference, masks, the
   three operations, whether the back set differs; depth test, mask, function; colour mask; blending; the clear's mask), and
   at the frame's end each class is one `app census` line, in the order of its first call: what a program does with stencil,
   measured (queue 121, the lead's request of 13:08). */
uint32_t xenos_gld_app_census_frame;

/* r48 (the lead's decisions 63 (3b) and 64; docs/gpu-raster-thread-plan.md, stage 1; conf `raster thread`, default off): in a
   GPU frame that has not moved, a drawing whose state the policy takes (no depth refused, no stencil under depth gpu) is copied
   to xenos_raster_queue and answered "taken" at once; the queue's thread runs xenos_raster_draw on the copy. Everything else
   that touches a frame (a clear, a drawing that is not queued, the frame's end, a context's end) first settles: waits until the
   thread has played the queued drawings. A refusal among them is late: Apple's renderer has not seen those drawings, so the frame
   is not drawn at all; the rest of its calls are swallowed, its end neither submits nor moves (the screen keeps the previous
   picture), the policy counts it as refused (Apple's frames next, with its back-off), and it is logged (`app late refusal`).
   One drawing thread only (the queue has one producer); the build and texture reads stay on the drawing thread. */
int xenos_gld_app_raster_thread;
static AppContext *queuedBy;
static uint32_t lateFrames, threadFrames;

/* r46s: the recording of one frame (conf `record N`, the context's frame N; 0: none) for host replay (tools/gpu/raster-replay.c):
   every raster call of the frame with its inputs and its answer, to /var/tmp/xenos-record.<pid>.<N>.bin. Big-endian words
   throughout, field by field (GLEngine's own bytes, the containers and the vertices, as they are), so it reads anywhere:
   header  'XRC1', 2, N, the state's words, the raster's words before clearDepth, then the raster settings and (version 2, r46x)
           the texture border settings (xenos_texture_border_gpu, xenos_texture_border_black)
   'B'     width, height, picture given (0/1), its address, row bytes, rows top
   'C'     slot, mask, state, raster, the answer
   'D'     slot, count, state, raster, unit (0/1) [id, unitBias, envColor[4], id1, unitBias1, envColor1[4], container 0x200 bytes,
           container1 given (0/1) [0x200 bytes]], count vertices of XR_RECORD_VERTEX bytes, the answer
   'E'     the end's answer, batches, vertices, textures, texture bytes
   version 4 (r53f, for tools/gpu/gl-replay.c, the G5's GL as the reference picture):
   'P'     after 'B' where a picture is given: its byte count (row bytes times height) and the bytes as they are in memory at
           the frame's begin (the drawing thread's view), padded to whole words
   'T'     before a 'D' whose unit names a texture: per level with a picture (both units), once per picture address and
           revision in the recording: the address, the revision, the byte count (row times height times the pixel's bytes)
           and GLEngine's bytes as they are, padded to whole words
   Recording costs that frame's time; nothing else changes. */
uint32_t xenos_gld_app_record_frame;
enum { XR_RECORD_VERTEX = XGS_V_TEX1 + 16, XR_RECORD_CONTAINER = 0x200 };
static FILE *recordFile;
static uint32_t recordContext;
static void rec32(uint32_t v) {
  const unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
  fwrite(b, 1, 4, recordFile);
}
static void recF(float f) { uint32_t w; memcpy(&w, &f, 4); rec32(w); }
static void recWords(const void *p, size_t bytes) {
  size_t i;
  for (i = 0; i + 4 <= bytes; i += 4) { uint32_t w; memcpy(&w, (const uint8_t *)p + i, 4); rec32(w); }
}
static void recState(const XenosGLDState *s, const XenosGLDRaster *rs) {
  uint64_t q;
  recWords(s, sizeof *s);
  recWords(rs, offsetof(XenosGLDRaster, clearDepth));
  memcpy(&q, &rs->clearDepth, 8);
  rec32((uint32_t)(q >> 32));
  rec32((uint32_t)q);
}
/* r53f: a block of bytes, its count first, padded to whole words */
static void recBytes(const uint8_t *p, uint32_t bytes) {
  static const uint8_t pad[4];
  rec32(bytes);
  fwrite(p, 1, bytes, recordFile);
  if (bytes & 3) fwrite(pad, 1, 4 - (bytes & 3), recordFile);
}
enum { kRecordTexels = 512, kRecordTexelMax = 16u << 20 };
static uint32_t recordTexelAt[kRecordTexels], recordTexelRevision[kRecordTexels], recordTexels;
/* r53f: a container's level pictures ('T'), each picture and revision once in the recording */
static void recTexels(const uint8_t *container) {
  XenosTextureInfo info;
  uint32_t k, i;
  if (container == NULL) return;
  xenos_texture_read(container, &info);
  for (k = 0; k < XT_MAX_LEVELS; k++) {
    const XenosTextureLevel *l = &info.level[k];
    const uint32_t pixel = xenos_texture_pixel_bytes(l->format, l->type);
    uint32_t bytes;
    const uint8_t *p;
    if (l->picture == 0 || l->width == 0 || l->height == 0 || l->width > 4096 || l->height > 4096 || pixel == 0 ||
        l->row < l->width) continue;
    bytes = l->row * l->height * pixel;
    if (bytes > kRecordTexelMax) continue;
    for (i = 0; i < recordTexels; i++)
      if (recordTexelAt[i] == l->picture && recordTexelRevision[i] == l->revision) break;
    if (i < recordTexels) continue;
    if ((p = hooks.memory(l->picture, bytes)) == NULL) continue;
    if (recordTexels < kRecordTexels) { recordTexelAt[recordTexels] = l->picture; recordTexelRevision[recordTexels++] = l->revision; }
    rec32('T'); rec32(l->picture); rec32(l->revision); recBytes(p, bytes);
  }
}
static void recordOpen(uint32_t context, const XenosRaster *r, int pictured) {
  char path[96];
  uint64_t q;
  if (recordFile) return;
  snprintf(path, sizeof path, "/var/tmp/xenos-record.%d.%u.bin", (int)getpid(), xenos_gld_app_record_frame);
  if ((recordFile = fopen(path, "wb")) == NULL) return;
  recordContext = context;
  recordTexels = 0;
  rec32(0x58524331); rec32(4); rec32(xenos_gld_app_record_frame);   /* r46x: version 2 adds the border settings; r46y: 3 the lod; r53f: 4 'P' and 'T' */
  rec32((uint32_t)(sizeof(XenosGLDState) / 4)); rec32((uint32_t)(offsetof(XenosGLDRaster, clearDepth) / 4));
  memcpy(&q, &xenos_raster_nearest_offset, 8); rec32((uint32_t)(q >> 32)); rec32((uint32_t)q);
  memcpy(&q, &xenos_raster_z_scale, 8); rec32((uint32_t)(q >> 32)); rec32((uint32_t)q);
  rec32((uint32_t)xenos_raster_homogeneous); rec32((uint32_t)xenos_raster_mip_gpu); rec32((uint32_t)xenos_raster_rgb_shared);
  rec32((uint32_t)xenos_raster_keep_constants); rec32((uint32_t)xenos_raster_convert_blocks);
  rec32(xenos_raster_strip_margin); rec32(xenos_raster_strip_limit);
  rec32((uint32_t)xenos_texture_border_gpu); rec32(xenos_texture_border_black);   /* version 2 */
  rec32((uint32_t)xenos_raster_lod_gpu);   /* version 3: conf `lod` */
  rec32('B'); rec32(r->width); rec32(r->height); rec32((uint32_t)pictured); rec32(r->bgAddress); rec32(r->bgRowBytes);
  rec32((uint32_t)r->bgRowsTop);
  if (pictured && r->bgAddress && r->bgRowBytes && r->height) {   /* r53f: the picture as it is now */
    const uint8_t *p = hooks.memory(r->bgAddress, r->bgRowBytes * r->height);
    if (p != NULL) { rec32('P'); recBytes(p, r->bgRowBytes * r->height); }
  }
}
enum { kCensusClasses = 24 };
typedef struct { uint32_t key[14], calls, vertices, first; } CensusClass;
static CensusClass census[kCensusClasses];
static uint32_t censusClasses, censusCalls, censusLost;

static void censusAdd(uint32_t slot, const XenosGLDState *s, const XenosGLDRaster *rs, uint32_t clearMask, uint32_t count) {
  uint32_t key[14], i;
  const int back = rs->backStencilFunc != rs->stencilFunc || rs->backStencilFail != rs->stencilFail ||
                   rs->backStencilDepthFail != rs->stencilDepthFail || rs->backStencilPass != rs->stencilPass;
  key[0] = slot; key[1] = s->stencilTest != 0; key[2] = rs->stencilFunc; key[3] = rs->stencilRef;
  key[4] = rs->stencilValueMask; key[5] = rs->stencilWriteMask; key[6] = rs->stencilFail; key[7] = rs->stencilDepthFail;
  key[8] = rs->stencilPass; key[9] = (uint32_t)back; key[10] = (s->depthTest != 0) | (rs->depthMask != 0) << 1 | rs->depthFunc << 16;
  key[11] = s->colorMask; key[12] = s->blendOn != 0; key[13] = clearMask;
  censusCalls++;
  for (i = 0; i < censusClasses; i++)
    if (!memcmp(census[i].key, key, sizeof key)) { census[i].calls++; census[i].vertices += count; return; }
  if (censusClasses == kCensusClasses) { censusLost++; return; }
  memcpy(census[censusClasses].key, key, sizeof key);
  census[censusClasses].calls = 1; census[censusClasses].vertices = count; census[censusClasses].first = censusCalls;
  censusClasses++;
}

static void censusReport(uint32_t context) {
  uint32_t i;
  if (hooks.line) {
    const uint32_t head[5] = {context, xenos_gld_app_census_frame, censusClasses, censusCalls, censusLost};
    hooks.line('D', "app census frame", head, 5);
    for (i = 0; i < censusClasses; i++) {
      uint32_t words[17];
      words[0] = census[i].first; words[1] = census[i].calls; words[2] = census[i].vertices;
      memcpy(words + 3, census[i].key, sizeof census[i].key);
      hooks.line('D', "app census", words, 17);
    }
  }
  censusClasses = censusCalls = censusLost = 0;
}

/* r46o (conf `census N`): the calls of frame N by GLEngine's slot (every slot of the dispatch table, not only the drawings):
   the slot counts are noted at every frame's end while a census is asked for, and at frame N's end each slot called since the
   frame before is one `app census slot` line (the context, the frame, the slot, its calls; the frame's end call counted) */
static uint32_t censusSlotsAt[XGS_SLOTS];
static int censusSlotsNoted;

static void censusSlots(uint32_t context, uint32_t frame) {
  uint32_t slot;
  if (hooks.line == NULL) return;
  if (!censusSlotsNoted) {
    const uint32_t words[2] = {context, frame};
    hooks.line('D', "app census slots unknown", words, 2);   /* no frame's end before it */
    return;
  }
  for (slot = 0; slot < XGS_SLOTS; slot++) {
    const uint32_t calls = xenos_gld_slots_count(slot) - censusSlotsAt[slot];
    if (calls) {
      const uint32_t words[4] = {context, frame, slot, calls};
      hooks.line('D', "app census slot", words, 4);
    }
  }
}

static void censusSlotsNote(void) {
  uint32_t slot;
  for (slot = 0; slot < XGS_SLOTS; slot++) censusSlotsAt[slot] = xenos_gld_slots_count(slot);
  censusSlotsNoted = 1;
}
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int32_t failures;

void xenos_gld_app_setup(const XgaHooks *h) { hooks = *h; }
uint32_t xenos_gld_app_failures(void) { return (uint32_t)failures; }

static uint32_t word(uint32_t address) {
  const uint8_t *p = address && hooks.memory ? hooks.memory(address, 4) : NULL;
  return p ? xgs32(p) : 0;
}

/* The context's record, made at its first clear (a context gets one only when it begins a frame). */
static AppContext *lastFound;                        /* r48g: the last context found (row 195: find's lock 2 % of the game) */

static AppContext *find(uint32_t context, int make) {
  AppContext *found = lastFound;
  unsigned i;
  if (found != NULL && context != 0 && found->context == context) return found;
  found = NULL;
  pthread_mutex_lock(&lock);
  for (i = 0; i < XGA_CONTEXTS && !found; i++)
    if (contexts[i].context == context) found = &contexts[i];
  for (i = 0; make && !found && i < XGA_CONTEXTS; i++)
    if (contexts[i].context == 0) {
      XenosRaster *frame = contexts[i].frames[0] ? contexts[i].frames[0] : malloc(sizeof *frame);
      XenosRaster *other = contexts[i].frames[1];      /* r48f */
      if (frame == NULL) break;
      if (other == NULL && xenos_gld_app_raster_thread == 3 && (other = malloc(sizeof *other)) == NULL) break;
      memset(&contexts[i], 0, sizeof contexts[i]);
      contexts[i].context = context;
      contexts[i].frame = contexts[i].frames[0] = frame;
      contexts[i].frames[1] = other;
      xenos_app_init(&contexts[i].policy, hooks.enter, hooks.backoffCap, hooks.forgive);
      found = &contexts[i];
    }
  if (found != NULL) lastFound = found;
  pthread_mutex_unlock(&lock);
  return found;
}

/* r55p (decision 128): after a frame's refusal for XT_LEVELS, where (raster.h's XR_LW_*, its detail), the texture's id, level
   and size: one line beside the refusal's own line */
static void levelsWhere(uint32_t context, uint32_t frame, const XenosRaster *r) {
  if (hooks.line && r->reason == XR_TEXTURE && r->textureReason == XT_LEVELS) {
    const uint32_t words[8] = {context, frame, r->levelsWhere[0], r->levelsWhere[1], r->levelsWhere[2], r->levelsWhere[3],
                               r->levelsWhere[4], r->levelsWhere[5]};
    hooks.line('D', "app levels where", words, 8);
  }
}

/* r54z (decision 122 (a)): after a late refusal for the depth range, one more line with its facts (xenos_raster.h's
   XenosRasterRefusedDepth): context, frame, site, the window z, the vertex's z and the offset (float bits), slot, vertex
   count, vertex, depth test, function, mask, near and far (float bits), offset on, factor and units (float bits). The
   `app late refusal` line itself is unchanged. */
static void lateDepth(uint32_t context, uint32_t frame, XenosRasterReason reason) {
  const XenosRasterRefusedDepth *d = &xenos_raster_refused_depth;
  uint32_t words[17];
  if (reason != XR_DEPTH_RANGE || !hooks.line) return;
  words[0] = context; words[1] = frame; words[2] = d->site;
  memcpy(&words[3], &d->z, 4); memcpy(&words[4], &d->vertexZ, 4); memcpy(&words[5], &d->offset, 4);
  words[6] = d->slot; words[7] = d->count; words[8] = d->vertex;
  words[9] = d->depthTest; words[10] = d->depthFunc; words[11] = d->depthMask;
  memcpy(&words[12], &d->depthNear, 4); memcpy(&words[13], &d->depthFar, 4);
  words[14] = d->offsetFill; memcpy(&words[15], &d->offsetFactor, 4); memcpy(&words[16], &d->offsetUnits, 4);
  hooks.line('D', "app late depth", words, 17);
}

/* r48: the queued drawings played; a late refusal marked */
static void settle(void) {
  AppContext *x = queuedBy;
  if (x == NULL) return;
  xenos_raster_queue_drain();
  queuedBy = NULL;
  x->queued = 0;
  if (x->frame->reason != XR_OK && !x->late) {
    x->late = 1;
    lateFrames++;
    if (hooks.line) {
      const uint32_t words[5] = {x->context, x->policy.frames, (uint32_t)x->frame->reason, (uint32_t)x->frame->textureReason, lateFrames};
      hooks.line('D', "app late refusal", words, 5);
      levelsWhere(x->context, x->policy.frames, x->frame);
      lateDepth(x->context, x->policy.frames, x->frame->reason);   /* r54z */
    }
  }
}

/* r48c (conf `raster pipeline`): the frame's begin, end, build and capture on the queue's thread, in the order of the calls; the
   drawing thread queues them and goes on, one frame ahead at most (xenos_raster_queue_ahead). A frame whose end finds a refusal
   is not submitted (`app late refusal`); the drawing thread learns it at its next call (lateAsync) and skips the frame it is in
   (its calls were withheld from Apple too), and the policy counts it refused. A failed build is a failure (failedAsync). */
static void beginOnPlayer(void *arg, uint32_t side, uint32_t unused2) {
  AppContext *x = (AppContext *)arg;
  XenosRaster *const f = x->frames[side & 1];          /* r48f: the side's frame (x->frame may be the other's by now) */
  uint32_t width = 0, height = 0, address = 0, rowBytes = 0;
  const int drawable = hooks.drawable != NULL && hooks.drawable(x->context, &width, &height);
  (void)unused2;
  xenos_raster_begin(f, width, height);
  if (drawable && hooks.background && hooks.picture != NULL && hooks.picture(x->context, &address, &rowBytes))
    xenos_raster_picture(f, address, rowBytes, hooks.rowsTop);
  if (!drawable) f->reason = XR_SIZE;                  /* no drawable: the frame is refused at its end */
}

/* r48f: every frame end handed to a player takes the next number on the drawing thread; under `raster pair` the two
   players end, submit and capture strictly in that order (each end advances it, refused or not) */
static pthread_mutex_t turnLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turnCond = PTHREAD_COND_INITIALIZER;
static uint32_t endsHanded, endsTurn;

static void endOnPlayer(void *arg, uint32_t number, uint32_t sideSeq) {
  AppContext *x = (AppContext *)arg;
  XenosRaster *r = x->frames[sideSeq & 1];
  const uint32_t seq = sideSeq >> 1;
  pthread_mutex_lock(&turnLock);
  while (((endsTurn ^ seq) & 0x7FFFFFFFu) != 0) pthread_cond_wait(&turnCond, &turnLock);
  pthread_mutex_unlock(&turnLock);
  xenos_raster_end(r);
  if (r->reason != XR_OK) {
    lateFrames++;
    x->lateAsync = 1;
    if (hooks.line) {
      const uint32_t words[5] = {x->context, number, (uint32_t)r->reason, (uint32_t)r->textureReason, lateFrames};
      hooks.line('D', "app late refusal", words, 5);
      levelsWhere(x->context, number, r);
      lateDepth(x->context, number, r->reason);   /* r54z */
    }
  } else {
    if (hooks.line) {
      const uint32_t words[5] = {x->context, number, r->textures, r->textureBytes, x->shadows};
      hooks.line('D', "app frame", words, 5);
      if (r->offsetClamps) {                           /* r58a: frames refused before it for a polygon offset's depth */
        static uint32_t clampedFrames;                 /* the ends run one at a time (endsTurn) */
        const uint32_t w[4] = {x->context, number, r->offsetClamps, ++clampedFrames};
        if (clampedFrames <= 16 || clampedFrames % 64 == 0) hooks.line('D', "app offset clamped", w, 4);
      }
    }
    if (hooks.submit == NULL || hooks.submit(x->context, r) != 0) x->failedAsync = 1;
  }
  if (hooks.capture) hooks.capture(x->context, number);
  pthread_mutex_lock(&turnLock);
  endsTurn++;
  pthread_cond_broadcast(&turnCond);
  pthread_mutex_unlock(&turnLock);
}

static void appleDrewOnPlayer(void *arg, uint32_t unused, uint32_t unused2) {
  (void)unused; (void)unused2;
  hooks.appleDrew(((AppContext *)arg)->context);
}

static int queueStart(void) {
  static int both;
  if (xenos_gld_app_raster_thread == 3 && !both) {     /* r48f: the second side's queue and player too */
    xenos_raster_queue_select(1);
    if (xenos_raster_queue_start(16u << 20) != 0) { xenos_raster_queue_select(0); return -1; }
    xenos_raster_queue_select(0);
    both = 1;
  }
  return xenos_raster_queue_start(xenos_gld_app_raster_thread >= 2 ? 16u << 20 : 8u << 20);
}

static void fail(AppContext *x, const char *what) {
  const uint32_t words[1] = {x->context};
  x->failed = 1;
  OSAtomicIncrement32(&failures);
  if (hooks.line) hooks.line('D', what, words, 1);
}

/* r20: the stub jumps here in place of Apple's drawing function, with GLEngine's arguments as they came (r3 to r10, and the
   caller's stack for more: twelve words are passed on; integer code only, so f1 to f13 reach Apple's function untouched).
   Apple's function runs with the colour mask zeroed, so it writes depth alone. */
typedef uint32_t (*XgaWide)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                            uint32_t, uint32_t);
static int timesOpen;
static uint32_t timesShadow, timesShadowCalls;   /* r46 (G-2): the time in Apple's depth drawing (shadowCall) and its calls */
static uint32_t shadowCall(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h,
                           uint32_t i, uint32_t j, uint32_t k, uint32_t l) {
  AppContext *x = find(a, 0);
  XgaWide stock;
  uint8_t saved[4], *mask;
  uint32_t result;
  uint32_t t0 = 0;
  if (x == NULL || x->shadowStock == 0) return 0;      /* not reached: enter sets both before it returns this function */
  if (hooks.times && hooks.microseconds && timesOpen) t0 = hooks.microseconds();
  stock = (XgaWide)(uintptr_t)x->shadowStock;
  mask = x->shadowMask;
  x->shadowStock = 0;
  if (x->shadowChecks < 4 && hooks.pictureSum) {      /* r20b: did Apple's renderer honour the zeroed mask? */
    const uint32_t before = hooks.pictureSum(a);
    uint32_t after, words[4];
    memcpy(saved, mask, 4);
    memset(mask, 0, 4);
    result = stock(a, b, c, d, e, f, g, h, i, j, k, l);
    memcpy(mask, saved, 4);
    after = hooks.pictureSum(a);
    words[0] = a; words[1] = x->policy.frames; words[2] = x->shadowChecks; words[3] = after != before;
    x->shadowChecks++;
    if (hooks.line) hooks.line('D', "app shadow", words, 4);
  } else {
    memcpy(saved, mask, 4);
    memset(mask, 0, 4);
    result = stock(a, b, c, d, e, f, g, h, i, j, k, l);
    memcpy(mask, saved, 4);
  }
  x->shadows++;
  if (t0) { timesShadow += hooks.microseconds() - t0; timesShadowCalls++; }
  return result;
}

/* G-03's view of a drawing slot: 1 if it is one xenos_raster_draw takes, and its vertices. */
static int vertices(uint32_t slot, const uint32_t *args, const uint8_t **out, uint32_t *count) {
  uint32_t n = args[2], i;
  if (slot == XR_SLOT_FAN && n > kMaxPointers && args[3] != 0 && args[3] < kMaxPointers) {
    /* r34 (queue 135, Chess on the generic renderer): GLEngine gives a fan as (centre vertex, the rest, the rest's count):
       args[1] stayed, args[2] was args[1] + 1 or 2 vertices, args[3] 2 or 16. The centre first, then the rest. */
    const uint8_t *centre = hooks.memory(args[1], kVertexBytes), *rest = hooks.memory(args[2], args[3] * kVertexBytes);
    if (centre == NULL || rest == NULL) return 0;
    out[0] = centre;
    for (i = 0; i < args[3]; i++) out[i + 1] = rest + i * kVertexBytes;
    *count = args[3] + 1;
    return 1;
  }
  if (slot >= XR_SLOT_POLYGON && slot <= XR_SLOT_QUAD_STRIP) {
    const uint8_t *base;
    if (n == 0 || n > kMaxPointers || (base = hooks.memory(args[1], n * kVertexBytes)) == NULL) return 0;
    for (i = 0; i < n; i++) out[i] = base + i * kVertexBytes;
  } else if (slot == XR_SLOT_POINTERS) {
    const uint8_t *list;
    if (n == 0 || n > kMaxPointers || (list = hooks.memory(args[1], n * 4)) == NULL) return 0;
    for (i = 0; i < n; i++)
      if ((out[i] = hooks.memory(xgs32(list + i * 4), kVertexBytes)) == NULL) return 0;
  } else
    return 0;
  *count = n;
  return 1;
}

/* A move. With depth off no drawing of the frame wrote depth (GL writes depth only with the depth test on, and such drawings
   were refused), so the depth so far is the frame's clear: Apple's own clear redoes it, depth bit only, instead of a readback
   (U2 not needed). [guess: the scissor of the redo is the frame's as at its clear] */
/* A1b: unit 0's texture as G-03's recorder takes it: GLEngine's container (state 4e00 for GL_TEXTURE_2D, 4dfc for the
   rectangle), the unit's LOD bias (3200) and environment colour (31c4); NULL without "textures on", without a texture, or
   when the container cannot be read (the recorder then refuses a textured drawing, and the frame is Apple's). */
static const XenosRasterUnit *unitOf(const uint8_t *state, const XenosGLDState *s, XenosRasterUnit *tu) {
  uint32_t id, k, w;
  if (!hooks.textures || (s->targets[0] != XGS_TARGET_2D && s->targets[0] != XGS_TARGET_RECTANGLE)) return NULL;
  id = xgs32(state + (s->targets[0] == XGS_TARGET_2D ? XGS_S_CONTAINER_2D : XGS_S_CONTAINER));   /* GLEngine's byte order */
  if (id == 0 || (tu->container = hooks.memory(id, 0x200)) == NULL) return NULL;
  tu->id = id;
  w = xgs32(state + XGS_S_UNIT_BIAS);
  memcpy(&tu->unitBias, &w, 4);
  for (k = 0; k < 4; k++) { w = xgs32(state + 0x31c4 + 4 * k); memcpy(&tu->envColor[k], &w, 4); }
  /* r38: unit 1 (g1a, docs/gpu-tiger-gl-stack.md): its 2D container at 4e00 + 0x14 (the rectangles at 4dfc, 4e10, 4e24), colour
     at 3240, LOD bias at 3200 + 0x7c (inferred: inside the unit's block of 0x7c, not seen);
     read only while its GL_TEXTURE_2D is on, else the recorder never looks */
  tu->id1 = 0;
  tu->container1 = NULL;
  if (s->targets[1] == XGS_TARGET_2D && s->targets[0] == XGS_TARGET_2D) {
    const uint32_t id1 = xgs32(state + XGS_S_CONTAINER_2D + XGS_S_CONTAINER_STEP);
    if (id1 != 0 && (tu->container1 = hooks.memory(id1, 0x200)) != NULL) {
      tu->id1 = id1;
      w = xgs32(state + XGS_S_UNIT_BIAS + XGS_S_UNIT);
      memcpy(&tu->unitBias1, &w, 4);
      for (k = 0; k < 4; k++) { w = xgs32(state + 0x31c4 + XGS_S_UNIT + 4 * k); memcpy(&tu->envColor1[k], &w, 4); }
    }
  }
  return tu;
}

static uint32_t act(AppContext *x, XenosAppAction a, uint32_t stock) {
  if (a == XA_DRAW_GPU) return 0;
  if (a == XA_MOVE) {
    XenosRaster *r = x->frame;
    const XenosRasterReason why = r->reason;
    const int redo = x->policy.moveDepth && (!hooks.allowDepth || hooks.depthGpu);   /* r46: depth gpu redoes Apple's clear too */
    int bad;
    r->reason = XR_OK;                                 /* what the frame holds so far, built as a frame */
    bad = hooks.move == NULL || hooks.move(x->context, r, x->policy.moveDepth && !redo) != 0;
    r->reason = why;
    if (!bad && redo) {
      XenosGLDFunction clear = xenos_gld_slots_original(x->context, XR_SLOT_CLEAR);
      if (clear == NULL) bad = 1;
      else clear(x->context, XR_CLEAR_DEPTH, x->clearThird, 0, 0, 0, 0, 0);
    }
    if (bad) fail(x, "app move failed");
    else if (hooks.depthGpu && x->policy.moveDepth && hooks.line) {
      /* r46: the moved part's depth is the GPU's alone: the context, the frame, the recorder's reason */
      const uint32_t words[3] = {x->context, x->policy.frames, (uint32_t)why};
      hooks.line('D', "app depth move", words, 3);
    }
  }
  return stock;
}

/* r40 ("times on"): the frame's time split. From the first call after a frame's end to its end (wall), the part spent inside
   this glue's own work on those calls (hooks: the recorder and the policy; Apple's function runs after the glue returns, so it
   is not in it), and the calls. One accumulator for all contexts: a program with one GL context (Chess, Quake 3) is what it
   is for. */
static uint32_t timesStart, timesHooks, timesCalls;
/* r46l: the last frame end's return (its call's whole time: the submit, the build, the wait and the copy), and the gap from it
   to the next frame's first call (Apple's flush, the program's own work, Apple's work before that call) */
static uint32_t timesEndAt, timesEndCost = 0xFFFFFFFFu, timesGap = 0xFFFFFFFFu;
static int timesEnded;
static uint32_t enterFrame(uint32_t index, const uint32_t *args);

uint32_t xenos_gld_app_enter(uint32_t index, const uint32_t *args) {
  uint32_t t0, result;
  if (!hooks.times || hooks.microseconds == NULL) return enterFrame(index, args);
  t0 = hooks.microseconds();
  if (!timesOpen) {
    timesOpen = 1; timesStart = t0; timesHooks = timesCalls = timesShadow = timesShadowCalls = 0;
    timesGap = timesEnded ? t0 - timesEndAt : 0xFFFFFFFFu;   /* r46l */
  }
  result = enterFrame(index, args);
  if (timesOpen) { timesHooks += hooks.microseconds() - t0; timesCalls++; }
  else {                                               /* r46l: this call ended the frame */
    const uint32_t t1 = hooks.microseconds();
    timesEndCost = t1 - t0; timesEndAt = t1; timesEnded = 1;
  }
  return result;
}

static void timesEnd(uint32_t context, uint32_t frames, int gpu) {
  uint32_t now, words[8];
  if (!hooks.times || hooks.microseconds == NULL || !timesOpen || hooks.line == NULL) return;
  now = hooks.microseconds();
  words[0] = context; words[1] = frames; words[2] = (uint32_t)gpu; words[3] = now - timesStart;
  words[4] = timesHooks; words[5] = timesCalls;
  words[6] = timesGap; words[7] = timesEndCost;        /* r46l: before this frame's first call, and the last frame end's call */
  hooks.line('D', "app times", words, 8);
  {
    /* r46 (G-2): Apple's depth drawing under `depth shadow` (shadowCall: Apple's own function, colour masked), outside the hooks'
       time: the context, the frames, its microseconds, its calls */
    const uint32_t shadow[4] = {context, frames, timesShadow, timesShadowCalls};
    hooks.line('D', "app shadow times", shadow, 4);
  }
  timesOpen = 0;                                       /* the frame's end call and its submit belong to no frame */
}

/* r49: a frame's begin, at its first clear or (`begin draw`) at its first drawing; third is the clear's third argument (a drawing
   passes the one kept). 1: begun on the queue's thread (pipeBegin: the drawing thread's frame flipped under `raster pair`), 2:
   begun in line, 0: not begun (no state or no drawable: Apple's). Moved out of the clear's path unchanged. */
static int beginFrame(AppContext *x, uint32_t context, const uint8_t *state, uint32_t third, int pipeBegin) {
  uint32_t width = 0, height = 0;
  int pictured = 0;
  if (pipeBegin && xenos_gld_app_raster_thread == 3 && x->frames[1] != NULL) {   /* r48f: the other side's queue and frame */
    x->side ^= 1;
    xenos_raster_queue_select(x->side);
    x->frame = x->frames[x->side];
  }
  if (pipeBegin && xenos_raster_queue_call(beginOnPlayer, x, (uint32_t)x->side, 0, 0)) {   /* r48c */
    queuedBy = x; x->queued = 1;
    xenos_app_begin(&x->policy);
    x->late = x->skipNext; x->skipNext = 0;            /* a late refusal seen between frames: this one is skipped too */
    x->clearThird = third;
    x->shadows = 0;
    return 1;
  }
  if (pipeBegin) settle();
  if (state == NULL || hooks.drawable == NULL || !hooks.drawable(context, &width, &height)) {
    static int32_t told;                              /* r26: a clear that begins no frame, the first 4 */
    if (hooks.line && OSAtomicIncrement32(&told) <= 4) {
      const uint32_t words[3] = {context, state != NULL, hooks.drawable != NULL};
      hooks.line('D', "app clear without drawable", words, 3);
    }
    return 0;
  }
  xenos_raster_begin(x->frame, width, height);
  if (hooks.background && hooks.picture != NULL) {     /* r36: the picture a frame without a colour clear starts from */
    uint32_t address = 0, rowBytes = 0;
    if (hooks.picture(context, &address, &rowBytes)) xenos_raster_picture(x->frame, address, rowBytes, hooks.rowsTop), pictured = 1;
  }
  xenos_app_begin(&x->policy);
  x->late = x->skipNext; x->skipNext = 0;              /* r48; r48c */
  if (xenos_gld_app_record_frame && x->policy.frames == xenos_gld_app_record_frame) recordOpen(context, x->frame, pictured);
  if (hooks.line && x->policy.frames <= 64) {          /* r26: each frame's begin (the first 64): Chess began none that ended */
    const uint32_t words[4] = {context, x->policy.frames, width, height};
    hooks.line('D', "app begin", words, 4);
  }
  x->clearThird = third;
  x->shadows = 0;
  return 2;
}

static uint32_t enterFrame(uint32_t index, const uint32_t *args) {
  const uint32_t slot = index % XGS_SLOTS, context = args[0];
  const uint32_t stock = (uint32_t)(uintptr_t)xenos_gld_slot_enter(index);   /* counts the call too */
  static const uint8_t *pointers[XGA_CONTEXTS][kMaxPointers];
  AppContext *x;
  XenosGLDState s;
  XenosGLDRaster rs;
  const uint8_t *state;

  if (hooks.memory == NULL || slot == XGA_SLOT_NOTHING || slot > 32) return stock;   /* not set up: Apple's */
  x = find(context, slot == XR_SLOT_CLEAR);
  if (x == NULL || x->failed) return stock;
  if (x->lateAsync || x->failedAsync) {                /* r48c: what the queue's thread found at a frame's end */
    settle();
    if (x->failedAsync) { x->failedAsync = 0; fail(x, "app submit failed"); return stock; }
    x->lateAsync = 0;
    if (!x->policy.inFrame) x->skipNext = 1;
    else if (x->policy.mode == XA_GPU && !x->policy.moved) x->late = 1;
  }

  if (slot == XGA_SLOT_FINISH || slot == XGA_SLOT_FLUSH || slot == XGA_SLOT_SWAP) {
    if (xenos_gld_app_raster_thread >= 2 && x->policy.inFrame && x->policy.mode == XA_GPU && !x->policy.moved && !x->late &&
        queuedBy == x) {                               /* r48c: the end, build and capture queued; one frame ahead at most */
      const uint32_t number = x->policy.frames;
      if (++threadFrames % 300 == 0 && hooks.line) {
        XenosRasterQueueCounts q;
        xenos_raster_queue_take(&q);
        {
          /* r51a: and the drawings queued without their state, the bytes queued in all */
          const uint32_t words[11] = {x->policy.frames, lateFrames, q.calls, q.refused, q.drains, q.full, q.waitUs, q.busyUs, q.bytes,
                                      q.same, q.written};
          hooks.line('D', "app raster thread", words, 11);
        }
      }
      timesEnd(context, x->policy.frames, 1);
      if (xenos_app_end(&x->policy) == XA_END_SUBMIT) {
        const uint32_t sideSeq = (endsHanded++ << 1) | (uint32_t)x->side;   /* r48f */
        if (!xenos_raster_queue_call(endOnPlayer, x, number, sideSeq, 1)) {
          settle();                                    /* cannot happen (a call is small): the end in line */
          endOnPlayer(x, number, sideSeq);
        }
      }
      if (hooks.frameEnd) hooks.frameEnd(context);
      xenos_raster_queue_ahead(1);
      return stock;
    }
    settle();                                          /* r48 */
    if (!x->policy.inFrame) return stock;
    const uint32_t number = x->policy.frames;          /* r46: the frame's number for capture */
    if (x->late) (void)xenos_app_call(&x->policy, 1, 0);   /* r48: a late refusal: refused, neither moved nor submitted */
    if (xenos_gld_app_raster_thread && ++threadFrames % 300 == 0 && hooks.line) {   /* r48: the thread's counts */
      XenosRasterQueueCounts q;
      xenos_raster_queue_take(&q);
      {
        const uint32_t words[11] = {x->policy.frames, lateFrames, q.calls, q.refused, q.drains, q.full, q.waitUs, q.busyUs, q.bytes,
                                    q.same, q.written};   /* r51a */
        hooks.line('D', "app raster thread", words, 11);
      }
    }
    if (xenos_gld_app_census_frame && x->policy.frames == xenos_gld_app_census_frame) {
      censusReport(context);                           /* r29 */
      censusSlots(context, x->policy.frames);          /* r46o */
    }
    if (xenos_gld_app_census_frame) censusSlotsNote();   /* r46o */
    xenos_raster_end(x->frame);
    if (recordFile && recordContext == context) {      /* r46s */
      rec32('E'); rec32((uint32_t)x->frame->reason); rec32(x->frame->batches); rec32(x->frame->vertices); rec32(x->frame->textures);
      rec32(x->frame->textureBytes);
      fclose(recordFile);
      recordFile = NULL;
      xenos_gld_app_record_frame = 0;
    }
    {
      const int wasGpu = x->policy.mode == XA_GPU && !x->policy.moved;
      if (!wasGpu && hooks.line) {                     /* A1b: an Apple frame and the recorder's reasons (G-03's, texture) */
        uint32_t words[7] = {context, x->policy.frames, (uint32_t)x->frame->reason, (uint32_t)x->frame->textureReason,
                             (uint32_t)x->policy.moved, 0, 0};
        if (x->frame->reason == XR_DEPTH_RANGE || (x->frame->reason == XR_TEXTURE && x->frame->textureReason == XT_PROJECTIVE))
          memcpy(&words[5], &xenos_raster_refused_z, 4);   /* r25: the z's float bits; r27: the q's */
        if (x->frame->reason == XR_TEXTURE && x->frame->textureReason == XT_PROJECTIVE)
          memcpy(&words[6], &xenos_raster_refused_w, 4);   /* r28: and its 1/w */
        if (x->frame->reason == XR_NO_CLEAR) words[5] = x->frame->noClearAt;   /* r53d: which check (XR_NC_*) */
        hooks.line('D', "app apple frame", words, 7);
        levelsWhere(context, x->policy.frames, x->frame);
      }
    }
    {
      const int gpuNext = x->policy.mode == XA_GPU && !x->policy.moved;
      timesEnd(context, x->policy.frames, gpuNext);
    }
    if (xenos_app_end(&x->policy) == XA_END_SUBMIT) {
      if (hooks.line) {                                /* A1b: which frames the GPU drew, and with how many textures */
        const uint32_t words[5] = {context, x->policy.frames, x->frame->textures, x->frame->textureBytes, x->shadows};
        hooks.line('D', "app frame", words, 5);
        if (x->frame->chainArea > 0) {               /* r41: decision 41's band: chain pixels, of them near a switch, per mille */
          const uint32_t band[4] = {context, x->policy.frames, (uint32_t)(x->frame->chainArea + 0.5),
                                    (uint32_t)(1000 * x->frame->bandArea / x->frame->chainArea + 0.5)};
          hooks.line('D', "app band", band, 4);
        }
      }
      if (hooks.submit == NULL || hooks.submit(context, x->frame) != 0) fail(x, "app submit failed");
    } else if (hooks.appleEnd) hooks.appleEnd(context);   /* r53g: Apple's frame (the full screen's end seen) */
    if (hooks.capture) hooks.capture(context, number);   /* r46 */
    return stock;                                      /* Apple's finish, flush or swap runs in every case */
  }

  state = hooks.memory(word(context + XENOS_GLD_STATE_AT), kStateBytes);
  if (slot == XR_SLOT_CLEAR) {
    XenosRasterReason why;
    /* r48b (row 189's sample: 15.6 % of the game thread waited at Quake 3's second view's clear): a clear inside a frame
       whose drawings are queued is queued too; others settle first */
    const int queueable = xenos_gld_app_raster_thread && x->policy.inFrame && x->policy.mode == XA_GPU && !x->policy.moved &&
                          queuedBy == x && state != NULL && recordFile == NULL &&
                          !(xenos_gld_app_census_frame && x->policy.frames == xenos_gld_app_census_frame);
    /* r48c: a GPU frame's begin queued (the drawable, the frame's begin and its picture on the queue's thread) */
    const int pipeBegin = xenos_gld_app_raster_thread >= 2 && !x->policy.inFrame && x->policy.mode == XA_GPU && state != NULL &&
                          !xenos_gld_app_record_frame && !xenos_gld_app_census_frame && (queuedBy == x || queuedBy == NULL) &&
                          queueStart() == 0;
    int queued = 0;
    if (!queueable && !pipeBegin) settle();            /* r48 */
    if (x->late && x->policy.inFrame) return 0;        /* r48: the rest of a skipped frame */
    if (!x->policy.inFrame) {                          /* r49: the begin, shared with `begin draw` */
      const int begun = beginFrame(x, context, state, args[2], pipeBegin);
      if (begun == 0) return stock;
      if (begun == 1 && x->late) return 0;
    }
    if (state == NULL) return act(x, xenos_app_call(&x->policy, 1, 0), stock);
    xenos_gld_read_state(state, &s);
    xenos_gld_read_raster(state, &rs);
    if (xenos_gld_app_census_frame && x->policy.frames == xenos_gld_app_census_frame) censusAdd(slot, &s, &rs, args[1], 0);
    if (queueable || (pipeBegin && queuedBy == x)) {   /* r48b: answered "taken"; a refusal comes late; r48c: the first clear */
      queued = xenos_raster_queue_clear(x->frame, args[1], &s, &rs, NULL);
      if (!queued) { settle(); if (x->late) return 0; }
    }
    why = queued ? XR_OK : xenos_raster_clear(x->frame, args[1], &s, &rs);
    if (recordFile && recordContext == context) { rec32('C'); rec32(slot); rec32(args[1]); recState(&s, &rs); rec32((uint32_t)why); }
    {
      const uint32_t kept = args[1] & (XR_CLEAR_DEPTH | XR_CLEAR_STENCIL);    /* S1: Apple's stencil kept in step as its depth */
      const uint32_t to = act(x, xenos_app_call(&x->policy, why != XR_OK, kept != 0), stock);
      if (to == 0 && hooks.depthShadow && kept) {      /* r20: Apple clears its depth too; S1: and its stencil */
        ((XenosGLDFunction)(uintptr_t)stock)(context, kept, args[2], args[3], args[4], args[5], args[6], args[7]);
        x->shadows++;
      }
      return to;
    }
  }
  if (!x->policy.inFrame && hooks.beginDraw && hooks.background && state != NULL &&
      ((slot >= XR_SLOT_POLYGON && slot <= XR_SLOT_QUAD_STRIP) || slot == XR_SLOT_POINTERS)) {
    /* r49 (`begin draw`): a drawing before any clear begins the frame (the drawable's picture first); others stay Apple's */
    const int pipeBegin = xenos_gld_app_raster_thread >= 2 && x->policy.mode == XA_GPU && !xenos_gld_app_record_frame &&
                          !xenos_gld_app_census_frame && (queuedBy == x || queuedBy == NULL) && queueStart() == 0;
    if (!pipeBegin) settle();
    if (beginFrame(x, context, state, x->clearThird, pipeBegin) == 1 && x->late) return 0;
  }
  if (x->late && x->policy.inFrame) return 0;          /* r48: the rest of a skipped frame */
  if (!x->policy.inFrame) {                            /* no clear yet: Apple's, as G-03 says */
    if (xenos_gld_app_raster_thread == 2 && queuedBy == x && hooks.appleDrew) {   /* r48c: in the queue's order */
      if (!xenos_raster_queue_call(appleDrewOnPlayer, x, 0, 0, 0)) { settle(); hooks.appleDrew(context); }
      return stock;
    }
    settle();                                          /* r48 */
    if (hooks.appleDrew) hooks.appleDrew(context);     /* r46 */
    return stock;
  }
  {
    const uint8_t **list = pointers[x - contexts];
    XenosRasterUnit tu;
    uint32_t count = 0;
    int refused = 1, depth = 0, writes = 0;
    uint32_t to;
    if (state != NULL && vertices(slot, args, list, &count)) {
      xenos_gld_read_state(state, &s);
      xenos_gld_read_raster(state, &rs);
      if (xenos_gld_app_census_frame && x->policy.frames == xenos_gld_app_census_frame) censusAdd(slot, &s, &rs, 0, count);
      /* S1: a stencil test counts as depth for the policy (a frame using it is taken only with the shadow on), and a drawing
         that can change stencil (the test on, a write mask, an operation other than KEEP) is shadowed as a depth write */
      depth = s.depthTest != 0 || s.stencilTest != 0;
      writes = (s.depthTest && rs.depthMask) ||
               (s.stencilTest && (rs.stencilWriteMask & 0xff) &&
                (rs.stencilFail != 0x1e00 || rs.stencilDepthFail != 0x1e00 || rs.stencilPass != 0x1e00));
      {
        const XenosRasterUnit *u = unitOf(state, &s, &tu);
        const int stateRefused = (depth && !hooks.allowDepth) || (s.stencilTest && hooks.depthGpu);   /* r46: depth gpu takes no stencil */
        XenosRasterReason drew;
        if (xenos_gld_app_raster_thread && x->policy.mode == XA_GPU && !x->policy.moved && !stateRefused && recordFile == NULL &&
            !(xenos_gld_app_census_frame && x->policy.frames == xenos_gld_app_census_frame) && (queuedBy == x || queuedBy == NULL) &&
            queueStart() == 0) {   /* r48: queued, answered "taken"; settled later; r48b: 8 MiB (row 189: 4 MiB full); r48c: 16 in a pipeline */
          int put = xenos_raster_queue_draw(x->frame, slot, list, count, &s, &rs, u, NULL);
          if (!put) { settle(); if (!x->late) put = xenos_raster_queue_draw(x->frame, slot, list, count, &s, &rs, u, NULL); }
          if (x->late) return 0;
          if (put) {
            queuedBy = x; x->queued = 1;
            {
              const uint32_t to = act(x, xenos_app_call(&x->policy, 0, depth), stock);
              if (to == 0 && hooks.depthShadow && writes) {
                x->shadowStock = stock;
                x->shadowMask = (uint8_t *)(uintptr_t)state + XGS_S_COLOR_MASK;
                return (uint32_t)(uintptr_t)shadowCall;
              }
              return to;
            }
          }
        }
        settle();                                      /* r48: in line; the frame's queued drawings first */
        if (x->late) return 0;
        drew = xenos_raster_draw(x->frame, slot, list, count, &s, &rs, u);
        refused = drew != XR_OK || stateRefused;
        if (recordFile && recordContext == context) {   /* r46s */
          uint32_t k;
          if (u) { recTexels(u->container); recTexels(u->container1); }   /* r53f */
          rec32('D'); rec32(slot); rec32(count); recState(&s, &rs); rec32(u != NULL);
          if (u) {
            rec32(u->id); recF(u->unitBias); for (k = 0; k < 4; k++) recF(u->envColor[k]);
            rec32(u->id1); recF(u->unitBias1); for (k = 0; k < 4; k++) recF(u->envColor1[k]);
            fwrite(u->container, 1, XR_RECORD_CONTAINER, recordFile);
            rec32(u->container1 != NULL);
            if (u->container1) fwrite(u->container1, 1, XR_RECORD_CONTAINER, recordFile);
          }
          for (k = 0; k < count; k++) fwrite(list[k], 1, XR_RECORD_VERTEX, recordFile);
          rec32((uint32_t)drew);
        }
      }
    }
    settle();                                          /* r48: no state or no vertices: in line, after the queued drawings */
    if (x->late) return 0;
    if (refused && hooks.line) {
      /* r32 (queue 123): a refused drawing, the first 16 of the program: its slot and arguments, whether its vertices were read,
         the recorder's reason, depth (Chess's frames were refused with the recorder's reason 0) */
      static int32_t told;
      if (OSAtomicIncrement32(&told) <= 16) {
        const uint32_t words[9] = {context, x->policy.frames, slot, args[1], args[2], args[3], count, (uint32_t)x->frame->reason,
                                   (uint32_t)depth | (uint32_t)hooks.allowDepth << 1};
        hooks.line('D', "app refused call", words, 9);
        levelsWhere(context, x->policy.frames, x->frame);
      }
      /* r50c (row 201: the key prompt's and the main menu's frames have no clear, and their first refused drawing tests depth):
         a refused drawing with depth or stencil on, the first 16 of the program: the depth test, function and write mask, the
         stencil test, its function and write mask, the frame's reason (decides whether way (a), ALWAYS with writes off, fits) */
      if (depth) {
        static int32_t toldDepth;
        if (OSAtomicIncrement32(&toldDepth) <= 16) {
          const uint32_t words[9] = {context, x->policy.frames, slot, s.depthTest, rs.depthFunc, rs.depthMask, s.stencilTest,
                                     rs.stencilWriteMask, (uint32_t)x->frame->reason};
          hooks.line('D', "app refused depth", words, 9);
        }
      }
      /* r37: the texture state of a drawing refused XR_TEXTURE (the first 16 of the program): the three units' target words
         and environment words (mode in the high half) as GLEngine's state holds them, and the texture reason; whether row
         139's refusals are unit 1 (the lightmaps of Quake 3, inferred) is read from it */
      if (state != NULL && x->frame->reason == XR_TEXTURE) {
        static int32_t toldState;
        if (OSAtomicIncrement32(&toldState) <= 16) {
          uint32_t words[9], u;
          words[0] = context; words[1] = x->policy.frames; words[2] = (uint32_t)x->frame->textureReason;
          for (u = 0; u < 3; u++) {
            words[3 + u] = xgs32(state + XGS_S_TARGETS + u * XGS_S_UNIT);
            words[6 + u] = xgs32(state + XGS_S_ENV + u * XGS_S_UNIT);
          }
          hooks.line('D', "app refused state", words, 9);
          if (count > 0 && list[0] != NULL) {          /* r37: the first vertex's words from 0x80 (unit 0's s, t, r, q at 0x80;
                                                          where unit 1's coordinates lie is not known) */
            uint32_t v[17];
            v[0] = x->policy.frames;
            for (u = 0; u < 16; u++) v[1 + u] = xgs32(list[0] + 0x80 + 4 * u);
            hooks.line('D', "app refused vertex", v, 17);
          }
        }
      }
    }
    to = act(x, xenos_app_call(&x->policy, refused || x->frame->reason != XR_OK, depth), stock);
    if (to == 0 && hooks.depthShadow && writes) {      /* r20: Apple draws its depth, colour masked, through shadowCall */
      x->shadowStock = stock;
      x->shadowMask = (uint8_t *)(uintptr_t)state + XGS_S_COLOR_MASK;
      return (uint32_t)(uintptr_t)shadowCall;
    }
    return to;
  }
}

const XenosAppPolicy *xenos_gld_app_policy(uint32_t context) {
  AppContext *x = find(context, 0);
  return x ? &x->policy : NULL;
}

static uint32_t quietDrains;

void xenos_gld_app_quiet(void) {
  if (xenos_gld_app_raster_thread < 2 || !xenos_raster_queue_pending() || xenos_raster_queue_on_player()) return;
  quietDrains++;
  xenos_raster_queue_drain();
  if (hooks.line && (quietDrains & (quietDrains - 1)) == 0) {          /* 1, 2, 4, 8, ...: how often it waits */
    const uint32_t words[1] = {quietDrains};
    hooks.line('D', "app quiet drain", words, 1);
  }
}

void xenos_gld_app_forget(uint32_t context) {
  AppContext *x = find(context, 0);
  if (x == NULL) return;
  settle();                                            /* r48 */
  if (hooks.line) {
    const XenosAppPolicy *p = &x->policy;
    const uint32_t words[7] = {context, p->frames, p->gpuFrames, p->stockFrames, p->moves, p->depthMoves, p->entries};
    hooks.line('D', "app counts", words, 7);
  }
  pthread_mutex_lock(&lock);
  x->context = 0;                                      /* the frame's memory stays for the next context */
  pthread_mutex_unlock(&lock);
}
