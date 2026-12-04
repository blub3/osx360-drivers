/*
 * test-pointer-guard: host test of xenos_pointer_take_out (xenos_present.c; b06-4's fix, 2026-12-04).
 * A model of the classic software cursor as IOFramebuffer of 10.4 behaves (written from its behaviour as measured by
 * pointer-under and read in Apple's IOGraphics source; nothing copied): drawing saves the pixels under the pointer's
 * rectangle and blends the image on top; removing writes the saved pixels back; a move removes the pointer if it is drawn
 * (show counts up), clears an obscured pointer (show counts down once), then draws it if show comes back to 0. The GLD reads
 * and writes rectangles of the screen through xenos_present and a read like xenos_display_attach's, with the pointer hook.
 * Invariants after every step: the screen is the desktop (what was written) with the pointer blended at its place when it is
 * drawn, else the desktop alone; the saved pixels are the desktop under the saved rectangle; a read sees only the desktop;
 * after a move the pointer is drawn again. Random steps, then planted faults that must be caught.
 *   gcc -std=c99 -Wall -Wextra -O2 -I XenosGLD/src -I include -o test-pointer-guard XenosGLD/test/test-pointer-guard.c \
 *       XenosGLD/src/xenos_present.c && ./test-pointer-guard [STEPS]
 */
#include "xenos_present.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SW = 240, SH = 160, PW = 16, PH = 16, FAULTS = 5 };

static uint32_t screen[SW * SH], desktop[SW * SH], save[64 * 64], image[PW * PH];
static int32_t show, obscured, locX, locY;
static XenosBounds saveRect;
static int fault;                              /* 0 none; planted faults 1.. */
static unsigned checks, failures, takeOuts;
static XenosScreen theScreen = { screen, SW * 4, SW, SH, NULL };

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

static XenosBounds pointerBounds(void) {
  XenosBounds b = { locX, locX + PW, locY, locY + PH };
  if (b.minx < 0) b.minx = 0;
  if (b.miny < 0) b.miny = 0;
  if (b.maxx > SW) b.maxx = SW;
  if (b.maxy > SH) b.maxy = SH;
  return b;
}
static void drawPointer(void) {
  int32_t x, y, w;
  saveRect = pointerBounds();
  w = saveRect.maxx - saveRect.minx;
  for (y = saveRect.miny; y < saveRect.maxy; y++)
    for (x = saveRect.minx; x < saveRect.maxx; x++) {
      save[(y - saveRect.miny) * w + (x - saveRect.minx)] = screen[y * SW + x];
      screen[y * SW + x] = blend(image[(y - locY) * PW + (x - locX)], screen[y * SW + x]);
    }
}
static void removePointer(void) {
  int32_t x, y, w = saveRect.maxx - saveRect.minx;
  for (y = saveRect.miny; y < saveRect.maxy; y++)
    for (x = saveRect.minx; x < saveRect.maxx; x++) screen[y * SW + x] = save[(y - saveRect.miny) * w + (x - saveRect.minx)];
}
static void movePointer(int32_t x, int32_t y) {
  if (!show++) removePointer();
  if (obscured) { obscured = 0; if (show) show--; }
  locX = x; locY = y;
  if (show && !--show) drawPointer();
}

/* the pointer hook as the WindowServer build has it, the lock left out (one thread here) */
static int hook(const XenosRect *area, int hold) {
  int r;
  if (!hold) return 0;
  if (fault == 1) return 0;                    /* no take-out at all (the GLD before the fix) */
  if (fault == 2) {                            /* marked hidden, but the saved pixels not written back */
    int32_t touch = saveRect.minx < area->x + area->w && area->x < saveRect.maxx && saveRect.miny < area->y + area->h && area->y < saveRect.maxy;
    if (!show && touch) { show = 1; obscured = 1; }
    return 1;
  }
  r = xenos_pointer_take_out(&show, &obscured, 0, saveRect, save, area, &theScreen);
  if (fault == 3 && r == 1) obscured = 0;      /* not marked obscured: the pointer never comes back */
  if (r == 1) takeOuts++;
  expect(r >= 0, "take-out not plausible", r, 0);
  return 1;
}

