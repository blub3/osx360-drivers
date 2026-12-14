/*
 * pointer-under.c
 * Diagnosis of b06-4's failed direct check (2026-12-04): 193 pixels along the pointer's path down an open menu differed
 * between the screen surface and Tiger's framebuffer. The GLD writes its CPU pictures into the framebuffer with plain stores
 * (xenos_present), without hiding IOFramebuffer's software pointer first; IOFramebuffer keeps the pixels under the pointer
 * and puts them back when the pointer moves. Does it put back old pixels over what the GLD wrote, and does the surface then
 * agree with the framebuffer? This reproduces it by program, as the GLD does it: the pointer placed, a block written under it
 * into the framebuffer, then the same block drawn by the GPU into the surface (the framebuffer first, as decideDirect), then
 * the pointer moved away, and both sides read. Run on the Xbox as root with XenosGPU (XenosGPUScreenTest), nothing attached,
 * nobody at the mouse (the pointer is moved by program).
 *
 *   pointer-under [hold]
 *
 * hold (b07's fix, 2026-12-04): every write into the framebuffer is done as the fixed GLD does it: XenosGPU asked to hold the
 * pointer out of the area (xenos_gpu_exec_pointer_hold: the pointer taken out if near, its saved pixels back), the write, and
 * the release (the pointer drawn again over the new pixels). Then the framebuffer and the surface must equal the block after
 * the move, the pointer must be drawn before the move (over the block) and after it. The saved pixels IOFramebuffer keeps
 * under its pointer are judged through its own removal: after the move, the framebuffer inside the rectangle the pointer
 * was drawn in before it (saveRect) is those saved pixels put back, and must be the block. (Until b07-1 this read them at
 * the last 16 KiB of the shared cursor memory: wrong, the memory is the 236-byte header and 17 image slots of 16 KiB,
 * exactly its 278,764 bytes; IOFramebuffer keeps them in its own memory, where XenosGPU reads them, 2026-12-04.) (b06's
 * "guard" took the pointer out from here through the shared cursor memory: that mapping is read-only for this client,
 * SIGBUS at 18:36.)
 *
 * Trials:
 *   still     the pointer at P for 100 ms; the block (120 x 120 around P) written; 100 ms; the pointer to Q (far); 150 ms
 *   tracking  as a menu drag: 10 times the pointer 16 rows down, 5 ms later the block written (a new colour each), 10 ms;
 *             then the pointer to Q; 150 ms
 * Each trial reads, inside the block: the framebuffer and the surface against the block's last colour, and the surface
 * against the framebuffer (counts, worst, box); first while the pointer is still in the block (just before the move), then
 * after the move. Afterwards the framebuffer's pixels from before the trial are written back (the pointer far away), and the
 * surface given the same. At the end the pointer goes back where it was and the surface is given up.
 * This is a diagnosis: it prints what it finds; exit 0 when every step could run, 1 on an error, 3 if the pointer cannot be
 * moved by program.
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

enum { W = 1920, H = 1080, Block = 120, Region = 320 };

static volatile uint32_t *fb;
static uint32_t rowWords;
static volatile StdFBShmem_t *shmem;
static uint32_t lfb[W * H], saved[Region * Region], fbNow[Region * Region], surf[Region * Region], want[Region * Region];
static uint32_t truth[Region * Region];        /* hold: what the region holds without the pointer (desktop, then the blocks) */
static XenosRect truthRect;
static int hold;
static uint32_t holdRefused, saveChecked, saveWrong, notRedrawn, notDrawnBefore;
enum { kCursorMemoryBytes = 278764 };

static int mapShared(void) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenonFramebufferTest"));
  io_connect_t connect = 0;
  vm_address_t address = 0;
  vm_size_t size = 0;
  if (service == 0 || IOServiceOpen(service, mach_task_self(), kIOFBSharedConnectType, &connect) != KERN_SUCCESS ||
      IOConnectMapMemory(connect, kIOFBCursorMemory, mach_task_self(), &address, &size, kIOMapAnywhere) != KERN_SUCCESS)
    return 0;
  shmem = (volatile StdFBShmem_t *)address;    /* read only (IOFramebuffer maps it so for this connection) */
  if (size < kCursorMemoryBytes || shmem->version != 3 || shmem->structSize != kCursorMemoryBytes || shmem->hardwareCursorActive) {
    fprintf(stderr, "pointer-under: shared cursor memory not as measured (%lu bytes, version %d, size %d, hardware %d)\n",
            (unsigned long)size, (int)shmem->version, (int)shmem->structSize, (int)shmem->hardwareCursorActive);
    return 0;
  }
  return 1;
}

