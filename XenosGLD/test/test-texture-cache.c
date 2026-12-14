/*
 * test-texture-cache: B-06's first form (xenos_texture_cache.c). The GPU copies live in plain memory here; after every use the
 * copy is compared word for word with the texels it stands for, so a stale copy is a failure.
 *   gcc -std=c99 -Wall -Wextra -I XenosGLD/src -o test-texture-cache XenosGLD/test/test-texture-cache.c XenosGLD/src/xenos_texture_cache.c
 */
#include "xenos_texture_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

/* The fake heap: allocations counted, refused on demand, GPU addresses unique. */
static long allocs, releases, live;
static int refuseAlloc;
static uint32_t nextGPU = 0x100000;
static int fakeAlloc(void *context, uint32_t bytes, XtcStorage *out) {
  (void)context;
  if (refuseAlloc) return 0;
  out->cpu = calloc(bytes / 4, 4);
  if (!out->cpu) return 0;
  out->gpu = nextGPU;
  nextGPU += bytes;
  out->bytes = bytes;
  out->handle = (void *)out->cpu;
  allocs++;
  live++;
  return 1;
}
static int refuseRelease;
static long releasesRefusedSeen;
static int fakeRelease(void *context, XtcStorage *s) {
  (void)context;
  if (refuseRelease) { releasesRefusedSeen++; return 0; }   /* the kernel refused: the storage stays "live" (lost) */
  free(s->handle);
  releases++;
  live--;
  return 1;
}

static XenosTextureCache cache;

/* "stagetime": a clock that moves one second per call, so every timed part adds exactly one per call. */
static double fakeTime;
static double fakeClock(void) { return fakeTime += 1.0; }

static const XtcEntry *entryAt(uint32_t gpu) {
  unsigned i;
  for (i = 0; i < XTC_MAX_ENTRIES; i++)
    if (cache.entry[i].used && cache.entry[i].storage.gpu == gpu) return &cache.entry[i];
  return NULL;
}


/* "reuse" tests: an entry put into the pool as the cache's eviction does (same bookkeeping as evictToPool). */
static void evictForTest(XtcEntry *e) {
  cache.pool[cache.poolCount].storage = e->storage;
  cache.pool[cache.poolCount].epoch = e->lastEpoch;
  cache.poolCount++;
  cache.poolBytes += e->storage.bytes;
  free(e->hash);
  memset(e, 0, sizeof *e);
}

/* The copy at gpu holds exactly the texels. */
static int same(uint32_t gpu, uint32_t pitch, const uint32_t *texels, uint32_t w, uint32_t h) {
  const XtcEntry *e = entryAt(gpu);
  uint32_t x, y;
  if (!e || e->pitch != pitch || pitch < w || pitch % 64) return 0;
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      if (e->storage.cpu[y * pitch + x] != texels[y * w + x]) return 0;
  return 1;
}

static uint32_t seed = 12345;
static uint32_t rnd(void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }

static XtcKey key(uint32_t n) {
  XtcKey k;
  memset(&k, 0, sizeof k);
  k.word[0] = n;
  k.word[1] = 0xabc00000u + n;
  return k;
}

