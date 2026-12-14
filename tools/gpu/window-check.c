/*
 * window-check.c
 * Does the picture on the screen keep changing? Opens one small window, paints it magenta, then green, and closes it,
 * with a copy of the screen before, with each colour and after it (GPU driver plan step 4.4, s3 and s4). Read-only
 * besides its own window, 112 x 72, without a shadow, at (240, 180), or at (240, 380) if the mouse pointer is near.
 *   window-check    AS EXPECTED: the window's inside became one colour, then another, then the old picture again, and
 *                   nothing else changed except in the menu bar (clock) at the top
 *   window-check settle
 *                   the same, judged on the picture that is shown when the GLD's lazy direct mode (B-03's next form)
 *                   leaves Tiger's framebuffer stale on purpose: before each copy a band window over every cap
 *                   (1920 x 240 at (0, 700), 460,800 pixels, away from the test window and the Dock) is shown and closed.
 *                   The GLD refuses its update, writes the surface back into the framebuffer and gives the surface up, so
 *                   the kernel shows the framebuffer again and the copy reads what is on the screen (b07-6, 2026-12-04).
 *   window-check settle-wide
 *                   the same with the wide band (1480 x 1058 at (440, 22), 1,565,840 pixels, settle-band.h), for caps
 *                   up to 1,565,839 (decision 22, 2026-12-10). "settle" is unchanged.
 * Do not move the mouse or touch the keyboard meanwhile (about 4 s, about 14 s with settle); the screen saver must be off.
 *
 * Build (G5): gcc -std=c99 -Wall -Wextra -arch ppc -mmacosx-version-min=10.4 -isysroot
 *   /Developer/SDKs/MacOSX10.4u.sdk -framework Carbon -o window-check tools/gpu/window-check.c
 * Exit: 0 as expected, 1 not, 2 usage or no display.
 */

#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "window-check.h"
#include "settle-band.h"

static uint32_t *copyScreen(const Screen *s) {
  uint32_t *to = (uint32_t *)malloc(s->width * s->height * 4);
  size_t y, x;
  if (to == NULL)
    exit(2);
  for (y = 0; y < s->height; y++) {
    const volatile uint32_t *row = (const volatile uint32_t *)(s->base + y * s->rowBytes);
    for (x = 0; x < s->width; x++)
      to[y * s->width + x] = row[x];
  }
  return to;
}

static void paint(WindowRef window, unsigned short red, unsigned short green, unsigned short blue) {
  RGBColor color;
  Rect all;
  color.red = red; color.green = green; color.blue = blue;
  SetPortWindowPort(window);
  GetWindowPortBounds(window, &all);
  RGBForeColor(&color);
  PaintRect(&all);
  QDFlushPortBuffer(GetWindowPort(window), NULL);
  RunCurrentEventLoop(0.7);
}

static int settleMode;   /* 1 the band, 2 the wide band (settle-band.h) */

/* settle: a window too big for the GLD shown and closed, so a stale framebuffer is written back and shown (see above) */
static void settle(void) {
  Rect band;
  WindowRef window = NULL;
  if (!settleMode)
    return;
  if (settleMode == 2)
    SetRect(&band, kWideBandLeft, kWideBandTop, kWideBandRight, kWideBandBottom);
  else
    SetRect(&band, kBandLeft, kBandTop, kBandRight, kBandBottom);
  if (CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &band, &window) || window == NULL) {
    printf("ERROR CreateNewWindow for the band\n");
    exit(2);
  }
  ShowWindow(window);
  paint(window, 0x4000, 0x4000, 0x4000);
  DisposeWindow(window);
  RunCurrentEventLoop(1.5);
}

int main(int argc, char **argv) {
  CGDirectDisplayID display = CGMainDisplayID();
  Rect bounds;
  Point mouse, mouseAfter;
  WindowRef window = NULL;
  uint32_t *before, *first, *second, *after;
  Screen s;
  OSStatus error;
  int bad;
  if (argc == 2 && !strcmp(argv[1], "settle"))
    settleMode = 1;
  else if (argc == 2 && !strcmp(argv[1], "settle-wide"))
    settleMode = 2;
  else if (argc != 1)
    return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(settleMode ? 40 : 20);
  s.base = (const uint8_t *)CGDisplayBaseAddress(display);
  s.rowBytes = CGDisplayBytesPerRow(display);
  s.width = CGDisplayPixelsWide(display);
  s.height = CGDisplayPixelsHigh(display);
  if (s.base == NULL || CGDisplayBitsPerPixel(display) != 32 || s.width < 640 || s.height < 480) {
    printf("ERROR no 32 bit display to read\n");
    return 2;
  }
  printf("screen %lu x %lu, %lu bytes per row\n", (unsigned long)s.width, (unsigned long)s.height,
         (unsigned long)s.rowBytes);
  GetGlobalMouse(&mouse);
  choose(mouse.h, mouse.v);
  printf("mouse at (%d, %d), window at (%ld, %ld)\n", mouse.h, mouse.v, kLeft, kTop);
  if (settleMode == 1)
    printf("settle: a band window (0, %d) 1920 x %d shown and closed before each copy\n", kBandTop, kBandBottom - kBandTop);
  else if (settleMode == 2)
    printf("settle: a wide band window (%d, %d) %d x %d shown and closed before each copy\n", kWideBandLeft, kWideBandTop,
           kWideBandRight - kWideBandLeft, kWideBandBottom - kWideBandTop);
  SetRect(&bounds, (short)kLeft, (short)kTop, (short)(kLeft + kWidth), (short)(kTop + kHeight));
  settle();
  before = copyScreen(&s);
  error = CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window);
  if (error || window == NULL) {
    printf("ERROR CreateNewWindow %d\n", (int)error);
    return 2;
  }
  ShowWindow(window);
  paint(window, 0xffff, 0, 0xffff);
  settle();
  first = copyScreen(&s);
  paint(window, 0, 0xffff, 0);
  settle();
  second = copyScreen(&s);
  DisposeWindow(window);
  RunCurrentEventLoop(1.0);
  settle();
  after = copyScreen(&s);
  bad = judge(&s, before, first, second, after);
  GetGlobalMouse(&mouseAfter);
  if (mouseAfter.h != mouse.h || mouseAfter.v != mouse.v) {
    printf("the mouse was moved, to (%d, %d)\n", mouseAfter.h, mouseAfter.v);
    bad = 1;
  }
  printf("%s\n", bad ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad;
}
