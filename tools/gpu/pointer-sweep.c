/*
 * pointer-sweep.c
 * B-02's validation without a camera or the owner (2026-12-04): the pointer is moved by program while the screen surface
 * (B-01) is shown, and after each move the surface around the old and the new pointer is read back and compared with Tiger's
 * framebuffer, which holds the software pointer (E-01 (a)). With B-02's first form (XenosGPU b04 and later) both must be
 * equal: no trail at the old place, no missing pointer at the new one. Run on the Xbox as root, with nothing else attached.
 *
 *   pointer-sweep [MOVES [PAUSE_MS [stale]]]  default 1000 moves, 60 ms after each move before the check
 *
 * stale (b06, B-02's second form): after the start, XenosGPU is asked to draw the pointer itself (kXenosGPUScreenStale);
 * the sweep then compares XenosGPU's pointer in the surface with IOFramebuffer's in the framebuffer, each channel within 2
 * (the blend's rounding); then 20 times a GPU fill of 200 x 200 under the pointer (lifted, drawn, presented): around the
 * pointer the surface must be the fill with the pointer blended on it (computed from the shared cursor memory), within 2.
 * The framebuffer is stale in those squares, so the whole-screen check at the end is left out.
 *
 * Steps: the shared cursor memory is mapped read-only (as cursor-shmem); the surface is attached, Tiger's framebuffer
 * uploaded into it with one exact REPLACE copy and presented (the surface is then shown); a whole-screen check; MOVES moves
 * to places from a fixed sequence (every 25th a corner or an edge), each checked; a burst of 100 moves 2 ms apart, checked
 * once after it; a whole-screen check; the pointer back where it was; the surface given up.
 * A check reads the framebuffer's rectangle before and after the surface's; if those two differ, the desktop was drawing
 * there meanwhile and the check is counted as "moving", not judged. Nothing copies the desktop's own drawing into the
 * surface during the sweep, so outside the old and the new pointer (each grown by 2) a pixel the desktop changed since the
 * upload is counted and named, not judged (b06's one failure, 2026-12-04: move 850's check covered the menu bar clock after
 * its minute had turned; replayed and measured on the host, see the plan log). The pointer's own pixels are always judged.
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

static uint32_t checks, moving, failed, worstAll, nearly, changedPixels, changedChecks;
static XenosRect startPointer;        /* the pointer in the upload: its place is judged always (no trail of it) */
static int staleMode;                 /* XenosGPU draws the pointer: differences up to 2 are the blend's rounding */

static int inside(XenosRect q, int32_t x, int32_t y) {
  return q.w > 0 && q.h > 0 && x >= q.x - 2 && y >= q.y - 2 && x < q.x + q.w + 2 && y < q.y + q.h + 2;
}