static void readFb(const XenosRect *r, uint32_t *out) {
  int32_t x, y;
  for (y = 0; y < r->h; y++) for (x = 0; x < r->w; x++) out[y * r->w + x] = fb[(r->y + y) * rowWords + r->x + x];
}
static void plainWrite(const XenosRect *r, const uint32_t *in) {       /* plain stores, as xenos_present */
  int32_t x, y;
  for (y = 0; y < r->h; y++) for (x = 0; x < r->w; x++) fb[(r->y + y) * rowWords + r->x + x] = in[y * r->w + x];
}
/* hold: as the fixed GLD (pointerHook in xenos_gld_display.c): XenosGPU holds the pointer out, the write, the release */
static void writeFb(const XenosRect *r, const uint32_t *in) {
  int taken = 0;
  if (!hold) { plainWrite(r, in); return; }
  if (xenos_gpu_exec_pointer_hold(r, &taken) != XD_GPU_OK) {
    holdRefused++;
    plainWrite(r, in);
    return;
  }
  plainWrite(r, in);
  xenos_gpu_exec_pointer_release();
}

/* RGB differences of a against b over r: count, worst, box (screen coordinates) */
static uint32_t compare(const char *what, const XenosRect *r, const uint32_t *a, const uint32_t *b) {
  uint32_t i, k, n = 0, worst = 0;
  int32_t l = W, t = H, rr = 0, bb = 0;
  for (i = 0; i < (uint32_t)(r->w * r->h); i++) {
    uint32_t d = 0;
    for (k = 0; k < 24; k += 8) { const uint32_t u = a[i] >> k & 255, v = b[i] >> k & 255, e = u > v ? u - v : v - u; if (e > d) d = e; }
    if (!d) continue;
    const int32_t x = r->x + (int32_t)(i % (uint32_t)r->w), y = r->y + (int32_t)(i / (uint32_t)r->w);
    n++;
    if (d > worst) worst = d;
    if (x < l) l = x;
    if (y < t) t = y;
    if (x + 1 > rr) rr = x + 1;
    if (y + 1 > bb) bb = y + 1;
  }
  printf("    %-34s %5u pixels differ", what, (unsigned)n);
  if (n) printf(", worst %3u, box (%d, %d) %d x %d", (unsigned)worst, (int)l, (int)t, (int)(rr - l), (int)(bb - t));
  printf("\n");
  return n;
}

/* the block written as the GLD writes an update: the framebuffer first, then the GPU into the surface */
static int writeBlock(const XenosRect *block, uint32_t colour) {
  XenosDisplayLayer layer;
  uint32_t fence = 0, i;
  for (i = 0; i < (uint32_t)(block->w * block->h); i++) want[i] = truth[i] = colour;   /* block is the whole region */
  writeFb(block, want);
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_FILL; layer.layer.mode = XC_REPLACE; layer.layer.right = W; layer.layer.bottom = H; layer.layer.color = colour;
  return xenos_gpu_exec_screen_compose_clipped(&layer, 1, 0, 0, block, 1, &fence) == XD_GPU_OK &&
         xenos_gpu_exec_screen_present(fence) == XD_GPU_OK;
}

static uint32_t totals[2][3];
static XenosRect drawnAt;                     /* where IOFramebuffer had drawn the pointer before the move (saveRect) */

static int look(const char *when, const XenosRect *block, uint32_t colour, int after) {
  uint32_t i;
  readFb(block, fbNow);
  if (xenos_gpu_exec_screen_read_rect(block, surf) != XD_GPU_OK) { fprintf(stderr, "pointer-under: read back failed\n"); return 0; }
  for (i = 0; i < (uint32_t)(block->w * block->h); i++) want[i] = colour;
  printf("  %s (pointer at %d, %d):\n", when, (int)shmem->cursorLoc.x, (int)shmem->cursorLoc.y);
  totals[after][0] += compare("framebuffer against the block", block, fbNow, want);
  totals[after][1] += compare("surface against the block", block, surf, want);
  totals[after][2] += compare("surface against the framebuffer", block, surf, fbNow);
  return 1;
}

