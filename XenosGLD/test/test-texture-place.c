/*
 * test-texture-place: xenos_texture_place (r46, G-2). Frames of random textures (a pool of containers whose levels change
 * revision now and then, chains, the drawable's picture, client storage) are placed in a small area, so copies are dropped
 * often. The area is simulated a 4 KiB page at a time: the build writes into each page of a texture not placed the key of
 * the texels it converts; every texture of every frame must then find its own key in each of its pages (a copy never stale),
 * a frame's textures never overlap, and a frame whose build did not write keeps no new copy.
 *   gcc -std=c99 -Wall -Wextra -I XenosGLD/src -I libxenos -o test-texture-place XenosGLD/test/test-texture-place.c \
 *     XenosGLD/src/xenos_texture_place.c XenosGLD/src/xenos_texture.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xenos_texture_place.h"

static unsigned long checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok) { failures++; if (failures <= 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b); }
}

static uint32_t rng = 1;
static uint32_t next(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

/* the texels' key of a texture as the build would convert it: a hash of everything they depend on */
static uint32_t keyOf(const XenosRasterTexture *x) {
  uint32_t h = 2166136261u, k;
  const uint32_t words[5] = {x->id, x->levelNumber, (uint32_t)x->base, x->top, x->mipOffset};
  for (k = 0; k < 5; k++) h = (h ^ words[k]) * 16777619u;
  for (k = 0; k < XT_MAX_LEVELS; k++) {
    const XenosTextureLevel *l = (x->levelNumber & XR_CHAIN) ? &x->chain[k] : (k == 0 ? &x->level : NULL);
    if (l == NULL || ((x->levelNumber & XR_CHAIN) && (k < (x->levelNumber & 0xFF) || k > x->top))) continue;
    h = (h ^ l->revision) * 16777619u; h = (h ^ l->picture) * 16777619u; h = (h ^ l->width) * 16777619u;
    h = (h ^ l->height) * 16777619u; h = (h ^ (uint32_t)l->client) * 16777619u;
  }
  return h | 1;
}

enum { kPool = 40, kAreaPages = 600 };
typedef struct { uint32_t id, width, height, revision[XT_MAX_LEVELS], picture; int chain, client; XenosTextureBase base; } Tex;
static Tex pool[kPool];
static uint32_t area[kAreaPages + 64];   /* one key per 4 KiB page */

static void makeLevel(const Tex *t, uint32_t k, XenosTextureLevel *l) {
  memset(l, 0, sizeof *l);
  l->width = t->width >> k ? t->width >> k : 1;
  l->height = t->height >> k ? t->height >> k : 1;
  l->row = l->width; l->format = 0x1908; l->type = 0x1401;
  l->revision = t->revision[k];
  l->picture = t->picture + k * 0x10000;
  l->client = t->client;
}

static void fill(XenosRasterTexture *x, const Tex *t) {
  memset(x, 0, sizeof *x);
  x->id = t->id;
  x->base = t->base;
  makeLevel(t, 0, &x->level);
  x->revision = x->level.revision;
  if (t->chain) {
    uint32_t k, top = 0;
    while ((t->width > t->height ? t->width : t->height) >> (top + 1)) top++;
    x->levelNumber = XR_CHAIN | 0;
    x->top = top;
    for (k = 0; k <= top; k++) makeLevel(t, k, &x->chain[k]);
    x->mipOffset = (xenos_texture_bytes(t->width, t->height) + 4095) & ~4095u;
  }
}

