/*
 * test-pointer-guard: host test of b07's pointer hold (XenosGPU/src/XenosPointerHold.h, the kernel's pure part) with the
 * GLD's use of it (xenos_present and a read as xenos_display_attach's, through XenosScreen's pointer hook). b06-4's fault,
 * 2026-12-04.
 * A model of the classic software cursor as IOFramebuffer of 10.4 behaves (written from its behaviour as measured by
 * pointer-under and read in Apple's IOGraphics source; nothing copied): cursorShow counts reasons to hide, 0 is drawn;
 * drawing saves the pixels under the pointer's rectangle and blends the image on top; removing writes them back; a move
 * removes the pointer if drawn (show + 1), clears an obscured pointer (show - 1), then draws it if show comes back to 0;
 * every entry only tries the shared lock and does nothing when it is busy. WindowServer's own reasons: obscure (typing) and
 * hide/show pairs. The kernel's hold as XenosGPU_Pointer.cpp does it: near the area, take under the lock; at the release give
 * the reason back and, if it was the only one, move the pointer where it is (which draws it, unless that finds the lock busy:
 * then the pointer comes back at the next real move); a give-back that finds the lock busy is tried again on the next tick.
 * Moves happen during holds (small steps, as a hand on the mouse during a few milliseconds of writing).
 * Invariants after every step: the screen is the desktop with the pointer blended at its place when it is drawn (show 0),
 * else the desktop alone; the saved pixels are the desktop under the saved rectangle; a read sees only the desktop; with no
 * reason of WindowServer's and no failed redraw, the pointer is drawn after a release and after a move.
 *   gcc -std=c99 -Wall -Wextra -O2 -I XenosGLD/src -I XenosGPU/src -I include -o test-pointer-guard \
 *       XenosGLD/test/test-pointer-guard.c XenosGLD/src/xenos_present.c && ./test-pointer-guard [STEPS]
 */
#include "xenos_present.h"
#include "XenosPointerHold.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SW = 240, SH = 160, PW = 16, PH = 16, HX = 3, HY = 2 };

static uint32_t screen[SW * SH], desktop[SW * SH], save[64 * 64], image[PW * PH];
static int32_t show, obscured, locX, locY, wsHides;     /* wsHides: WindowServer's hide/show pairs open */
static XphBounds saveRect;
static int fault;                              /* 0 none; planted faults 1.. */
static int lockBusy;                           /* the next lock attempt of IOFramebuffer's move fails */
static unsigned checks, failures, holds, takes, drawnAgain, nextMove, stillHidden, giveRetries, busyMoves, raced, odd;
static XenosScreen theScreen = { screen, SW * 4, SW, SH, NULL };
static struct { int on, taken, giving; XphArea area; } hold;   /* the kernel's hold */

static uint32_t state = 7;
static uint32_t rnd(uint32_t n) { state = state * 1664525u + 1013904223u; return (state >> 8) % n; }

static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 10 && !fault) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static uint32_t blend(uint32_t s, uint32_t d) {   /* premultiplied source over d, per channel */
  const uint32_t a = s >> 24;
  uint32_t out = 0, k;
  if (a == 0) return d;
  if (a == 255) return s;
  for (k = 0; k < 32; k += 8) {
    uint32_t c = (s >> k & 255) + ((d >> k & 255) * (255 - a) + 127) / 255;
    out |= (c > 255 ? 255 : c) << k;
  }
  return out;
}

static XphBounds clipped(XphBounds b) {
  if (b.minx < 0) b.minx = 0;
  if (b.miny < 0) b.miny = 0;
  if (b.maxx > SW) b.maxx = SW;
  if (b.maxy > SH) b.maxy = SH;
  if (b.maxx < b.minx) b.maxx = b.minx;
  if (b.maxy < b.miny) b.maxy = b.miny;
  return b;
}
static XphBounds pointerAt(void) { return xph_pointer_bounds(locX, locY, HX, HY, PW, PH); }

