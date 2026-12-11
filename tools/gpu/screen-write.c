/*
 * screen-write.c
 * May a program write the screen through CGDisplayBaseAddress, and is the mapping cached? (GPU plan step 4.3, g2a.) Opens
 * window-check's small window, paints it magenta, writes 4 x 4 pixels inside it, looks at them (at once, after half a
 * second, and with the whole screen copied before and after), puts them back. Nothing else is written.
 *   screen-write
 * Do not move the mouse or touch the keyboard meanwhile (about 4 s); the screen saver must be off.
 */
#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include "window-check.h"

static uint32_t *copyScreen(const Screen *s) {
  uint32_t *to = (uint32_t *)malloc(s->width * s->height * 4);
  size_t y, x;
  if (to == NULL) exit(2);
  for (y = 0; y < s->height; y++) {
    const volatile uint32_t *row = (const volatile uint32_t *)(s->base + y * s->rowBytes);
    for (x = 0; x < s->width; x++) to[y * s->width + x] = row[x];
  }
  return to;
}

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec * 1e-6;
}

int main(void) {
  CGDirectDisplayID display = CGMainDisplayID();
  Rect bounds;
  Point mouse, mouseAfter;
  WindowRef window = NULL;
  RGBColor color;
  Rect all;
  Screen s;
  uint32_t *before, *during, *after, old[16];
  unsigned long n[4], m[4];
  unsigned x, y, wrong = 0, later = 0, back = 0, i;
  volatile uint32_t *pixel;
  volatile uint32_t sum = 0;
  double t0, t1;
  long px, py;
  int bad;
  setvbuf(stdout, NULL, _IOLBF, 0);
  alarm(20);
  s.base = (const uint8_t *)CGDisplayBaseAddress(display);
  s.rowBytes = CGDisplayBytesPerRow(display);
  s.width = CGDisplayPixelsWide(display);
  s.height = CGDisplayPixelsHigh(display);
  if (s.base == NULL || CGDisplayBitsPerPixel(display) != 32 || s.width < 640 || s.height < 480) {
    printf("ERROR no 32 bit display\n");
    return 2;
  }
  printf("screen %lu x %lu, %lu bytes per row, mapped at %p\n", (unsigned long)s.width, (unsigned long)s.height, (unsigned long)s.rowBytes, s.base);
  GetGlobalMouse(&mouse);
  choose(mouse.h, mouse.v);
  printf("mouse at (%d, %d), window at (%ld, %ld)\n", mouse.h, mouse.v, kLeft, kTop);
  SetRect(&bounds, (short)kLeft, (short)kTop, (short)(kLeft + kWidth), (short)(kTop + kHeight));
  if (CreateNewWindow(kPlainWindowClass, kWindowNoShadowAttribute, &bounds, &window) || window == NULL) return 2;
  ShowWindow(window);
  color.red = 0xffff; color.green = 0; color.blue = 0xffff;
  SetPortWindowPort(window);
  GetWindowPortBounds(window, &all);
  RGBForeColor(&color);
  PaintRect(&all);
  QDFlushPortBuffer(GetWindowPort(window), NULL);
  RunCurrentEventLoop(0.7);
  before = copyScreen(&s);
  t0 = now();
  for (i = 0; i < 200; i++)
    for (x = 0; x < 64; x++) sum += ((const volatile uint32_t *)(s.base + (size_t)(kTop + 20) * s.rowBytes))[kLeft + x];
  t1 = now();
  printf("reading: %.1f MB/s\n", 200.0 * 64 * 4 / (t1 - t0) / 1e6);
  px = kLeft + 50;
  py = kTop + 30;
  for (y = 0; y < 4; y++)
    for (x = 0; x < 4; x++) {
      pixel = (volatile uint32_t *)(uintptr_t)(s.base + (size_t)(py + y) * s.rowBytes) + px + x;
      old[y * 4 + x] = *pixel;
      *pixel = 0x0012ab34u + (y * 4 + x);
      wrong += *pixel != 0x0012ab34u + (y * 4 + x);
    }
  RunCurrentEventLoop(0.5);
  during = copyScreen(&s);
  for (y = 0; y < 4; y++)
    for (x = 0; x < 4; x++) later += during[(size_t)(py + y) * s.width + px + x] != 0x0012ab34u + (y * 4 + x);
  for (y = 0; y < 4; y++)
    for (x = 0; x < 4; x++) *((volatile uint32_t *)(uintptr_t)(s.base + (size_t)(py + y) * s.rowBytes) + px + x) = old[y * 4 + x];
  RunCurrentEventLoop(0.3);
  after = copyScreen(&s);
  for (y = 0; y < 4; y++)
    for (x = 0; x < 4; x++) back += after[(size_t)(py + y) * s.width + px + x] != old[y * 4 + x];
  count(&s, before, during, n);
  count(&s, before, after, m);
  DisposeWindow(window);
  RunCurrentEventLoop(0.5);
  GetGlobalMouse(&mouseAfter);
  printf("pixels written: 16, wrong at once %u, wrong after half a second %u, not back %u\n", wrong, later, back);
  printf("while written, changed pixels: menu bar %lu, outside %lu, frame %lu, inside %lu; after writing back: %lu, %lu, %lu, %lu\n", n[0], n[1], n[2], n[3], m[0], m[1], m[2], m[3]);
  bad = wrong || later || back || n[1] || n[2] || n[3] != 16 || m[1] || m[2] || m[3];
  if (mouseAfter.h != mouse.h || mouseAfter.v != mouse.v) { printf("the mouse was moved\n"); bad = 1; }
  printf("%s\n", bad ? "NOT AS EXPECTED" : "AS EXPECTED");
  return bad;
}
