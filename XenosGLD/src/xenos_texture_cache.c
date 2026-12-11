/*
 * xenos_texture_cache.c: see xenos_texture_cache.h.
 */
#include "xenos_texture_cache.h"
#include <stdlib.h>
#include <string.h>

void xtc_init(XenosTextureCache *c, const XtcHooks *hooks, uint32_t budgetBytes) {
  memset(c, 0, sizeof *c);
  c->hooks = *hooks;
  c->budget = budgetBytes;
  c->update = 1;
  c->epoch = 1;
}

static uint32_t sizeClass(uint32_t bytes) {
  uint32_t k = 0;
  while (k + 1 < XTC_SIZE_CLASSES && bytes >= 4096u << k) k++;
  return k;
}

void xtc_next_update(XenosTextureCache *c) { c->update++; }

/* Two independent 32-bit lanes over the band's words, each word mixed with its index in the band (a word moved within the
   band changes the hash). Multiplications by odd constants and rotations: cheap on the Xenon, no 64-bit arithmetic. */
void xtc_hash_band(const uint32_t *texels, uint32_t width, uint32_t rows, uint32_t out[2]) {
  uint32_t a = 0x811c9dc5u ^ width, b = 0x9e3779b9u ^ (rows << 16), i;
  const uint32_t n = width * rows;
  for (i = 0; i < n; i++) {
    const uint32_t w = texels[i] ^ i;
    a = (a ^ w) * 0x01000193u;
    a = a << 13 | a >> 19;
    b = (b + w) * 0x85ebca77u;
    b ^= b >> 15;
  }
  out[0] = a;
  out[1] = b ^ (a >> 7);
}

static double clk(const XenosTextureCache *c) { return c->hooks.clock ? c->hooks.clock() : 0; }

static void releaseStorage(XenosTextureCache *c, XtcStorage *s) {
  const double t0 = clk(c);
  if (!c->hooks.release(c->hooks.context, s)) c->counts.releasesRefused++;
  c->counts.releaseSeconds += clk(c) - t0;
  c->held -= s->bytes;
}

static void release(XenosTextureCache *c, XtcEntry *e) {
  releaseStorage(c, &e->storage);
  free(e->hash);
  memset(e, 0, sizeof *e);
}

/* "reuse": an evicted entry's storage into the pool (held unchanged); a full pool releases it at once. */
static void evictToPool(XenosTextureCache *c, XtcEntry *e) {
  c->counts.evictions++;
  c->counts.evictBytes[sizeClass(e->storage.bytes)]++;
  if (c->poolCount < XTC_POOL) {
    c->pool[c->poolCount].storage = e->storage;
    c->pool[c->poolCount].epoch = e->lastEpoch;
    c->poolCount++;
    c->poolBytes += e->storage.bytes;
    c->counts.pooled++;
    free(e->hash);
    memset(e, 0, sizeof *e);
  } else {
    release(c, e);
  }
}

static void poolRemove(XenosTextureCache *c, uint32_t i) {
  c->poolBytes -= c->pool[i].storage.bytes;
  c->pool[i] = c->pool[--c->poolCount];
}

/* The largest pooled storage released (to make room within the budget). */
static void poolReleaseLargest(XenosTextureCache *c) {
  uint32_t i, best = 0;
  XtcStorage s;
  for (i = 1; i < c->poolCount; i++)
    if (c->pool[i].storage.bytes > c->pool[best].storage.bytes) best = i;
  s = c->pool[best].storage;
  poolRemove(c, best);
  releaseStorage(c, &s);
  c->counts.poolReleased++;
}

/* The smallest pooled storage of at least bytes and at most twice them whose last reader has completed; -1: none (*waiting:
   one would fit but the GPU may still read it). */
static int poolFit(XenosTextureCache *c, uint32_t bytes, int *waiting) {
  uint32_t i;
  int best = -1;
  *waiting = 0;
  for (i = 0; i < c->poolCount; i++) {
    const XtcPooled *p = &c->pool[i];
    if (p->storage.bytes < bytes || p->storage.bytes / 2 > bytes) continue;
    if (p->epoch > c->doneEpoch) { *waiting = 1; continue; }
    if (best < 0 || p->storage.bytes < c->pool[best].storage.bytes) best = (int)i;
  }
  return best;
}

void xtc_set_reuse(XenosTextureCache *c, int on) {
  if (!on) xtc_pool_drop(c);
  c->reuse = on != 0;
}

void xtc_completed(XenosTextureCache *c) { c->doneEpoch = c->epoch++; }

void xtc_pool_drop(XenosTextureCache *c) {
  while (c->poolCount) {
    XtcStorage s = c->pool[c->poolCount - 1].storage;
    poolRemove(c, c->poolCount - 1);
    releaseStorage(c, &s);
    c->counts.poolReleased++;
  }
}

