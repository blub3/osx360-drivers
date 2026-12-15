/* xenos_raster_queue (r48): see xenos_raster_queue.h.
 *
 * r48c: a ring. The arena (a power of two) holds the calls one after another, each a Head and what it carries; positions count
 * bytes from the start and only grow (their uint32_t wrap is harmless: the arena's size divides 2^32, and they compare by
 * differences). A call that would cross the arena's end is put at its start, after a wrap mark filling the rest. The caller
 * publishes `written` after a call is complete; the player publishes `played` after each call it has played. A call waits for
 * room when the ring is full. Each side that waits says so in a flag and checks again after a full barrier; the other side
 * signals only when it sees the flag (both store, then barrier, then load: at least one of them sees the other). */
#include "xenos_raster_queue.h"
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#if defined(__ppc__) || defined(__ppc64__) || defined(__powerpc__)
/* A full sync: the handshake below needs a store ordered before a later load. OSMemoryBarrier is not enough: it jumps to the
   commpage, which on the G5 gave a lost wakeup (both threads in cond_wait, sampled 12-15 20:5x), as lwsync orders no store
   before a load; Apple's GCC 4.2.1 for PowerPC has no __sync builtins */
#define BARRIER() __asm__ __volatile__("sync" : : : "memory")
#elif defined(__APPLE__)
#include <libkern/OSAtomic.h>
#define BARRIER() OSMemoryBarrier()
#else
#define BARRIER() __sync_synchronize()
#endif

enum { kVertexSpan = XGS_V_TEX1 + 16, kContainerBytes = 0x200, kAlign = 16 };
enum { kDraw = 0, kDrawUnit = 1, kClear = 2, kCall = 3, kWrap = 4 };

typedef struct {
  uint32_t bytes, slot, count, kind;               /* kWrap: only bytes and kind are written */
  XenosRaster *r;
  XenosRasterReason *answer;
  const uint8_t **list;
  XenosRasterQueueFunction fn;                     /* kCall: fn(arg, slot, count); end: counted as a frame's end */
  void *arg;
  uint32_t end, pad;
  XenosGLDState s;
  XenosGLDRaster rs;
  XenosRasterUnit unit;
} Head;

static uint8_t *arena;
static uint32_t arenaBytes, arenaMask;
static volatile uint32_t written, played, endsQueued, endsDone;
static volatile int playerSleeps, callerWaits;
static volatile uint32_t wantPlayed, wantEnds;        /* r48c: what the waiting caller needs: the player signals only then */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER, done = PTHREAD_COND_INITIALIZER;
static XenosRasterQueueCounts counts;
static int started;

static uint32_t microseconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (uint32_t)tv.tv_sec * 1000000u + (uint32_t)tv.tv_usec;
}
static uint32_t up(uint32_t n) { return (n + kAlign - 1) & ~(uint32_t)(kAlign - 1); }

static void *player(void *unused) {
  uint32_t read = 0;
  (void)unused;
  for (;;) {
    uint32_t to = written, t0;
    BARRIER();                                         /* the calls up to `to` are complete before they are read */
    if (read == to) {
      pthread_mutex_lock(&lock);
      playerSleeps = 1;
      BARRIER();
      while (read == written) pthread_cond_wait(&wake, &lock);
      playerSleeps = 0;
      pthread_mutex_unlock(&lock);
      continue;
    }
    t0 = microseconds();
    while (read != to) {
      Head *h = (Head *)(arena + (read & arenaMask));
      const uint32_t bytes = h->bytes;
      const int isEnd = h->kind == kCall && h->end;  /* read now: after `played` the room may be reused */
      if (h->kind == kCall) {
        h->fn(h->arg, h->slot, h->count);
        counts.callbacks++;
      } else if (h->kind != kWrap) {
        const XenosRasterReason why = h->kind == kClear ? xenos_raster_clear(h->r, h->count, &h->s, &h->rs)
                                      : xenos_raster_draw(h->r, h->slot, h->list, h->count, &h->s, &h->rs, h->kind == kDrawUnit ? &h->unit : NULL);
        if (h->answer) *h->answer = why;
        counts.calls++;
        if (why != XR_OK) counts.refused++;
      }
      read += bytes;
      BARRIER();                                       /* the call's effects (frame, answer) before `played` */
      played = read;
      if (isEnd) endsDone++;
      BARRIER();
      if (callerWaits) {
        BARRIER();                                     /* the caller's wants, stored before its flag */
        if ((int32_t)(read - wantPlayed) >= 0 && (int32_t)(endsDone - wantEnds) >= 0) {
          pthread_mutex_lock(&lock);
          pthread_cond_signal(&done);
          pthread_mutex_unlock(&lock);
        }
      }
    }
    counts.busyUs += microseconds() - t0;
  }
  return NULL;
}