static int trial(int tracking, CGPoint p, CGPoint far, uint32_t number) {
  XenosRect region, block;
  XenosDisplayLayer layer;
  uint32_t colour = 0, fence = 0, k;
  CGPoint at = p;
  const int32_t span = tracking ? 160 : 0;     /* the tracking moves go 160 rows further down */
  block.w = Block; block.h = Block + span;
  block.x = (int32_t)p.x - Block / 2; block.y = (int32_t)p.y - Block / 2;
  if (block.x < 0) block.x = 0;
  if (block.y < 0) block.y = 0;
  if (block.x + block.w > W) block.x = W - block.w;
  if (block.y + block.h > H) block.y = H - block.h;
  region = block;
  if (region.h > Region) { fprintf(stderr, "pointer-under: region\n"); return 0; }
  printf("trial %u (%s) at %d, %d: block (%d, %d) %d x %d\n", (unsigned)number, tracking ? "tracking" : "still", (int)p.x, (int)p.y,
         (int)block.x, (int)block.y, (int)block.w, (int)block.h);
  CGWarpMouseCursorPosition(far);
  usleep(150000);
  readFb(&region, saved);                      /* the desktop's pixels there, the pointer far away */
  memcpy(truth, saved, sizeof(uint32_t) * (size_t)(region.w * region.h));
  truthRect = region;
  CGWarpMouseCursorPosition(p);
  usleep(100000);
  printf("  pointer's rectangle at P: (%d, %d) to (%d, %d)\n", (int)shmem->cursorRect.minx, (int)shmem->cursorRect.miny,
         (int)shmem->cursorRect.maxx, (int)shmem->cursorRect.maxy);
  if (!tracking) {
    colour = 0xff000000u | ((number * 0x2f6b13u) & 0xffffff);
    if (!writeBlock(&block, colour)) { fprintf(stderr, "pointer-under: block not drawn\n"); return 0; }
    usleep(100000);
  } else {
    for (k = 0; k < 10; k++) {
      at.y = p.y + 16 * k;
      CGWarpMouseCursorPosition(at);
      usleep(5000);
      colour = 0xff000000u | (((number * 10 + k) * 0x2f6b13u) & 0xffffff);
      if (!writeBlock(&block, colour)) { fprintf(stderr, "pointer-under: block not drawn\n"); return 0; }
      usleep(10000);
    }
    usleep(100000);
  }
  if (!look("before the move", &block, colour, 0)) return 0;
  if (hold && shmem->cursorShow != 0) { notDrawnBefore++; printf("    the pointer is not drawn before the move (show %d, obscured %d)\n", (int)shmem->cursorShow, (int)shmem->cursorObscured); }
  drawnAt.x = shmem->saveRect.minx; drawnAt.y = shmem->saveRect.miny;
  drawnAt.w = shmem->saveRect.maxx - shmem->saveRect.minx; drawnAt.h = shmem->saveRect.maxy - shmem->saveRect.miny;
  CGWarpMouseCursorPosition(far);
  usleep(150000);
  if (!look("after the move", &block, colour, 1)) return 0;
  if (hold && shmem->cursorShow == 0 && drawnAt.w > 0 && drawnAt.h > 0 && drawnAt.x >= block.x && drawnAt.y >= block.y &&
      drawnAt.x + drawnAt.w <= block.x + block.w && drawnAt.y + drawnAt.h <= block.y + block.h) {
    uint32_t wrong = 0;
    int32_t x, y;
    for (y = drawnAt.y; y < drawnAt.y + drawnAt.h; y++)
      for (x = drawnAt.x; x < drawnAt.x + drawnAt.w; x++) wrong += ((fb[y * rowWords + x] ^ colour) & 0xffffff) != 0;
    saveChecked++;
    printf("    the saved pixels, put back by IOFramebuffer's removal in (%d, %d) %d x %d: %u of %d unlike the block\n",
           (int)drawnAt.x, (int)drawnAt.y, (int)drawnAt.w, (int)drawnAt.h, (unsigned)wrong, (int)(drawnAt.w * drawnAt.h));
    if (wrong) saveWrong++;
  }
  if (shmem->cursorShow != 0) { notRedrawn++; printf("    the pointer is not drawn after the move (show %d, obscured %d)\n", (int)shmem->cursorShow, (int)shmem->cursorObscured); }
  /* the desktop's pixels back, the pointer far away; the surface the same */
  memcpy(truth, saved, sizeof(uint32_t) * (size_t)(region.w * region.h));
  writeFb(&region, saved);
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_COPY; layer.layer.mode = XC_REPLACE; layer.layer.right = region.w; layer.layer.bottom = region.h;
  layer.layer.source = XC_SOURCE_ARGB; layer.texels = saved;
  if (xenos_gpu_exec_screen_compose_clipped(&layer, 1, region.x, region.y, &region, 1, &fence) != XD_GPU_OK) {
    fprintf(stderr, "pointer-under: restore not drawn\n");
    return 0;
  }
  return 1;
}