/* The least recently used entry not used in this update; NULL if there is none. */
static XtcEntry *oldest(XenosTextureCache *c) {
  XtcEntry *best = NULL;
  uint32_t i;
  for (i = 0; i < XTC_MAX_ENTRIES; i++) {
    XtcEntry *e = &c->entry[i];
    if (e->used && e->lastUse != c->update && (!best || e->lastUse < best->lastUse)) best = e;
  }
  return best;
}

int xtc_copy_doubles = 0;

typedef double XtcDouble __attribute__((__may_alias__));   /* the words read as doubles: only moved, never computed */

void xtc_copy_row(volatile uint32_t *to, const uint32_t *from, uint32_t words) {
  uint32_t i = 0;
  if (xtc_copy_doubles && words >= 2 && (((uintptr_t)to ^ (uintptr_t)from) & 7) == 0) {
    uint32_t k, pairs;
    volatile XtcDouble *t;
    const XtcDouble *f;
    if ((uintptr_t)to & 7) { to[0] = from[0]; i = 1; }
    t = (volatile XtcDouble *)(uintptr_t)(to + i);
    f = (const XtcDouble *)(uintptr_t)(from + i);
    pairs = (words - i) / 2;
    for (k = 0; k + 4 <= pairs; k += 4) {
      const XtcDouble a = f[k], b = f[k + 1], c = f[k + 2], d = f[k + 3];
      t[k] = a; t[k + 1] = b; t[k + 2] = c; t[k + 3] = d;
    }
    for (; k < pairs; k++) t[k] = f[k];
    i += pairs * 2;
  }
  for (; i < words; i++) to[i] = from[i];
}

static void writeBand(XtcEntry *e, const uint32_t *texels, uint32_t band) {
  const uint32_t top = band * XTC_BAND_ROWS, bottom = top + XTC_BAND_ROWS < e->height ? top + XTC_BAND_ROWS : e->height;
  uint32_t y;
  for (y = top; y < bottom; y++) xtc_copy_row(e->storage.cpu + y * e->pitch, texels + y * e->width, e->width);
}

static void hashBand(XenosTextureCache *c, const uint32_t *texels, uint32_t width, uint32_t rows, uint32_t out[2]) {
  const double t0 = clk(c);
  xtc_hash_band(texels, width, rows, out);
  c->counts.hashSeconds += clk(c) - t0;
}
static void writeBandTimed(XenosTextureCache *c, XtcEntry *e, const uint32_t *texels, uint32_t band) {
  const double t0 = clk(c);
  writeBand(e, texels, band);
  c->counts.writeSeconds += clk(c) - t0;
}