static pthread_t playerThread;
/* r48d: the queue's own thread (a drain from it would wait for itself) */
int xenos_raster_queue_on_player(void) { return started && pthread_equal(pthread_self(), playerThread); }

int xenos_raster_queue_start(uint32_t bytes) {
  pthread_t thread;
  pthread_attr_t attr;
  uint32_t size = 1u << 20;
  if (started) return 0;
  while (size < bytes && size < (1u << 28)) size <<= 1;   /* a power of two */
  arenaBytes = size; arenaMask = size - 1;
  if ((arena = malloc(arenaBytes)) == NULL) return -1;
  written = played = endsQueued = endsDone = 0;
  pthread_attr_init(&attr);
  pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&thread, &attr, player, NULL) != 0) { pthread_attr_destroy(&attr); free(arena); arena = NULL; return -1; }
  pthread_attr_destroy(&attr);
  playerThread = thread;
  started = 1;
  return 0;
}

/* Waits (the flag handshake) until ok() holds; the time is counted. The player wakes the caller only when `played` reaches
   wantPlayed and endsDone wantEnds (a signal per played call made the two threads take turns: the G5's player 6.3 -> 16.5 ms). */
static int roomFor(uint32_t n) { return arenaBytes - (written - played) >= n; }
static int allPlayed(uint32_t unused) { (void)unused; return played == written; }
static int endsWithin(uint32_t ahead) { return endsQueued - endsDone <= ahead; }
static void waitFor(int (*ok)(uint32_t), uint32_t n) {
  uint32_t t0;
  if (ok(n)) return;
  t0 = microseconds();
  wantPlayed = ok == roomFor ? written + n - arenaBytes : ok == allPlayed ? written : played;
  wantEnds = ok == endsWithin ? endsQueued - n : endsDone;
  BARRIER();                                           /* the wants before the flag */
  pthread_mutex_lock(&lock);
  callerWaits = 1;
  BARRIER();
  while (!ok(n)) pthread_cond_wait(&done, &lock);
  callerWaits = 0;
  pthread_mutex_unlock(&lock);
  counts.drains++;
  counts.waitUs += microseconds() - t0;
}

static void publish(uint32_t need) {
  BARRIER();                                           /* the call is complete before it is published */
  written += need;
  BARRIER();
  if (playerSleeps) {
    pthread_mutex_lock(&lock);
    pthread_cond_signal(&wake);
    pthread_mutex_unlock(&lock);
  }
}

/* Room for a call of `need` bytes at the ring's next place (after a wrap mark if it would cross the end); NULL if it can never
   fit. Waits for the player while the ring is full. */
static Head *reserve(uint32_t need) {
  uint32_t at;
  if (!started || need > arenaBytes / 2) return NULL;
  at = written & arenaMask;
  if (at + need > arenaBytes) {                        /* the rest of the arena: a wrap mark */
    const uint32_t rest = arenaBytes - at;
    Head *w;
    counts.full++;
    waitFor(roomFor, rest);
    w = (Head *)(arena + at);
    w->bytes = rest; w->kind = kWrap;
    publish(rest);
  }
  waitFor(roomFor, need);
  if (written - played + need > counts.bytes) counts.bytes = written - played + need;
  return (Head *)(arena + (written & arenaMask));
}

