/*
 * test-gld-app: the app variant's glue (xenos_gld_app.c) through the app form of the slot stubs (gld_slot_stubs.sh ... app),
 * on the G5. A fake Apple renderer: one function per slot that logs (slot, context) and returns 0x5a5a. GLEngine is played
 * by calling the dispatch table's words, as GLEngine does, with a context whose word +0xd8 points to a state block and with
 * 256-byte vertices. The submit and move hooks check the frame they are given and log. Checked per frame: which calls
 * reached Apple's functions, which stubs returned 0 without calling them, how many submits and moves, and the counts.
 * Programs: all takeable; a refused call (lines) in the middle of a GPU frame; the depth test on with depth off; a toggle
 * every frame; drawings before any clear; two contexts at once.
 *   make-gld.sh builds and runs it.
 */
#include "xenos_gld_app.h"
#include "xenos_gld_slots.h"
#include "xenos_raster_queue.h"   /* r48 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned checks, failures;
static void expectNow(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}
/* r48c: under `raster pipeline` (TEST_RASTER_THREAD=2) the queue's thread plays the last frame's end and build after the frame's
   end returns: every check first lets it finish (the comma sequences the drain before the condition is evaluated) */
#define expect(ok, what, a, b) (xenos_raster_queue_drain(), expectNow((ok), (what), (a), (b)))

/* ---- the fake renderer ---- */
enum { kSlots = 33, kLog = 4096 };
static struct { uint32_t slot, context; } logged[kLog];
static unsigned logCount;
static uint32_t lastClearMask;
static uint32_t maskSeen[33];          /* r20: GLEngine's colour mask (8 red .. 1 alpha) as Apple's function saw it */
static uint32_t maskOf(uint32_t record) {
  const uint8_t *r = (const uint8_t *)(uintptr_t)record, *st;
  st = (const uint8_t *)(uintptr_t)((uint32_t)r[XGS_C_STATE] << 24 | (uint32_t)r[XGS_C_STATE + 1] << 16 | (uint32_t)r[XGS_C_STATE + 2] << 8 | r[XGS_C_STATE + 3]);
  return (st[XGS_S_COLOR_MASK] ? 8u : 0) | (st[XGS_S_COLOR_MASK + 1] ? 4u : 0) | (st[XGS_S_COLOR_MASK + 2] ? 2u : 0) | (st[XGS_S_COLOR_MASK + 3] ? 1u : 0);
}
#define FAKE(n) static uint32_t f##n(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) { \
    (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; \
    if (n == 1) lastClearMask = b; \
    maskSeen[n] = maskOf(a); \
    if (logCount < kLog) { logged[logCount].slot = n; logged[logCount].context = a; logCount++; } return 0x5a5a; }
FAKE(0) FAKE(1) FAKE(2) FAKE(3) FAKE(4) FAKE(5) FAKE(6) FAKE(7) FAKE(8) FAKE(9) FAKE(10) FAKE(11) FAKE(12) FAKE(13) FAKE(14)
FAKE(15) FAKE(16) FAKE(17) FAKE(18) FAKE(19) FAKE(20) FAKE(21) FAKE(22) FAKE(23) FAKE(24) FAKE(25) FAKE(26) FAKE(27) FAKE(28)
FAKE(29) FAKE(30) FAKE(31) FAKE(32)
static XenosGLDFunction fakes[kSlots] = {f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18,
                                         f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31, f32};
static int isStock(uint32_t address) {
  for (unsigned i = 0; i < kSlots; i++) if ((uint32_t)(uintptr_t)fakes[i] == address) return 1;
  return 0;
}
static unsigned stockCalls(uint32_t slot, uint32_t context) {
  unsigned n = 0;
  for (unsigned i = 0; i < logCount; i++) n += logged[i].slot == slot && logged[i].context == context;
  return n;
}

/* ---- GLEngine's side ---- */
typedef struct {
  uint8_t record[0x100];             /* the renderer context: +0xd8 the state's address */
  uint8_t state[0x8000];
  uint32_t table[64];
  uint8_t vertices[64 * 256];
  uint32_t pointerList[64];
} Ctx;
static Ctx ctxA, ctxB;
static uint32_t addr(const void *p) { return (uint32_t)(uintptr_t)p; }
static void put32(uint8_t *p, uint32_t w) { p[0] = (uint8_t)(w >> 24); p[1] = (uint8_t)(w >> 16); p[2] = (uint8_t)(w >> 8); p[3] = (uint8_t)w; }
static void put16(uint8_t *p, uint32_t w) { p[0] = (uint8_t)(w >> 8); p[1] = (uint8_t)w; }
static void putF(uint8_t *p, float f) { uint32_t w; memcpy(&w, &f, 4); put32(p, w); }

static void plainState(Ctx *c) {
  uint8_t *s = c->state;
  memset(s, 0, sizeof c->state);
  for (int i = 0; i < 4; i++) s[XGS_S_COLOR_MASK + i] = 1;
  put16(s + XGS_S_POLYGON_FRONT, 0x1b02); put16(s + XGS_S_POLYGON_BACK, 0x1b02);
  put16(s + XGS_S_SHADE, 0x1d01);
  put16(s + XGS_S_BLEND_SRC_RGB, 1); put16(s + XGS_S_BLEND_SRC_A, 1);
  put16(s + XGS_S_DEPTH_FUNC, 0x201); s[XGS_S_DEPTH_MASK] = 1;
  put16(s + XGS_S_BLEND_EQUATION_RGB, 0x8006); put16(s + XGS_S_BLEND_EQUATION_ALPHA, 0x8006);
  putF(s + XGS_S_DEPTH_FAR, 1);
  for (int i = 0; i < 4; i++) putF(s + XGS_S_CLEAR_COLOR + 4 * i, i == 3 ? 1.0f : 0.25f);
  putF(s + XGS_S_CLEAR_DEPTH, 1);
}
static void makeCtx(Ctx *c) {
  memset(c, 0, sizeof *c);
  plainState(c);
  put32(c->record + XGS_C_STATE, addr(c->state));
  for (unsigned i = 0; i < kSlots; i++) c->table[i] = (uint32_t)(uintptr_t)fakes[i];
  for (int v = 0; v < 64; v++) {     /* small triangles inside a 64 x 64 drawable, colours, z 0.5, w 1 */
    uint8_t *p = c->vertices + v * 256;
    putF(p, (float)(4 + (v % 3) * 20 + v % 7)); putF(p + 4, (float)(4 + (v / 3 % 3) * 18)); putF(p + 8, 0.5f); putF(p + 12, 1);
    for (int k = 0; k < 4; k++) putF(p + 0x30 + 4 * k, k == 3 ? 1.0f : (float)((v + k) % 4) / 3.0f);
    putF(p + 0x8c, 1);
    putF(p + 0x9c, 1);                                 /* r38: unit 1's q */
    c->pointerList[v] = addr(p);
  }
}
static uint32_t call(Ctx *c, uint32_t slot, uint32_t b, uint32_t n) {
  return ((XenosGLDFunction)(uintptr_t)c->table[slot])(addr(c->record), b, n, 0, 0, 0, 0, 0);
}
static uint32_t clear(Ctx *c) { return call(c, XR_SLOT_CLEAR, XR_CLEAR_COLOR | XR_CLEAR_DEPTH, 0); }
static uint32_t triangles(Ctx *c, uint32_t n) { return call(c, XR_SLOT_TRIANGLES, addr(c->vertices), 3 * n); }
/* r34: a fan in the generic renderer's three-word form (queue 135): the centre, the rest from vertex 1, the rest's count */
static uint32_t fan3(Ctx *c, uint32_t rest) {
  return ((XenosGLDFunction)(uintptr_t)c->table[XR_SLOT_FAN])(addr(c->record), addr(c->vertices), addr(c->vertices + 256), rest,
                                                               0, 0, 0, 0);
}
static uint32_t lines(Ctx *c) { return call(c, 7, addr(c->vertices), 2); }
static uint32_t flush(Ctx *c) { return call(c, XGA_SLOT_FLUSH, 0, 0); }

