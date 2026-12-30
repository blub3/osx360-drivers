/* xenos_raster_queue (r48): see xenos_raster_queue.h.
 *
 * r48c: a ring. The arena (a power of two) holds the calls one after another, each a Head and what it carries; positions count
 * bytes from the start and only grow (their uint32_t wrap is harmless: the arena's size divides 2^32, and they compare by
 * differences). A call that would cross the arena's end is put at its start, after a wrap mark filling the rest. The caller
 * publishes `written` after a call is complete; the player publishes `played` after each call it has played. A call waits for
 * room when the ring is full. Each side that waits says so in a flag and checks again after a full barrier; the other side
 * signals only when it sees the flag (both store, then barrier, then load: at least one of them sees the other). */
#include "xenos_raster_queue.h"
#include "xenos_same_words.h"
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
/* r48g: stores before stores only (a call's bytes before `written`): lwsync, encoded as a word (the assembler's default
   processor has no lwsync; a processor without it runs it as sync) */
#define STORES() __asm__ __volatile__(".long 0x7c2004ac" : : : "memory")
#elif defined(__APPLE__)
#include <libkern/OSAtomic.h>
#define BARRIER() OSMemoryBarrier()
#define STORES() OSMemoryBarrier()
#else
#define BARRIER() __sync_synchronize()
#define STORES() __sync_synchronize()
#endif

enum { kVertexSpan = XGS_V_TEX1 + 16, kContainerBytes = 0x200, kAlign = 16 };
enum { kDraw = 0, kDrawUnit = 1, kClear = 2, kCall = 3, kWrap = 4, kDrawSame = 5 };   /* r51a: kDrawSame */

int xenos_raster_queue_same;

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

/* r48f (stage 3, conf `raster pair`): two queues, each with its own player thread; `q` is the drawing thread's current one
   (xenos_raster_queue_select), and each player's own `q` shadows it */
typedef struct {
  uint8_t *arena;
  uint32_t arenaBytes, arenaMask;
  volatile uint32_t written, played, endsQueued, endsDone;
  volatile int playerSleeps, callerWaits;
  volatile uint32_t wantPlayed, wantEnds;           /* r48c: what the waiting caller needs: the player signals only then */
  pthread_mutex_t lock;
  pthread_cond_t wake, done;
  XenosRasterQueueCounts counts;
  int started;
  pthread_t playerThread;
  /* r51a: the last drawing queued in full, as the caller queued it (its containers' bytes copied here) and as the player played
     it (its own copy): a kDrawSame call is drawn with the player's */
  int lastValid, lastHasUnit, playedValid, playedHasUnit;
  XenosGLDState lastS, playedS;
  XenosGLDRaster lastRs, playedRs;
  XenosRasterUnit lastUnit, playedUnit;
  uint8_t lastC0[kContainerBytes], lastC1[kContainerBytes], playedC0[kContainerBytes], playedC1[kContainerBytes];
  XenosRasterSetup setup;                          /* r57a: the last drawing's, the player's own */
} Q;
static Q queues[2] = {{.lock = PTHREAD_MUTEX_INITIALIZER, .wake = PTHREAD_COND_INITIALIZER, .done = PTHREAD_COND_INITIALIZER},
                      {.lock = PTHREAD_MUTEX_INITIALIZER, .wake = PTHREAD_COND_INITIALIZER, .done = PTHREAD_COND_INITIALIZER}};
static Q *q = &queues[0];

static uint32_t microseconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (uint32_t)tv.tv_sec * 1000000u + (uint32_t)tv.tv_usec;
}
static uint32_t up(uint32_t n) { return (n + kAlign - 1) & ~(uint32_t)(kAlign - 1); }

/* r51a: the player keeps the full drawing it has just played (state, raster settings, unit and the containers' bytes): the ring's
   room of that call may be reused once `played` passes it, so a later kDrawSame never points into the ring */
static void playedKeep(Q *q, const Head *h) {
  q->playedS = h->s; q->playedRs = h->rs;
  q->playedHasUnit = h->kind == kDrawUnit;
  if (q->playedHasUnit) {
    q->playedUnit = h->unit;
    if (h->unit.container) { memcpy(q->playedC0, h->unit.container, kContainerBytes); q->playedUnit.container = q->playedC0; }
    if (h->unit.container1) { memcpy(q->playedC1, h->unit.container1, kContainerBytes); q->playedUnit.container1 = q->playedC1; }
  }
  q->playedValid = 1;
}