static void checkAll(const char *what) {
  uint32_t i, bad = 0;
  static uint32_t want[SW * SH];
  memcpy(want, desktop, sizeof want);
  if (!show) {
    const XenosBounds b = pointerBounds();
    int32_t x, y;
    for (y = b.miny; y < b.maxy; y++)
      for (x = b.minx; x < b.maxx; x++) want[y * SW + x] = blend(image[(y - locY) * PW + (x - locX)], want[y * SW + x]);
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
  if (rnd(3) == 0) { r->x = locX - 20 + (int32_t)rnd(30); r->y = locY - 20 + (int32_t)rnd(30); }   /* often near the pointer */
}

/* a write as the GLD's (xenos_present with the hook) and a read as xenos_display_attach's */
static void gldWrite(void) {
  static XenosShape shape;
  static uint32_t picture[60 * 60];
  uint32_t i, colour = 0xff000000u | rnd(0xffffff);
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
  show = 1; obscured = 0; locX = 50; locY = 40;
  if (!--show) drawPointer();                  /* IOFramebuffer starts hidden (1); showing it once draws it */
  theScreen.pointer = hook;
  for (i = 0; i < steps; i++) {
    switch (rnd(4)) {
      case 0: movePointer((int32_t)rnd(SW + 10) - 5, (int32_t)rnd(SH + 10) - 5);
              expect(show == 0, "the pointer not drawn after a move", show, obscured); break;
      case 1: gldRead(); break;
      default: gldWrite(); break;
    }
    checkAll("the screen is not the desktop with the pointer");
  }
  return failures - before;
}

int main(int argc, char **argv) {
  const uint32_t steps = argc > 1 ? (uint32_t)atoi(argv[1]) : 20000;
  unsigned caught = 0, f;
  XenosRect area = { 0, 0, 10, 10 };
  int32_t s = 0, o = 0;
  XenosBounds odd = { 0, 65, 0, 10 }, inside = { 2, 10, 2, 10 };
  /* the plausibility rules: nothing written when the saved rectangle is not possible */
  memset(screen, 0x5a, sizeof screen);
  expect(xenos_pointer_take_out(&s, &o, 0, odd, save, &area, &theScreen) == -1 && s == 0, "a 65-wide saved rectangle refused", s, 0);
  expect(xenos_pointer_take_out(&s, &o, 1, inside, save, &area, &theScreen) == 0 && s == 0, "a hardware cursor left alone", s, 0);
  s = 1;
  expect(xenos_pointer_take_out(&s, &o, 0, inside, save, &area, &theScreen) == 0 && s == 1, "a hidden pointer left alone", s, 0);
  s = 0; area.x = 10;
  expect(xenos_pointer_take_out(&s, &o, 0, inside, save, &area, &theScreen) == 0 && s == 0, "an area just beside it left alone", s, 0);
  expect(screen[0] == 0x5a5a5a5au, "nothing written by the refusals", (long)screen[0], 0);
  fault = 0;
  run(steps);
  printf("test-pointer-guard: %u steps, %u take-outs, %u checks, %u failures\n", (unsigned)steps, takeOuts, checks, failures);
  if (failures) { printf("test-pointer-guard: FAIL\n"); return 1; }
  for (f = 1; f <= 3; f++) {
    fault = (int)f;
    if (run(steps / 4) > 0) caught++;
    else printf("test-pointer-guard: planted fault %u NOT caught\n", f);
  }
  fault = 0;
  printf("test-pointer-guard: planted faults caught %u of 3\n", caught);
  printf("test-pointer-guard: %s\n", caught == 3 ? "PASS" : "FAIL");
  return caught == 3 ? 0 : 1;
}
