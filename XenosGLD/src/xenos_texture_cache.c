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

void xtc_hash_tile(const uint32_t *texels, uint32_t stride, uint32_t cols, uint32_t rows, uint32_t out[2]) {
  uint32_t a = 0x811c9dc5u ^ cols, b = 0x9e3779b9u ^ (rows << 16), i = 0, x, y;
  for (y = 0; y < rows; y++) {
    const uint32_t *row = texels + y * stride;
    for (x = 0; x < cols; x++, i++) {
      const uint32_t w = row[x] ^ i;
      a = (a ^ w) * 0x01000193u;
      a = a << 13 | a >> 19;
      b = (b + w) * 0x85ebca77u;
      b ^= b >> 15;
    }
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
  free(e->valid);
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

void xtc_set_part(XenosTextureCache *c, int on) {
  xtc_drop_all(c);
  c->part = on != 0;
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

/* Tile t (band t / tilesAcross, column block t % tilesAcross): its rectangle in texels. */
static void tileRect(const XtcEntry *e, uint32_t t, uint32_t *x, uint32_t *y, uint32_t *cols, uint32_t *rows) {
  const uint32_t band = t / e->tilesAcross, k = t % e->tilesAcross;
  *y = band * XTC_BAND_ROWS;
  *rows = *y + XTC_BAND_ROWS < e->height ? XTC_BAND_ROWS : e->height - *y;
  *x = k * e->tileCols;
  *cols = *x + e->tileCols < e->width ? e->tileCols : e->width - *x;
}

static void hashTile(XenosTextureCache *c, const XtcEntry *e, const uint32_t *texels, uint32_t t, uint32_t out[2]) {
  uint32_t x, y, cols, rows;
  const double t0 = clk(c);
  tileRect(e, t, &x, &y, &cols, &rows);
  if (cols == e->width) xtc_hash_band(texels + y * e->width, cols, rows, out);   /* a whole band: as before */
  else xtc_hash_tile(texels + y * e->width + x, e->width, cols, rows, out);
  c->counts.hashSeconds += clk(c) - t0;
}

static void writeTile(XenosTextureCache *c, XtcEntry *e, const uint32_t *texels, uint32_t t) {
  uint32_t x, y, cols, rows, r;
  const double t0 = clk(c);
  tileRect(e, t, &x, &y, &cols, &rows);
  for (r = y; r < y + rows; r++) xtc_copy_row(e->storage.cpu + r * e->pitch + x, texels + r * e->width + x, cols);
  c->counts.writeSeconds += clk(c) - t0;
  c->counts.bandsWritten++;
  c->counts.bytesWritten += (double)rows * cols * 4;
}

static uint32_t tileBytes(const XtcEntry *e, uint32_t t) {
  uint32_t x, y, cols, rows;
  tileRect(e, t, &x, &y, &cols, &rows);
  return rows * cols * 4;
}

int xtc_use(XenosTextureCache *c, const XtcKey *key, const uint32_t *texels, uint32_t width, uint32_t height, uint32_t *gpu,
            uint32_t *pitch) {
  return xtc_use_part(c, key, texels, width, height, 0, 0, width, height, gpu, pitch);
}

int xtc_use_part(XenosTextureCache *c, const XtcKey *key, const uint32_t *texels, uint32_t width, uint32_t height,
                 uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t *gpu, uint32_t *pitch) {
  XtcEntry *e = NULL, *slot = NULL;
  uint32_t i, bands, tiles, across, cols, t, bytes, k0, k1, b0, b1, band, k;
  double t0;
  int got, sameKey = 0, fit = -1, waiting = 0;
  if (!texels || width == 0 || height == 0 || width > 4096 || height > 4096) { c->counts.refused++; return 0; }
  if (!c->part) { x0 = y0 = 0; x1 = width; y1 = height; }
  if (x1 > width) x1 = width;
  if (y1 > height) y1 = height;
  if (x0 >= x1 || y0 >= y1) { c->counts.refused++; return 0; }
  for (i = 0; i < XTC_MAX_ENTRIES; i++) {
    XtcEntry *x = &c->entry[i];
    if (!x->used) { if (!slot) slot = x; continue; }
    if (!memcmp(&x->key, key, sizeof *key)) {
      if (x->width == width && x->height == height) { e = x; break; }
      sameKey = 1;
    }
  }
  bands = (height + XTC_BAND_ROWS - 1) / XTC_BAND_ROWS;
  cols = c->part ? XTC_TILE_COLS : width;
  across = (width + cols - 1) / cols;
  tiles = bands * across;
  b0 = y0 / XTC_BAND_ROWS; b1 = (y1 - 1) / XTC_BAND_ROWS;   /* the tiles needed: bands b0..b1, column blocks k0..k1 */
  k0 = x0 / cols; k1 = (x1 - 1) / cols;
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
    e->hash = malloc(tiles * 2 * sizeof *e->hash);
    e->valid = calloc(tiles, 1);
    if (!e->hash || !e->valid) { free(e->hash); free(e->valid); e->hash = NULL; e->valid = NULL; c->counts.refused++; return 0; }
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
        free(e->valid);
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
    e->tileCols = cols;
    e->tilesAcross = across;
    c->held += e->storage.bytes;
    c->counts.misses++;
    for (t = 0; t < tiles; t++) e->hash[t * 2] = e->hash[t * 2 + 1] = 0;
    /* a new copy: every needed tile is written, whatever its hash; the others stay not valid */
    for (t = 0; t < tiles; t++) {
      band = t / across; k = t % across;
      if (band < b0 || band > b1 || k < k0 || k > k1) { c->counts.bytesSkipped += tileBytes(e, t); continue; }
      hashTile(c, e, texels, t, &e->hash[t * 2]);
      writeTile(c, e, texels, t);
      e->valid[t] = 1;
    }
    e->lastUse = c->update;
    e->lastEpoch = c->epoch;
    *gpu = e->storage.gpu;
    *pitch = e->pitch;
    return 1;
  }
  if (e->lastUse == c->update) {
    /* Used before in this update: the GPU may not have read it yet, so it is not written now. Equal texels use it as it is;
       changed ones (GLEngine changed the texture between two drawings), or a needed tile never written, are staged by the
       caller. */
    uint32_t kept = 0;
    for (t = 0; t < tiles; t++) {
      uint32_t h[2];
      band = t / across; k = t % across;
      if (band < b0 || band > b1 || k < k0 || k > k1) continue;
      if (!e->valid[t]) { c->counts.refused++; return 0; }
      hashTile(c, e, texels, t, h);
      if (h[0] != e->hash[t * 2] || h[1] != e->hash[t * 2 + 1]) { c->counts.refused++; return 0; }
      kept++;
    }
    c->counts.bandsKept += kept;
    e->lastEpoch = c->epoch;
    *gpu = e->storage.gpu;
    *pitch = e->pitch;
    return 1;
  }
  for (t = 0; t < tiles; t++) {
    uint32_t h[2];
    band = t / across; k = t % across;
    if (band < b0 || band > b1 || k < k0 || k > k1) { c->counts.bytesSkipped += tileBytes(e, t); continue; }
    hashTile(c, e, texels, t, h);
    if (e->valid[t] && h[0] == e->hash[t * 2] && h[1] == e->hash[t * 2 + 1]) {
      c->counts.bandsKept++;
      c->counts.bytesKept += tileBytes(e, t);
      continue;
    }
    e->hash[t * 2] = h[0];
    e->hash[t * 2 + 1] = h[1];
    writeTile(c, e, texels, t);
    e->valid[t] = 1;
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
