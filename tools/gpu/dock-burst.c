/*
 * dock-burst.c
 * b12/b13 (2026-12-06): does a Dock-like update reach the shown screen surface within one refresh, now that the GLD stages
 * every copy source before the paced wait and submits its batches back to back? b11-6's Dock updates were seen half drawn
 * (35 to 126 ms with uploads between batches). Judged by the program, no eyes: run on the Xbox as root with XenosGPU
 * (XenosGPUScreen), nothing attached, the desktop running. The screen shows the drawn surface while it runs (about 10 s),
 * then the desktop again.
 *   1. The surface is attached (seeded with the desktop), read back once (the seed), and presented.
 *   2. UPDATES updates through the GLD's direct path (xenos_gpu_exec_screen_compose_clipped), paced, with the texture cache
 *      (48 MiB, as the GLD in WindowServer): the region (247, 926) 1430 x 154, as the Dock's, in 10 rectangles; a fill of
 *      it, then 40 copy layers ("icons", every other one blended with alpha 255), overlapping, their sizes changing from
 *      update to update (48 to 96 pixels: new cache entries, as the magnified Dock's) and one band of their texels
 *      changing each update. Each update is presented.
 *   3. Per update: the pace report (drawn after the wait, staged before it, batches) and the wall time.
 *   4. After the last update the region is read back and compared with the picture the program expects (fills and opaque
 *      copies are exact); outside it the seed.
 *   dock-burst [UPDATES] [private]
 * PASS: every update drawn (no refusal), every update on the shown surface drawn within one refresh (16,700 us) after its
 * wait, and the region read back equal to the expected picture except inside one 64 x 64 box (the pointer).
 * b14: outside the region the surface is not judged (b13-1: b11's seed re-presents copy the framebuffer, there the running
 * screen saver, into the surface after the seed was read). "private": the GLD's private surface (xenos_gpu_exec_screen_private);
 * first, 1 s after the attach, one update of a single 40 x 40 fill in the whole region: the region read back before and
 * after must differ only by that fill (the screen's pixels went into the private surface and back unchanged).
 */
#include <unistd.h>
#include "xenos_gpu_exec.h"
#include "xenos_display.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

enum { W = 1920, H = 1080, RX = 247, RY = 926, RW = 1430, RH = 154, Icons = 40, Clips = 10, MaxSide = 96, RefreshUS = 16700,
       PointerBox = 64 };

static double now(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec * 1e-6; }
static int cmpu(const void *a, const void *b) { const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }

static uint32_t side(uint32_t u, uint32_t j) { return 48 + (u * 7 + j * 13) % 49; }
static uint32_t texel(uint32_t u, uint32_t j, uint32_t x, uint32_t y, uint32_t s) {
  /* one band of 16 rows changes per update (its own colour), the rest stays */
  const uint32_t band = (u + j) % ((s + 15) / 16), k = y / 16 == band ? u : 0;
  return 0xFF000000u | ((j * 37 + x * 3 + k * 11) & 255) << 16 | ((y * 5 + j * 11) & 255) << 8 | ((x ^ y ^ j ^ k) & 255);
}

