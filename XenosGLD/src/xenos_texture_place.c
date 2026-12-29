/*
 * xenos_texture_place.c: see xenos_texture_place.h (r46, G-2).
 */
#include "xenos_texture_place.h"
#include <string.h>

void xtp_init(XenosTexturePlace *p) { memset(p, 0, sizeof *p); }

static int chained(const XenosRasterTexture *x) { return (x->levelNumber & XR_CHAIN) != 0; }

uint32_t xtp_bytes(const XenosRasterTexture *x) {
  if (chained(x)) return x->mipOffset + xenos_texture_chain_bytes(x->level.width, x->level.height);
  return xenos_texture_bytes(x->level.width, x->level.height);
}

static int sameLevel(const XenosTextureLevel *a, const XenosTextureLevel *b) {
  return a->revision == b->revision && a->width == b->width && a->height == b->height && a->row == b->row &&
         a->format == b->format && a->type == b->type && a->picture == b->picture && a->client == b->client;
}

/* The levels a texture's texels come from: the level, or the chain's base to top. */
static int sameTexels(const XenosRasterTexture *a, const XenosRasterTexture *b) {
  uint32_t k;
  if (a->id != b->id || a->levelNumber != b->levelNumber || a->base != b->base || !sameLevel(&a->level, &b->level)) return 0;
  if (!chained(a)) return 1;
  if (a->top != b->top || a->mipOffset != b->mipOffset) return 0;
  for (k = a->levelNumber & 0xFF; k <= a->top && k < XT_MAX_LEVELS; k++)
    if (!sameLevel(&a->chain[k], &b->chain[k])) return 0;
  return 1;
}

static int keepable(const XenosRasterTexture *x) {
  uint32_t k;
  if (x->id == XR_BACKGROUND_ID || x->level.client) return 0;
  if (chained(x))
    for (k = x->levelNumber & 0xFF; k <= x->top && k < XT_MAX_LEVELS; k++)
      if (x->chain[k].client) return 0;
  return 1;
}

int xtp_keepable(const XenosRasterTexture *x) { return keepable(x); }   /* r56 */

static void dropAll(XenosTexturePlace *p) {
  p->count = p->countBefore = 0;
  p->low = p->lowBefore = 0;
  p->resets++;
}

/* One try at the frame: 1 if it fits beside the copies there are. */
static int tryPlace(XenosTexturePlace *p, XenosRaster *r) {
  uint32_t i, e, high = p->areaBytes;
  p->frameHits = p->frameMisses = p->frameBytesKept = 0;
  for (i = 0; i < r->textures; i++) {
    XenosRasterTexture *x = &r->texture[i];
    const uint32_t bytes = xtp_bytes(x);
    x->placed = 0;
    if (!keepable(x)) {                                 /* from the top, this frame only */
      if (bytes > high - p->low) return 0;
      high -= bytes;
      x->offset = high;
      continue;
    }
    for (e = 0; e < p->count; e++)
      if (sameTexels(&p->entry[e].key, x)) break;
    if (e < p->count) {
      x->offset = p->entry[e].key.offset;
      x->placed = !p->entry[e].pending;                 /* a copy made earlier in this frame is written by the build anyway */
      if (x->placed) { p->frameHits++; p->frameBytesKept += bytes; }
      continue;
    }
    if (p->count == XTP_MAX || bytes > high - p->low) return 0;
    x->offset = p->low;
    p->entry[p->count].key = *x;
    p->entry[p->count].bytes = bytes;
    p->entry[p->count].pending = 1;
    p->count++;
    p->low += bytes;
    p->frameMisses++;
  }
  return 1;
}

int xtp_place(XenosTexturePlace *p, XenosRaster *r, uint32_t areaGpu, uint32_t areaBytes) {
  uint32_t i;
  if (p->areaGpu != areaGpu || p->areaBytes != areaBytes) {
    dropAll(p);
    p->areaGpu = areaGpu;
    p->areaBytes = areaBytes;
  }
  p->lowBefore = p->low;
  p->countBefore = p->count;
  if (tryPlace(p, r)) { p->hits += p->frameHits; p->misses += p->frameMisses; return 1; }
  /* the copies and the frame do not fit together: every copy dropped, the frame again from the bottom */
  dropAll(p);
  if (tryPlace(p, r)) { p->hits += p->frameHits; p->misses += p->frameMisses; return 1; }
  /* the frame alone does not fit: its own layout (from 0, contiguous, as recorded), nothing kept */
  dropAll(p);
  p->unplaced++;
  {
    uint32_t at = 0;
    for (i = 0; i < r->textures; i++) {
      r->texture[i].placed = 0;
      r->texture[i].offset = at;
      at += xtp_bytes(&r->texture[i]);
    }
  }
  p->frameHits = p->frameMisses = p->frameBytesKept = 0;
  return 0;
}

void xtp_done(XenosTexturePlace *p, int written) {
  uint32_t e;
  for (e = 0; e < p->count; e++) p->entry[e].pending = 0;
  if (!written) {                                       /* the new copies' texels were not written: forgotten */
    p->count = p->countBefore;
    p->low = p->lowBefore;
  }
  p->countBefore = p->count;
  p->lowBefore = p->low;
}
