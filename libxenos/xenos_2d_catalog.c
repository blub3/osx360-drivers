/*
 * xenos_2d_catalog.c
 * libxenos: the catalog's 2D tests. See xenos_2d_catalog.h. Surfaces of 32 x 32 pixels: the destination is the readback
 * page 0x1000, the source 0x5000, vertices at 0x2000. The pictures start as blocks of colour from the seed.
 */

#include "xenos_2d_catalog.h"
#include "xenos_2d_tests.h"
#include <string.h>

enum { kDst = XENOS_TEST_READBACK, kScratch = 0x2000, kSrc = 0x5000 };

uint32_t xenos_2d_pattern(uint32_t seed, uint32_t which, uint32_t x, uint32_t y) {
  uint32_t state = seed * 2654435761u + which * 40503u + (y / 4) * 977u + (x / 4) * 7919u + 1;
  state = state * 1664525u + 1013904223u;
  state ^= state >> 15;
  state = state * 1664525u + 1013904223u;
  return 0xff000000u | (state >> 8);
}

static void surfaces(const XenosTestMemory *m, Xenos2DSurface s[2]) {
  xenos_2d_surface_init(&s[0], m->gpu + kDst, 32, 32);
  xenos_2d_surface_init(&s[1], m->gpu + kSrc, 32, 32);
}

static int overlap(const Xenos2DOp *op) {
  uint32_t w = op->rect.right - op->rect.left, h = op->rect.bottom - op->rect.top;
  uint32_t dx = op->rect.left > op->srcX ? op->rect.left - op->srcX : op->srcX - op->rect.left;
  uint32_t dy = op->rect.top > op->srcY ? op->rect.top - op->srcY : op->srcY - op->rect.top;
  return dx < w && dy < h && dx + dy != 0;
}

/* The operation of a seed. */
static Xenos2DOp operation(const XenosTestMemory *m, uint32_t seed, int scroll) {
  Xenos2DSurface s[2];
  Xenos2DOp op;
  int dst, src;
  uint32_t state = seed * 2654435761u + 99;
  surfaces(m, s);
  if (seed <= 1) {
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = s[0];
    op.src = scroll ? s[0] : s[1];
    if (scroll) {                                        /* everything moves up by 6 rows, as when a window scrolls */
      op.rect.right = 32;
      op.rect.bottom = 26;
      op.srcY = 6;
    } else {
      op.rect.left = 5;
      op.rect.top = 4;
      op.rect.right = 27;
      op.rect.bottom = 24;
      op.srcX = 3;
      op.srcY = 6;
    }
    return op;
  }
  do xenos_2d_random_op(s, &state, scroll ? XENOS_2D_SCROLLS : XENOS_2D_COPIES, &op, &dst, &src);
  while (dst != 0 || (scroll && !overlap(&op)));
  return op;
}

static uint32_t build(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int scroll) {
  const Xenos2DOp op = operation(m, seed, scroll);
  Xenos2DScratch scratch = { m->gpu + kScratch, m->cpu + kScratch / 4 };
  for (uint32_t i = 0; i < 1024; i++) m->cpu[kDst / 4 + i] = m->cpu[kSrc / 4 + i] = 0;
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t word = xenos_tile_word(x, y);
      m->cpu[kDst / 4 + word] = xenos_2d_pattern(seed, 0, x, y);
      m->cpu[kSrc / 4 + word] = xenos_2d_pattern(seed, 1, x, y);
    }
  if (!xenos_2d_record(cmd, &op, 0, &scratch)) return 0;
  return cmd->overflow ? 0 : cmd->count;
}

static int verify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int scroll) {
  static uint32_t dst[1024], src[1024];
  const Xenos2DOp op = operation(m, seed, scroll);
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      dst[xenos_tile_word(x, y)] = xenos_2d_pattern(seed, 0, x, y);
      src[xenos_tile_word(x, y)] = xenos_2d_pattern(seed, 1, x, y);
    }
  xenos_2d_cpu(&op, dst, scroll ? dst : src);
  r->pixels = scroll ? XENOS_TEST_PIXELS : 2 * XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (uint32_t y = 0; y < 32; y++) {
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t i = y * 32 + x, word = xenos_tile_word(x, y), observed = m->cpu[kDst / 4 + word];
      r->image[i] = observed;
      r->reference[i] = dst[word];
      r->mask[i] = observed == dst[word] ? XENOS_PIXEL_OK : XENOS_PIXEL_WRONG;
      r->hash = (r->hash ^ observed) * 16777619u;
      if (observed != dst[word] && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = observed;
        r->expected = dst[word];
      }
      /* The copy must not change its source. */
      if (!scroll && m->cpu[kSrc / 4 + word] != src[word] && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = m->cpu[kSrc / 4 + word];
        r->expected = src[word];
      }
    }
  }
  return r->mismatches == 0;
}

uint32_t xenos_build_Copy2D(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, 0); }
int xenos_verify_Copy2D(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, 0); }
uint32_t xenos_build_Scroll2D(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return build(m, s, c, 1); }
int xenos_verify_Scroll2D(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return verify(m, s, r, 1); }
