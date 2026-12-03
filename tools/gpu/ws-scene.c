/*
 * ws-scene.c
 * GPU plan step 4.3, G3 "GPU alone" (g3a to g3d): one window with a known picture (fields of colour and a line of text) moved
 * to four places one after another, then closed. After each step, and once more after closing, the window's frame and 24
 * pixels around it (its shadow) are copied from the screen (CGDisplayBaseAddress, read only) into OUTDIR/stepN. Run once with
 * WindowServer's GL off (g3a, the reference) and once with it on; ws-scene.py compares the two.
 *   ws-scene [--small|--tiny] OUTDIR           --tiny may take a display-log path after OUTDIR
 *   ws-scene --tiny-background               capture the tiny scene's background to stdout without opening a window
 *   ws-scene --selftest
 * --small uses nearby window positions and paced repaints for the 32,768-pixel g3b limit.
 * --tiny uses a borderless, shadowless window for the 4,400-pixel g3d limit.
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
#include <sys/stat.h>
#include <unistd.h>

enum { WINW = 240, WINH = 160, SMALL_W = 112, SMALL_H = 72, MARGIN = 24, TITLE = 22, MENU = 22, STEPS = 4,
       REPAINTS = 24, PIXEL_CAP = 32768, TINY_W = 48, TINY_H = 40, TINY_CAP = 4400 };
/* below the Finder window that opens by itself after every GUI restart (up to about y 470, g3a's first try) and above the Dock */
static const long places[STEPS][2] = {{300, 540}, {700, 600}, {1100, 540}, {1400, 620}};
static const long smallPlaces[STEPS][2] = {{300, 540}, {328, 540}, {328, 560}, {300, 560}};
static const long tinyPlaces[STEPS][2] = {{300, 540}, {308, 540}, {308, 548}, {300, 548}};
static const uint8_t *base;
static size_t rowBytes, sw, sh;

static uint32_t screenAt(size_t x, size_t y) { return *(const volatile uint32_t *)(base + y * rowBytes + x * 4); }

static void paint(WindowRef window, int phase, int textHeight) {
  static const RGBColor fields[4] = {{0xffff, 0, 0}, {0, 0xffff, 0}, {0, 0, 0xffff}, {0x8000, 0x8000, 0x8000}};
  static const RGBColor black = {0, 0, 0};
  static const unsigned char text[] = {15, 'o', 's', 'x', '3', '6', '0', ' ', 'w', 's', '-', 's', 'c', 'e', 'n', 'e'};   /* a Pascal string */
  Rect all, r;
  int i;
  SetPortWindowPort(window);
  GetWindowPortBounds(window, &all);
  const int fieldWidth = (all.right - all.left) / 4;
  for (i = 0; i < 4; i++) {
    SetRect(&r, (short)(all.left + i * fieldWidth), all.top, (short)(all.left + (i + 1) * fieldWidth), (short)(all.bottom - textHeight));
    RGBForeColor(&fields[(i + phase) % 4]);
    PaintRect(&r);
  }
  if (textHeight) {
    SetRect(&r, all.left, (short)(all.bottom - textHeight), all.right, all.bottom);
    EraseRect(&r);
    RGBForeColor(&black);
    MoveTo((short)(all.left + 8), (short)(all.bottom - 10));
    DrawString(text);
  }
  QDFlushPortBuffer(GetWindowPort(window), NULL);
}

/* The copy of one step; the inside is given in screen coordinates. */
static int writePixels(FILE *f, const Rect *frame, const Rect *inside) {
  long x0 = frame->left - MARGIN, y0 = frame->top - MARGIN, x1 = frame->right + MARGIN, y1 = frame->bottom + MARGIN, x, y;
  if (x0 < 0) x0 = 0;
  if (y0 < MENU) y0 = MENU;
  if (x1 > (long)sw) x1 = (long)sw;
  if (y1 > (long)sh) y1 = (long)sh;
  if (x1 <= x0 || y1 <= y0) return 0;
  fprintf(f, "%ld %ld %ld %ld %d %d %d %d\n", x0, y0, x1 - x0, y1 - y0, inside->left, inside->top, inside->right - inside->left, inside->bottom - inside->top);
  for (y = y0; y < y1; y++)
    for (x = x0; x < x1; x++) {
      const uint32_t w = screenAt((size_t)x, (size_t)y);
      const uint8_t b[4] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w};
      fwrite(b, 1, 4, f);
    }
  return !ferror(f);
}