/* ---- hooks ---- */
static const uint8_t *memory(uint32_t address, uint32_t bytes) { (void)bytes; return (const uint8_t *)(uintptr_t)address; }
static int drawable(uint32_t context, uint32_t *w, uint32_t *h) { (void)context; *w = 64; *h = 64; return 1; }
static uint8_t windowPicture[64 * 64 * 4];   /* r36: the drawable's buffer */
static unsigned pictureAsks;
static int picture(uint32_t context, uint32_t *address, uint32_t *rowBytes) {
  (void)context; pictureAsks++; *address = addr(windowPicture); *rowBytes = 64 * 4; return 1;
}
static unsigned submits, moves, moveDepths, lastMoveVertices, lastSubmitVertices, badFrames;
static int failSubmit;
static unsigned lastSubmitTextures;
static int submit(uint32_t context, XenosRaster *r) {
  (void)context;
  submits++; lastSubmitVertices = r->vertices; lastSubmitTextures = r->textures;
  if (r->reason != XR_OK || !r->cleared || r->batches == 0) badFrames++;
  return failSubmit;
}
static int move(uint32_t context, XenosRaster *r, int depth) {
  (void)context;
  moves++; moveDepths += depth != 0; lastMoveVertices = r->vertices;
  if (r->reason != XR_OK) badFrames++;
  return 0;
}
static uint32_t clockHook(void) { static uint32_t t; return t += 1000; }
/* r40: the "app times" lines: their count and the last one's words */
static unsigned timesLines, shadowLines, depthMoveLines;
static uint32_t timesWords[8], shadowWords[4];
static unsigned timesNoGap;
static uint32_t censusSlotCalls[64], censusSlotLines, censusSlotFrame;   /* r46o */                    /* r46l: lines with no frame end before them */
static void line(char kind, const char *name, const uint32_t *words, unsigned count) {
  (void)kind;
  if (!strcmp(name, "app times") && count == 8) {
    timesLines++; memcpy(timesWords, words, sizeof timesWords);
    timesNoGap += words[6] == 0xFFFFFFFFu && words[7] == 0xFFFFFFFFu;
  }
  if (!strcmp(name, "app depth move") && count == 3) depthMoveLines++;   /* r46 */
  if (!strcmp(name, "app census slot") && count == 4 && words[2] < 64) {   /* r46o */
    censusSlotLines++; censusSlotCalls[words[2]] += words[3]; censusSlotFrame = words[1];
  }
  if (!strcmp(name, "app shadow times") && count == 4) { shadowLines++; memcpy(shadowWords, words, sizeof shadowWords); }   /* r46 */
}
static uint32_t fakeNow;
static uint32_t fakeMicroseconds(void) { return fakeNow += 7; }   /* each reading 7 later */
static int setupTimes;

static int setupTextures;                    /* A1b: "textures on" */
static int setupShadow;                      /* r20: "depth shadow" */
static int setupDepthGpu;                    /* r46: "depth gpu" */
static int setupCapture;                     /* r46: "capture N" */
static int setupAppleDrew;                   /* r46: "background last" */
static unsigned appleDrewCalls;
static void appleDrewHook(uint32_t context) { (void)context; appleDrewCalls++; }
static unsigned captureCalls;
static uint32_t captureFrames[8];
static void captureHook(uint32_t context, uint32_t frame) { (void)context; if (captureCalls < 8) captureFrames[captureCalls] = frame; captureCalls++; }
static int setupAppleEnd;                    /* r53g: the Apple frame's end hook */
static unsigned appleEndCalls, appleEndSubmits[8];
static void appleEndHook(uint32_t context) { (void)context; if (appleEndCalls < 8) appleEndSubmits[appleEndCalls] = submits; appleEndCalls++; }
static int setupBackground;                  /* r36: "background on" */
static int setupBeginDraw;                   /* r49: "begin draw" */
static unsigned sums;
static uint32_t pictureSum(uint32_t context) { (void)context; sums++; return 7; }   /* r20b: the check's path, unchanged picture */
static void setup(int allowDepth) {
  XgsHooks sh = {isStock, line, clockHook};
  XgaHooks ah;
  memset(&ah, 0, sizeof ah);
  ah.memory = memory; ah.drawable = drawable; ah.submit = submit; ah.move = move; ah.line = line;
  ah.enter = 2; ah.backoffCap = 16; ah.forgive = 64; ah.allowDepth = allowDepth; ah.textures = setupTextures;
  ah.depthShadow = setupShadow;
  ah.depthGpu = setupDepthGpu;
  ah.capture = setupCapture ? captureHook : NULL;
  ah.appleDrew = setupAppleDrew ? appleDrewHook : NULL;
  ah.appleEnd = setupAppleEnd ? appleEndHook : NULL;
  ah.pictureSum = setupShadow ? pictureSum : NULL;
  ah.picture = picture; ah.background = setupBackground; ah.rowsTop = 1;
  ah.beginDraw = setupBeginDraw;
  ah.microseconds = setupTimes ? fakeMicroseconds : NULL; ah.times = setupTimes;
  xenos_gld_slots_setup(&sh);
  xenos_gld_app_setup(&ah);
}
static void reset(Ctx *c) {
  xenos_gld_app_forget(addr(c->record));
  xenos_gld_slots_forget(addr(c->record));
  makeCtx(c);
  xenos_gld_slots_take(addr(c->record), c->table);
  logCount = 0; submits = moves = moveDepths = badFrames = 0;
}