/* IOFramebuffer */
static void drawPointer(void) {
  const XphBounds at = pointerAt();
  int32_t x, y, w;
  saveRect = clipped(at);
  w = saveRect.maxx - saveRect.minx;
  for (y = saveRect.miny; y < saveRect.maxy; y++)
    for (x = saveRect.minx; x < saveRect.maxx; x++) {
      save[(y - saveRect.miny) * w + (x - saveRect.minx)] = screen[y * SW + x];
      screen[y * SW + x] = blend(image[(y - at.miny) * PW + (x - at.minx)], screen[y * SW + x]);
    }
}
static void removePointer(void) {
  int32_t x, y, w = saveRect.maxx - saveRect.minx;
  for (y = saveRect.miny; y < saveRect.maxy; y++)
    for (x = saveRect.minx; x < saveRect.maxx; x++) screen[y * SW + x] = save[(y - saveRect.miny) * w + (x - saveRect.minx)];
}
static void movePointer(int32_t x, int32_t y) {   /* moveCursor: the lock only tried */
  if (lockBusy) { lockBusy = 0; busyMoves++; return; }
  if (!show++) removePointer();
  if (obscured) { obscured = 0; if (show) show--; }
  locX = x; locY = y;
  if (show && !--show) drawPointer();
}
/* WindowServer's own reasons */
static void wsObscure(void) { if (!obscured) { obscured = 1; if (!show++) removePointer(); } }
static void wsHide(void) { wsHides++; if (!show++) removePointer(); }
static void wsShow(void) { if (wsHides > 0) { wsHides--; if (show && !--show) drawPointer(); } }

/* XenosGPU's hold (XenosGPU_Pointer.cpp's order, the lock taken for take and give) */
static int kernelHold(const XenosRect *area) {
  XphArea a;
  int r = 0;
  a.x = area->x; a.y = area->y; a.w = area->w; a.h = area->h;
  if (hold.on) return 0;
  hold.taken = 0;
  if (fault != 1 && xph_near(show, saveRect, pointerAt(), a)) {
    if (fault == 2) { show++; r = 1; }              /* counted, but the saved pixels not written back */
    else if (fault == 4) { removePointer(); r = 1; } /* written back, but not counted: a move draws it again */
    else r = xph_take(&show, saveRect, save, screen, SW, SW, SH);
    expect(r >= 0, "take not plausible", r, show);
    if (r < 0) return 0;
    hold.taken = r == 1 && fault != 4;
    takes++;
  }
  hold.on = 1;
  hold.giving = 0;
  hold.area = a;
  holds++;
  return 1;
}
static void kernelGive(void) {
  if (hold.taken) {
    int given;
    if (rnd(8) == 0) { hold.giving = 1; giveRetries++; return; }   /* the lock busy: again on the next tick */
    if (fault == 3) { if (show > 0) show--; hold.on = hold.giving = 0; return; }   /* given back without the redraw */
    given = xph_give(&show, &obscured);
    if (given == 1) {
      if (rnd(6) == 0) lockBusy = 1;              /* the move finds the lock busy: back at the next real move */
      movePointer(locX, locY);
      if (show == 0) drawnAgain++; else nextMove++;
    } else if (given == 0) stillHidden++;
    else { odd++; expect(0, "give not as a take leaves it", show, obscured); }
  } else if (show == 0 && xph_touch(saveRect, hold.area, 0)) {
    raced++;
  }
  hold.on = hold.giving = 0;
}
static void kernelTick(void) { if (hold.on && hold.giving) { hold.giving = 0; kernelGive(); } }

/* the GLD's hook: as xenos_gld_display.c's pointerHook (hold, then release) */
static int hook(const XenosRect *area, int on) {
  if (on) return kernelHold(area);
  if (hold.on && !hold.giving) kernelGive();
  return 0;
}

static void checkAll(const char *what) {
  uint32_t i, bad = 0;
  static uint32_t want[SW * SH];
  memcpy(want, desktop, sizeof want);
  if (!show) {
    const XphBounds at = pointerAt(), b = clipped(at);
    int32_t x, y;
    for (y = b.miny; y < b.maxy; y++)
      for (x = b.minx; x < b.maxx; x++) want[y * SW + x] = blend(image[(y - at.miny) * PW + (x - at.minx)], want[y * SW + x]);
    for (y = saveRect.miny; y < saveRect.maxy; y++)
      for (x = saveRect.minx; x < saveRect.maxx; x++)
        if (save[(y - saveRect.miny) * (saveRect.maxx - saveRect.minx) + (x - saveRect.minx)] != desktop[y * SW + x]) bad++;
    expect(bad == 0, "saved pixels are not the desktop's", bad, 0);
  }
  for (i = 0, bad = 0; i < SW * SH; i++) bad += screen[i] != want[i];
  expect(bad == 0, what, bad, show);
}

