/*
 * pointer-sweep.c
 * B-02's validation without a camera or the owner (2026-12-04): the pointer is moved by program while the screen surface
 * (B-01) is shown, and after each move the surface around the old and the new pointer is read back and compared with Tiger's
 * framebuffer, which holds the software pointer (E-01 (a)). With B-02's first form (XenosGPU b04 and later) both must be
 * equal: no trail at the old place, no missing pointer at the new one. Run on the Xbox as root, with nothing else attached.
 *
 *   pointer-sweep [MOVES [PAUSE_MS]]          default 1000 moves, 60 ms after each move before the check
 *
 * Steps: the shared cursor memory is mapped read-only (as cursor-shmem); the surface is attached, Tiger's framebuffer
 * uploaded into it with one exact REPLACE copy and presented (the surface is then shown); a whole-screen check; MOVES moves
 * to places from a fixed sequence (every 25th a corner or an edge), each checked; a burst of 100 moves 2 ms apart, checked
 * once after it; a whole-screen check; the pointer back where it was; the surface given up.
 * A check reads the framebuffer's rectangle before and after the surface's; if those two differ, the desktop was drawing
 * there meanwhile and the check is counted as "moving", not judged.
 * Exit: 0 every judged check equal; 1 a difference or an error; 2 usage; 3 the pointer cannot be moved by program.
 */
#include "xenos_gpu_exec.h"
#include "xenos_display.h"
#include <ApplicationServices/ApplicationServices.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOGraphicsTypes.h>
#include <IOKit/graphics/IOFramebufferShared.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 1920, H = 1080, MAXR = 256 };

static volatile const uint32_t *fb;
static uint32_t rowWords;
static const volatile StdFBShmem_t *shmem;
static uint32_t lfb[W * H], surface[W * H], before[MAXR * MAXR], after[MAXR * MAXR], got[MAXR * MAXR];

static int mapShared(void) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenonFramebufferTest"));
  io_connect_t connect = 0;
  vm_address_t address = 0;
  vm_size_t size = 0;
  if (service == 0 || IOServiceOpen(service, mach_task_self(), kIOFBSharedConnectType, &connect) != KERN_SUCCESS ||
      IOConnectMapMemory(connect, kIOFBCursorMemory, mach_task_self(), &address, &size, kIOMapAnywhere) != KERN_SUCCESS)
    return 0;
  shmem = (const volatile StdFBShmem_t *)address;
  return 1;
}

/* the pointer's drawn rectangle, clipped to the screen */
static XenosRect pointerRect(void) {
  XenosRect r;
  int32_t l = shmem->cursorRect.minx, t = shmem->cursorRect.miny, rr = shmem->cursorRect.maxx, b = shmem->cursorRect.maxy;
  if (l < 0) l = 0;
  if (t < 0) t = 0;
  if (rr > W) rr = W;
  if (b > H) b = H;
  r.x = l; r.y = t; r.w = rr > l ? rr - l : 0; r.h = b > t ? b - t : 0;
  return r;
}

static XenosRect unite(XenosRect a, XenosRect b, int32_t grow) {
  XenosRect r;
  int32_t l, t, rr, bb;
  if (a.w == 0 || a.h == 0) a = b;
  if (b.w == 0 || b.h == 0) b = a;
  l = (a.x < b.x ? a.x : b.x) - grow; t = (a.y < b.y ? a.y : b.y) - grow;
  rr = (a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w) + grow; bb = (a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h) + grow;
  if (l < 0) l = 0;
  if (t < 0) t = 0;
  if (rr > W) rr = W;
  if (bb > H) bb = H;
  if (rr - l > MAXR) rr = l + MAXR;
  if (bb - t > MAXR) bb = t + MAXR;
  r.x = l; r.y = t; r.w = rr - l; r.h = bb - t;
  return r;
}

static void copyFramebuffer(const XenosRect *r, uint32_t *out) {
  int32_t x, y;
  for (y = 0; y < r->h; y++)
    for (x = 0; x < r->w; x++) out[y * r->w + x] = fb[(r->y + y) * rowWords + r->x + x];
}

static uint32_t differ(const uint32_t *a, const uint32_t *b, uint32_t n, uint32_t *worst) {
  uint32_t i, k, count = 0;
  *worst = 0;
  for (i = 0; i < n; i++) {
    uint32_t d = 0;
    for (k = 0; k < 24; k += 8) {
      const uint32_t u = a[i] >> k & 255, v = b[i] >> k & 255, e = u > v ? u - v : v - u;
      if (e > d) d = e;
    }
    if (d) { count++; if (d > *worst) *worst = d; }
  }
  return count;
}

static uint32_t checks, moving, failed, worstAll;

/* 1 equal, 0 different, -1 moving, -2 error */
static int checkRect(XenosRect r, const char *what, int report) {
  uint32_t worst, n;
  if (r.w == 0 || r.h == 0) return 1;
  copyFramebuffer(&r, before);
  if (xenos_gpu_exec_screen_read_rect(&r, got) != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: read back failed\n"); return -2; }
  copyFramebuffer(&r, after);
  if (differ(before, after, (uint32_t)(r.w * r.h), &worst) != 0) { moving++; return -1; }
  checks++;
  n = differ(got, before, (uint32_t)(r.w * r.h), &worst);
  if (n == 0) return 1;
  failed++;
  if (worst > worstAll) worstAll = worst;
  if (report)
    printf("pointer-sweep: %s: %u pixels differ (worst %u) in (%d, %d) %d x %d; pointer at %d, %d\n", what, (unsigned)n,
           (unsigned)worst, (int)r.x, (int)r.y, (int)r.w, (int)r.h, (int)shmem->cursorLoc.x, (int)shmem->cursorLoc.y);
  return 0;
}

static int wholeScreen(const char *what) {
  uint32_t worst, n, x, y;
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) lfb[y * W + x] = fb[y * rowWords + x];
  if (xenos_gpu_exec_screen_read_back(surface) != XD_GPU_OK) return -2;
  n = differ(surface, lfb, W * H, &worst);
  printf("pointer-sweep: whole screen %s: %u pixels differ, worst %u\n", what, (unsigned)n, (unsigned)worst);
  checks++;
  if (n != 0) { failed++; if (worst > worstAll) worstAll = worst; }
  return n == 0;
}

