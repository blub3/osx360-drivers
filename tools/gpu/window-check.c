/*
 * window-check.c
 * Does the picture on the screen keep changing? Opens one small window, paints it magenta, then green, and closes it,
 * with a copy of the screen before, with each colour and after it (GPU driver plan step 4.4, s3 and s4). Read-only
 * besides its own window, 112 x 72, without a shadow, at (240, 180), or at (240, 380) if the mouse pointer is near.
 *   window-check    AS EXPECTED: the window's inside became one colour, then another, then the old picture again, and
 *                   nothing else changed except in the menu bar (clock) at the top
 * Do not move the mouse or touch the keyboard meanwhile (about 4 s); the screen saver must be off.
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

int main(int argc, char **argv) {
  CGDirectDisplayID display = CGMainDisplayID();
  Rect bounds;
  Point mouse, mouseAfter;
  WindowRef window = NULL;
  uint32_t *before, *first, *second, *after;
  Screen s;
  OSStatus error;
  int bad;
  (void)argv;
  if (argc != 1)
    return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(20);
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
  SetRect(&bounds, (short)kLeft, (short)kTop, (short)(kLeft + kWidth), (short)(kTop + kHeight));
  before = copyScreen(&s);
  error = CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window);
  if (error || window == NULL) {
    printf("ERROR CreateNewWindow %d\n", (int)error);
    return 2;
  }
  ShowWindow(window);
  paint(window, 0xffff, 0, 0xffff);
  first = copyScreen(&s);
  paint(window, 0, 0xffff, 0);
  second = copyScreen(&s);
  DisposeWindow(window);
  RunCurrentEventLoop(1.0);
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