static void randomRect(XenosRect *r) {
  r->w = 1 + (int32_t)rnd(60); r->h = 1 + (int32_t)rnd(60);
  r->x = (int32_t)rnd(SW + 20) - 10; r->y = (int32_t)rnd(SH + 20) - 10;
  if (rnd(3) == 0) { r->x = locX - 30 + (int32_t)rnd(40); r->y = locY - 30 + (int32_t)rnd(40); }   /* often near the pointer */
}

/* a small move during a hold: at most 16 pixels each way, twice at most (well inside kXphMargin) */
static void handMove(void) {
  int32_t x = locX + (int32_t)rnd(33) - 16, y = locY + (int32_t)rnd(33) - 16;
  if (x < -5) x = -5;
  if (y < -5) y = -5;
  if (x > SW + 5) x = SW + 5;
  if (y > SH + 5) y = SH + 5;
  movePointer(x, y);
}

/* a write as the GLD's: the hold, the picture written in two halves with moves between, the release */
static void gldWrite(void) {
  static XenosShape shape;
  static uint32_t picture[60 * 60];
  const uint32_t colour = 0xff000000u | rnd(0xffffff);
  uint32_t i;
  int32_t x, y, half, moves = (int32_t)rnd(3);
  int held;
  randomRect(&shape.bounds);
  for (i = 0; i < (uint32_t)(shape.bounds.w * shape.bounds.h); i++) picture[i] = colour + i;
  held = theScreen.pointer && theScreen.pointer(&shape.bounds, 1);
  /* as xenos_present, without its own hook call (held here, so that moves can come between the halves) */
  theScreen.pointer = NULL;
  half = shape.bounds.h / 2;
  shape.count = 1;
  shape.rect[0] = shape.bounds; shape.rect[0].h = half;
  if (half > 0) xenos_present(&shape, picture, (uint32_t)shape.bounds.w, &theScreen);
  while (moves-- > 0) handMove();
  shape.rect[0] = shape.bounds; shape.rect[0].y += half; shape.rect[0].h -= half;
  xenos_present(&shape, picture, (uint32_t)shape.bounds.w, &theScreen);
  theScreen.pointer = hook;
  if (held) theScreen.pointer(NULL, 0);
  for (y = shape.bounds.y; y < shape.bounds.y + shape.bounds.h; y++)
    for (x = shape.bounds.x; x < shape.bounds.x + shape.bounds.w; x++)
      if (x >= 0 && y >= 0 && x < SW && y < SH) desktop[y * SW + x] = picture[(y - shape.bounds.y) * shape.bounds.w + (x - shape.bounds.x)];
}
/* a write through xenos_present itself (its own hook calls), no moves */
static void gldPresent(void) {
  static XenosShape shape;
  static uint32_t picture[60 * 60];
  const uint32_t colour = 0xff000000u | rnd(0xffffff);
  uint32_t i;
  int32_t x, y;
  randomRect(&shape.bounds);
  shape.count = 1;
  shape.rect[0] = shape.bounds;
  for (i = 0; i < (uint32_t)(shape.bounds.w * shape.bounds.h); i++) picture[i] = colour + i;
  xenos_present(&shape, picture, (uint32_t)shape.bounds.w, &theScreen);
  for (y = shape.bounds.y; y < shape.bounds.y + shape.bounds.h; y++)
    for (x = shape.bounds.x; x < shape.bounds.x + shape.bounds.w; x++)
      if (x >= 0 && y >= 0 && x < SW && y < SH) desktop[y * SW + x] = picture[(y - shape.bounds.y) * shape.bounds.w + (x - shape.bounds.x)];
}
static void gldRead(void) {
  XenosRect r;
  int32_t x, y;
  uint32_t bad = 0;
  randomRect(&r);
  const int held = theScreen.pointer && theScreen.pointer(&r, 1);
  for (y = r.y; y < r.y + r.h; y++)
    for (x = r.x; x < r.x + r.w; x++)
      if (x >= 0 && y >= 0 && x < SW && y < SH && screen[y * SW + x] != desktop[y * SW + x]) bad++;
  if (held) theScreen.pointer(NULL, 0);
  expect(bad == 0, "a read saw the pointer's image", bad, 0);
}