static uint32_t seed = 12345;
static uint32_t next(uint32_t range) { seed = seed * 1103515245u + 12345u; return (seed >> 8) % range; }

static void place(uint32_t i, CGPoint *p) {
  static const CGPoint edges[8] = {{0, 0}, {W - 1, 0}, {0, H - 1}, {W - 1, H - 1}, {W - 1, 540}, {960, H - 1}, {0, 540}, {960, 0}};
  if (i % 25 == 24) { *p = edges[(i / 25) % 8]; return; }
  p->x = next(W); p->y = next(H);
}

int main(int argc, char **argv) {
  const CGDirectDisplayID display = CGMainDisplayID();
  uint32_t moves = argc > 1 ? (uint32_t)atoi(argv[1]) : 1000, pause = argc > 2 ? (uint32_t)atoi(argv[2]) : 60, i, missed = 0;
  uint32_t fence = 0, x, y;
  XenosDisplayLayer layer;
  XenosRect clip = {0, 0, W, H}, old, now;
  CGPoint home, p;
  int r, bad = 0;
  if (argc > 3 || moves == 0 || moves > 100000 || pause > 10000) { fprintf(stderr, "usage: pointer-sweep [MOVES [PAUSE_MS]]\n"); return 2; }
  fb = (volatile const uint32_t *)CGDisplayBaseAddress(display);
  rowWords = (uint32_t)CGDisplayBytesPerRow(display) / 4;
  if (fb == NULL || CGDisplayPixelsWide(display) != W || CGDisplayPixelsHigh(display) != H) { fprintf(stderr, "pointer-sweep: display\n"); return 2; }
  if (!mapShared()) { fprintf(stderr, "pointer-sweep: shared cursor memory not mapped\n"); return 2; }
  home.x = shmem->cursorLoc.x; home.y = shmem->cursorLoc.y;
  /* can the pointer be moved by program at all? (before anything is attached) */
  p.x = 600; p.y = 400;
  if (CGWarpMouseCursorPosition(p) != kCGErrorSuccess) { fprintf(stderr, "pointer-sweep: CGWarpMouseCursorPosition refused\n"); return 3; }
  usleep(100000);
  if (shmem->cursorLoc.x != 600 || shmem->cursorLoc.y != 400) {
    fprintf(stderr, "pointer-sweep: the pointer did not move (at %d, %d)\n", (int)shmem->cursorLoc.x, (int)shmem->cursorLoc.y);
    return 3;
  }
  printf("pointer-sweep: the pointer moves by program (from %d, %d); %u moves, %u ms after each\n", (int)home.x, (int)home.y,
         (unsigned)moves, (unsigned)pause);
  if ((r = xenos_gpu_exec_screen_attach()) != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: attach %d\n", r); return 1; }
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) lfb[y * W + x] = fb[y * rowWords + x];
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_COPY; layer.layer.mode = XC_REPLACE; layer.layer.right = W; layer.layer.bottom = H;
  layer.layer.source = XC_SOURCE_ARGB; layer.texels = lfb;
  r = xenos_gpu_exec_screen_compose_clipped(&layer, 1, 0, 0, &clip, 1, &fence);
  if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_present(fence);
  if (r != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: upload or present %d\n", r); xenos_gpu_exec_screen_detach(); return 1; }
  usleep(100000);
  if (wholeScreen("at the start") < 0) bad = 1;
  old = pointerRect();
  for (i = 0; i < moves && !bad; i++) {
    char what[64];
    place(i, &p);
    if (CGWarpMouseCursorPosition(p) != kCGErrorSuccess) { bad = 1; break; }
    usleep(pause * 1000);
    if (shmem->cursorLoc.x != (int16_t)p.x || shmem->cursorLoc.y != (int16_t)p.y) missed++;
    now = pointerRect();
    snprintf(what, sizeof what, "move %u to %d, %d", (unsigned)i, (int)p.x, (int)p.y);
    if (checkRect(unite(old, now, 2), what, failed < 20) == -2) bad = 1;
    old = now;
  }
  if (!bad) {                         /* a burst: only the end is checked */
    for (i = 0; i < 100; i++) { place(i, &p); CGWarpMouseCursorPosition(p); usleep(2000); }
    usleep(pause * 1000);
    now = pointerRect();
    if (checkRect(unite(now, now, 2), "after a burst of 100 moves 2 ms apart", 1) == -2) bad = 1;
    usleep(100000);
    if (wholeScreen("at the end") < 0) bad = 1;
  }
  CGWarpMouseCursorPosition(home);
  usleep(100000);
  xenos_gpu_exec_screen_detach();
  printf("pointer-sweep: %u checks judged, %u failed (worst %u), %u moving (not judged), %u moves not where asked%s\n",
         (unsigned)checks, (unsigned)failed, (unsigned)worstAll, (unsigned)moving, (unsigned)missed, bad ? "; STOPPED on an error" : "");
  printf("pointer-sweep: %s\n", !bad && failed == 0 ? "PASS" : "FAIL");
  return !bad && failed == 0 ? 0 : 1;
}
