/*
 * test-drawn-pointer.c: XenosDrawnPointer.h (B-02's second form) on the host and as PowerPC code on the G5.
 *   cc -std=c99 -I libxenos XenosGPU/test/test-drawn-pointer.c libxenos/xenos_2d.c libxenos/xenos_cmd.c ... (see make-gld.sh)
 * Checks: the tile order against libxenos's xenos_2d_word for a whole 1920 x 1088 surface; the byte map learnt for all 24
 * byte orders and refused for pairs without variety; draw and restore leave the surface as it was, word for word; the
 * drawn pixels are the blend of a reference computed without tiling; clipping at the four edges; the rows test; the
 * adoption of a framebuffer pointer (check and put back) with the right and a wrong saved layout. b08: learning within a
 * tolerance (the 24 numbered maps; pairs off by 1 taken, off by 3, too many off by 1 and grey pairs refused; the first unlike
 * pair reported) and the saved pixels checked within it.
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

/* b08: learning within D-01's 2 per channel (blended pixels drawn twice may differ by 1), with planted faults */
static uint32_t nudge(uint32_t v, uint32_t channel, int by) {
  const int c = (int)(v >> (8 * channel) & 0xff) + by;
  const uint32_t clamped = c < 0 ? 0u : c > 255 ? 255u : (uint32_t)c;
  return (v & ~(0xffu << (8 * channel))) | clamped << (8 * channel);
}
static void learningNear(void) {
  static const uint8_t perms[24][4] = {
    {0,1,2,3},{0,1,3,2},{0,2,1,3},{0,2,3,1},{0,3,1,2},{0,3,2,1},{1,0,2,3},{1,0,3,2},{1,2,0,3},{1,2,3,0},{1,3,0,2},{1,3,2,0},
    {2,0,1,3},{2,0,3,1},{2,1,0,3},{2,1,3,0},{2,3,0,1},{2,3,1,0},{3,0,1,2},{3,0,2,1},{3,1,0,2},{3,1,2,0},{3,2,0,1},{3,2,1,0}};
  uint32_t fb[1024], sw[1024], p, i, k, codes = 0, seen[24], firstPlanted, planted;
  XdpByteMap m = {{0, 0, 0}, 0}, best = {{0, 0, 0}, 0};
  XdpFit fit;
  /* the 24 numbered maps: all different, each a permutation */
  for (p = 0; p < 24; p++) {
    xdp_map_number(p, &m);
    seen[p] = xdp_map_code(&m);
    k = 1u << m.rgb[0] | 1u << m.rgb[1] | 1u << m.rgb[2] | 1u << m.other;
    expect(k == 15, "numbered map is a permutation", (long)p, (long)k);
    for (i = 0; i < p; i++) if (seen[i] == seen[p]) codes++;
  }
  expect(codes == 0, "24 different numbered maps", (long)codes, 0);
  m.rgb[0] = 3; m.rgb[1] = 2; m.rgb[2] = 1; m.other = 0;
  expect(xdp_map_code(&m) == 0x0123, "map code as XenosGPU reports it (b07-6d's 0x0123)", (long)xdp_map_code(&m), 0);
  for (p = 0; p < 24; p++) {
    /* a tenth of the pairs off by 1 in one channel: exact learning refuses, near learning finds the map */
    firstPlanted = 1024; planted = 0;
    for (i = 0; i < 1024; i++) {
      uint32_t drawn;
      fb[i] = rnd() & 0xffffff;
      drawn = fb[i];
      if (rnd() % 10 == 0) {
        drawn = nudge(fb[i], rnd() % 3, (rnd() & 1) ? 1 : -1);
        if (drawn != fb[i]) { planted++; if (firstPlanted == 1024) firstPlanted = i; }
      }
      sw[i] = permute(perms[p], drawn | 0xff000000u);
    }
    expect(!xdp_learn(fb, sw, 1024, &m), "off by 1: exact learning refuses", (long)p, (long)planted);
    {
      const int ok = xdp_learn_near(fb, sw, 1024, 2, &m, &fit, &best);
      int right = ok && m.other == perms[p][3];
      for (k = 0; k < 3; k++) right = right && m.rgb[k] == perms[p][k];
      expect(right, "off by 1: near learning finds the map", (long)p, ok);
      expect(fit.exact == 1024 - planted && fit.near == planted && fit.far == 0 && fit.first == firstPlanted,
             "off by 1: the fit counted, the first unlike found", (long)fit.exact, (long)fit.first);
    }
    /* one pair off by 3 (beyond D-01): refused, and the best map's report names it */
    for (i = 0; i < 1024; i++) sw[i] = permute(perms[p], fb[i] | 0xff000000u);
    sw[700] = permute(perms[p], nudge(fb[700], 1, (fb[700] >> 8 & 0xff) > 128 ? -3 : 3) | 0xff000000u);
    expect(!xdp_learn_near(fb, sw, 1024, 2, &m, &fit, &best), "off by 3: refused", (long)p, 0);
    {
      int right = best.other == perms[p][3];
      for (k = 0; k < 3; k++) right = right && best.rgb[k] == perms[p][k];
      expect(right && fit.far == 1 && fit.first == 700 && fit.exact == 1023, "off by 3: the report names the pair",
             (long)fit.far, (long)fit.first);
    }
    /* more than a quarter off by 1: refused (that is no longer a few blended pixels) */
    for (i = 0; i < 1024; i++) sw[i] = permute(perms[p], (i % 3 == 0 ? nudge(fb[i], 0, (fb[i] & 0xff) ? -1 : 1) : fb[i]) | 0xff000000u);
    expect(!xdp_learn_near(fb, sw, 1024, 2, &m, &fit, &best), "a third off by 1: refused", (long)p, (long)fit.exact);
    /* grey pairs (every map fits): refused, never a guess */
    for (i = 0; i < 1024; i++) { fb[i] = 0x404040; sw[i] = permute(perms[p], (i % 7 ? 0x404040u : 0x404140u) | 0x40000000u); }
    expect(!xdp_learn_near(fb, sw, 1024, 2, &m, &fit, &best), "grey pairs refused (near)", (long)p, 0);
    /* the kernel's second chance: a map learnt before, checked with xdp_fit and xdp_fits */
    for (i = 0; i < 1024; i++) { fb[i] = 0x404040; sw[i] = permute(perms[p], (i % 7 ? 0x404040u : 0x404140u) | 0x40000000u); }
    for (k = 0; k < 3; k++) m.rgb[k] = perms[p][k];
    m.other = perms[p][3];
    xdp_fit(fb, sw, 1024, &m, 2, &fit);
    expect(xdp_fits(&fit, 1024), "grey pairs fit the map learnt before", (long)fit.exact, (long)fit.far);
    sw[5] = permute(perms[p], 0x404440u | 0x40000000u);
    xdp_fit(fb, sw, 1024, &m, 2, &fit);
    expect(!xdp_fits(&fit, 1024) && fit.far == 1, "the map learnt before: a pair off by 4 refuses it", (long)fit.far, 0);
  }
  expect(!xdp_learn_near(fb, sw, 0, 2, &m, &fit, &best), "no pairs refused (near)", 0, 0);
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
  uint32_t fb[64], sw[64], i, x, y, compared, wrong, saved[16 * 16], shifted[16 * 16], nearSaved[16 * 16];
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
  wrong = xdp_check_saved(surface, PITCH, saved, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, 0, &compared);
  expect(wrong == 0 && compared == 136, "adopt: the saved pixels fit", (long)wrong, (long)compared);
  wrong = xdp_check_saved(surface, PITCH, shifted, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, 2, &compared);
  expect(wrong > 100, "adopt: a wrong layout is seen (also within 2)", (long)wrong, (long)compared);
  /* b08: saved pixels off by 1 (a blended desktop drawn by Quartz, the surface by the GPU): within 2 they fit */
  for (i = 0; i < 256; i++) nearSaved[i] = nudge(saved[i], i % 3, (saved[i] >> (8 * (i % 3)) & 0xff) ? -1 : 1);
  wrong = xdp_check_saved(surface, PITCH, nearSaved, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, 0, &compared);
  expect(wrong == 136, "adopt: off by 1 differs exactly", (long)wrong, (long)compared);
  wrong = xdp_check_saved(surface, PITCH, nearSaved, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, 2, &compared);
  expect(wrong == 0 && compared == 136, "adopt: off by 1 fits within 2", (long)wrong, (long)compared);
  nearSaved[200] = nudge(saved[200], 2, (saved[200] >> 16 & 0xff) > 128 ? -3 : 3);
  wrong = xdp_check_saved(surface, PITCH, nearSaved, ix, iy, 16, 16, image, 16, 16, ix, iy, &m, 2, &compared);
  expect(wrong == (image[200] == 0 ? 1u : 0u), "adopt: off by 3 is seen within 2", (long)wrong, (long)image[200]);
  xdp_put_saved(surface, PITCH, saved, ix, iy, 16, 16, &m);
  expect(memcmp(surface, copy, sizeof surface) == 0, "adopt: put back, the pointer gone", 0, 0);
}

