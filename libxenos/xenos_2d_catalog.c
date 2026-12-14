/*
 * xenos_2d_catalog.c
 * libxenos: the catalog's 2D tests. See xenos_2d_catalog.h. Surfaces of 32 x 32 pixels: the destination is the readback
 * page 0x1000, the source 0x5000 (tiled) or 0x6000 (linear, the compositor group's formats), vertices at 0x2000. The pictures
 * start as blocks of colour from the seed.
 */

#include "xenos_2d_catalog.h"
#include "xenos_2d_tests.h"
#include <string.h>

enum { kDst = XENOS_TEST_READBACK, kScratch = 0x2000, kSrc = 0x5000, kLinear = 0x6000, kLinearBytes = 0x2000 };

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

/* ---- C-07: the compositor group. The operation classes the compositor (XenosGLD's direct path) draws with, each against
   libxenos' CPU reference (xenos_2d_cpu), with the owner's tolerances of D-01: opaque exact, blended 1, faded 2, and for the
   texture unit's bilinear filter 8 against GL's rule (its 6-bit weights, c2b). ---- */

enum { kFill = 0, kBlendFill, kBlendCopy, kFade, kStretch, kFormats, kClasses };
static const uint32_t kTolerance[kClasses] = { 0, 1, 1, 2, 8, 0 };

/* The linear source of the formats class: its words from the seed (any bits: every format decodes them its own way). */
static uint32_t linearWord(uint32_t seed, uint32_t i) {
  uint32_t state = seed * 2246822519u + i * 3266489917u + 7;
  state ^= state >> 13;
  state = state * 1664525u + 1013904223u;
  return state ^ state >> 16;
}

static Xenos2DOp compositorOp(const XenosTestMemory *m, uint32_t seed, int which) {
  static const Xenos2DFormat formats[4] = { XENOS_2D_ARGB, XENOS_2D_BGRA, XENOS_2D_RGB565, XENOS_2D_XRGB1555 };
  Xenos2DSurface s[2];
  Xenos2DOp op;
  int dst, src;
  uint32_t state = seed * 2654435761u + 1000u * (uint32_t)which + 99;
  const uint32_t kinds[kClasses] = { XENOS_2D_FILLS, XENOS_2D_BLENDED_FILLS, XENOS_2D_BLENDED_COPIES, XENOS_2D_FADED, XENOS_2D_COPIES,
                                     XENOS_2D_COPIES };
  surfaces(m, s);
  do xenos_2d_random_op(s, &state, kinds[which], &op, &dst, &src);
  while (dst != 0);
  if (which == kStretch) {
    /* C2: from texel (s0, t0), ds, dt texels a pixel (1/4 to 1: enlarging or 1:1 only, the owner's c2c choice, shrinking copies
       are refused by the compositor), clamped to the source. s0 = m/8 + 1/32 and ds = n/8 put every pixel centre's sample at an
       odd multiple of 1/32 texel: never on a texel edge (nearest filtering is then not a matter of rounding, here or on the
       hardware), and the bilinear weights are whole 32nds. */
    op.scaled = 1;
    op.linear = (int)(state >> 9 & 1);
    op.s0 = (float)((state >> 3) % 192) / 8.0f + 1.0f / 32;
    op.t0 = (float)((state >> 11) % 192) / 8.0f + 1.0f / 32;
    op.ds = (float)(2 + (state >> 17) % 7) / 8.0f;
    op.dt = seed % 3 == 0 ? op.ds : (float)(2 + (state >> 5) % 7) / 8.0f;
  }
  if (which == kFormats) {
    const Xenos2DFormat f = formats[seed % 4];
    const uint32_t bytes = xenos_2d_pixel_bytes(f);
    xenos_2d_linear_init(&op.src, m->gpu + kLinear, 32, 32, 256 / bytes, f);
  }
  return op;
}