static int copy(const char *dir, int step, const Rect *frame, const Rect *inside) {
  char path[512];
  int ok;
  FILE *f;
  snprintf(path, sizeof path, "%s/step%d", dir, step);
  f = fopen(path, "wb");
  if (!f) return 0;
  ok = writePixels(f, frame, inside);
  return fclose(f) == 0 && ok;
}

static int tinyBackground(void) {
  Rect area, frame, noWindow;
  int i;
  SetRect(&noWindow, 0, 0, 0, 0);
  for (i = 0; i < STEPS; i++) {
    const long x = tinyPlaces[i][0], y = tinyPlaces[i][1];
    /* A plain Carbon window has a one-pixel frame around its content. */
    SetRect(&frame, (short)(x - 1), (short)(y - 1), (short)(x + TINY_W + 1), (short)(y + TINY_H + 1));
    if (i == 0) area = frame;
    else UnionRect(&area, &frame, &area);
  }
  return writePixels(stdout, &area, &noWindow) && fflush(stdout) == 0 ? 0 : 2;
}

/* 1 if the window's four fields are seen where they must be (nothing over the window). */
static int visible(const Rect *inside, int phase, int textHeight) {
  static const uint32_t want[4] = {0xff0000, 0x00ff00, 0x0000ff, 0x808080};
  int i;
  long x, y;
  const int fieldWidth = (inside->right - inside->left) / 4;
  if (inside->left < 0 || inside->top < 0 || inside->right > (long)sw || inside->bottom > (long)sh) return 0;
  for (i = 0; i < 4; i++)
    for (y = inside->top + 4; y < inside->bottom - textHeight - 4; y += 7)
      for (x = inside->left + i * fieldWidth + 4; x < inside->left + (i + 1) * fieldWidth - 4; x += 5)
        if ((screenAt((size_t)x, (size_t)y) & 0xffffff) != want[(i + phase) % 4]) return 0;
  return 1;
}

static long moveBounds(const long (*positions)[2], int width, int height, int margin) {
  long largest = 0;
  int i;
  for (i = 0; i < STEPS; i++) {
    const int previous = i ? i - 1 : 0;
    const long w = width + 2 * margin + labs(positions[i][0] - positions[previous][0]);
    const long h = height + 2 * margin + labs(positions[i][1] - positions[previous][1]);
    if (w * h > largest) largest = w * h;
  }
  return largest;
}

static int selftest(void) {
  const long largest = moveBounds(smallPlaces, SMALL_W, SMALL_H + TITLE, MARGIN);
  /* The borderless window has no shadow. Allow four pixels per edge for the damage rectangle. */
  const long tiny = moveBounds(tinyPlaces, TINY_W, TINY_H, 4);
  const int ok = largest <= PIXEL_CAP && tiny <= TINY_CAP && REPAINTS >= 20 && REPAINTS % 2 == 0;
  printf("ws-scene selftest %s: largest move bounds %ld pixels (cap %d), %d repaints\n", ok ? "PASS" : "FAIL", largest, PIXEL_CAP, REPAINTS);
  printf("ws-scene tiny: largest move bounds with margin %ld pixels (cap %d)\n", tiny, TINY_CAP);
  return !ok;
}

static int markDisplayLog(const char *log, int step) {
  struct stat info;
  if (!log) return 1;
  if (stat(log, &info) != 0) { perror(log); return 0; }
  printf("display log after step %d: %lld bytes\n", step, (long long)info.st_size);
  return 1;
}