/* Decision 11 (2026-12-07): a pointer with fewer than 8 comparable saved pixels and none differing is "later", asked again;
   1,000 asks of such pointers (places and sizes at random, w * h < 8, the image transparent) never adopt and never refuse,
   and the surface stays as it was (the kernel changes nothing before the answer: modelled by putting back only on ADOPT).
   One differing pixel refuses at any count; 8 compared and none differing adopts. */
static void tooFew(void) {
  static const uint8_t perm[4] = {1, 2, 3, 0};
  XdpByteMap m = {{0, 0, 0}, 0};
  uint32_t fb[64], sw[64], i, x, y, compared, wrong, saved[8], adopted = 0, refused = 0, later = 0, comparedMax = 0;
  for (i = 0; i < 64; i++) { fb[i] = rnd() & 0xffffff; sw[i] = permute(perm, fb[i]); }
  expect(xdp_learn(fb, sw, 64, &m), "byte map (too few)", 0, 0);
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) { linear[y * W + x] = rnd() & 0xffffff; surface[xdp_word(PITCH, x, y)] = permute(perm, linear[y * W + x]); }
  memcpy(copy, surface, sizeof surface);
  memset(image, 0, 64 * sizeof image[0]);
  for (i = 0; i < 1000; i++) {
    const uint32_t w = 1 + rnd() % 7, h = 1 + rnd() % (7 / w), sx = rnd() % (W - w), sy = rnd() % (H - h);
    int answer;
    for (y = 0; y < h; y++)
      for (x = 0; x < w; x++) saved[y * w + x] = linear[(sy + y) * W + sx + x];
    wrong = xdp_check_saved(surface, PITCH, saved, (int32_t)sx, (int32_t)sy, w, h, image, w, h, (int32_t)sx, (int32_t)sy, &m, 2,
                            &compared);
    answer = xdp_adopt_answer(wrong, compared);
    if (compared > comparedMax) comparedMax = compared;
    if (answer == XDP_ADOPT) { adopted++; xdp_put_saved(surface, PITCH, saved, (int32_t)sx, (int32_t)sy, w, h, &m); }
    else if (answer == XDP_REFUSE_WRONG) refused++;
    else later++;
  }
  expect(adopted == 0 && refused == 0 && later == 1000, "too few: 1,000 asks, all later", (long)adopted, (long)refused);
  expect(comparedMax < 8 && comparedMax > 0, "too few: fewer than 8 compared in every ask", (long)comparedMax, 0);
  expect(memcmp(surface, copy, sizeof surface) == 0, "too few: the surface unchanged", 0, 0);
  /* one differing pixel among 3 compared: refused, as before */
  for (i = 0; i < 3; i++) saved[i] = linear[10 * W + 20 + i];
  saved[1] = nudge(saved[1], 0, (saved[1] & 0xff) > 128 ? -5 : 5);
  wrong = xdp_check_saved(surface, PITCH, saved, 20, 10, 3, 1, image, 3, 1, 20, 10, &m, 2, &compared);
  expect(xdp_adopt_answer(wrong, compared) == XDP_REFUSE_WRONG && wrong == 1 && compared == 3, "too few: one wrong of 3 refuses",
         (long)wrong, (long)compared);
  /* 8 compared, none differing: adopted (the limit as before) */
  for (i = 0; i < 8; i++) saved[i] = linear[10 * W + 20 + i];
  wrong = xdp_check_saved(surface, PITCH, saved, 20, 10, 8, 1, image, 8, 1, 20, 10, &m, 2, &compared);
  expect(xdp_adopt_answer(wrong, compared) == XDP_ADOPT && compared == 8, "too few: 8 compared adopts", (long)wrong, (long)compared);
  expect(xdp_adopt_answer(0, 7) == XDP_LATER_TOO_FEW && xdp_adopt_answer(1, 7) == XDP_REFUSE_WRONG &&
         xdp_adopt_answer(1, 136) == XDP_REFUSE_WRONG && xdp_adopt_answer(0, 0) == XDP_LATER_TOO_FEW, "too few: the answer table", 0, 0);
}

int main(void) {
  tileOrder();
  learning();
  learningNear();
  blend();
  drawRestore();
  adopt();
  tooFew();
  printf("test-drawn-pointer: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