int main(int argc, char **argv) {
  static uint32_t seed[W * H], want[W * H], got[W * H], texels[Icons][MaxSide * MaxSide];
  static uint32_t drawn[10000], staged[10000], batches[10000], wall[10000];
  const uint32_t updates = argc > 1 ? (uint32_t)atoi(argv[1]) : 300;
  XenosDisplayLayer layers[1 + Icons];
  XenosRect clips[Clips];
  uint32_t u, j, i, x, y, fence = 0, shown = 0, over = 0, notShown = 0, refusedWaits = 0;
  int r;
  const int usePrivate = argc > 2 && !strcmp(argv[2], "private");
  uint32_t roundTrip = 0;
  if (argc > 3 || (argc > 2 && !usePrivate) || updates < 1 || updates > 10000) { fprintf(stderr, "usage: dock-burst [UPDATES] [private]\n"); return 2; }
  for (i = 0; i < Clips; i++) { clips[i].x = RX + (int32_t)i * 143; clips[i].y = RY; clips[i].w = 143; clips[i].h = RH; }
  if ((r = xenos_gpu_exec_screen_attach()) != XD_GPU_OK) { fprintf(stderr, "dock-burst: attach %d\n", r); return 1; }
  if ((r = xenos_gpu_exec_screen_read_back(seed)) != XD_GPU_OK) { fprintf(stderr, "dock-burst: seed read back %d\n", r); xenos_gpu_exec_screen_detach(); return 1; }
  memcpy(want, seed, sizeof want);
  xenos_gpu_exec_screen_cache(1, 48u << 20);
  xenos_gpu_exec_screen_pace(1);
  if (usePrivate) {
    XenosRect whole = {RX, RY, RW, RH};
    XenosDisplayLayer one;
    xenos_gpu_exec_screen_private(1);
    sleep(1);
    r = xenos_gpu_exec_screen_read_back(want);
    memset(&one, 0, sizeof one);
    one.layer.kind = XC_FILL; one.layer.mode = XC_REPLACE; one.layer.color = 0xFF10C040u;
    one.layer.left = RX + 100; one.layer.top = RY + 50; one.layer.right = RX + 140; one.layer.bottom = RY + 90;
    if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_compose_clipped(&one, 1, 0, 0, &whole, 1, &fence);
    if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_present(fence);
    if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_read_back(got);
    if (r != XD_GPU_OK) { fprintf(stderr, "dock-burst: round trip %d\n", r); xenos_gpu_exec_screen_detach(); printf("dock-burst: FAIL (round trip)\n"); return 1; }
    for (y = RY + 50; y < RY + 90; y++) for (x = RX + 100; x < RX + 140; x++) want[y * W + x] = one.layer.color;
    for (y = RY; y < RY + RH; y++) for (x = RX; x < RX + RW; x++) roundTrip += (got[y * W + x] & 0xFFFFFFu) != (want[y * W + x] & 0xFFFFFFu);
    printf("private round trip: %u pixels of the region differ from before plus the fill (private %u us, drawn %u us after the wait)\n",
           roundTrip, (unsigned)xenos_gpu_exec_pace.privateUS, (unsigned)xenos_gpu_exec_pace.drawnUS);
  }
  for (u = 0; u < updates; u++) {
    double t0;
    memset(layers, 0, sizeof layers);
    layers[0].layer.kind = XC_FILL; layers[0].layer.mode = XC_REPLACE; layers[0].layer.color = 0xFF303844u + (u & 15);
    layers[0].layer.left = RX; layers[0].layer.top = RY; layers[0].layer.right = RX + RW; layers[0].layer.bottom = RY + RH;
    for (j = 0; j < Icons; j++) {
      XenosDisplayLayer *l = &layers[1 + j];
      const uint32_t s = side(u, j), left = RX + 13 + j * 35, top = RY + RH - 4 - s;
      for (y = 0; y < s; y++) for (x = 0; x < s; x++) texels[j][y * s + x] = texel(u, j, x, y, s);
      l->layer.kind = XC_COPY; l->layer.mode = j & 1 ? XC_STRAIGHT : XC_REPLACE;
      l->layer.left = left; l->layer.top = top; l->layer.right = left + s; l->layer.bottom = top + s;
      l->layer.texture.name = 1 + j;
      l->texels = texels[j];
    }
    t0 = now();
    r = xenos_gpu_exec_screen_compose_clipped(layers, 1 + Icons, 0, 0, clips, Clips, &fence);
    if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_present(fence);
    wall[u] = (uint32_t)((now() - t0) * 1e6);
    if (r != XD_GPU_OK) {
      fprintf(stderr, "dock-burst: update %u: %d\n", u, r);
      xenos_gpu_exec_screen_pace(0); xenos_gpu_exec_screen_cache(0, 0); xenos_gpu_exec_screen_detach();
      printf("dock-burst: FAIL (update %u not drawn)\n", u);
      return 1;
    }
    drawn[u] = xenos_gpu_exec_pace.drawnUS; staged[u] = xenos_gpu_exec_pace.stagedUS; batches[u] = xenos_gpu_exec_pace.batches;
    if (!xenos_gpu_exec_pace.waited || xenos_gpu_exec_pace.result != 0) refusedWaits++;
    if (xenos_gpu_exec_pace.notShown) notShown++;
    else { shown++; if (drawn[u] > RefreshUS) over++; }
    if (u < 3 || u + 1 == updates)
      printf("update %u: drawn %u us after the wait (line %u), staged %u us before it, private %u us, %u batches, %u us in all\n", u, drawn[u],
             (unsigned)xenos_gpu_exec_pace.line, staged[u], (unsigned)xenos_gpu_exec_pace.privateUS, batches[u], wall[u]);
    /* the expected picture: the layers in order, inside the region (the clips cover it exactly) */
    for (y = RY; y < RY + RH; y++) for (x = RX; x < RX + RW; x++) want[y * W + x] = layers[0].layer.color;
    for (j = 0; j < Icons; j++) {
      const XenosComposeLayer *l = &layers[1 + j].layer;
      const uint32_t s = l->right - l->left;
      for (y = l->top; y < l->bottom; y++) for (x = l->left; x < l->right && x < RX + RW; x++) want[y * W + x] = texels[j][(y - l->top) * s + x - l->left];
    }
  }
  {
    const XtcCounts *k = xenos_gpu_exec_cache_counts();
    if (k) printf("texture cache: %u hits, %u misses, %u refused, %u evictions; bands %u written, %u kept\n", k->hits, k->misses, k->refused,
                  k->evictions, k->bandsWritten, k->bandsKept);
  }
  xenos_gpu_exec_screen_pace(0);
  r = xenos_gpu_exec_screen_read_back(got);
  xenos_gpu_exec_screen_private(0);
  xenos_gpu_exec_screen_cache(0, 0);
  xenos_gpu_exec_screen_detach();
  if (r != XD_GPU_OK) { printf("dock-burst: FAIL (read back %d)\n", r); return 1; }
  {
    uint32_t differ = 0, worst = 0, l = W, t = H, rr = 0, b = 0, insideRegion = 0;
    for (y = RY; y < RY + RH; y++)
      for (x = RX; x < RX + RW; x++) {
        const uint32_t p = got[y * W + x], q = want[y * W + x];
        uint32_t d = 0, c;
        for (c = 0; c < 24; c += 8) { const uint32_t a = p >> c & 255, e = q >> c & 255, f = a > e ? a - e : e - a; if (f > d) d = f; }
        if (!d) continue;
        differ++;
        if (x >= RX && x < RX + RW && y >= RY && y < RY + RH) insideRegion++;
        if (d > worst) worst = d;
        if (x < l) l = x;
        if (y < t) t = y;
        if (x + 1 > rr) rr = x + 1;
        if (y + 1 > b) b = y + 1;
      }
    qsort(drawn, updates, sizeof drawn[0], cmpu); qsort(staged, updates, sizeof staged[0], cmpu);
    qsort(batches, updates, sizeof batches[0], cmpu); qsort(wall, updates, sizeof wall[0], cmpu);
    printf("dock-burst: %u updates, %u on the shown surface (%u before it was shown), %u waits not done\n", updates, shown, notShown, refusedWaits);
    printf("drawn after the wait: median %u us, 95th %u us, max %u us; over one refresh (%u us): %u\n", drawn[updates / 2],
           drawn[(95 * updates + 99) / 100 - 1], drawn[updates - 1], RefreshUS, over);
    printf("staged before the wait: median %u us, max %u us; batches: median %u, max %u; in all: median %u us, max %u us\n",
           staged[updates / 2], staged[updates - 1], batches[updates / 2], batches[updates - 1], wall[updates / 2], wall[updates - 1]);
    printf("read back: %u pixels differ (%u inside the region), worst %u", differ, insideRegion, worst);
    if (differ) printf(", box (%u, %u) %u x %u", l, t, rr - l, b - t);
    printf("\n");
    {
      const int pictureOk = !differ || (rr - l <= PointerBox && b - t <= PointerBox);
      const int pass = pictureOk && over == 0 && refusedWaits == 0 && shown > 0 && roundTrip == 0;
      printf("dock-burst: %s\n", pass ? "PASS" : "FAIL");
      return !pass;
    }
  }
}