int xtc_use(XenosTextureCache *c, const XtcKey *key, const uint32_t *texels, uint32_t width, uint32_t height, uint32_t *gpu,
            uint32_t *pitch) {
  XtcEntry *e = NULL, *slot = NULL;
  uint32_t i, bands, band, bytes;
  double t0;
  int got, sameKey = 0, fit = -1, waiting = 0;
  if (!texels || width == 0 || height == 0 || width > 4096 || height > 4096) { c->counts.refused++; return 0; }
  for (i = 0; i < XTC_MAX_ENTRIES; i++) {
    XtcEntry *x = &c->entry[i];
    if (!x->used) { if (!slot) slot = x; continue; }
    if (!memcmp(&x->key, key, sizeof *key)) {
      if (x->width == width && x->height == height) { e = x; break; }
      sameKey = 1;
    }
  }
  bands = (height + XTC_BAND_ROWS - 1) / XTC_BAND_ROWS;
  if (e) {
    c->counts.hits++;
  } else {
    const uint32_t p = (width + 63) & ~63u;
    /* the command checker counts a texture's rows rounded up to 32 (XenosCommandCheck.c, textureLevelBytes) */
    bytes = (p * 4 * ((height + 31) & ~31u) + 4095) & ~4095u;
    if (bytes > c->budget) { c->counts.refused++; return 0; }
    if (!c->reuse) {
      while (c->held + bytes > c->budget || !slot) {
        XtcEntry *victim = oldest(c);
        if (!victim) { c->counts.refused++; return 0; }
        c->counts.evictBytes[sizeClass(victim->storage.bytes)]++;
        release(c, victim);
        c->counts.evictions++;
        if (!slot) slot = victim;
      }
    } else {
      while (!slot) {
        XtcEntry *victim = oldest(c);
        if (!victim) { c->counts.refused++; return 0; }
        evictToPool(c, victim);
        slot = victim;
      }
      fit = poolFit(c, bytes, &waiting);
      /* Room within the budget: pooled storage that does not fit is released first (largest first); then the oldest entry
         goes into the pool, and is taken if it fits. */
      while (fit < 0 && c->held + bytes > c->budget) {
        if (c->poolCount) {
          poolReleaseLargest(c);
        } else {
          XtcEntry *victim = oldest(c);
          if (!victim) { c->counts.refused++; return 0; }
          evictToPool(c, victim);
          fit = poolFit(c, bytes, &waiting);
        }
      }
      if (fit < 0) {
        if (waiting) c->counts.poolNotDone++; else c->counts.poolNoFit++;
      }
    }
    e = slot;
    e->hash = malloc(bands * 2 * sizeof *e->hash);
    if (!e->hash) { c->counts.refused++; return 0; }
    if (fit >= 0) {
      e->storage = c->pool[fit].storage;
      poolRemove(c, (uint32_t)fit);
      c->held -= e->storage.bytes;   /* added again below, as for a new allocation */
      c->counts.reused++;
    } else {
      t0 = clk(c);
      got = c->hooks.alloc(c->hooks.context, bytes, &e->storage);
      c->counts.allocSeconds += clk(c) - t0;
      if (!got || e->storage.bytes < bytes) {
        if (e->storage.bytes && !c->hooks.release(c->hooks.context, &e->storage)) c->counts.releasesRefused++;
        free(e->hash);
        memset(e, 0, sizeof *e);
        c->counts.refused++;
        return 0;
      }
      c->counts.allocated++;
    }
    c->counts.missBytes[sizeClass(bytes)]++;   /* the bytes needed */
    if (sameKey) c->counts.missSameKey++; else c->counts.missNewKey++;
    e->used = 1;
    e->key = *key;
    e->width = width;
    e->height = height;
    e->pitch = p;
    c->held += e->storage.bytes;
    c->counts.misses++;
    for (band = 0; band < bands; band++) e->hash[band * 2] = e->hash[band * 2 + 1] = 0;
    /* a new copy: every band is written, whatever its hash */
    for (band = 0; band < bands; band++) {
      const uint32_t rows = band * XTC_BAND_ROWS + XTC_BAND_ROWS < height ? XTC_BAND_ROWS : height - band * XTC_BAND_ROWS;
      hashBand(c, texels + band * XTC_BAND_ROWS * width, width, rows, &e->hash[band * 2]);
      writeBandTimed(c, e, texels, band);
      c->counts.bandsWritten++;
      c->counts.bytesWritten += (double)rows * width * 4;
    }
    e->lastUse = c->update;
    e->lastEpoch = c->epoch;
    *gpu = e->storage.gpu;
    *pitch = e->pitch;
    return 1;
  }
  if (e->lastUse == c->update) {
    /* Used before in this update: the GPU may not have read it yet, so it is not written now. Equal texels use it as it is;
       changed ones (GLEngine changed the texture between two drawings) are staged by the caller. */
    for (band = 0; band < bands; band++) {
      const uint32_t rows = band * XTC_BAND_ROWS + XTC_BAND_ROWS < height ? XTC_BAND_ROWS : height - band * XTC_BAND_ROWS;
      uint32_t h[2];
      hashBand(c, texels + band * XTC_BAND_ROWS * width, width, rows, h);
      if (h[0] != e->hash[band * 2] || h[1] != e->hash[band * 2 + 1]) { c->counts.refused++; return 0; }
    }
    c->counts.bandsKept += bands;
    e->lastEpoch = c->epoch;
    *gpu = e->storage.gpu;
    *pitch = e->pitch;
    return 1;
  }
  for (band = 0; band < bands; band++) {
    const uint32_t rows = band * XTC_BAND_ROWS + XTC_BAND_ROWS < height ? XTC_BAND_ROWS : height - band * XTC_BAND_ROWS;
    uint32_t h[2];
    hashBand(c, texels + band * XTC_BAND_ROWS * width, width, rows, h);
    if (h[0] == e->hash[band * 2] && h[1] == e->hash[band * 2 + 1]) {
      c->counts.bandsKept++;
      c->counts.bytesKept += (double)rows * width * 4;
      continue;
    }
    e->hash[band * 2] = h[0];
    e->hash[band * 2 + 1] = h[1];
    writeBandTimed(c, e, texels, band);
    c->counts.bandsWritten++;
    c->counts.bytesWritten += (double)rows * width * 4;
  }
  e->lastUse = c->update;
  e->lastEpoch = c->epoch;
  *gpu = e->storage.gpu;
  *pitch = e->pitch;
  return 1;
}

void xtc_drop_all(XenosTextureCache *c) {
  uint32_t i;
  for (i = 0; i < XTC_MAX_ENTRIES; i++)
    if (c->entry[i].used) release(c, &c->entry[i]);
  xtc_pool_drop(c);
}