int main(void) {
  static uint32_t tex[8][300 * 200];
  static const uint32_t w[8] = {300, 64, 1, 200, 17, 256, 90, 128}, h[8] = {200, 64, 1, 33, 16, 17, 150, 1};
  XtcHooks hooks = {fakeAlloc, fakeRelease, NULL, NULL};
  uint32_t gpu = 0, pitch = 0, i, round, before;
  XtcKey k;
  for (i = 0; i < 8; i++) {
    uint32_t j;
    for (j = 0; j < w[i] * h[i]; j++) tex[i][j] = rnd() | 0xff000000u;
  }

  /* one texture: new, kept, one band changed, the last band changed */
  xtc_init(&cache, &hooks, 4u << 20);
  k = key(0);
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200), "new copy", 0, 0);
  expect(cache.counts.misses == 1 && cache.counts.bandsWritten == 13 && pitch == 320, "new: 13 bands written, pitch 320",
         (long)cache.counts.bandsWritten, (long)pitch);
  xtc_next_update(&cache);
  before = cache.counts.bandsWritten;
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200) &&
         cache.counts.bandsWritten == before && cache.counts.hits == 1, "unchanged: nothing written", (long)cache.counts.bandsWritten, 0);
  xtc_next_update(&cache);
  tex[0][37 * 300 + 299] ^= 1;      /* band 2 */
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200) &&
         cache.counts.bandsWritten == before + 1, "one pixel changed: one band", (long)(cache.counts.bandsWritten - before), 0);
  xtc_next_update(&cache);
  tex[0][199 * 300] ^= 0x10000;     /* band 12, the short last one (8 rows) */
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200) &&
         cache.counts.bandsWritten == before + 2, "last band changed", (long)(cache.counts.bandsWritten - before), 0);
  /* two pixels swapped inside one band: the hash sees the order */
  xtc_next_update(&cache);
  {
    const uint32_t t = tex[0][5]; tex[0][5] = tex[0][6]; tex[0][6] = t;
  }
  expect(tex[0][5] != tex[0][6] && xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200) &&
         cache.counts.bandsWritten == before + 3, "two pixels swapped: written", (long)(cache.counts.bandsWritten - before), 0);
  /* used twice in one update: equal texels reuse it; changed ones are refused and the copy is left as it was */
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200), "twice, equal", 0, 0);
  tex[0][0] ^= 1;
  {
    uint32_t g2 = 7, p2 = 7;
    const uint32_t refusedBefore = cache.counts.refused;
    expect(xtc_use(&cache, &k, tex[0], 300, 200, &g2, &p2) == 0 && cache.counts.refused == refusedBefore + 1 && g2 == 7,
           "twice, changed: refused", (long)g2, 0);
    tex[0][0] ^= 1;
    expect(same(gpu, pitch, tex[0], 300, 200), "twice, changed: the copy as the GPU may still read it", 0, 0);
    tex[0][0] ^= 1;
  }
  /* same key, other size: another copy */
  xtc_next_update(&cache);
  expect(xtc_use(&cache, &k, tex[1], 64, 64, &gpu, &pitch) == 1 && same(gpu, pitch, tex[1], 64, 64) && cache.counts.misses == 2,
         "same key, other size: a new copy", (long)cache.counts.misses, 0);
  /* refusals: empty, too wide, over the budget, the hook refusing */
  expect(xtc_use(&cache, &k, tex[1], 0, 64, &gpu, &pitch) == 0 && xtc_use(&cache, &k, NULL, 64, 64, &gpu, &pitch) == 0 &&
         xtc_use(&cache, &k, tex[1], 5000, 1, &gpu, &pitch) == 0, "empty or too wide: refused", 0, 0);
  {
    XenosTextureCache small;
    XtcKey k2 = key(77);
    xtc_init(&small, &hooks, 64 << 10);
    expect(xtc_use(&small, &k2, tex[0], 300, 200, &gpu, &pitch) == 0 && small.held == 0, "over the budget: refused", (long)small.held, 0);
    refuseAlloc = 1;
    expect(xtc_use(&small, &k2, tex[1], 64, 64, &gpu, &pitch) == 0 && small.held == 0, "the hook refusing", 0, 0);
    refuseAlloc = 0;
    xtc_drop_all(&small);
  }
  xtc_drop_all(&cache);
  expect(live == 0 && cache.held == 0, "drop all: nothing held", live, (long)cache.held);

  /* random: eight textures under four keys each, changed at random between updates; every use compared word for word. With
     a budget for all of them (4 MiB) most bands are kept; with 1 MiB (they need about 1.7 MiB) copies are evicted. */
  {
    static const uint32_t budgets[2] = {4u << 20, 1u << 20};
    unsigned phase;
    for (phase = 0; phase < 2; phase++) {
      xtc_init(&cache, &hooks, budgets[phase]);
      for (round = 0; round < 20000; round++) {
        const uint32_t t = rnd() % 8, variant = rnd() % 4, changes = rnd() % 8 == 0 ? rnd() % 4 : 0;
        uint32_t c;
        if (rnd() % 3 == 0) xtc_next_update(&cache);
        for (c = 0; c < changes; c++) tex[t][rnd() % (w[t] * h[t])] = rnd();
        k = key(t * 4 + variant);
        if (xtc_use(&cache, &k, tex[t], w[t], h[t], &gpu, &pitch)) {
          expect(same(gpu, pitch, tex[t], w[t], h[t]), "random: the copy equals the texels", (long)round, (long)t);
        }
        expect(cache.held <= cache.budget, "random: within the budget", (long)cache.held, (long)cache.budget);
      }
      printf("random, budget %u KiB: %u hits, %u misses, %u refused, %u evictions, %u bands written, %u kept, %.0f KiB written, %.0f KiB kept\n",
             budgets[phase] >> 10, cache.counts.hits, cache.counts.misses, cache.counts.refused, cache.counts.evictions,
             cache.counts.bandsWritten, cache.counts.bandsKept, cache.counts.bytesWritten / 1024, cache.counts.bytesKept / 1024);
      if (phase == 0)
        expect(cache.counts.evictions == 0 && cache.counts.bandsKept > 4 * cache.counts.bandsWritten, "random, all fit: no eviction, most bands kept",
               (long)cache.counts.evictions, (long)cache.counts.bandsKept);
      else
        expect(cache.counts.evictions > 0, "random, too little: evictions", (long)cache.counts.evictions, 0);
      xtc_drop_all(&cache);
      expect(live == 0 && allocs == releases, "random: every allocation released", live, allocs - releases);
    }
  }

  /* the hash: one bit anywhere in a band changes it */
  {
    static uint32_t band[256 * 16];
    uint32_t a[2], b[2], bit, misses = 0;
    for (i = 0; i < 256 * 16; i++) band[i] = rnd();
    xtc_hash_band(band, 256, 16, a);
    for (bit = 0; bit < 4096; bit++) {
      const uint32_t word = rnd() % (256 * 16), mask = 1u << (rnd() % 32);
      band[word] ^= mask;
      xtc_hash_band(band, 256, 16, b);
      if (a[0] == b[0] && a[1] == b[1]) misses++;
      band[word] ^= mask;
    }
    expect(misses == 0, "hash: every single-bit change seen", (long)misses, 0);
  }
  /* stagetime: without a clock nothing is timed; with one, each hash, write, alloc and release is (texels unchanged) */
  expect(cache.counts.hashSeconds == 0 && cache.counts.writeSeconds == 0 && cache.counts.allocSeconds == 0 &&
         cache.counts.releaseSeconds == 0, "no clock: no time", 0, 0);
  xtc_drop_all(&cache);
  hooks.clock = fakeClock;
  xtc_init(&cache, &hooks, 320u * 4 * 224 + 64u * 4 * 64 - 4096);   /* both do not fit: the second evicts the first */
  k = key(40);
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200), "timed: new copy", 0, 0);
  expect(cache.counts.hashSeconds == 13 && cache.counts.writeSeconds == 13 && cache.counts.allocSeconds == 1 &&
         cache.counts.releaseSeconds == 0, "timed: 13 hashes, 13 writes, 1 alloc", (long)cache.counts.hashSeconds,
         (long)cache.counts.writeSeconds);
  xtc_next_update(&cache);
  tex[0][5 * 300 + 7] ^= 1;
  expect(xtc_use(&cache, &k, tex[0], 300, 200, &gpu, &pitch) == 1 && same(gpu, pitch, tex[0], 300, 200), "timed: one band changed", 0, 0);
  expect(cache.counts.hashSeconds == 26 && cache.counts.writeSeconds == 14, "timed: 13 more hashes, 1 more write",
         (long)cache.counts.hashSeconds, (long)cache.counts.writeSeconds);
  xtc_next_update(&cache);
  k = key(41);
  expect(xtc_use(&cache, &k, tex[1], 64, 64, &gpu, &pitch) == 1 && same(gpu, pitch, tex[1], 64, 64), "timed: second texture", 0, 0);
  expect(cache.counts.releaseSeconds == 1 && cache.counts.allocSeconds == 2 && cache.counts.evictions >= 1,
         "timed: one eviction released and timed", (long)cache.counts.releaseSeconds, (long)cache.counts.allocSeconds);
  xtc_drop_all(&cache);
  expect(live == 0, "timed: nothing left", live, 0);

  /* Decision 21, "reuse": evicted storage pooled and reused, only after a completed wait, only if at least half of it is needed;
     the pool inside the budget; emptied by drop, by xtc_pool_drop and by turning reuse off. */
  hooks.clock = NULL;
  {
    const uint32_t one = 64u * 4 * 64;                       /* a 64 x 64 copy: 16 KiB */
    long allocsBefore;
    uint32_t gA = 0, gB = 0;
    xtc_init(&cache, &hooks, one);                           /* room for one copy */
    xtc_set_reuse(&cache, 1);
    k = key(100);
    expect(xtc_use(&cache, &k, tex[1], 64, 64, &gA, &pitch) == 1, "reuse: first copy", 0, 0);
    xtc_next_update(&cache);
    /* not completed yet: the first copy's storage may still be read, so it is not reused */
    allocsBefore = allocs;
    k = key(101);
    expect(xtc_use(&cache, &k, tex[1], 64, 64, &gB, &pitch) == 1 && same(gB, pitch, tex[1], 64, 64), "reuse: second copy", 0, 0);
    expect(cache.counts.reused == 0 && cache.counts.poolNotDone == 1 && allocs == allocsBefore + 1 && gB != gA,
           "reuse: not before the wait completed", (long)cache.counts.reused, (long)cache.counts.poolNotDone);
    expect(cache.held <= cache.budget && cache.poolCount == 0, "reuse: within the budget, pool released for room",
           (long)cache.held, (long)cache.poolCount);
    xtc_completed(&cache);
    xtc_next_update(&cache);
    allocsBefore = allocs;
    k = key(102);
    tex[1][0] ^= 0x55;
    expect(xtc_use(&cache, &k, tex[1], 64, 64, &gA, &pitch) == 1 && same(gA, pitch, tex[1], 64, 64), "reuse: third copy", 0, 0);
    expect(cache.counts.reused == 1 && allocs == allocsBefore && gA == gB, "reuse: the completed storage taken, no allocation",
           (long)cache.counts.reused, (long)(allocs - allocsBefore));
    expect(cache.held == one && cache.poolBytes == 0, "reuse: held counts it once", (long)cache.held, (long)cache.poolBytes);
    tex[1][0] ^= 0x55;
    xtc_drop_all(&cache);
    expect(live == 0 && cache.held == 0 && cache.poolCount == 0, "reuse: drop all empties entries and pool", live, (long)cache.held);

    /* the size rule: a 64 KiB storage is not given to a copy that needs 16 KiB (more than twice); 24 KiB takes 32 KiB */
    xtc_init(&cache, &hooks, 4u << 20);
    xtc_set_reuse(&cache, 1);
    {
      XtcEntry *e;
      k = key(110);
      expect(xtc_use(&cache, &k, tex[5], 256, 17, &gA, &pitch) == 1, "size: 256 x 17 (32 KiB)", 0, 0);
      k = key(111);
      expect(xtc_use(&cache, &k, tex[0], 300, 200, &gB, &pitch) == 1, "size: 300 x 200", 0, 0);
      xtc_completed(&cache);
      xtc_next_update(&cache);
      /* evict both into the pool by hand: the cache's own eviction is tested above */
      e = (XtcEntry *)entryAt(gA);
      expect(e != NULL, "size: entry found", 0, 0);
      if (e) evictForTest(e);
      e = (XtcEntry *)entryAt(gB);
      if (e) evictForTest(e);
      expect(cache.poolCount == 2, "size: two pooled", (long)cache.poolCount, 0);
      /* pooled: 32 KiB (256 x 17) and 280 KiB (300 x 200). 200 x 33 needs 64 KiB: 32 is too small, 280 more than twice */
      allocsBefore = allocs;
      before = cache.counts.poolNoFit;
      k = key(112);
      expect(xtc_use(&cache, &k, tex[3], 200, 33, &gpu, &pitch) == 1, "size: 200 x 33", 0, 0);
      expect(allocs == allocsBefore + 1 && cache.counts.poolNoFit == before + 1 && gpu != gA && gpu != gB &&
             same(gpu, pitch, tex[3], 200, 33), "size: 64 KiB needed, nothing of 64 to 128 KiB pooled: allocated",
             (long)(allocs - allocsBefore), (long)(cache.counts.poolNoFit - before));
      /* 64 x 64 needs 16 KiB: the 32 KiB storage is exactly twice, so it is taken */
      allocsBefore = allocs;
      k = key(113);
      expect(xtc_use(&cache, &k, tex[1], 64, 64, &gpu, &pitch) == 1, "size: 64 x 64", 0, 0);
      expect(allocs == allocsBefore && gpu == gA && same(gpu, pitch, tex[1], 64, 64) && cache.counts.reused == 1,
             "size: 16 KiB needed, 32 KiB pooled: reused", (long)(allocs - allocsBefore), (long)cache.counts.reused);
    }
    xtc_drop_all(&cache);
    expect(live == 0, "size: nothing left", live, 0);

    /* random with reuse: every use compared word for word, the budget held, a completed wait after most updates */
    {
      static const uint32_t budgets[2] = {4u << 20, 1u << 20};
      unsigned phase;
      for (phase = 0; phase < 2; phase++) {
        xtc_init(&cache, &hooks, budgets[phase]);
        xtc_set_reuse(&cache, 1);
        for (round = 0; round < 20000; round++) {
          const uint32_t tt = rnd() % 8, variant = rnd() % 16, changes = rnd() % 8 == 0 ? rnd() % 4 : 0;
          uint32_t c;
          if (rnd() % 3 == 0) { if (rnd() % 4) xtc_completed(&cache); xtc_next_update(&cache); }
          for (c = 0; c < changes; c++) tex[tt][rnd() % (w[tt] * h[tt])] = rnd();
          k = key(200 + tt * 16 + variant);
          if (xtc_use(&cache, &k, tex[tt], w[tt], h[tt], &gpu, &pitch))
            expect(same(gpu, pitch, tex[tt], w[tt], h[tt]), "reuse random: the copy equals the texels", (long)round, (long)tt);
          expect(cache.held <= cache.budget, "reuse random: within the budget", (long)cache.held, (long)cache.budget);
          {
            uint32_t sum = 0, n;
            for (n = 0; n < XTC_MAX_ENTRIES; n++) if (cache.entry[n].used) sum += cache.entry[n].storage.bytes;
            for (n = 0; n < cache.poolCount; n++) sum += cache.pool[n].storage.bytes;
            expect(sum == cache.held, "reuse random: held is entries plus pool", (long)sum, (long)cache.held);
            for (n = 0; n < cache.poolCount; n++)
              expect(entryAt(cache.pool[n].storage.gpu) == NULL, "reuse random: a pooled storage belongs to no entry", (long)n, 0);
          }
        }
        printf("reuse random, budget %u KiB: %u hits, %u misses, %u allocated, %u reused, %u pooled, %u released from the pool, no fit %u, not done %u, refused %u\n",
               budgets[phase] >> 10, cache.counts.hits, cache.counts.misses, cache.counts.allocated, cache.counts.reused,
               cache.counts.pooled, cache.counts.poolReleased, cache.counts.poolNoFit, cache.counts.poolNotDone, cache.counts.refused);
        if (phase == 1) expect(cache.counts.reused > 0 && cache.counts.poolNotDone > 0, "reuse random: reused, and waited", 0, 0);
        xtc_pool_drop(&cache);
        expect(cache.poolCount == 0 && cache.poolBytes == 0, "reuse random: pool dropped", (long)cache.poolCount, 0);
        xtc_set_reuse(&cache, 0);
        xtc_drop_all(&cache);
        expect(live == 0 && allocs == releases, "reuse random: every allocation released", live, allocs - releases);
      }
    }

    /* a refused release is counted (the storage is lost, as the GLD loses a handle the kernel would not free) */
    xtc_init(&cache, &hooks, 4u << 20);
    k = key(120);
    expect(xtc_use(&cache, &k, tex[1], 64, 64, &gpu, &pitch) == 1, "refused release: a copy", 0, 0);
    refuseRelease = 1;
    xtc_drop_all(&cache);
    refuseRelease = 0;
    expect(cache.counts.releasesRefused == 1 && releasesRefusedSeen == 1 && cache.held == 0, "refused release: counted",
           (long)cache.counts.releasesRefused, (long)cache.held);
    live--;   /* the fake's lost storage, so later checks start from zero */

    /* sizes counted with reuse off as well: class k holds sizes below 4 KiB << k, so 16 KiB is in class 3 */
    xtc_init(&cache, &hooks, 4u << 20);
    k = key(130);
    expect(xtc_use(&cache, &k, tex[1], 64, 64, &gpu, &pitch) == 1 && cache.counts.missBytes[3] == 1 && cache.counts.missNewKey == 1,
           "sizes: 16 KiB counted in class 3 (16 to 32 KiB), new key", (long)cache.counts.missBytes[3], (long)cache.counts.missNewKey);
    xtc_next_update(&cache);
    expect(xtc_use(&cache, &k, tex[3], 200, 33, &gpu, &pitch) == 1 && cache.counts.missSameKey == 1,
           "sizes: same key, other size", (long)cache.counts.missSameKey, 0);
    xtc_drop_all(&cache);
  }

  printf("test-texture-cache: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