int main(void) {
  uint32_t A;
  setup(0);
  if (getenv("TEST_RASTER_THREAD")) xenos_gld_app_raster_thread = atoi(getenv("TEST_RASTER_THREAD"));   /* r48; r48c: 2 the pipeline */
  if (getenv("TEST_QUEUE_SAME")) xenos_raster_queue_same = atoi(getenv("TEST_QUEUE_SAME"));   /* r51a: conf `queue same` */
  makeCtx(&ctxA); makeCtx(&ctxB);
  A = addr(ctxA.record);

  /* 1. all takeable: frames 1 and 2 Apple's, 3 to 20 the GPU's (enter 2) */
  reset(&ctxA);
  for (int f = 0; f < 20; f++) {
    const unsigned before = logCount;
    uint32_t rc = clear(&ctxA), rt = triangles(&ctxA, 2), rf = flush(&ctxA);
    const int gpu = f >= 2;
    expect(rc == (gpu ? 0u : 0x5a5au) && rt == (gpu ? 0u : 0x5a5au), "all takeable: the stubs' answers", f, (long)rt);
    expect(rf == 0x5a5a, "flush always reaches Apple's", f, (long)rf);
    expect(logCount - before == (gpu ? 1u : 3u), "all takeable: Apple's calls per frame", f, (long)(logCount - before));
  }
  expect(submits == 18 && moves == 0 && badFrames == 0, "all takeable: 18 submits, no move", (long)submits, (long)moves);
  expect(lastSubmitVertices == 6, "a submitted frame holds its 2 triangles", (long)lastSubmitVertices, 6);
  expect(xenos_gld_slots_count(XR_SLOT_TRIANGLES) >= 20, "the stubs still count", (long)xenos_gld_slots_count(XR_SLOT_TRIANGLES), 20);
  {
    const XenosAppPolicy *p = xenos_gld_app_policy(A);
    expect(p && p->gpuFrames == 18 && p->stockFrames == 2 && p->entries == 1, "all takeable: the policy's counts", p ? (long)p->gpuFrames : -1, 18);
  }

  /* 2. a refused call (lines) in the middle of a GPU frame: one move with the 2 triangles before it, Apple draws the rest */
  reset(&ctxA);
  for (int f = 0; f < 3; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
  {
    const unsigned before = logCount;
    uint32_t rc = clear(&ctxA), r1 = triangles(&ctxA, 2), rl = lines(&ctxA), r2 = triangles(&ctxA, 1);
    flush(&ctxA);
    expect(rc == 0 && r1 == 0, "the GPU frame's first calls", (long)rc, (long)r1);
    expect(rl == 0x5a5a && r2 == 0x5a5a, "after the move Apple draws", (long)rl, (long)r2);
    expect(moves == 1 && lastMoveVertices == 6, "one move with what came before", (long)moves, (long)lastMoveVertices);
    expect(moveDepths == 0, "depth off: the move takes no depth readback", (long)moveDepths, 0);
    expect(stockCalls(XR_SLOT_CLEAR, A) == 2 + 1 && logged[before].slot == XR_SLOT_CLEAR && lastClearMask == XR_CLEAR_DEPTH,
           "depth off: Apple's clear redoes the depth (depth bit only) before the rest", (long)stockCalls(XR_SLOT_CLEAR, A), (long)lastClearMask);
    expect(stockCalls(7, A) == 1 && logCount - before == 4, "Apple got the depth clear, lines, the last triangles and flush", (long)(logCount - before), 4);
    expect(submits == 1, "the moved frame is not submitted", (long)submits, 1);
  }
  {   /* the back-off: the first move holds off `enter` (2) frames (it doubles for the next move), then 2 clean frames */
    unsigned firstGpu = 0;
    for (int f = 1; f <= 12 && !firstGpu; f++) {
      if (clear(&ctxA) == 0) firstGpu = (unsigned)f;
      triangles(&ctxA, 1); flush(&ctxA);
    }
    expect(firstGpu == 3, "back on the GPU after the back-off", (long)firstGpu, 3);
  }
  {   /* a colour-only clear: after the back-off, a move without depth */
    unsigned m = moves, clears = stockCalls(XR_SLOT_CLEAR, A);
    call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_COLOR, 0); triangles(&ctxA, 1); lines(&ctxA); flush(&ctxA);
    expect(moves == m + 1 && moveDepths == 0 && stockCalls(XR_SLOT_CLEAR, A) == clears, "colour-only clear: a move without depth, no redo",
           (long)(moves - m), (long)stockCalls(XR_SLOT_CLEAR, A));
  }

  /* 3. depth test on, depth off (the first console form): never the GPU's */
  reset(&ctxA);
  ctxA.state[XGS_S_DEPTH_TEST] = 1;
  for (int f = 0; f < 20; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
  expect(submits == 0 && moves == 0 && stockCalls(XR_SLOT_TRIANGLES, A) == 20, "depth on, depth off: all Apple's", (long)submits, (long)moves);

  /* 3b. r20, depth shadow: depth frames on the GPU; each depth-writing drawing also reaches Apple's with the colour masked,
     each depth clear as a depth-only clear; a move in a depth frame takes the colour only */
  setupShadow = 1; setup(1);
  reset(&ctxA);
  ctxA.state[XGS_S_DEPTH_TEST] = 1;
  for (int f = 0; f < 6; f++) {
    const unsigned before = logCount;
    uint32_t rc, rt, rf;
    lastClearMask = 0; maskSeen[XR_SLOT_TRIANGLES] = 99;
    rc = clear(&ctxA); rt = triangles(&ctxA, 2); rf = flush(&ctxA);
    if (f < 2) { expect(rc == 0x5a5a && rt == 0x5a5a && logCount - before == 3, "shadow: Apple's first frames", f, (long)(logCount - before)); continue; }
    expect(rc == 0, "shadow: the clear is the GPU's", f, (long)rc);
    expect(lastClearMask == XR_CLEAR_DEPTH, "shadow: Apple clears its depth alone", f, (long)lastClearMask);
    expect(rt == 0x5a5a && maskSeen[XR_SLOT_TRIANGLES] == 0, "shadow: Apple drew the triangles with the colour masked", f, (long)maskSeen[XR_SLOT_TRIANGLES]);
    expect(maskOf(A) == 15, "shadow: the colour mask is back after the call", f, (long)maskOf(A));
    expect(rf == 0x5a5a && logCount - before == 3, "shadow: Apple's calls (depth clear, triangles, flush)", f, (long)(logCount - before));
  }
  expect(submits == 4 && moves == 0 && badFrames == 0, "shadow: 4 submits", (long)submits, (long)moves);
  expect(sums == 8, "shadow: the first 4 drawing shadows summed before and after", (long)sums, 8);
  {   /* a refused call in a depth GPU frame: a move with depth, no redo clear */
    const unsigned clears = stockCalls(XR_SLOT_CLEAR, A);
    clear(&ctxA); triangles(&ctxA, 1); lines(&ctxA); triangles(&ctxA, 1); flush(&ctxA);
    expect(moves == 1 && moveDepths == 1, "shadow: the move carries depth", (long)moves, (long)moveDepths);
    expect(stockCalls(XR_SLOT_CLEAR, A) == clears + 1, "shadow: only the shadow's depth clear, no redo", (long)(stockCalls(XR_SLOT_CLEAR, A) - clears), 1);
    expect(maskSeen[XR_SLOT_TRIANGLES] == 15 && maskOf(A) == 15, "shadow: after the move Apple draws in colour", (long)maskSeen[XR_SLOT_TRIANGLES], 15);
  }
  {   /* depth test on, depth writes off: the GPU's alone, no shadow */
    reset(&ctxA);
    ctxA.state[XGS_S_DEPTH_TEST] = 1;
    for (int f = 0; f < 4; f++) {   /* the depth cleared with writes on (the recorder needs it), the drawings with writes off */
      ctxA.state[XGS_S_DEPTH_MASK] = 1; clear(&ctxA);
      ctxA.state[XGS_S_DEPTH_MASK] = 0; triangles(&ctxA, 1); flush(&ctxA);
    }
    ctxA.state[XGS_S_DEPTH_MASK] = 1;
    expect(stockCalls(XR_SLOT_TRIANGLES, A) == 2 && submits == 2, "shadow: no depth writes, no shadow drawing", (long)stockCalls(XR_SLOT_TRIANGLES, A), (long)submits);
  }
  {   /* no depth test: as before, nothing reaches Apple's but the flush (the clear still writes depth: shadowed) */
    reset(&ctxA);
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
    expect(stockCalls(XR_SLOT_TRIANGLES, A) == 2 && submits == 2, "shadow: no depth test, no shadow drawing", (long)stockCalls(XR_SLOT_TRIANGLES, A), (long)submits);
  }
  {   /* S1: Chess's stencil mark (queue 121): ALWAYS, KEEP/KEEP/REPLACE, depth off. The stencil clear reaches Apple's with the
         depth clear, the stencil-writing drawing is shadowed (colour masked); a stencil test that keeps (all KEEP) is not */
    static const uint16_t front[4] = {0x207, 0x1e00, 0x1e00, 0x1e01};
    reset(&ctxA);
    ctxA.state[XGS_S_STENCIL_TEST] = 1;
    for (int k = 0; k < 4; k++)
      for (int side = 0; side < 2; side++) {
        uint8_t *p = ctxA.state + XGS_S_STENCIL_FUNC + 2 * k + side * XGS_S_STENCIL_BACK;
        p[0] = (uint8_t)(front[k] >> 8); p[1] = (uint8_t)front[k];
      }
    put32(ctxA.state + XGS_S_STENCIL_VALUE_MASK, 0xff); put32(ctxA.state + XGS_S_STENCIL_WRITE_MASK, 0xff);
    for (int f = 0; f < 6; f++) {
      uint32_t rc, rt;
      lastClearMask = 0; maskSeen[XR_SLOT_TRIANGLES] = 99;
      rc = call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_COLOR | XR_CLEAR_DEPTH | XR_CLEAR_STENCIL, 0); rt = triangles(&ctxA, 1); flush(&ctxA);
      if (f < 2) continue;
      expect(rc == 0 && lastClearMask == (XR_CLEAR_DEPTH | XR_CLEAR_STENCIL), "S1: the clear the GPU's, Apple clears depth and stencil",
             f, (long)lastClearMask);
      expect(rt == 0x5a5a && maskSeen[XR_SLOT_TRIANGLES] == 0 && maskOf(A) == 15, "S1: Apple drew the stencil mark with the colour masked",
             f, (long)maskSeen[XR_SLOT_TRIANGLES]);
    }
    expect(submits == 4 && moves == 0 && badFrames == 0, "S1: 4 stencil frames submitted", (long)submits, (long)moves);
    ctxA.state[XGS_S_STENCIL_PASS + 1] = ctxA.state[XGS_S_STENCIL_PASS + XGS_S_STENCIL_BACK + 1] = 0x00;   /* all KEEP: writes nothing */
    {
      const unsigned before = stockCalls(XR_SLOT_TRIANGLES, A), s0 = submits;
      for (int f = 0; f < 2; f++) { call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_COLOR | XR_CLEAR_DEPTH | XR_CLEAR_STENCIL, 0); triangles(&ctxA, 1); flush(&ctxA); }
      expect(stockCalls(XR_SLOT_TRIANGLES, A) == before && submits == s0 + 2, "S1: a stencil test that keeps, no shadow drawing",
             (long)(stockCalls(XR_SLOT_TRIANGLES, A) - before), (long)(submits - s0));
    }
  }
  {   /* r46, depth gpu: depth frames on the GPU with no call of Apple's for them (no shadow, no depth clear); a move in one
         redoes Apple's depth clear and says so; a stencil test is refused */
    setupShadow = 0; setupDepthGpu = 1; setup(1);
    reset(&ctxA);
    ctxA.state[XGS_S_DEPTH_TEST] = 1;
    depthMoveLines = 0;
    for (int f = 0; f < 6; f++) {
      const unsigned before = logCount;
      uint32_t rc, rt, rf;
      rc = clear(&ctxA); rt = triangles(&ctxA, 2); rf = flush(&ctxA);
      if (f < 2) { expect(rc == 0x5a5a && rt == 0x5a5a, "depth gpu: Apple's first frames", f, (long)(logCount - before)); continue; }
      expect(rc == 0 && rt == 0, "depth gpu: the clear and the triangles are the GPU's", f, (long)rt);
      expect(rf == 0x5a5a && logCount - before == 1, "depth gpu: Apple's calls (the flush alone)", f, (long)(logCount - before));
    }
    expect(submits == 4 && moves == 0 && badFrames == 0 && depthMoveLines == 0, "depth gpu: 4 submits", (long)submits, (long)moves);
    {   /* a refused call in a depth GPU frame: a move without depth, Apple's depth clear redone, one "app depth move" line */
      const unsigned clears = stockCalls(XR_SLOT_CLEAR, A);
      lastClearMask = 0;
      clear(&ctxA); triangles(&ctxA, 1); lines(&ctxA); triangles(&ctxA, 1); flush(&ctxA);
      expect(moves == 1 && moveDepths == 0, "depth gpu: the move carries no depth", (long)moves, (long)moveDepths);
      expect(stockCalls(XR_SLOT_CLEAR, A) == clears + 1 && lastClearMask == XR_CLEAR_DEPTH, "depth gpu: Apple's depth clear redone",
             (long)(stockCalls(XR_SLOT_CLEAR, A) - clears), (long)lastClearMask);
      expect(depthMoveLines == 1, "depth gpu: the move said", (long)depthMoveLines, 1);
    }
    {   /* a stencil test: refused, the frame Apple's */
      reset(&ctxA);
      ctxA.state[XGS_S_STENCIL_TEST] = 1;
      const unsigned s0 = submits;
      for (int f = 0; f < 6; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
      expect(submits == s0, "depth gpu: no stencil frame on the GPU", (long)(submits - s0), 0);
    }
    setupDepthGpu = 0; setup(0);
  }
  {   /* S1: without the shadow a stencil frame is never the GPU's (Apple's stencil would fall behind for a move) */
    static const uint16_t front[4] = {0x207, 0x1e00, 0x1e00, 0x1e01};
    setupShadow = 0; setup(0);
    reset(&ctxA);
    ctxA.state[XGS_S_STENCIL_TEST] = 1;
    for (int k = 0; k < 4; k++)
      for (int side = 0; side < 2; side++) {
        uint8_t *p = ctxA.state + XGS_S_STENCIL_FUNC + 2 * k + side * XGS_S_STENCIL_BACK;
        p[0] = (uint8_t)(front[k] >> 8); p[1] = (uint8_t)front[k];
      }
    put32(ctxA.state + XGS_S_STENCIL_VALUE_MASK, 0xff); put32(ctxA.state + XGS_S_STENCIL_WRITE_MASK, 0xff);
    for (int f = 0; f < 6; f++) { call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_COLOR | XR_CLEAR_DEPTH | XR_CLEAR_STENCIL, 0); triangles(&ctxA, 1); flush(&ctxA); }
    expect(submits == 0 && stockCalls(XR_SLOT_TRIANGLES, A) == 6, "S1: no shadow, stencil frames all Apple's", (long)submits,
           (long)stockCalls(XR_SLOT_TRIANGLES, A));
  }
  setupShadow = 0; setup(0);

  /* 4. a toggle every frame (lines in every second frame): never the GPU's, never a move */
  reset(&ctxA);
  for (int f = 0; f < 200; f++) { clear(&ctxA); triangles(&ctxA, 1); if (f & 1) lines(&ctxA); flush(&ctxA); }
  expect(submits == 0 && moves == 0 && stockCalls(XR_SLOT_TRIANGLES, A) == 200, "toggle: all Apple's", (long)submits, (long)moves);

  /* 5. drawings before any clear: Apple's, no record */
  reset(&ctxA);
  for (int f = 0; f < 5; f++) { expect(triangles(&ctxA, 1) == 0x5a5a, "no clear: Apple's", f, 0); flush(&ctxA); }
  expect(xenos_gld_app_policy(A) == NULL, "no clear: no context record", 0, 0);

  /* 6. two contexts at once: B toggles, A all takeable; neither changes the other */
  reset(&ctxA); reset(&ctxB);
  for (int f = 0; f < 30; f++) {
    clear(&ctxA); clear(&ctxB); triangles(&ctxA, 1); triangles(&ctxB, 1);
    if (f & 1) lines(&ctxB);
    flush(&ctxB); flush(&ctxA);
  }
  {
    const XenosAppPolicy *pa = xenos_gld_app_policy(A), *pb = xenos_gld_app_policy(addr(ctxB.record));
    expect(pa && pa->gpuFrames == 28 && pb && pb->gpuFrames == 0 && moves == 0, "two contexts apart", pa ? (long)pa->gpuFrames : -1, pb ? (long)pb->gpuFrames : -1);
  }

  /* 7. polygons by pointers (slot 18) are taken like triangles */
  reset(&ctxA);
  for (int f = 0; f < 4; f++) { clear(&ctxA); call(&ctxA, XR_SLOT_POINTERS, addr(ctxA.pointerList), 4); flush(&ctxA); }
  expect(submits == 2 && badFrames == 0, "pointer slot: GPU frames", (long)submits, 2);

  /* 8. a failed submit: the context stays Apple's */
  reset(&ctxA);
  failSubmit = 1;
  for (int f = 0; f < 10; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
  failSubmit = 0;
  /* r48c: under `raster pipeline` the failure is seen when the queue's thread has built: up to one frame later, that frame tried
     too or withheld (1 or 2 submits, 8 or 9 of Apple's, by the threads' timing); one failure either way */
  /* r48f: under `raster pair` up to two frames later (1 to 3 submits, 7 to 9 of Apple's) */
  expect(xenos_gld_app_raster_thread >= 2 ? submits >= 1 && (long)submits <= (long)xenos_gld_app_raster_thread && xenos_gld_app_failures() == 1 &&
                                            (long)stockCalls(XR_SLOT_TRIANGLES, A) >= 10 - (long)xenos_gld_app_raster_thread &&
                                            stockCalls(XR_SLOT_TRIANGLES, A) <= 9
                                          : submits == 1 && xenos_gld_app_failures() == 1 && stockCalls(XR_SLOT_TRIANGLES, A) == 9,
         "a failed submit: Apple's from then on",
         (long)submits, (long)stockCalls(XR_SLOT_TRIANGLES, A));

  /* 9. A1b, "textures on": a textured frame whose container cannot be read (id 0, then a container of zeros) stays Apple's;
     the context does not fail, and plain frames go on to the GPU */
  setupTextures = 1;
  setup(0);
  reset(&ctxA);
  {
    static uint8_t zeros[0x800];
    const unsigned failedBefore = (unsigned)xenos_gld_app_failures();
    for (int f = 0; f < 6; f++) {
      clear(&ctxA);
      put32(ctxA.state + XGS_S_TARGETS, XGS_TARGET_2D);
      put32(ctxA.state + XGS_S_CONTAINER_2D, f < 3 ? 0 : addr(zeros));
      triangles(&ctxA, 1);
      put32(ctxA.state + XGS_S_TARGETS, 0);
      flush(&ctxA);
    }
    expect(submits == 0 && (unsigned)xenos_gld_app_failures() == failedBefore && stockCalls(XR_SLOT_TRIANGLES, A) == 6,
           "A1b: textured frames without a readable texture stay Apple's", (long)submits, (long)stockCalls(XR_SLOT_TRIANGLES, A));
    for (int f = 0; f < 5; f++) { clear(&ctxA); triangles(&ctxA, 1); flush(&ctxA); }
    expect(submits == 3 && (unsigned)xenos_gld_app_failures() == failedBefore, "A1b: plain frames after them on the GPU (enter 2)",
           (long)submits, (long)xenos_gld_app_failures());

    /* a readable 4 x 4 RGBA texture (GLEngine's container as texture-ref.h writes it: CLAMP_TO_EDGE, LINEAR, one level):
       the textured frames go to the GPU with the texture in their table */
    static uint8_t box[0x800], pic[4 * 4 * 4];
    memset(box, 0xEE, sizeof box);
    put16(box + 0x44, 0x812f); put16(box + 0x46, 0x812f); put16(box + 0x4a, 0x2601); put16(box + 0x4c, 0x2601);
    for (int k = 0; k < 4; k++) putF(box + 0x50 + 4 * k, 0);
    putF(box + 0x64, -1000); putF(box + 0x68, 1000); putF(box + 0x6c, 0);
    put16(box + 0x70, 0); put16(box + 0x72, 1000); put16(box + 0x88, 0x8058);
    for (int k = 0; k < 13; k++) memset(box + 0xd4 + 0x18 * k, 0, 0x18);
    put32(box + 0xd4, 1000); put16(box + 0xd8, 4); put16(box + 0xda, 4); put32(box + 0xdc, 0);
    put16(box + 0xe0, 4); put16(box + 0xe2, 4); put16(box + 0xe4, 0x1908); put16(box + 0xe6, 0x1401); put32(box + 0xe8, addr(pic));
    submits = 0;
    for (int f = 0; f < 5; f++) {
      clear(&ctxA);
      put32(ctxA.state + XGS_S_TARGETS, XGS_TARGET_2D);
      put32(ctxA.state + XGS_S_CONTAINER_2D, addr(box));
      put32(ctxA.state + XGS_S_ENV, 0x2100u << 16);     /* GL_MODULATE, as GLEngine always has a mode (0: refused) */
      triangles(&ctxA, 1);
      put32(ctxA.state + XGS_S_TARGETS, 0); put32(ctxA.state + XGS_S_ENV, 0);
      flush(&ctxA);
    }
    expect(submits >= 3 && lastSubmitTextures == 1 && badFrames == 0 && (unsigned)xenos_gld_app_failures() == failedBefore,
           "A1b: textured frames on the GPU with their texture", (long)submits, (long)lastSubmitTextures);
    /* r38: unit 1 on GL_TEXTURE_2D beside unit 0: without its container Apple's; with it (state 4e14) on the GPU, two textures */
    {
      static uint8_t box1[0x800], pic1[4 * 4 * 4];
      memcpy(box1, box, sizeof box1);
      put32(box1 + 0xe8, addr(pic1));
      for (int with = 0; with < 2; with++) {
        reset(&ctxA);
        submits = 0;
        for (int f = 0; f < 5; f++) {
          clear(&ctxA);
          put32(ctxA.state + XGS_S_TARGETS, XGS_TARGET_2D);
          put32(ctxA.state + XGS_S_CONTAINER_2D, addr(box));
          put32(ctxA.state + XGS_S_ENV, 0x2100u << 16);
          put32(ctxA.state + XGS_S_TARGETS + XGS_S_UNIT, XGS_TARGET_2D);
          put32(ctxA.state + XGS_S_CONTAINER_2D + XGS_S_CONTAINER_STEP, with ? addr(box1) : 0);
          put32(ctxA.state + XGS_S_ENV + XGS_S_UNIT, 0x2100u << 16);
          triangles(&ctxA, 1);
          put32(ctxA.state + XGS_S_TARGETS, 0); put32(ctxA.state + XGS_S_ENV, 0);
          put32(ctxA.state + XGS_S_TARGETS + XGS_S_UNIT, 0); put32(ctxA.state + XGS_S_ENV + XGS_S_UNIT, 0);
          flush(&ctxA);
        }
        if (with)
          expect(submits >= 3 && lastSubmitTextures == 2 && badFrames == 0 && (unsigned)xenos_gld_app_failures() == failedBefore,
                 "r38: two units on the GPU with both textures", (long)submits, (long)lastSubmitTextures);
        else
          expect(submits == 0 && (unsigned)xenos_gld_app_failures() == failedBefore, "r38: unit 1 without its container stays Apple's",
                 (long)submits, 0);
      }
    }
  }
  setupTextures = 0;
  setup(0);

  /* r46: appleDrew: called for a drawing before a frame's clear (Apple's), never for one inside a frame */
  {
    /* a context is known from its first clear on: one frame first, then a drawing after its end and before the next clear */
    setupAppleDrew = 1; setup(0);
    reset(&ctxA);
    appleDrewCalls = 0;
    clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA);
    expect(appleDrewCalls == 0, "r46: a frame's drawings not told", (long)appleDrewCalls, 0);
    triangles(&ctxA, 2);
    expect(appleDrewCalls == 1, "r46: a drawing outside a frame told", (long)appleDrewCalls, 1);
    clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA);
    expect(appleDrewCalls == 1, "r46: a drawing inside a frame not told", (long)appleDrewCalls, 1);
    setupAppleDrew = 0; setup(0);
    reset(&ctxA);
    appleDrewCalls = 0;
    clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA);
    triangles(&ctxA, 2);
    expect(appleDrewCalls == 0, "r46: none when off", (long)appleDrewCalls, 0);
  }
  /* r46: capture: called once at each frame's end, with the frames' numbers in order */
  {
    setupCapture = 1; setup(0);
    reset(&ctxA);
    captureCalls = 0;
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(captureCalls == 4 && captureFrames[1] == captureFrames[0] + 1 && captureFrames[3] == captureFrames[0] + 3,
           "r46: capture at each frame's end", (long)captureCalls, (long)captureFrames[0]);
    setupCapture = 0; setup(0);
    reset(&ctxA);
    captureCalls = 0;
    for (int f = 0; f < 2; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(captureCalls == 0, "r46: no capture when off", (long)captureCalls, 0);
  }
  /* r53g (decision 109 (c)): the Apple frame's end hook: at the end of each frame Apple's renderer drew (enter 2: frames 1
     and 2), never at a submitted one (frames 3 and 4); off: never */
  {
    setupAppleEnd = 1; setup(0);
    reset(&ctxA);
    appleEndCalls = 0;
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(appleEndCalls == 2 && appleEndSubmits[0] == 0 && appleEndSubmits[1] == 0 && submits == 2,
           "r53g: the hook at Apple's frames only", (long)appleEndCalls, (long)submits);
    setupAppleEnd = 0; setup(0);
    reset(&ctxA);
    appleEndCalls = 0;
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(appleEndCalls == 0, "r53g: no hook when off", (long)appleEndCalls, 0);
  }
  /* r46o: census 3: frame 3's calls by slot, the frame's end call counted: clear 1, triangles 2, flush 1; nothing else */
  {
    reset(&ctxA);
    memset(censusSlotCalls, 0, sizeof censusSlotCalls);
    censusSlotLines = censusSlotFrame = 0;
    xenos_gld_app_census_frame = 3;
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); triangles(&ctxA, 1); flush(&ctxA); }
    xenos_gld_app_census_frame = 0;
    expect(censusSlotLines == 3 && censusSlotFrame == 3 && censusSlotCalls[XR_SLOT_CLEAR] == 1 && censusSlotCalls[XR_SLOT_TRIANGLES] == 2 &&
           censusSlotCalls[XGA_SLOT_FLUSH] == 1, "r46o: the census frame's calls by slot", (long)censusSlotLines,
           (long)censusSlotCalls[XR_SLOT_TRIANGLES]);
    censusSlotLines = 0;
    for (int f = 0; f < 2; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(censusSlotLines == 0, "r46o: no census lines without a census", (long)censusSlotLines, 0);
  }
  /* r46s: record 3: frame 3's raster calls in /var/tmp/xenos-record.<pid>.3.bin, in order: the header, begin, the clear, two
     drawings (2 and 1 triangles: 6 and 3 vertices), the end; the setting cleared after it; kept as $TEST_RECORD for
     raster-replay if set, else removed */
  {
    char path[96];
    FILE *f;
    uint8_t *b = NULL;
    long n = 0;
    reset(&ctxA);
    xenos_gld_app_record_frame = 3;
    for (int f2 = 0; f2 < 4; f2++) { clear(&ctxA); triangles(&ctxA, 2); triangles(&ctxA, 1); flush(&ctxA); }
    expect(xenos_gld_app_record_frame == 0, "r46s: record cleared after its frame", (long)xenos_gld_app_record_frame, 0);
    snprintf(path, sizeof path, "/var/tmp/xenos-record.%d.3.bin", (int)getpid());
    if ((f = fopen(path, "rb")) != NULL) {
      fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
      b = malloc((size_t)n + 4);
      if (fread(b, 1, (size_t)n, f) != (size_t)n) n = 0;
      fclose(f);
    }
    expect(b != NULL && n > 0, "r46s: the recording written", n, 0);
    if (b != NULL && n > 0) {
#define RW(o) ((uint32_t)b[o] << 24 | (uint32_t)b[(o) + 1] << 16 | (uint32_t)b[(o) + 2] << 8 | b[(o) + 3])
      const uint32_t sw = RW(12), rw = RW(16), stateBytes = 4 * (sw + rw + 2);
      long at = 76;                                    /* r46x: version 2, the border settings after the strip limit; r46y: 3, the lod */
      char order[16];
      uint32_t k = 0, counts[2] = {0, 0}, d = 0, pBlocks = 0;
      expect(RW(0) == 0x58524331 && RW(4) == 4 && RW(8) == 3, "r46s: the recording's header", (long)RW(0), (long)RW(8));
      expect(sw == sizeof(XenosGLDState) / 4 && rw == offsetof(XenosGLDRaster, clearDepth) / 4, "r46s: the state's words", (long)sw, (long)rw);
      while (at + 4 <= n && k < 15) {
        const uint32_t t = RW(at);
        order[k++] = (char)t;
        if (t == 'B') at += 28;
        else if (t == 'P') { pBlocks++; at += 8 + ((RW(at + 4) + 3) & ~3u); }   /* r53f: the picture, padded */
        else if (t == 'T') { k--; at += 16 + ((RW(at + 12) + 3) & ~3u); }        /* r53f: a texture level, not in the order */
        else if (t == 'C') at += 12 + stateBytes + 4;
        else if (t == 'D') {
          const uint32_t count = RW(at + 8), unit = RW(at + 12 + stateBytes);
          if (d < 2) counts[d++] = count;
          at += 16 + stateBytes + (unit ? 48 + 0x200 + 4 + (RW(at + 16 + stateBytes + 48 + 0x200) ? 0x200 : 0) : 0) + count * (0x90 + 16) + 4;
        } else if (t == 'E') { at += 24; break; }
        else break;
      }
      order[k] = 0;
      if (pBlocks) { memmove(order + 1, order + 2, strlen(order + 1)); }   /* r53f: 'P' after 'B' is not in the order */
      expect(pBlocks <= 1, "r53f: at most one picture block", (long)pBlocks, 0);
      expect(!strcmp(order, "BCDDE") && at == n && counts[0] == 6 && counts[1] == 3, "r46s: begin, clear, two drawings, end, nothing more",
             (long)k, (long)(n - at));
#undef RW
    }
    free(b);
    if (getenv("TEST_RECORD") == NULL || rename(path, getenv("TEST_RECORD")) != 0) remove(path);
  }
  /* r40: times on: one "app times" line per frame (context, frame, GPU, wall, glue, calls); off: none */
  {
    reset(&ctxA);
    timesLines = shadowLines = timesNoGap = 0;
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    expect(timesLines == 0, "r40: no times lines when off", (long)timesLines, 0);
    expect(shadowLines == 0, "r46: no shadow times lines when off", (long)shadowLines, 0);
    setupTimes = 1;
    setup(0);
    reset(&ctxA);
    for (int f = 0; f < 4; f++) { clear(&ctxA); triangles(&ctxA, 2); flush(&ctxA); }
    /* calls of a frame: clear, triangles, flush (the flush ends it, its own time not counted); each call two readings, 7 apart */
    expect(timesLines == 4 && timesWords[1] == 4 && timesWords[2] == 1 && timesWords[5] == 2 && timesWords[4] == 14 &&
           timesWords[3] >= timesWords[4], "r40: times lines on", (long)timesLines, (long)timesWords[4]);
    /* r46l: the frame end's call reads the clock three times (14), the next frame's first call one reading later (7); the first
       frame has no frame end before it */
    expect(timesWords[6] == 7 && timesWords[7] == 14 && timesNoGap == 1, "r46l: the gap and the frame end's time",
           (long)timesWords[6], (long)timesWords[7]);
    /* r46: a shadow times line with each (no depth shadow here: 0 microseconds, 0 calls) */
    expect(shadowLines == 4 && shadowWords[1] == 4 && shadowWords[2] == 0 && shadowWords[3] == 0, "r46: shadow times lines on",
           (long)shadowLines, (long)shadowWords[3]);
    setupTimes = 0;
    setup(0);
  }

  /* r34: fans, both forms: frames 1 and 2 Apple's, then the GPU's; a fan of 5 vertices is 3 triangles */
  reset(&ctxA);
  {
    const unsigned s0 = submits;
    for (int f = 0; f < 6; f++) {
      uint32_t rc = clear(&ctxA), rt = f % 2 ? fan3(&ctxA, 4) : call(&ctxA, XR_SLOT_FAN, addr(ctxA.vertices), 5), rf = flush(&ctxA);
      const int gpu = f >= 2;
      expect(rc == (gpu ? 0u : 0x5a5au) && rt == (gpu ? 0u : 0x5a5au) && rf == 0x5a5a, "fans: taken from the third frame", f, (long)rt);
    }
    expect(submits - s0 == 4 && lastSubmitVertices == 9, "fans: 4 submits of 3 triangles (9 vertices)", (long)(submits - s0),
           (long)lastSubmitVertices);
    reset(&ctxA);
    for (int f = 0; f < 4; f++) {
      uint32_t rt;
      clear(&ctxA);
      rt = fan3(&ctxA, f < 2 ? 4 : (f == 2 ? 0 : 5000));
      flush(&ctxA);
      if (f >= 2) expect(rt == 0x5a5a, "fans: a rest count of 0 or above 4095 is refused (Apple's)", f, (long)rt);
    }
  }
  /* r36: Quake 3's frames: a depth clear alone, then drawings. Background off: Apple's every time (XR_NO_CLEAR); on: taken
     from the third frame, the window's picture the frame's first batch */
  for (int on = 0; on < 2; on++) {
    unsigned s0;
    setupBackground = on;
    setup(0);
    reset(&ctxA);
    s0 = submits; pictureAsks = 0;
    for (int f = 0; f < 6; f++) {
      uint32_t rc = call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_DEPTH, 0), rt = triangles(&ctxA, 2);
      uint32_t rc2 = call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_DEPTH, 0), rt2 = triangles(&ctxA, 1), rf = flush(&ctxA);   /* a second view */
      const int gpu = on && f >= 2;
      expect(rc == (gpu ? 0u : 0x5a5au) && rt == (gpu ? 0u : 0x5a5au) && rc2 == rc && rt2 == rt && rf == 0x5a5a,
             on ? "r36 background on: a depth-only frame is taken from the third" : "r36 background off: a depth-only frame stays Apple's",
             f, (long)rt);
    }
    expect(submits - s0 == (on ? 4u : 0u) && (!on || (lastSubmitVertices == 6 + 6 + 6 + 3 && lastSubmitTextures == 1)),
           "r36: submits; the picture, the drawings and the second clear's 6 vertices", (long)(submits - s0), (long)lastSubmitVertices);
    expect(on ? pictureAsks >= 4 : pictureAsks == 0, "r36: the picture asked for only with background on", on, (long)pictureAsks);
  }
  /* r49 (the play start of 2026-12-15): Quake 3's menu. 2D first (no clear yet), then the banner's depth cleared in its scissor
     only, drawings with the depth test in it, 2D over it. Without `begin draw` and `depth part`: Apple's every time; with them:
     taken from the third frame; a depth-tested drawing whose scissor leaves the cleared part: refused (never submitted) */
  for (int k = 0; k < 3; k++) {
    const int on = k > 0, outside = k == 2;
    unsigned s0;
    setupBackground = 1; setupBeginDraw = on; setupDepthGpu = 1; xenos_raster_depth_part = on;
    setup(1);
    reset(&ctxA);
    s0 = submits; badFrames = 0;
    for (int f = 0; f < 6; f++) {
      uint32_t r2d, rc, rz, rt, rf;
      ctxA.state[XGS_S_DEPTH_TEST] = 0; ctxA.state[XGS_S_SCISSOR_ON] = 0;
      r2d = triangles(&ctxA, 2);
      put32(ctxA.state + XGS_S_SCISSOR_X, 8); put32(ctxA.state + XGS_S_SCISSOR_Y, 8);
      put32(ctxA.state + XGS_S_SCISSOR_W, 32); put32(ctxA.state + XGS_S_SCISSOR_H, 24);
      ctxA.state[XGS_S_SCISSOR_ON] = 1;
      rc = call(&ctxA, XR_SLOT_CLEAR, XR_CLEAR_DEPTH, 0);
      ctxA.state[XGS_S_DEPTH_TEST] = 1;
      if (outside) ctxA.state[XGS_S_SCISSOR_ON] = 0;
      rz = triangles(&ctxA, 2);
      ctxA.state[XGS_S_DEPTH_TEST] = 0; ctxA.state[XGS_S_SCISSOR_ON] = 0;
      rt = triangles(&ctxA, 1);
      rf = flush(&ctxA);
      if (!outside) {
        const int gpu = on && f >= 2;
        expect(r2d == (gpu ? 0u : 0x5a5au) && rc == r2d && rz == r2d && rt == r2d && rf == 0x5a5a,
               on ? "r49 begin draw, depth part: the menu's frame taken from the third" : "r49 begin clear: the menu's frame stays Apple's",
               f, (long)r2d);
      }
    }
    ctxA.state[XGS_S_DEPTH_TEST] = 0; ctxA.state[XGS_S_SCISSOR_ON] = 0;
    expect(submits - s0 == (on && !outside ? 4u : 0u) && badFrames == 0 &&
           (!on || outside || lastSubmitVertices == 6 + 6 + 6 + 6 + 3),
           outside ? "r49: a depth-tested drawing outside the cleared part: never submitted" :
                     "r49: submits; the picture, the 2D, the part's clear, the depth drawings and the 2D over them",
           (long)(submits - s0), (long)lastSubmitVertices);
  }
  setupBeginDraw = 0; setupDepthGpu = 0; xenos_raster_depth_part = 0;
  setupBackground = 0;
  setup(0);
  if (xenos_gld_app_raster_thread) {                  /* r48: the thread's share of the drawings */
    XenosRasterQueueCounts q;
    xenos_raster_queue_take(&q);
    printf("test-gld-app: raster thread: %u drawings played, %u refused late, %u drains that waited\n", q.calls, q.refused, q.drains);
  }
  printf("test-gld-app: %s, %u checks\n", failures ? "FAIL" : "PASS", checks);
  return failures ? 1 : 0;
}