/* r51a: whether a drawing's inputs equal the last drawing queued in full on this queue (bytes compared; a float of another bit
   pattern, -0 against 0, counts as different: then it is queued in full, which is always right). r55a: compared by
   xenos_same_words (eight words a turn), the same answer as memcmp's == 0 */
static int sameAsLast(const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *u) {
  const XenosRasterUnit *l = &q->lastUnit;
  if (!xenos_raster_queue_same || !q->lastValid || (u != NULL) != q->lastHasUnit) return 0;
  if (!xenos_same_words(s, &q->lastS, sizeof *s) || !xenos_same_words(rs, &q->lastRs, offsetof(XenosGLDRaster, clearDepth)) ||
      !xenos_same_words(&rs->clearDepth, &q->lastRs.clearDepth, sizeof rs->clearDepth)) return 0;
  if (u == NULL) return 1;
  if (u->id != l->id || u->id1 != l->id1 || (u->container == NULL) != (l->container == NULL) ||
      (u->container1 == NULL) != (l->container1 == NULL)) return 0;
  if (!xenos_same_words(&u->unitBias, &l->unitBias, 5 * sizeof(float)) ||
      !xenos_same_words(&u->unitBias1, &l->unitBias1, 5 * sizeof(float))) return 0;
  if (u->container && !xenos_same_words(u->container, q->lastC0, kContainerBytes)) return 0;
  if (u->container1 && !xenos_same_words(u->container1, q->lastC1, kContainerBytes)) return 0;
  return 1;
}
static void lastKeep(const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *u) {
  q->lastS = *s; q->lastRs = *rs;
  q->lastHasUnit = u != NULL;
  if (u) {
    q->lastUnit = *u;
    if (u->container) { memcpy(q->lastC0, u->container, kContainerBytes); q->lastUnit.container = q->lastC0; }
    if (u->container1) { memcpy(q->lastC1, u->container1, kContainerBytes); q->lastUnit.container1 = q->lastC1; }
  }
  q->lastValid = 1;
}

static void *player(void *own) {
  Q *const q = (Q *)own;                               /* r48f: this player's queue */
  uint32_t read = 0;
  for (;;) {
    uint32_t to = q->written, t0;
    BARRIER();                                         /* the calls up to `to` are complete before they are read */
    if (read == to) {
      pthread_mutex_lock(&q->lock);
      q->playerSleeps = 1;
      BARRIER();
      while (read == q->written) {                     /* r48h: at most 1 ms: a wake-up the drawing thread missed costs no more */
        struct timeval now;
        struct timespec until;
        gettimeofday(&now, NULL);
        until.tv_sec = now.tv_sec + (now.tv_usec + 1000) / 1000000;
        until.tv_nsec = (long)((now.tv_usec + 1000) % 1000000) * 1000;
        pthread_cond_timedwait(&q->wake, &q->lock, &until);
      }
      q->playerSleeps = 0;
      pthread_mutex_unlock(&q->lock);
      continue;
    }
    t0 = microseconds();
    while (read != to) {
      Head *h = (Head *)(q->arena + (read & q->arenaMask));
      const uint32_t bytes = h->bytes;
      const int isEnd = h->kind == kCall && h->end;  /* read now: after `q->played` the room may be reused */
      if (h->kind == kCall) {
        h->fn(h->arg, h->slot, h->count);
        q->counts.callbacks++;
      } else if (h->kind == kDrawSame) {               /* r51a: the last full drawing's state, the player's own copy */
        XenosRasterReason why = XR_SLOT;               /* cannot happen: the caller queues one only after a full one */
        if (q->playedValid) {
          h->r->packedVertices = (int)h->pad;          /* r51b */
          why = xenos_raster_draw_kept(h->r, h->slot, h->list, h->count, &q->playedS, &q->playedRs,
                                       q->playedHasUnit ? &q->playedUnit : NULL, &q->setup, 1);
          h->r->packedVertices = 0;
        }
        if (h->answer) *h->answer = why;
        q->counts.calls++;
        if (why != XR_OK) q->counts.refused++;
      } else if (h->kind != kWrap) {
        XenosRasterReason why;
        if (h->kind == kClear) why = xenos_raster_clear(h->r, h->count, &h->s, &h->rs);
        else {
          h->r->packedVertices = (int)h->pad;          /* r51b */
          why = xenos_raster_draw_kept(h->r, h->slot, h->list, h->count, &h->s, &h->rs, h->kind == kDrawUnit ? &h->unit : NULL,
                                       &q->setup, 0);
          h->r->packedVertices = 0;
          playedKeep(q, h);
        }
        if (h->answer) *h->answer = why;
        q->counts.calls++;
        if (why != XR_OK) q->counts.refused++;
      }
      read += bytes;
      BARRIER();                                       /* the call's effects (frame, answer) before `q->played` */
      q->played = read;
      if (isEnd) q->endsDone++;
      BARRIER();
      if (q->callerWaits) {
        BARRIER();                                     /* the caller's wants, stored before its flag */
        if ((int32_t)(read - q->wantPlayed) >= 0 && (int32_t)(q->endsDone - q->wantEnds) >= 0) {
          pthread_mutex_lock(&q->lock);
          pthread_cond_signal(&q->done);
          pthread_mutex_unlock(&q->lock);
        }
      }
    }
    q->counts.busyUs += microseconds() - t0;
  }
  return NULL;
}

