/*
 * screen-compare.c
 * B-03's diagnosis (2026-12-04): where do the screen surface and Tiger's framebuffer differ? Run on the Xbox as root with
 * XenosGPU b01 (XenosGPUScreenTest) and nothing attached. Nothing is presented: the screen does not change.
 *   1. Tiger's framebuffer is copied (32-bit loads).
 *   2. The surface is attached (the kernel seeds it with the desktop's own present) and read back.
 *   3. The copy of the framebuffer is uploaded into the whole surface with one REPLACE copy (the GLD's exact 2D path) and read
 *      back again.
 *   4. The surface is given up.
 * Each read back is compared with the framebuffer copy (RGB, as the GLD's direct check); the three pictures are written as
 * raw ARGB words (1920 x 1080, big-endian) into OUT_DIR for the host.
 *
 *   screen-compare OUT_DIR [flush]
 * flush: before the attach, every 32-byte line of the framebuffer is written from the CPU's data cache to memory (dcbst,
 * then sync): whether the seed differs because the GPU reads memory the CPU's cache has not written yet.
 */
#include "xenos_gpu_exec.h"
#include "xenos_display.h"
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 1920, H = 1080 };

static void compare(const char *what, const uint32_t *a, const uint32_t *b) {
  uint32_t x, y, over0 = 0, over2 = 0, worst = 0, left = W, top = H, right = 0, bottom = 0, hist[9] = {0};
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) {
      const uint32_t p = a[y * W + x], q = b[y * W + x];
      uint32_t d = 0, k;
      for (k = 0; k < 24; k += 8) {
        const uint32_t u = p >> k & 255, v = q >> k & 255, e = u > v ? u - v : v - u;
        if (e > d) d = e;
      }
      if (d == 0) continue;
      over0++;
      hist[d < 8 ? d : 8]++;
      if (d > 2) over2++;
      if (d > worst) worst = d;
      if (x < left) left = x;
      if (y < top) top = y;
      if (x + 1 > right) right = x + 1;
      if (y + 1 > bottom) bottom = y + 1;
    }
  printf("%s: %u pixels differ, %u by more than 2, worst %u, box (%u, %u) %u x %u; by difference 1..7, 8+: %u %u %u %u %u %u %u %u\n",
         what, (unsigned)over0, (unsigned)over2, (unsigned)worst, over0 ? (unsigned)left : 0, over0 ? (unsigned)top : 0,
         over0 ? (unsigned)(right - left) : 0, over0 ? (unsigned)(bottom - top) : 0, (unsigned)hist[1], (unsigned)hist[2],
         (unsigned)hist[3], (unsigned)hist[4], (unsigned)hist[5], (unsigned)hist[6], (unsigned)hist[7], (unsigned)hist[8]);
}

static int save(const char *dir, const char *name, const uint32_t *picture) {
  char path[512];
  FILE *f;
  snprintf(path, sizeof path, "%s/%s", dir, name);
  f = fopen(path, "wb");
  if (f == NULL || fwrite(picture, 4, W * H, f) != W * H) { perror(path); if (f) fclose(f); return 0; }
  fclose(f);
  return 1;
}

int main(int argc, char **argv) {
  static uint32_t lfb[W * H], seed[W * H], upload[W * H], after[W * H];
  const CGDirectDisplayID display = CGMainDisplayID();
  volatile const uint32_t *fb;
  uint32_t rowWords, x, y, fence = 0;
  XenosDisplayLayer layer;
  XenosRect clip = {0, 0, W, H};
  int r;
  if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "flush"))) { fprintf(stderr, "usage: screen-compare OUT_DIR [flush]\n"); return 2; }
  fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  rowWords = (uint32_t)CGDisplayBytesPerRow(display) / 4;
  if (fb == NULL || CGDisplayPixelsWide(display) != W || CGDisplayPixelsHigh(display) != H || rowWords < W) {
    fprintf(stderr, "screen-compare: framebuffer %p, %u x %u\n", (void *)fb, (unsigned)CGDisplayPixelsWide(display),
            (unsigned)CGDisplayPixelsHigh(display));
    return 1;
  }
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) lfb[y * W + x] = fb[y * rowWords + x];
  if (argc == 3) {
    const char *line = (const char *)fb, *end = (const char *)(fb + rowWords * H);
    for (; line < end; line += 32) __asm__ volatile("dcbst 0,%0" : : "r"(line) : "memory");
    __asm__ volatile("sync" : : : "memory");
    printf("screen-compare: framebuffer written from the data cache (dcbst, %u bytes)\n", (unsigned)(rowWords * 4 * H));
  }
  if ((r = xenos_gpu_exec_screen_attach()) != XD_GPU_OK) { fprintf(stderr, "screen-compare: attach %d\n", r); return 1; }
  r = xenos_gpu_exec_screen_read_back(seed);
  if (r != XD_GPU_OK) { fprintf(stderr, "screen-compare: read back of the seed %d\n", r); xenos_gpu_exec_screen_detach(); return 1; }
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_COPY;
  layer.layer.mode = XC_REPLACE;
  layer.layer.right = W;
  layer.layer.bottom = H;
  layer.layer.source = XC_SOURCE_ARGB;
  layer.texels = lfb;
  r = xenos_gpu_exec_screen_compose_clipped(&layer, 1, 0, 0, &clip, 1, &fence);
  if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_read_back(upload);
  xenos_gpu_exec_screen_detach();
  if (r != XD_GPU_OK) { fprintf(stderr, "screen-compare: upload or its read back %d\n", r); return 1; }
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) after[y * W + x] = fb[y * rowWords + x];
  compare("framebuffer before against after (the desktop moving meanwhile)", lfb, after);
  compare("seed (the kernel's present at attach) against the framebuffer", seed, lfb);
  compare("upload (one REPLACE copy of the framebuffer) against the framebuffer", upload, lfb);
  if (!save(argv[1], "lfb.raw", lfb) || !save(argv[1], "seed.raw", seed) || !save(argv[1], "upload.raw", upload)) return 1;
  printf("screen-compare: written to %s\n", argv[1]);
  return 0;
}