/* 1 equal, 0 different, -1 moving, -2 error. a, b: the old and the new pointer rectangle (judged always). */
static int checkRect(XenosRect r, XenosRect a, XenosRect b, const char *what, int report) {
  uint32_t worst, n, changed = 0;
  int32_t x, y, l = W, t = H, rr = 0, bb = 0;
  if (r.w == 0 || r.h == 0) return 1;
  copyFramebuffer(&r, before);
  if (xenos_gpu_exec_screen_read_rect(&r, got) != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: read back failed\n"); return -2; }
  copyFramebuffer(&r, after);
  if (differ(before, after, (uint32_t)(r.w * r.h), &worst) != 0) { moving++; return -1; }
  checks++;
  for (y = 0; y < r.h; y++)
    for (x = 0; x < r.w; x++) {
      const int32_t px = r.x + x, py = r.y + y;
      const uint32_t i = (uint32_t)(y * r.w + x);
      if (inside(a, px, py) || inside(b, px, py) || inside(startPointer, px, py) || ((before[i] ^ lfb[py * W + px]) & 0xffffff) == 0)
        continue;
      got[i] = before[i];             /* the desktop's own change: not the sweep's business */
      changed++;
      if (px < l) l = px;
      if (py < t) t = py;
      if (px + 1 > rr) rr = px + 1;
      if (py + 1 > bb) bb = py + 1;
    }
  if (changed) {
    changedPixels += changed;
    if (changedChecks++ < 20)
      printf("pointer-sweep: %s: %u pixels the desktop changed since the upload, in (%d, %d) %d x %d, outside the pointer: not judged\n",
             what, (unsigned)changed, (int)l, (int)t, (int)(rr - l), (int)(bb - t));
  }
  n = differ(got, before, (uint32_t)(r.w * r.h), &worst);
  if (n == 0) return 1;
  if (staleMode && worst <= 2) { nearly++; return 1; }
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

/* stale mode: the pointer's image as XenosGPU draws it (frame 0 only; the sweep never changes the shape) */
static int pointerImage(const volatile uint32_t **image, uint32_t *w, uint32_t *h, int32_t *x, int32_t *y) {
  if (shmem->frame != 0 || shmem->cursorShow != 0 || shmem->cursorObscured) return 0;
  *w = (uint32_t)shmem->cursorSize[0].width; *h = (uint32_t)shmem->cursorSize[0].height;
  if (*w == 0 || *h == 0 || *w > 64 || *h > 64) return 0;
  *image = (const volatile uint32_t *)((const volatile uint8_t *)shmem + 236);
  *x = shmem->cursorLoc.x - shmem->hotSpot[0].x; *y = shmem->cursorLoc.y - shmem->hotSpot[0].y;
  return 1;
}
static uint32_t blendOver(uint32_t under, uint32_t pixel) {
  const uint32_t a = pixel >> 24;
  uint32_t out = 0, k;
  if (pixel == 0) return under & 0xffffff;
  for (k = 0; k < 24; k += 8) {
    uint32_t c = (pixel >> k & 0xff) + ((under >> k & 0xff) * (255 - a) + 127) / 255;
    out |= (c > 255 ? 255 : c) << k;
  }
  return out;
}

/* A fill of 200 x 200 around the pointer, drawn the way the GLD draws (one compose, the rows lifted first), then the surface
   around the pointer against the fill with the pointer blended on it. 1 within 2 everywhere, 0 not, -2 error. */
static int fillUnder(uint32_t i, CGPoint at) {
  const uint32_t colour = 0xff000000u | (i * 0x3a5f17u & 0xffffff);
  XenosDisplayLayer layer;
  XenosRect clip, around;
  const volatile uint32_t *image;
  uint32_t fence = 0, w, h, x, y, n = 0, worst = 0, k;
  int32_t ix, iy;
  CGWarpMouseCursorPosition(at);
  usleep(100000);
  clip.x = (int32_t)at.x - 100; clip.y = (int32_t)at.y - 100; clip.w = 200; clip.h = 200;
  if (clip.x < 0) clip.x = 0;
  if (clip.y < 0) clip.y = 0;
  if (clip.x + clip.w > W) clip.x = W - clip.w;
  if (clip.y + clip.h > H) clip.y = H - clip.h;
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_FILL; layer.layer.mode = XC_REPLACE; layer.layer.right = W; layer.layer.bottom = H; layer.layer.color = colour;
  if (xenos_gpu_exec_screen_compose_clipped(&layer, 1, 0, 0, &clip, 1, &fence) != XD_GPU_OK ||
      xenos_gpu_exec_screen_present(fence) != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: fill %u not drawn\n", (unsigned)i); return -2; }
  usleep(100000);                     /* the drop: on the present when done, else on the next timer tick */
  if (!pointerImage(&image, &w, &h, &ix, &iy)) { fprintf(stderr, "pointer-sweep: fill %u: pointer not frame 0\n", (unsigned)i); return -2; }
  around.x = ix - 8; around.y = iy - 8; around.w = (int32_t)w + 16; around.h = (int32_t)h + 16;
  if (around.x < clip.x) around.x = clip.x;
  if (around.y < clip.y) around.y = clip.y;
  if (around.x + around.w > clip.x + clip.w) around.w = clip.x + clip.w - around.x;
  if (around.y + around.h > clip.y + clip.h) around.h = clip.y + clip.h - around.y;
  if (xenos_gpu_exec_screen_read_rect(&around, got) != XD_GPU_OK) { fprintf(stderr, "pointer-sweep: read back failed\n"); return -2; }
  for (y = 0; y < (uint32_t)around.h; y++)
    for (x = 0; x < (uint32_t)around.w; x++) {
      const int32_t px = around.x + (int32_t)x, py = around.y + (int32_t)y;
      const int inImage = px >= ix && py >= iy && px < ix + (int32_t)w && py < iy + (int32_t)h;
      const uint32_t want = inImage ? blendOver(colour, image[(uint32_t)(py - iy) * w + (uint32_t)(px - ix)]) : colour & 0xffffff;
      uint32_t d = 0;
      for (k = 0; k < 24; k += 8) {
        const uint32_t u = got[y * (uint32_t)around.w + x] >> k & 255, v = want >> k & 255, e = u > v ? u - v : v - u;
        if (e > d) d = e;
      }
      if (d > 2) n++;
      if (d > worst) worst = d;
    }
  checks++;
  if (n == 0) return 1;
  failed++;
  if (worst > worstAll) worstAll = worst;
  printf("pointer-sweep: fill %u at %d, %d: %u pixels beyond 2 (worst %u) around the pointer\n", (unsigned)i, (int)at.x, (int)at.y,
         (unsigned)n, (unsigned)worst);
  return 0;
}

int main(int argc, char **argv) {
  const CGDirectDisplayID display = CGMainDisplayID();
  uint32_t moves = argc > 1 ? (uint32_t)atoi(argv[1]) : 1000, pause = argc > 2 ? (uint32_t)atoi(argv[2]) : 60, i, missed = 0;
  uint32_t fence = 0, x, y;
  XenosDisplayLayer layer;
  XenosRect clip = {0, 0, W, H}, old, now;
  CGPoint home, p;
  int r, bad = 0;
  staleMode = argc > 3 && !strcmp(argv[3], "stale");
  if (argc > 4 || (argc > 3 && !staleMode) || moves == 0 || moves > 100000 || pause > 10000) {
    fprintf(stderr, "usage: pointer-sweep [MOVES [PAUSE_MS [stale]]]\n");
    return 2;
  }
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
  if (staleMode && !bad) {            /* b06: XenosGPU draws the pointer from now on (it may want the pointer settled first) */
    for (i = 0; i < 40 && (r = xenos_gpu_exec_screen_stale()) == XD_GPU_AGAIN; i++) usleep(50000);
    printf("pointer-sweep: stale asked: %s after %u tries\n", r == XD_GPU_OK ? "agreed" : r == XD_GPU_AGAIN ? "not ready" : "refused", (unsigned)i + 1);
    if (r != XD_GPU_OK) bad = 1;
    xenos_gpu_exec_screen_lazy(1);
    usleep(100000);
  }
  old = startPointer = pointerRect();
  for (i = 0; i < moves && !bad; i++) {
    char what[64];
    place(i, &p);
    if (CGWarpMouseCursorPosition(p) != kCGErrorSuccess) { bad = 1; break; }
    usleep(pause * 1000);
    if (shmem->cursorLoc.x != (int16_t)p.x || shmem->cursorLoc.y != (int16_t)p.y) missed++;
    now = pointerRect();
    snprintf(what, sizeof what, "move %u to %d, %d", (unsigned)i, (int)p.x, (int)p.y);
    if (checkRect(unite(old, now, 2), old, now, what, failed < 20) == -2) bad = 1;
    old = now;
  }
  if (!bad) {                         /* a burst: only the end is checked */
    for (i = 0; i < 100; i++) { place(i, &p); CGWarpMouseCursorPosition(p); usleep(2000); }
    usleep(pause * 1000);
    now = pointerRect();
    if (checkRect(unite(now, now, 2), now, now, "after a burst of 100 moves 2 ms apart", 1) == -2) bad = 1;
    usleep(100000);
    if (!staleMode && wholeScreen("at the end") < 0) bad = 1;
  }
  for (i = 0; staleMode && !bad && i < 20; i++) {
    place(i * 7 + 3, &p);
    if (fillUnder(i, p) == -2) bad = 1;
  }
  CGWarpMouseCursorPosition(home);
  usleep(100000);
  xenos_gpu_exec_screen_detach();
  printf("pointer-sweep: %u checks judged, %u failed (worst %u), %u moving (not judged), %u moves not where asked%s\n",
         (unsigned)checks, (unsigned)failed, (unsigned)worstAll, (unsigned)moving, (unsigned)missed, bad ? "; STOPPED on an error" : "");
  if (staleMode) printf("pointer-sweep: stale: %u checks passed with differences of 1 or 2 (the blend's rounding)\n", (unsigned)nearly);
  printf("pointer-sweep: %u pixels in %u checks changed by the desktop since the upload, outside the pointer (not judged)\n",
         (unsigned)changedPixels, (unsigned)changedChecks);
  printf("pointer-sweep: %s\n", !bad && failed == 0 ? "PASS" : "FAIL");
  return !bad && failed == 0 ? 0 : 1;
}