/* r48d: the queue's own thread (a drain from it would wait for itself) */
int xenos_raster_queue_on_player(void) {
  return (queues[0].started && pthread_equal(pthread_self(), queues[0].playerThread)) ||
         (queues[1].started && pthread_equal(pthread_self(), queues[1].playerThread));
}

/* r48f: the drawing thread's current queue (0 or 1); started on its first xenos_raster_queue_start */
void xenos_raster_queue_select(int which) { q = &queues[which & 1]; }

int xenos_raster_queue_start(uint32_t bytes) {
  pthread_t thread;
  pthread_attr_t attr;
  uint32_t size = 1u << 20;
  if (q->started) return 0;
  while (size < bytes && size < (1u << 28)) size <<= 1;   /* a power of two */
  q->arenaBytes = size; q->arenaMask = size - 1;
  if ((q->arena = malloc(q->arenaBytes)) == NULL) return -1;
  q->written = q->played = q->endsQueued = q->endsDone = 0;
  pthread_attr_init(&attr);
  pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&thread, &attr, player, q) != 0) { pthread_attr_destroy(&attr); free(q->arena); q->arena = NULL; return -1; }
  pthread_attr_destroy(&attr);
  q->playerThread = thread;
  q->started = 1;
  return 0;
}

/* Waits (the flag handshake) until ok() holds; the time is counted. The player wakes the caller only when `q->played` reaches
   q->wantPlayed and q->endsDone q->wantEnds (a signal per q->played call made the two threads take turns: the G5's player 6.3 -> 16.5 ms). */
static int roomFor(uint32_t n) { return q->arenaBytes - (q->written - q->played) >= n; }
static int allPlayed(uint32_t unused) { (void)unused; return q->played == q->written; }
static int endsWithin(uint32_t ahead) { return q->endsQueued - q->endsDone <= ahead; }
static void waitFor(int (*ok)(uint32_t), uint32_t n) {
  uint32_t t0;
  if (ok(n)) return;
  t0 = microseconds();
  q->wantPlayed = ok == roomFor ? q->written + n - q->arenaBytes : ok == allPlayed ? q->written : q->played;
  q->wantEnds = ok == endsWithin ? q->endsQueued - n : q->endsDone;
  BARRIER();                                           /* the wants before the flag */
  pthread_mutex_lock(&q->lock);
  q->callerWaits = 1;
  BARRIER();
  while (!ok(n)) pthread_cond_wait(&q->done, &q->lock);
  q->callerWaits = 0;
  pthread_mutex_unlock(&q->lock);
  q->counts.drains++;
  q->counts.waitUs += microseconds() - t0;
}

static void publish(uint32_t need) {
  STORES();                                            /* the call is complete before it is published (r48g: lwsync) */
  q->written += need;
  q->counts.written += need;                           /* r51a */
  /* r48h: no sync here (row 197: publish 5 % of the game thread): a stale sleep flag only delays the player, whose sleep
     ends after 1 ms at the latest */
  if (q->playerSleeps) {
    pthread_mutex_lock(&q->lock);
    pthread_cond_signal(&q->wake);
    pthread_mutex_unlock(&q->lock);
  }
}

/* Room for a call of `need` bytes at the ring's next place (after a wrap mark if it would cross the end); NULL if it can never
   fit. Waits for the player while the ring is full. */
static Head *reserve(uint32_t need) {
  uint32_t at;
  if (!q->started || need > q->arenaBytes / 2) return NULL;
  at = q->written & q->arenaMask;
  if (at + need > q->arenaBytes) {                        /* the rest of the q->arena: a wrap mark */
    const uint32_t rest = q->arenaBytes - at;
    Head *w;
    q->counts.full++;
    waitFor(roomFor, rest);
    w = (Head *)(q->arena + at);
    w->bytes = rest; w->kind = kWrap;
    publish(rest);
  }
  waitFor(roomFor, need);
  if (q->written - q->played + need > q->counts.bytes) q->counts.bytes = q->written - q->played + need;
  return (Head *)(q->arena + (q->written & q->arenaMask));
}

