/* xenos_raster_queue (r48): see xenos_raster_queue.h.
 *
 * The arena holds the calls one after another, each a Head, its vertex pointers, its containers and its vertices; positions
 * are counted in bytes from the start of the arena's use (they only grow, and compare by != so their wrap does no harm). The
 * caller publishes `written` after a call is complete; the player publishes `played` after it has played up to there. Each
 * side that waits says so in a flag and checks again after a full barrier; the other side signals only when it sees the
 * flag (both store, then barrier, then load: at least one of them sees the other). The arena is emptied only in a drain, when
 * the player has played everything: `base` (the position of the arena's first byte) moves to `written` then. */
#include "xenos_raster_queue.h"
#include <pthread.h>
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

typedef struct {
  uint32_t bytes, slot, count, hasUnit;          /* r48b: hasUnit 2: a clear, count its mask */
  XenosRaster *r;
  XenosRasterReason *answer;
  const uint8_t **list;
  XenosGLDState s;
  XenosGLDRaster rs;
  XenosRasterUnit unit;
} Head;

static uint8_t *arena;
static uint32_t arenaBytes;
static volatile uint32_t written, played, base;
static volatile int playerSleeps, callerWaits;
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
static void publish(uint32_t need);

static void *player(void *unused) {
  uint32_t read = 0;
  (void)unused;
  for (;;) {
    uint32_t to = written, t0;
    BARRIER();                              /* the calls up to `to` are complete before they are read */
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
      Head *h = (Head *)(arena + (read - base));
      const XenosRasterReason why = h->hasUnit == 2 ? xenos_raster_clear(h->r, h->count, &h->s, &h->rs)
                                    : xenos_raster_draw(h->r, h->slot, h->list, h->count, &h->s, &h->rs, h->hasUnit ? &h->unit : NULL);
      if (h->answer) *h->answer = why;
      counts.calls++;
      if (why != XR_OK) counts.refused++;
      read += h->bytes;
    }
    counts.busyUs += microseconds() - t0;
    BARRIER();                              /* the frame's changes and the answers before `played` */
    played = read;
    BARRIER();
    if (callerWaits) {
      pthread_mutex_lock(&lock);
      pthread_cond_signal(&done);
      pthread_mutex_unlock(&lock);
    }
  }
  return NULL;
}

int xenos_raster_queue_start(uint32_t bytes) {
  pthread_t thread;
  pthread_attr_t attr;
  if (started) return 0;
  arenaBytes = up(bytes);
  if ((arena = malloc(arenaBytes)) == NULL) return -1;
  written = played = base = 0;
  pthread_attr_init(&attr);
  pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&thread, &attr, player, NULL) != 0) { pthread_attr_destroy(&attr); free(arena); arena = NULL; return -1; }
  pthread_attr_destroy(&attr);
  started = 1;
  return 0;
}

int xenos_raster_queue_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                            const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit,
                            XenosRasterReason *answer) {
  const uint32_t at = written - base;
  const uint32_t containers = unit ? (unit->container != NULL) + (unit->container1 != NULL) : 0;
  const uint32_t need = up(sizeof(Head)) + up(count * sizeof(const uint8_t *)) + containers * kContainerBytes + count * kVertexSpan;
  uint8_t *p;
  Head *h;
  uint32_t k;
  if (!started || need > arenaBytes - at) { if (started) counts.full++; return 0; }
  p = arena + at;
  h = (Head *)p;
  h->bytes = need; h->slot = slot; h->count = count; h->hasUnit = unit != NULL;
  h->r = r; h->answer = answer;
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
  if (at + need > counts.bytes) counts.bytes = at + need;
  publish(need);
  return 1;
}

static void publish(uint32_t need) {
  BARRIER();                                         /* the call is complete before it is published */
  written += need;
  BARRIER();
  if (playerSleeps) {
    pthread_mutex_lock(&lock);
    pthread_cond_signal(&wake);
    pthread_mutex_unlock(&lock);
  }
}

int xenos_raster_queue_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs,
                             XenosRasterReason *answer) {
  const uint32_t at = written - base, need = up(sizeof(Head));
  Head *h;
  if (!started || need > arenaBytes - at) { if (started) counts.full++; return 0; }
  h = (Head *)(arena + at);
  h->bytes = need; h->slot = 0; h->count = mask; h->hasUnit = 2;
  h->r = r; h->answer = answer; h->list = NULL;
  h->s = *s; h->rs = *rs;
  if (at + need > counts.bytes) counts.bytes = at + need;
  publish(need);
  return 1;
}

int xenos_raster_queue_pending(void) { return started && played != written; }

void xenos_raster_queue_drain(void) {
  if (!started) return;
  if (played != written) {
    const uint32_t t0 = microseconds();
    pthread_mutex_lock(&lock);
    callerWaits = 1;
    BARRIER();
    while (played != written) pthread_cond_wait(&done, &lock);
    callerWaits = 0;
    pthread_mutex_unlock(&lock);
    counts.drains++;
    counts.waitUs += microseconds() - t0;
  }
  BARRIER();                                /* the player's changes to the frames and answers, seen from here on */
  base = written;                                      /* the arena is empty: the next call is at its start */
}

void xenos_raster_queue_take(XenosRasterQueueCounts *out) {
  *out = counts;
  memset(&counts, 0, sizeof counts);
}
