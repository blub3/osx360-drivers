/*
 * test-drawn-pointer.c: XenosDrawnPointer.h (B-02's second form) on the host and as PowerPC code on the G5.
 *   cc -std=c99 -I libxenos XenosGPU/test/test-drawn-pointer.c libxenos/xenos_2d.c libxenos/xenos_cmd.c ... (see make-gld.sh)
 * Checks: the tile order against libxenos's xenos_2d_word for a whole 1920 x 1088 surface; the byte map learnt for all 24
 * byte orders and refused for pairs without variety; draw and restore leave the surface as it was, word for word; the
 * drawn pixels are the blend of a reference computed without tiling; clipping at the four edges; the rows test; the
 * adoption of a framebuffer pointer (check and put back) with the right and a wrong saved layout.
 */
#include "../src/XenosDrawnPointer.h"
#include "xenos_2d.h"
#include <stdio.h>
#include <string.h>

enum { W = 256, H = 128, PITCH = 256, ROWS = 128 };

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (ok) return;
  failures++;
  if (failures <= 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static uint32_t state = 7;
static uint32_t rnd(void) { state = state * 1664525u + 1013904223u; return state >> 4; }

static uint32_t surface[PITCH * ROWS], copy[PITCH * ROWS], linear[W * H];
static uint32_t image[64 * 64];

/* a permutation of the four bytes: byte k of the framebuffer pixel goes to byte perm[k] of the surface word */
static uint32_t permute(const uint8_t perm[4], uint32_t v) {
  uint32_t out = 0, k;
  for (k = 0; k < 4; k++) out |= (v >> (8 * k) & 0xff) << (8 * perm[k]);
  return out;
}

static void tileOrder(void) {
  Xenos2DSurface s;
  uint32_t x, y, bad = 0;
  xenos_2d_surface_init(&s, 0, 1920, 1080);
  for (y = 0; y < 1088; y++)
    for (x = 0; x < 1920; x++) if (xdp_word(s.pitch, x, y) != xenos_2d_word(&s, x, y)) bad++;
  expect(bad == 0 && s.pitch == 1920, "tile order as libxenos (1920 x 1088)", (long)bad, (long)s.pitch);
}

static void learning(void) {
  static const uint8_t perms[24][4] = {
    {0,1,2,3},{0,1,3,2},{0,2,1,3},{0,2,3,1},{0,3,1,2},{0,3,2,1},{1,0,2,3},{1,0,3,2},{1,2,0,3},{1,2,3,0},{1,3,0,2},{1,3,2,0},
    {2,0,1,3},{2,0,3,1},{2,1,0,3},{2,1,3,0},{2,3,0,1},{2,3,1,0},{3,0,1,2},{3,0,2,1},{3,1,0,2},{3,1,2,0},{3,2,0,1},{3,2,1,0}};
  uint32_t fb[500], sw[500], p, i, k;
  XdpByteMap m = {{0, 0, 0}, 0};
  for (p = 0; p < 24; p++) {
    for (i = 0; i < 500; i++) { fb[i] = rnd() & 0xffffff; sw[i] = permute(perms[p], fb[i] | 0xff000000u); }
    {
      const int ok = xdp_learn(fb, sw, 500, &m);
      int right = ok && m.other == perms[p][3];
      for (k = 0; k < 3; k++) right = right && m.rgb[k] == perms[p][k];
      expect(right, "byte map learnt", (long)p, ok);
      for (i = 0; right && i < 500; i++) {
        right = xdp_rgb(&m, sw[i]) == fb[i] && xdp_word_of(&m, fb[i], sw[i]) == sw[i];
      }
      expect(right, "byte map converts both ways", (long)p, 0);
    }
    /* with the fourth byte equal to a colour byte in every pair (no variety): refused, never a guess */
    for (i = 0; i < 500; i++) { fb[i] = 0x404040; sw[i] = permute(perms[p], fb[i] | 0x40000000u); }
    expect(!xdp_learn(fb, sw, 500, &m), "grey pairs refused", (long)p, 0);
  }
  /* one pair that does not fit (the desktop changed meanwhile): no map */
  for (i = 0; i < 500; i++) { fb[i] = rnd() & 0xffffff; sw[i] = permute(perms[5], fb[i]); }
  sw[123] ^= 0x10;
  expect(!xdp_learn(fb, sw, 500, &m), "a pair that does not fit refused", 0, 0);
  expect(!xdp_learn(fb, sw, 0, &m), "no pairs refused", 0, 0);
}

static void blend(void) {
  expect(xdp_blend(0x123456, 0) == 0x123456, "blend: nothing", 0, 0);
  expect(xdp_blend(0x123456, 0xff000000u) == 0, "blend: opaque black", 0, 0);
  expect(xdp_blend(0x123456, 0xffffffffu) == 0xffffff, "blend: opaque white", 0, 0);
  expect(xdp_blend(0xffffff, 0x80000000u) == 0x7f7f7f, "blend: half black over white", (long)xdp_blend(0xffffff, 0x80000000u), 0);
  expect(xdp_blend(0xffffff, 0x40ffffffu) == 0xffffff, "blend: clamped", 0, 0);
  {                                 /* against a floating-point reference, rounded to nearest */
    uint32_t i, k, bad = 0;
    for (i = 0; i < 100000; i++) {
      const uint32_t a = rnd() & 255, under = rnd() & 0xffffff, c = rnd() & 0xffffff, pixel = a << 24 | c;
      uint32_t want = 0;
      for (k = 0; k < 24; k += 8) {
        const double v = (double)(c >> k & 255) + (double)(under >> k & 255) * (255 - a) / 255.0;
        const uint32_t r = (uint32_t)(v + 0.5);
        want |= (r > 255 ? 255 : r) << k;
      }
      if (pixel == 0) want = under;
      if (xdp_blend(under, pixel) != want) bad++;
    }
    expect(bad == 0, "blend: as the floating-point reference", (long)bad, 0);
  }
}

static void drawRestore(void) {
  static const uint8_t perm[4] = {3, 2, 1, 0};
  XdpByteMap m = {{0, 0, 0}, 0};
  static XdpSaved s;
  uint32_t fb[64], sw[64], i, round, x, y, bad, wrongDraw;
  for (i = 0; i < 64; i++) { fb[i] = rnd() & 0xffffff; sw[i] = permute(perm, fb[i] | 0xff000000u); }
  expect(xdp_learn(fb, sw, 64, &m), "byte map for the surface", 0, 0);
  for (round = 0; round < 400; round++) {
    const uint32_t iw = 1 + rnd() % 64, ih = 1 + rnd() % 64;
    const int32_t ix = (int32_t)(rnd() % (W + 80)) - 40, iy = (int32_t)(rnd() % (H + 80)) - 40;
    for (y = 0; y < H; y++)
      for (x = 0; x < W; x++) {
        linear[y * W + x] = rnd() & 0xffffff;
        surface[xdp_word(PITCH, x, y)] = permute(perm, linear[y * W + x] | 0xff000000u);
      }
    for (i = 0; i < iw * ih; i++) {
      const uint32_t a = rnd() % 4 == 0 ? 0 : rnd() % 2 ? 255 : rnd() & 255;
      uint32_t c = rnd() & 0xffffff, k, v = 0;
      for (k = 0; k < 24; k += 8) v |= ((c >> k & 255) * a / 255) << k;   /* premultiplied */
      image[i] = a == 0 ? 0 : a << 24 | v;
    }
    memcpy(copy, surface, sizeof surface);
    xdp_draw(&s, surface, PITCH, W, H, image, iw, ih, ix, iy, &m);
    bad = wrongDraw = 0;
    for (y = 0; y < H; y++)
      for (x = 0; x < W; x++) {
        const int inside = (int32_t)x >= ix && (int32_t)x < ix + (int32_t)iw && (int32_t)y >= iy && (int32_t)y < iy + (int32_t)ih;
        const uint32_t got = surface[xdp_word(PITCH, x, y)];
        if (!inside) { if (got != copy[xdp_word(PITCH, x, y)]) bad++; continue; }
        {
          const uint32_t pixel = image[(uint32_t)((int32_t)y - iy) * iw + (uint32_t)((int32_t)x - ix)];
          const uint32_t want = pixel == 0 ? linear[y * W + x] : xdp_blend(linear[y * W + x], pixel);
          if ((got & 0xffffff00u) != (permute(perm, want) & 0xffffff00u) || (got & 0xff) != 0xff) wrongDraw++;
        }
      }
    expect(bad == 0, "draw: nothing outside the image changed", (long)round, (long)bad);
    expect(wrongDraw == 0, "draw: every image pixel the blend over the old one", (long)round, (long)wrongDraw);
    {
      const int onSurface = ix + (int32_t)iw > 0 && iy + (int32_t)ih > 0 && ix < W && iy < H;
      expect(s.drawn == onSurface, "draw: drawn when on the surface", (long)round, s.drawn);
      if (s.drawn) {
        expect(xdp_meets_rows(&s, (uint32_t)s.y, (uint32_t)s.y + 1) && !xdp_meets_rows(&s, (uint32_t)s.y / 32 * 32 + 32 + s.h + 32, 2000),
               "rows: meets its own, not far below", (long)round, 0);
        expect(xdp_meets_rows(&s, (uint32_t)s.y / 32 * 32, (uint32_t)s.y / 32 * 32 + 1), "rows: meets its block's first row", (long)round, 0);
      }
    }
    xdp_restore(&s, surface, PITCH);
    expect(memcmp(surface, copy, sizeof surface) == 0 && !s.drawn, "restore: the surface as before", (long)round, 0);
    expect(!xdp_meets_rows(&s, 0, 100000), "rows: nothing drawn meets nothing", (long)round, 0);
  }
  /* too big: nothing drawn, nothing changed */
  memcpy(copy, surface, sizeof surface);
  xdp_draw(&s, surface, PITCH, W, H, image, 65, 10, 5, 5, &m);
  expect(!s.drawn && memcmp(surface, copy, sizeof surface) == 0, "draw: 65 wide refused", 0, 0);
}

/* IOFramebuffer's pointer in the surface (copied from the framebuffer) and its saved pixels */
static void adopt(void) {
  static const uint8_t perm[4] = {1, 2, 3, 0};
  XdpByteMap m = {{0, 0, 0}, 0};
  uint32_t fb[64], sw[64], i, x, y, compared, wrong, saved[16 * 16], shifted[16 * 16];
  const int32_t ix = 100, iy = 50;
  for (i = 0; i < 64; i++) { fb[i] = rnd() & 0xffffff; sw[i] = permute(perm, fb[i]); }
  expect(xdp_learn(fb, sw, 64, &m), "byte map (adopt)", 0, 0);
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) { linear[y * W + x] = rnd() & 0xffffff; surface[xdp_word(PITCH, x, y)] = permute(perm, linear[y * W + x]); }
  memcpy(copy, surface, sizeof surface);
  for (i = 0; i < 256; i++) image[i] = (i % 16) < (i / 16) ? 0xff000000u | (i * 0x10101) : 0;   /* a triangle */
  for (y = 0; y < 16; y++)
    for (x = 0; x < 16; x++) {
      const uint32_t at = xdp_word(PITCH, (uint32_t)ix + x, (uint32_t)iy + y);
      saved[y * 16 + x] = linear[(iy + y) * W + ix + x];
      shifted[y * 16 + x] = linear[(iy + y) * W + ix + x + 1];
      if (image[y * 16 + x]) surface[at] = permute(perm, xdp_blend(linear[(iy + y) * W + ix + x], image[y * 16 + x]));
    }
  wrong = xdp_check_saved(surface, PITCH, saved, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, &compared);
  expect(wrong == 0 && compared == 136, "adopt: the saved pixels fit", (long)wrong, (long)compared);
  wrong = xdp_check_saved(surface, PITCH, shifted, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, &compared);
  expect(wrong > 100, "adopt: a wrong layout is seen", (long)wrong, (long)compared);
  xdp_put_saved(surface, PITCH, saved, ix, iy, 16, 16, &m);
  expect(memcmp(surface, copy, sizeof surface) == 0, "adopt: put back, the pointer gone", 0, 0);
}

int main(void) {
  tileOrder();
  learning();
  blend();
  drawRestore();
  adopt();
  printf("test-drawn-pointer: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