static unsigned run(uint32_t steps) {
  uint32_t i, k;
  unsigned before = failures;
  for (i = 0; i < SW * SH; i++) screen[i] = desktop[i] = 0xff000000u | rnd(0xffffff);
  for (i = 0; i < PW * PH; i++) {
    const uint32_t a = rnd(3) == 0 ? 0 : rnd(2) ? 255 : rnd(256);
    uint32_t p = a << 24;
    for (k = 0; k < 24; k += 8) p |= (rnd(a + 1)) << k;      /* premultiplied */
    image[i] = p;
  }
  show = 1; obscured = 0; wsHides = 0; locX = 50; locY = 40; lockBusy = 0;
  memset(&hold, 0, sizeof hold);
  if (!--show) drawPointer();                  /* IOFramebuffer starts hidden (1); showing it once draws it */
  theScreen.pointer = hook;
  for (i = 0; i < steps; i++) {
    const uint32_t what = rnd(64);
    int movedClean = 0;
    kernelTick();
    if (what < 16) {
      const int busy = rnd(10) == 0;
      lockBusy = busy;
      movePointer((int32_t)rnd(SW + 10) - 5, (int32_t)rnd(SH + 10) - 5);
      movedClean = !busy && !hold.on && wsHides == 0;
    } else if (what < 24) gldRead();
    else if (what < 32) gldPresent();
    else if (what == 32) wsObscure();
    else if (what == 33) wsHide();
    else if (what < 38) wsShow();
    else gldWrite();
    if (movedClean) expect(show == 0, "the pointer not drawn after a move", show, obscured);
    if (what >= 38 && !hold.on && wsHides == 0 && !obscured && !lockBusy && fault == 0)
      expect(show == 0, "the pointer not drawn after a release", show, obscured);
    checkAll("the screen is not the desktop with the pointer");
  }
  kernelTick();
  return failures - before;
}

int main(int argc, char **argv) {
  const uint32_t steps = argc > 1 ? (uint32_t)atoi(argv[1]) : 20000;
  unsigned caught = 0, f;
  int32_t s, o = 0;
  XphBounds odd64 = { 0, 65, 0, 10 }, inside = { 2, 10, 2, 10 };
  XphArea area = { 0, 0, 10, 10 };
  /* the rules alone */
  memset(screen, 0x5a, sizeof screen);
  s = 0;
  expect(xph_take(&s, odd64, save, screen, SW, SW, SH) == -1 && s == 0, "a 65-wide saved rectangle refused", s, 0);
  expect(screen[0] == 0x5a5a5a5au, "nothing written by the refusal", (long)screen[0], 0);
  s = 2;
  expect(xph_take(&s, inside, save, screen, SW, SW, SH) == 1 && s == 3 && screen[2 * SW + 2] == 0x5a5a5a5au,
         "a hidden pointer counted, nothing written", s, 0);
  s = 1; o = 1;
  expect(xph_give(&s, &o) == -1 && s == 1 && o == 1, "obscured with one reason left alone", s, o);
  s = 0; o = 0;
  expect(xph_give(&s, &o) == -1 && s == 0, "a give without a take left alone", s, o);
  s = 1; o = 0;
  expect(xph_give(&s, &o) == 1 && s == 1 && o == 1, "the only reason: left obscured for the move", s, o);
  s = 3; o = 1;
  expect(xph_give(&s, &o) == 0 && s == 2 && o == 1, "others still hide it", s, o);
  area.x = 10 + kXphMargin;
  expect(!xph_touch(inside, area, kXphMargin), "far beyond the margin not near", 0, 0);
  area.x = 10 + kXphMargin - 1;
  expect(xph_touch(inside, area, kXphMargin), "just inside the margin near", 0, 0);
  fault = 0;
  run(steps);
  printf("test-pointer-guard: %u steps, %u holds, %u taken, %u drawn again, %u at the next move, %u still hidden, %u give "
         "retries, %u moves dropped (lock busy), %u raced, %u odd; %u checks, %u failures\n", (unsigned)steps, holds, takes,
         drawnAgain, nextMove, stillHidden, giveRetries, busyMoves, raced, odd, checks, failures);
  if (failures || raced || takes < steps / 20 || drawnAgain < takes / 4 || nextMove == 0 || stillHidden == 0 || giveRetries == 0) {
    printf("test-pointer-guard: FAIL%s\n", failures ? "" : " (a path not exercised, or a race)");
    return 1;
  }
  for (f = 1; f <= 4; f++) {
    fault = (int)f;
    if (run(steps / 4) > 0) caught++;
    else printf("test-pointer-guard: planted fault %u NOT caught\n", f);
  }
  fault = 0;
  printf("test-pointer-guard: planted faults caught %u of 4 (no hold; not written back; given back without the redraw; "
         "written back but not counted)\n", caught);
  printf("test-pointer-guard: %s\n", caught == 4 ? "PASS" : "FAIL");
  return caught == 4 ? 0 : 1;
}
