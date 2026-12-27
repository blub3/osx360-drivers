/*
 * screen-square.c
 * Diagnosis of run sheet step 3 (2026-12-04, b06): the owner saw `xenos-test screen` show no dark band and a trail of old
 * squares. Does the screen surface's memory hold what is drawn? Run on the Xbox as root with XenosGPU (XenosGPUScreenTest),
 * nothing attached. By default nothing is presented: the screen does not change.
 *   1. The surface is attached (the kernel seeds it with the desktop) and read back: the seed.
 *   2. FRAMES frames of the square test, each as one update through the GLD's direct path (xenos_gpu_exec_screen_compose_clipped,
 *      the path WindowServer's updates take): the band 768 x 192 at (576, 444) filled with 0xFF202830, then the 128 x 128
 *      square at (576 + 8 f mod 640, 476) with the test's colour of frame f; clipped to the band.
 *   3. After each frame the whole surface is read back and compared (red, green, blue) with the seed with the band and the
 *      square drawn in; outside the band it must still equal the seed.
 *   4. The surface is given up.
 *   screen-square OUT_DIR [FRAMES] [present]
 * present: each frame is presented as well (the surface is shown, as in the test; the desktop comes back at the detach).
 * Writes the band (768 x 192, with 32 rows above and below) of the seed and of each frame's read back as PPM into OUT_DIR.
 */
#include "xenos_gpu_exec.h"
#include "xenos_display.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 1920, H = 1080, BandX = 576, BandY = 444, BandW = 768, BandH = 192, Square = 128, Margin = 32 };

static uint32_t squareColour(uint32_t f) { return 0xFF000000u | ((f * 3) & 0xFF) << 16 | 0x80 << 8 | (255 - ((f * 3) & 0xFF)); }

static void fill(uint32_t *p, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint32_t c) {
  uint32_t x, y;
  for (y = y0; y < y0 + h; y++) for (x = x0; x < x0 + w; x++) p[y * W + x] = c;
}

/* differences in red, green and blue: count, worst, box; inside and outside the band */
static unsigned compare(const char *what, const uint32_t *got, const uint32_t *want) {
  uint32_t x, y, in = 0, out = 0, worst = 0, l = W, t = H, r = 0, b = 0, firstX = 0, firstY = 0, firstGot = 0, firstWant = 0;
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) {
      const uint32_t p = got[y * W + x], q = want[y * W + x];
      uint32_t d = 0, k;
      for (k = 0; k < 24; k += 8) { const uint32_t u = p >> k & 255, v = q >> k & 255, e = u > v ? u - v : v - u; if (e > d) d = e; }
      if (!d) continue;
      if (!in && !out) { firstX = x; firstY = y; firstGot = p; firstWant = q; }
      if (x >= BandX && x < BandX + BandW && y >= BandY && y < BandY + BandH) in++; else out++;
      if (d > worst) worst = d;
      if (x < l) l = x;
      if (y < t) t = y;
      if (x + 1 > r) r = x + 1;
      if (y + 1 > b) b = y + 1;
    }
  printf("%s: %u pixels differ inside the band, %u outside, worst %u", what, in, out, worst);
  if (in || out) printf(", box (%u, %u) %u x %u, first (%u, %u) read 0x%08x wanted 0x%08x", l, t, r - l, b - t, firstX, firstY, firstGot, firstWant);
  printf("\n");
  return in + out;
}

static void ppm(const char *dir, const char *name, const uint32_t *p) {
  char path[512];
  FILE *f;
  uint32_t x, y;
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  if (!(f = fopen(path, "wb"))) { perror(path); return; }
  fprintf(f, "P6\n%d %d\n255\n", BandW, BandH + 2 * Margin);
  for (y = BandY - Margin; y < BandY + BandH + Margin; y++)
    for (x = BandX; x < BandX + BandW; x++) { const uint32_t c = p[y * W + x]; fputc(c >> 16 & 255, f); fputc(c >> 8 & 255, f); fputc(c & 255, f); }
  fclose(f);
}

int main(int argc, char **argv) {
  static uint32_t seed[W * H], want[W * H], got[W * H];
  const uint32_t frames = argc > 2 ? (uint32_t)atoi(argv[2]) : 4;
  const int present = argc > 3 && !strcmp(argv[3], "present");
  XenosDisplayLayer layer[2];
  XenosRect clip = {BandX, BandY, BandW, BandH};
  uint32_t f, fence = 0, bad = 0;
  char name[64];
  int r;
  if (argc < 2 || frames < 1 || frames > 200 || (argc > 3 && !present)) { fprintf(stderr, "usage: screen-square OUT_DIR [FRAMES] [present]\n"); return 2; }
  if ((r = xenos_gpu_exec_screen_attach()) != XD_GPU_OK) { fprintf(stderr, "screen-square: attach %d\n", r); return 1; }
  if ((r = xenos_gpu_exec_screen_read_back(seed)) != XD_GPU_OK) { fprintf(stderr, "screen-square: seed read back %d\n", r); xenos_gpu_exec_screen_detach(); return 1; }
  ppm(argv[1], "seed", seed);
  memcpy(want, seed, sizeof want);
  for (f = 0; f < frames; f++) {
    const uint32_t x = (f * 8) % (BandW - Square);
    memset(layer, 0, sizeof layer);
    layer[0].layer.kind = layer[1].layer.kind = XC_FILL;
    layer[0].layer.mode = layer[1].layer.mode = XC_REPLACE;
    layer[0].layer.left = BandX; layer[0].layer.top = BandY; layer[0].layer.right = BandX + BandW; layer[0].layer.bottom = BandY + BandH;
    layer[0].layer.color = 0xFF202830;
    layer[1].layer.left = BandX + x; layer[1].layer.top = BandY + 32; layer[1].layer.right = BandX + x + Square; layer[1].layer.bottom = BandY + 32 + Square;
    layer[1].layer.color = squareColour(f);
    r = xenos_gpu_exec_screen_compose_clipped(layer, 2, 0, 0, &clip, 1, &fence);
    if (r == XD_GPU_OK && present) r = xenos_gpu_exec_screen_present(fence);
    if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_read_back(got);
    if (r != XD_GPU_OK) { fprintf(stderr, "screen-square: frame %u: %d\n", f, r); xenos_gpu_exec_screen_detach(); return 1; }
    fill(want, BandX, BandY, BandW, BandH, 0xFF202830);
    fill(want, BandX + x, BandY + 32, Square, Square, squareColour(f));
    snprintf(name, sizeof name, "frame %u (square at %u)", f, BandX + x);
    bad += compare(name, got, want) != 0;
    if (f < 8 || f + 1 == frames) { snprintf(name, sizeof name, "frame%03u", f); ppm(argv[1], name, got); }
  }
  xenos_gpu_exec_screen_detach();
  printf("screen-square: %u frames%s, %u with differences: %s\n", frames, present ? " presented" : " (not presented)", bad, bad ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad != 0;
}
