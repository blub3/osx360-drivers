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

static void release(XenosTextureCache *c, XtcEntry *e) {
  const double t0 = clk(c);
  c->hooks.release(c->hooks.context, &e->storage);
  c->counts.releaseSeconds += clk(c) - t0;
  c->held -= e->storage.bytes;
  free(e->hash);
  memset(e, 0, sizeof *e);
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
  int got;
  if (!texels || width == 0 || height == 0 || width > 4096 || height > 4096) { c->counts.refused++; return 0; }
  for (i = 0; i < XTC_MAX_ENTRIES; i++) {
    XtcEntry *x = &c->entry[i];
    if (!x->used) { if (!slot) slot = x; continue; }
    if (x->width == width && x->height == height && !memcmp(&x->key, key, sizeof *key)) { e = x; break; }
  }
  bands = (height + XTC_BAND_ROWS - 1) / XTC_BAND_ROWS;
  if (e) {
    c->counts.hits++;
  } else {
    const uint32_t p = (width + 63) & ~63u;
    /* the command checker counts a texture's rows rounded up to 32 (XenosCommandCheck.c, textureLevelBytes) */
    bytes = (p * 4 * ((height + 31) & ~31u) + 4095) & ~4095u;
    if (bytes > c->budget) { c->counts.refused++; return 0; }
    while (c->held + bytes > c->budget || !slot) {
      XtcEntry *victim = oldest(c);
      if (!victim) { c->counts.refused++; return 0; }
      release(c, victim);
      c->counts.evictions++;
      if (!slot) slot = victim;
    }
    e = slot;
    e->hash = malloc(bands * 2 * sizeof *e->hash);
    if (!e->hash) { c->counts.refused++; return 0; }
    t0 = clk(c);
    got = c->hooks.alloc(c->hooks.context, bytes, &e->storage);
    c->counts.allocSeconds += clk(c) - t0;
    if (!got || e->storage.bytes < bytes) {
      if (e->storage.bytes) c->hooks.release(c->hooks.context, &e->storage);
      free(e->hash);
      memset(e, 0, sizeof *e);
      c->counts.refused++;
      return 0;
    }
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
  *gpu = e->storage.gpu;
  *pitch = e->pitch;
  return 1;
}

void xtc_drop_all(XenosTextureCache *c) {
  uint32_t i;
  for (i = 0; i < XTC_MAX_ENTRIES; i++)
    if (c->entry[i].used) release(c, &c->entry[i]);
}