int xenos_raster_queue_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                            const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit,
                            XenosRasterReason *answer) {
  const uint32_t containers = unit ? (unit->container != NULL) + (unit->container1 != NULL) : 0;
  const uint32_t need = up(sizeof(Head)) + up(count * sizeof(const uint8_t *)) + containers * kContainerBytes + count * kVertexSpan;
  Head *h = reserve(need);
  uint8_t *p;
  uint32_t k;
  if (h == NULL) return 0;
  p = (uint8_t *)h;
  h->bytes = need; h->slot = slot; h->count = count; h->kind = unit != NULL ? kDrawUnit : kDraw;
  h->r = r; h->answer = answer; h->fn = NULL; h->arg = NULL; h->end = 0;
  h->s = *s; h->rs = *rs;
  p += up(sizeof(Head));
  h->list = (const uint8_t **)p;
  p += up(count * sizeof(const uint8_t *));
  if (unit) {
    h->unit = *unit;
    if (unit->container) { memcpy(p, unit->container, kContainerBytes); h->unit.container = p; p += kContainerBytes; }
    if (unit->container1) { memcpy(p, unit->container1, kContainerBytes); h->unit.container1 = p; p += kContainerBytes; }
  }
  for (k = 0; k < count; k++) {                        /* the words xenos_raster_read_vertex reads, at their places */
    const uint8_t *v = vertices[k];
    if (v == NULL) { h->list[k] = NULL; continue; }
    if (k > 0 && v == vertices[k - 1]) { h->list[k] = h->list[k - 1]; continue; }
    memcpy(p + XGS_V_WINDOW, v + XGS_V_WINDOW, 16);
    memcpy(p + XGS_V_COLOR, v + XGS_V_COLOR, 16);
    memcpy(p + XGS_V_TEX0, v + XGS_V_TEX0, 32);        /* unit 0's s, t, r, q and unit 1's (TEX1 follows TEX0) */
    h->list[k] = p;
    p += kVertexSpan;
  }
  publish(need);
  return 1;
}

int xenos_raster_queue_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs,
                             XenosRasterReason *answer) {
  const uint32_t need = up(sizeof(Head));
  Head *h = reserve(need);
  if (h == NULL) return 0;
  h->bytes = need; h->slot = 0; h->count = mask; h->kind = kClear;
  h->r = r; h->answer = answer; h->list = NULL; h->fn = NULL; h->arg = NULL; h->end = 0;
  h->s = *s; h->rs = *rs;
  publish(need);
  return 1;
}

int xenos_raster_queue_call(XenosRasterQueueFunction fn, void *arg, uint32_t a, uint32_t b, int end) {
  const uint32_t need = up(offsetof(Head, s));
  Head *h = reserve(need);
  if (h == NULL) return 0;
  h->bytes = need; h->slot = a; h->count = b; h->kind = kCall;
  h->r = NULL; h->answer = NULL; h->list = NULL; h->fn = fn; h->arg = arg; h->end = end != 0;
  if (end) endsQueued++;
  publish(need);
  return 1;
}

void xenos_raster_queue_ahead(uint32_t ends) {
  if (started) waitFor(endsWithin, ends);
}

int xenos_raster_queue_pending(void) { return started && played != written; }

void xenos_raster_queue_drain(void) {
  if (!started) return;
  waitFor(allPlayed, 0);
  BARRIER();                                           /* the player's changes to the frames and answers, seen from here on */
}

void xenos_raster_queue_take(XenosRasterQueueCounts *out) {
  *out = counts;
  memset(&counts, 0, sizeof counts);
}