int main(void) {
  static XenosTexturePlace p;
  static XenosRaster r;
  uint32_t frames = 0, placedTextures = 0, converted = 0, keptNot = 0, unplaced = 0, rolledBack = 0;
  const uint32_t areaBytes = kAreaPages * 4096u;
  xtp_init(&p);
  for (uint32_t i = 0; i < kPool; i++) {
    static const uint32_t sizes[] = {1, 8, 32, 33, 64, 128, 256};
    Tex *t = &pool[i];
    t->id = 0x1000 + i;
    t->width = sizes[next() % 7]; t->height = sizes[next() % 7];
    for (uint32_t k = 0; k < XT_MAX_LEVELS; k++) t->revision[k] = 1;
    t->picture = 0x20000000u + i * 0x100000u;
    t->chain = next() % 3 == 0;
    t->client = i % 13 == 5;
    t->base = (XenosTextureBase)(next() % 2 ? XT_RGBA : XT_RGB);
  }
  pool[0].id = XR_BACKGROUND_ID; pool[0].width = 640; pool[0].height = 480; pool[0].chain = 0; pool[0].client = 0;
  for (uint32_t f = 0; f < 4000; f++) {
    /* a level changes now and then (a new revision, sometimes a new picture) */
    if (next() % 4 == 0) { Tex *t = &pool[next() % kPool]; t->revision[next() % 3]++; if (next() % 4 == 0) t->picture += 0x1000; }
    uint32_t want = 1 + next() % 24, used[kPool] = {0};
    memset(&r, 0, sizeof r);
    for (uint32_t n = 0; n < want; n++) {
      const uint32_t i = next() % kPool;
      if (used[i]) continue;
      used[i] = 1;
      fill(&r.texture[r.textures], &pool[i]);
      r.textureBytes += xtp_bytes(&r.texture[r.textures]);
      r.textures++;
    }
    /* now and then the area moves (the GLD grew it): every copy goes */
    const uint32_t gpu = f % 997 == 996 ? 0x9000000u + f : 0x8000000u;
    if (gpu != 0x8000000u) memset(area, 0, sizeof area);
    if (r.textureBytes > areaBytes) { f--; continue; }   /* the GLD's area always holds one frame */
    const int ok = xtp_place(&p, &r, gpu, areaBytes);
    if (!ok) unplaced++;
    frames++;
    /* a frame's textures inside the area, 4 KiB aligned, never overlapping */
    for (uint32_t a = 0; a < r.textures; a++) {
      const XenosRasterTexture *x = &r.texture[a];
      const uint32_t bytes = xtp_bytes(x);
      expect(x->offset % 4096 == 0 && x->offset + bytes <= areaBytes, "inside the area, aligned", (long)x->offset, (long)bytes);
      for (uint32_t b = a + 1; b < r.textures; b++) {
        const XenosRasterTexture *y = &r.texture[b];
        expect(x->offset + bytes <= y->offset || y->offset + xtp_bytes(y) <= x->offset, "no overlap in a frame", (long)a, (long)b);
      }
      const int never = x->id == XR_BACKGROUND_ID || x->level.client;
      if (never) { expect(!x->placed, "the picture and client storage never placed", (long)x->id, 0); keptNot++; }
    }
    /* the build: a frame fails before its uploads now and then (nothing written) */
    const int written = next() % 50 != 0;
    if (written)
      for (uint32_t a = 0; a < r.textures; a++) {
        const XenosRasterTexture *x = &r.texture[a];
        if (x->placed) { placedTextures++; continue; }
        converted++;
        for (uint32_t pg = 0; pg < xtp_bytes(x) / 4096; pg++) area[x->offset / 4096 + pg] = keyOf(x);
      }
    else {
      rolledBack++;
      /* a failed build may still have written part of a new copy: scribble over the not-placed ones */
      for (uint32_t a = 0; a < r.textures; a++)
        if (!r.texture[a].placed) area[r.texture[a].offset / 4096] = 0xdeadbeefu;
    }
    /* what the GPU reads: every page of every texture holds its own key */
    if (written)
      for (uint32_t a = 0; a < r.textures; a++) {
        const XenosRasterTexture *x = &r.texture[a];
        unsigned bad = 0;
        for (uint32_t pg = 0; pg < xtp_bytes(x) / 4096; pg++) bad += area[x->offset / 4096 + pg] != keyOf(x);
        expect(bad == 0, "every page the texture's own texels", (long)a, (long)bad);
      }
    xtp_done(&p, written);
  }
  expect(placedTextures > 1000, "copies were used", (long)placedTextures, 1000);
  expect(p.resets > 10, "copies were dropped for room", (long)p.resets, 10);
  expect(rolledBack > 10, "builds that wrote nothing", (long)rolledBack, 10);
  printf("test-texture-place: frames %u, textures placed (not converted) %u, converted %u, never kept %u, resets %u, "
         "frames not placed %u, builds that wrote nothing %u\n", frames, placedTextures, converted, keptNot, p.resets, unplaced,
         rolledBack);
  printf("test-texture-place: %s, %lu checks, %lu failures\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures ? 1 : 0;
}