static uint32_t compositorBuild(const XenosTestMemory *m, uint32_t seed, XenosCmd *cmd, int which) {
  const Xenos2DOp op = compositorOp(m, seed, which);
  Xenos2DScratch scratch = { m->gpu + kScratch, m->cpu + kScratch / 4 };
  const int allowFade = xenos_2d_allow_fade;
  int ok;
  for (uint32_t i = 0; i < 1024; i++) m->cpu[kDst / 4 + i] = m->cpu[kSrc / 4 + i] = 0;
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t word = xenos_tile_word(x, y);
      m->cpu[kDst / 4 + word] = xenos_2d_pattern(seed, 0, x, y);
      m->cpu[kSrc / 4 + word] = xenos_2d_pattern(seed, 1, x, y);
    }
  for (uint32_t i = 0; i < kLinearBytes / 4; i++) m->cpu[kLinear / 4 + i] = linearWord(seed, i);
  if (xenos_2d_chunks(&op) > (0x5000 - kScratch) / XENOS_2D_SCRATCH_CHUNK) return 0;
  xenos_2d_allow_fade = which == kFade;      /* faded copies: off by default, on for this test (passed on the Xbox, 2026-12-01) */
  ok = 1;
  for (uint32_t chunk = 0; ok && chunk < xenos_2d_chunks(&op); chunk++) ok = xenos_2d_record(cmd, &op, chunk, &scratch);
  ok = ok && xenos_2d_chunks(&op) != 0;
  xenos_2d_allow_fade = allowFade;
  return ok && !cmd->overflow ? cmd->count : 0;
}

static int compositorVerify(const XenosTestMemory *m, uint32_t seed, XenosTestReport *r, int which) {
  static uint32_t dst[1024], src[1024], linear[kLinearBytes / 4];
  const Xenos2DOp op = compositorOp(m, seed, which);
  const uint32_t tolerance = kTolerance[which];
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      dst[xenos_tile_word(x, y)] = xenos_2d_pattern(seed, 0, x, y);
      src[xenos_tile_word(x, y)] = xenos_2d_pattern(seed, 1, x, y);
    }
  for (uint32_t i = 0; i < kLinearBytes / 4; i++) linear[i] = linearWord(seed, i);
  xenos_2d_cpu(&op, dst, which == kFormats ? linear : src);
  r->pixels = XENOS_TEST_PIXELS;
  r->mismatches = 0;
  r->hash = 2166136261u;
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      const uint32_t i = y * 32 + x, word = xenos_tile_word(x, y), observed = m->cpu[kDst / 4 + word], expected = dst[word];
      uint32_t worst = 0;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        const uint32_t a = observed >> shift & 255, b = expected >> shift & 255, d = a > b ? a - b : b - a;
        if (d > worst) worst = d;
      }
      r->image[i] = observed;
      r->reference[i] = expected;
      r->mask[i] = worst == 0 ? XENOS_PIXEL_OK : worst <= tolerance ? XENOS_PIXEL_EITHER : XENOS_PIXEL_WRONG;
      r->hash = (r->hash ^ observed) * 16777619u;
      if (worst > tolerance && r->mismatches++ == 0) {
        r->firstX = x;
        r->firstY = y;
        r->observed = observed;
        r->expected = expected;
      }
    }
  /* The source must stay as it was. */
  for (uint32_t i = 0; i < 1024; i++)
    if (m->cpu[kSrc / 4 + i] != src[i] && r->mismatches++ == 0) { r->firstX = r->firstY = 0xFFFF; r->observed = m->cpu[kSrc / 4 + i]; r->expected = src[i]; }
  for (uint32_t i = 0; i < kLinearBytes / 4; i++)
    if (m->cpu[kLinear / 4 + i] != linear[i] && r->mismatches++ == 0) { r->firstX = r->firstY = 0xFFFF; r->observed = m->cpu[kLinear / 4 + i]; r->expected = linear[i]; }
  return r->mismatches == 0;
}

#define COMPOSITOR(Name, which) \
  uint32_t xenos_build_##Name(const XenosTestMemory *m, uint32_t s, XenosCmd *c) { return compositorBuild(m, s, c, which); } \
  int xenos_verify_##Name(const XenosTestMemory *m, uint32_t s, XenosTestReport *r) { return compositorVerify(m, s, r, which); }
COMPOSITOR(Fill2D, kFill)
COMPOSITOR(BlendFill2D, kBlendFill)
COMPOSITOR(BlendCopy2D, kBlendCopy)
COMPOSITOR(Fade2D, kFade)
COMPOSITOR(Stretch2D, kStretch)
COMPOSITOR(Formats2D, kFormats)