int main(int argc, char **argv) {
  const CGDirectDisplayID display = CGMainDisplayID();
  static const CGPoint still[6] = {{400, 300}, {960, 540}, {1500, 300}, {300, 800}, {1600, 800}, {700, 700}};
  static const CGPoint tracking[4] = {{200, 150}, {1200, 200}, {600, 450}, {1700, 500}};
  XenosDisplayLayer layer;
  XenosRect clip = {0, 0, W, H};
  CGPoint home, p, far;
  uint32_t fence = 0, x, y, i, n = 0;
  int r, ok = 1;
  setvbuf(stdout, NULL, _IOLBF, 0);            /* lines out at once, also into a pipe */
  hold = argc == 2 && !strcmp(argv[1], "hold");
  if (argc > 2 || (argc == 2 && !hold)) { fprintf(stderr, "usage: pointer-under [hold]\n"); return 2; }
  fb = (volatile uint32_t *)CGDisplayBaseAddress(display);
  rowWords = (uint32_t)CGDisplayBytesPerRow(display) / 4;
  if (fb == NULL || CGDisplayPixelsWide(display) != W || CGDisplayPixelsHigh(display) != H) { fprintf(stderr, "pointer-under: display\n"); return 2; }
  if (!mapShared()) { fprintf(stderr, "pointer-under: shared cursor memory not mapped\n"); return 2; }
  home.x = shmem->cursorLoc.x; home.y = shmem->cursorLoc.y;
  p.x = 600; p.y = 400;
  if (CGWarpMouseCursorPosition(p) != kCGErrorSuccess) { fprintf(stderr, "pointer-under: CGWarpMouseCursorPosition refused\n"); return 3; }
  usleep(100000);
  if (shmem->cursorLoc.x != 600 || shmem->cursorLoc.y != 400) { fprintf(stderr, "pointer-under: the pointer did not move\n"); return 3; }
  if ((r = xenos_gpu_exec_screen_attach()) != XD_GPU_OK) { fprintf(stderr, "pointer-under: attach %d\n", r); return 1; }
  for (y = 0; y < H; y++) for (x = 0; x < W; x++) lfb[y * W + x] = fb[y * rowWords + x];
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_COPY; layer.layer.mode = XC_REPLACE; layer.layer.right = W; layer.layer.bottom = H;
  layer.layer.source = XC_SOURCE_ARGB; layer.texels = lfb;
  r = xenos_gpu_exec_screen_compose_clipped(&layer, 1, 0, 0, &clip, 1, &fence);
  if (r == XD_GPU_OK) r = xenos_gpu_exec_screen_present(fence);
  if (r != XD_GPU_OK) { fprintf(stderr, "pointer-under: upload or present %d\n", r); xenos_gpu_exec_screen_detach(); return 1; }
  usleep(100000);
  for (i = 0; ok && i < 6; i++) {
    far.x = still[i].x < 960 ? 1850 : 60; far.y = still[i].y < 540 ? 1000 : 60;
    ok = trial(0, still[i], far, ++n);
  }
  for (i = 0; ok && i < 4; i++) {
    far.x = tracking[i].x < 960 ? 1850 : 60; far.y = 1000;
    ok = trial(1, tracking[i], far, ++n);
  }
  CGWarpMouseCursorPosition(home);
  usleep(100000);
  xenos_gpu_exec_screen_detach();
  printf("pointer-under: before the moves: framebuffer %u, surface %u, surface against framebuffer %u pixels unlike\n",
         (unsigned)totals[0][0], (unsigned)totals[0][1], (unsigned)totals[0][2]);
  printf("pointer-under: after the moves:  framebuffer %u, surface %u, surface against framebuffer %u pixels unlike\n",
         (unsigned)totals[1][0], (unsigned)totals[1][1], (unsigned)totals[1][2]);
  if (hold) {
    const XenosPointerCounts *c = xenos_gpu_exec_pointer_counts();
    const int pass = ok && totals[1][0] == 0 && totals[1][1] == 0 && totals[1][2] == 0 && c->taken >= 10 && holdRefused == 0 &&
                     c->odd == 0 && c->raced == 0 && c->releaseFailed == 0 && saveChecked >= 10 && saveWrong == 0 &&
                     notRedrawn == 0 && notDrawnBefore == 0;
    printf("pointer-under: hold: %u holds, %u taken, %u drawn again, %u at the next move, %u still hidden, %u not taken, %u odd, "
           "%u raced, %u release failures; refused %u (last 0x%08x); saved pixels checked %u times (through the removal), unlike %u; "
           "not drawn before a move %u, after a move %u\n", (unsigned)c->holds, (unsigned)c->taken, (unsigned)c->drawn,
           (unsigned)c->nextMove, (unsigned)c->stillHidden, (unsigned)c->notTaken, (unsigned)c->odd, (unsigned)c->raced,
           (unsigned)c->releaseFailed, (unsigned)holdRefused, (unsigned)c->lastRefusal, (unsigned)saveChecked, (unsigned)saveWrong,
           (unsigned)notDrawnBefore, (unsigned)notRedrawn);
    printf("pointer-under: hold: %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
  }
  printf("pointer-under: %s\n", ok ? "every trial ran" : "STOPPED on an error");
  return ok ? 0 : 1;
}