int xenos_raster_queue_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                            const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit,
                            XenosRasterReason *answer) {
  const int same = sameAsLast(s, rs, unit);           /* r51a */
  const uint32_t containers = unit && !same ? (unit->container != NULL) + (unit->container1 != NULL) : 0;
  const uint32_t head = same ? up(offsetof(Head, s)) : up(sizeof(Head));
  const int packed = xenos_raster_queue_same != 0;   /* r51b: with `queue same` the vertices packed (64 bytes, not 160) */
  const uint32_t span = packed ? XR_PACKED_BYTES : kVertexSpan;
  const uint32_t need = head + up(count * sizeof(const uint8_t *)) + containers * kContainerBytes + count * span;
  Head *h = reserve(need);
  uint8_t *p;
  uint32_t k;
  if (h == NULL) return 0;
  p = (uint8_t *)h;
  h->bytes = need; h->slot = slot; h->count = count; h->kind = same ? kDrawSame : unit != NULL ? kDrawUnit : kDraw;
  h->r = r; h->answer = answer; h->fn = NULL; h->arg = NULL; h->end = 0; h->pad = (uint32_t)packed;   /* r51b: pad = packed */
  if (!same) { h->s = *s; h->rs = *rs; }
  p += head;
  h->list = (const uint8_t **)p;
  p += up(count * sizeof(const uint8_t *));
  if (same) q->counts.same++;
  else if (xenos_raster_queue_same) lastKeep(s, rs, unit);
  if (unit && !same) {
    h->unit = *unit;
    if (unit->container) { memcpy(p, unit->container, kContainerBytes); h->unit.container = p; p += kContainerBytes; }
    if (unit->container1) { memcpy(p, unit->container1, kContainerBytes); h->unit.container1 = p; p += kContainerBytes; }
  }
  for (k = 0; k < count; k++) {                        /* the words xenos_raster_read_vertex reads, at their places */
    const uint8_t *v = vertices[k];
    if (v == NULL) { h->list[k] = NULL; continue; }
    if (k > 0 && v == vertices[k - 1]) { h->list[k] = h->list[k - 1]; continue; }
    if (packed) {                                      /* r51b */
      memcpy(p + XR_PACKED_WINDOW, v + XGS_V_WINDOW, 16);
      memcpy(p + XR_PACKED_COLOR, v + XGS_V_COLOR, 16);
      memcpy(p + XR_PACKED_TEX0, v + XGS_V_TEX0, 32);  /* TEX1 follows TEX0 in both layouts */
    } else {
      memcpy(p + XGS_V_WINDOW, v + XGS_V_WINDOW, 16);
      memcpy(p + XGS_V_COLOR, v + XGS_V_COLOR, 16);
      memcpy(p + XGS_V_TEX0, v + XGS_V_TEX0, 32);      /* unit 0's s, t, r, q and unit 1's (TEX1 follows TEX0) */
    }
    h->list[k] = p;
    p += span;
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
  if (end) q->endsQueued++;
  publish(need);
  return 1;
}

void xenos_raster_queue_ahead(uint32_t ends) {
  if (q->started) waitFor(endsWithin, ends);
}

int xenos_raster_queue_pending(void) {
  return (queues[0].started && queues[0].played != queues[0].written) || (queues[1].started && queues[1].played != queues[1].written);
}

void xenos_raster_queue_drain(void) {                  /* r48f: both queues */
  Q *const was = q;
  int i;
  for (i = 0; i < 2; i++) {
    q = &queues[i];
    if (q->started) waitFor(allPlayed, 0);
  }
  q = was;
  BARRIER();                                           /* the player's changes to the frames and answers, seen from here on */
}

void xenos_raster_queue_take(XenosRasterQueueCounts *out) {
  Q *const a = &queues[0], *const b = &queues[1];   /* r48f: both queues' counts together */
  *out = a->counts;
  out->calls += b->counts.calls; out->refused += b->counts.refused; out->drains += b->counts.drains; out->full += b->counts.full;
  out->waitUs += b->counts.waitUs; out->busyUs += b->counts.busyUs; out->callbacks += b->counts.callbacks;
  out->same += b->counts.same; out->written += b->counts.written;   /* r51a */
  if (b->counts.bytes > out->bytes) out->bytes = b->counts.bytes;
  memset(&a->counts, 0, sizeof a->counts);
  memset(&b->counts, 0, sizeof b->counts);
}
