/*
 * ws-scene.c
 * GPU plan step 4.3, G3 "GPU alone" (g3a to g3d): one window with a known picture (fields of colour and a line of text) moved
 * to four places one after another, then closed. After each step, and once more after closing, the window's frame and 24
 * pixels around it (its shadow) are copied from the screen (CGDisplayBaseAddress, read only) into OUTDIR/stepN. Run once with
 * WindowServer's GL off (g3a, the reference) and once with it on; ws-scene.py compares the two.
 *   ws-scene OUTDIR
 * File stepN: one line "x y w h ix iy iw ih" (the copied rectangle on the screen, then the window's inside), then w * h
 * pixels as 32-bit words, big endian, rows from the top. The menu bar (the top 22 rows) is never copied.
 * Keep the pointer away from the middle of the screen and hands off the keyboard; the screen saver must be off.
 * Exit: 0 copied, 2 usage or not possible, 3 not started: the pointer in the way or the window not all visible.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { WINW = 240, WINH = 160, MARGIN = 24, MENU = 22, STEPS = 4 };
/* below the Finder window that opens by itself after every GUI restart (up to about y 470, g3a's first try) and above the Dock */
static const long places[STEPS][2] = {{300, 540}, {700, 600}, {1100, 540}, {1400, 620}};
static const uint8_t *base;
static size_t rowBytes, sw, sh;

static uint32_t screenAt(size_t x, size_t y) { return *(const volatile uint32_t *)(base + y * rowBytes + x * 4); }

static void paint(WindowRef window) {
  static const RGBColor fields[4] = {{0xffff, 0, 0}, {0, 0xffff, 0}, {0, 0, 0xffff}, {0x8000, 0x8000, 0x8000}};
  static const RGBColor black = {0, 0, 0};
  static const unsigned char text[] = {15, 'o', 's', 'x', '3', '6', '0', ' ', 'w', 's', '-', 's', 'c', 'e', 'n', 'e'};   /* a Pascal string */
  Rect all, r;
  int i;
  SetPortWindowPort(window);
  GetWindowPortBounds(window, &all);
  for (i = 0; i < 4; i++) {
    SetRect(&r, (short)(all.left + i * (WINW / 4)), all.top, (short)(all.left + (i + 1) * (WINW / 4)), (short)(all.bottom - 30));
    RGBForeColor(&fields[i]);
    PaintRect(&r);
  }
  SetRect(&r, all.left, (short)(all.bottom - 30), all.right, all.bottom);
  EraseRect(&r);
  RGBForeColor(&black);
  MoveTo((short)(all.left + 8), (short)(all.bottom - 10));
  DrawString(text);
  QDFlushPortBuffer(GetWindowPort(window), NULL);
}

/* The copy of one step; the inside is given in screen coordinates. */
static int copy(const char *dir, int step, const Rect *frame, const Rect *inside) {
  char path[512];
  FILE *f;
  long x0 = frame->left - MARGIN, y0 = frame->top - MARGIN, x1 = frame->right + MARGIN, y1 = frame->bottom + MARGIN, x, y;
  if (x0 < 0) x0 = 0;
  if (y0 < MENU) y0 = MENU;
  if (x1 > (long)sw) x1 = (long)sw;
  if (y1 > (long)sh) y1 = (long)sh;
  snprintf(path, sizeof path, "%s/step%d", dir, step);
  f = fopen(path, "wb");
  if (!f) return 0;
  fprintf(f, "%ld %ld %ld %ld %d %d %d %d\n", x0, y0, x1 - x0, y1 - y0, inside->left, inside->top, inside->right - inside->left, inside->bottom - inside->top);
  for (y = y0; y < y1; y++)
    for (x = x0; x < x1; x++) {
      const uint32_t w = screenAt((size_t)x, (size_t)y);
      const uint8_t b[4] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w};
      fwrite(b, 1, 4, f);
    }
  return fclose(f) == 0;
}

/* 1 if the window's four fields are seen where they must be (nothing over the window). */
static int visible(const Rect *inside) {
  static const uint32_t want[4] = {0xff0000, 0x00ff00, 0x0000ff, 0x808080};
  int i;
  long x, y;
  for (i = 0; i < 4; i++)
    for (y = inside->top + 4; y < inside->bottom - 34; y += 7)
      for (x = inside->left + i * (WINW / 4) + 4; x < inside->left + (i + 1) * (WINW / 4) - 4; x += 5)
        if ((screenAt((size_t)x, (size_t)y) & 0xffffff) != want[i]) return 0;
  return 1;
}

int main(int argc, char **argv) {
  const CGDirectDisplayID display = CGMainDisplayID();
  WindowRef window = NULL;
  Rect bounds, frame, inside;
  Point mouse;
  int step;
  if (argc != 2) { printf("usage: ws-scene OUTDIR\n"); return 2; }
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  base = (const uint8_t *)CGDisplayBaseAddress(display);
  rowBytes = CGDisplayBytesPerRow(display);
  sw = CGDisplayPixelsWide(display);
  sh = CGDisplayPixelsHigh(display);
  if (base == NULL || CGDisplayBitsPerPixel(display) != 32) { printf("ERROR no 32 bit display\n"); return 2; }
  GetGlobalMouse(&mouse);
  for (step = 0; step < STEPS; step++)
    if (mouse.h >= places[step][0] - 80 && mouse.h < places[step][0] + WINW + 80 && mouse.v >= places[step][1] - 100 && mouse.v < places[step][1] + WINH + 80) {
      printf("NOT STARTED: the pointer at (%d, %d) is in the way\n", mouse.h, mouse.v);
      return 3;
    }
  SetRect(&bounds, (short)places[0][0], (short)places[0][1], (short)(places[0][0] + WINW), (short)(places[0][1] + WINH));
  if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) || window == NULL) { printf("ERROR window\n"); return 2; }
  SetWindowTitleWithCFString(window, CFSTR("ws-scene"));
  ShowWindow(window);
  SelectWindow(window);
  for (step = 0; step < STEPS; step++) {
    if (step) MoveWindow(window, (short)places[step][0], (short)places[step][1], false);
    paint(window);
    RunCurrentEventLoop(1.5);
    GetWindowBounds(window, kWindowStructureRgn, &frame);
    GetWindowBounds(window, kWindowContentRgn, &inside);
    if (!visible(&inside)) {
      printf("NOT STARTED: the window is not all visible at step %d\n", step);
      DisposeWindow(window);
      return 3;
    }
    if (!copy(argv[1], step, &frame, &inside)) { printf("ERROR copy %d\n", step); DisposeWindow(window); return 2; }
    printf("step %d: frame (%d, %d) %d x %d, inside (%d, %d) %d x %d\n", step, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
           inside.left, inside.top, inside.right - inside.left, inside.bottom - inside.top);
  }
  DisposeWindow(window);
  RunCurrentEventLoop(1.5);
  inside.left = inside.top = inside.right = inside.bottom = 0;      /* closed: no inside */
  if (!copy(argv[1], STEPS, &frame, &inside)) { printf("ERROR copy %d\n", STEPS); return 2; }
  printf("step %d: closed, the last place copied again\nDONE\n", STEPS);
  return 0;
}