int main(int argc, char **argv) {
  CGDirectDisplayID display;
  WindowRef window = NULL;
  Rect bounds, frame, inside;
  Point mouse;
  int step;
  if (argc == 2 && !strcmp(argv[1], "--selftest")) return selftest();
  const int small = argc == 3 && !strcmp(argv[1], "--small");
  const int live = (argc == 3 || argc == 4) && !strcmp(argv[1], "--live-scanout");
  const int tiny = live || ((argc == 3 || argc == 4) && !strcmp(argv[1], "--tiny"));
  const int background = argc == 2 && !strcmp(argv[1], "--tiny-background");
  if (!small && !tiny && (argc != 2 || (argv[1][0] == '-' && !background))) {
    printf("usage: ws-scene [--small|--tiny|--live-scanout] OUTDIR [TINY_DISPLAY_LOG]\n"
           "       ws-scene --tiny-background\n");
    return 2;
  }
  const char *directory = argv[small || tiny ? 2 : 1];
  const char *log = argc == 4 ? argv[3] : NULL;
  const long (*positions)[2] = tiny ? tinyPlaces : small ? smallPlaces : places;
  const int width = tiny ? TINY_W : small ? SMALL_W : WINW, height = tiny ? TINY_H : small ? SMALL_H : WINH;
  const int textHeight = tiny ? 0 : 30;
  if (!background) setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(120);
  display = CGMainDisplayID();
  base = (const uint8_t *)CGDisplayBaseAddress(display);
  rowBytes = CGDisplayBytesPerRow(display);
  sw = CGDisplayPixelsWide(display);
  sh = CGDisplayPixelsHigh(display);
  if (base == NULL || CGDisplayBitsPerPixel(display) != 32) { fprintf(stderr, "ERROR no 32 bit display\n"); return 2; }
  if (background) return tinyBackground();
  GetGlobalMouse(&mouse);
  for (step = 0; step < STEPS; step++)
    if (mouse.h >= positions[step][0] - 80 && mouse.h < positions[step][0] + width + 80 && mouse.v >= positions[step][1] - 100 && mouse.v < positions[step][1] + height + 80) {
      printf("NOT STARTED: the pointer at (%d, %d) is in the way\n", mouse.h, mouse.v);
      return 3;
    }
  if (!markDisplayLog(log, -1)) return 2;     /* just before the first window event */
  SetRect(&bounds, (short)positions[0][0], (short)positions[0][1], (short)(positions[0][0] + width), (short)(positions[0][1] + height));
  if (CreateNewWindow(tiny ? kPlainWindowClass : kDocumentWindowClass, tiny ? kWindowNoShadowAttribute : kWindowStandardDocumentAttributes,
                      &bounds, &window) || window == NULL) { printf("ERROR window\n"); return 2; }
  if (!tiny) SetWindowTitleWithCFString(window, CFSTR("ws-scene"));
  ShowWindow(window);
  SelectWindow(window);
  for (step = 0; step < STEPS; step++) {
    if (step) MoveWindow(window, (short)positions[step][0], (short)positions[step][1], false);
    paint(window, 0, textHeight);
    RunCurrentEventLoop(live && step == 0 ? 4.0 : 1.5);
    GetWindowBounds(window, kWindowStructureRgn, &frame);
    GetWindowBounds(window, kWindowContentRgn, &inside);
    if (tiny && (frame.left != inside.left - 1 || frame.top != inside.top - 1 ||
                 frame.right != inside.right + 1 || frame.bottom != inside.bottom + 1)) {
      fprintf(stderr, "ERROR unexpected tiny window frame\n"); DisposeWindow(window); return 2;
    }
    if (!visible(&inside, 0, textHeight)) {
      printf("NOT STARTED: the window is not all visible at step %d\n", step);
      DisposeWindow(window);
      return 3;
    }
    if (!copy(directory, step, &frame, &inside) || !markDisplayLog(log, step)) {
      printf("ERROR copy %d\n", step); DisposeWindow(window); return 2;
    }
    printf("step %d: frame (%d, %d) %d x %d, inside (%d, %d) %d x %d\n", step, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
           inside.left, inside.top, inside.right - inside.left, inside.bottom - inside.top);
  }
  if (small) {
    int i;
    for (i = 1; i <= REPAINTS; i++) {
      paint(window, i % 2, textHeight);
      RunCurrentEventLoop(0.30);
      if (!visible(&inside, i % 2, textHeight)) {
        printf("ERROR repaint %d did not reach the screen\n", i);
        DisposeWindow(window);
        return 2;
      }
    }
    printf("%d repaints visible at the last position\n", REPAINTS);
  }
  DisposeWindow(window);
  RunCurrentEventLoop(1.5);
  inside.left = inside.top = inside.right = inside.bottom = 0;      /* closed: no inside */
  if (!copy(directory, STEPS, &frame, &inside) || !markDisplayLog(log, STEPS)) { printf("ERROR copy %d\n", STEPS); return 2; }
  printf("step %d: closed, the last place copied again\nDONE\n", STEPS);
  return 0;
}
