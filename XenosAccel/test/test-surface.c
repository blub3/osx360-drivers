/* Tests what XenosAccel's surface client accepts (src/xenos_surface_check.h). Runs anywhere; the buffers are
 * malloced to their exact size, so that a sanitizer or a guarded malloc sees a read beyond the end. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/xenos_surface_check.h"

static unsigned checks, failures;

static void expect(int got, int want, const char *what, long a, long b) {
  checks++;
  if (got != want) {
    failures++;
    if (failures <= 20) printf("FAIL %s (%ld, %ld): %d, expected %d\n", what, a, b, got, want);
  }
}

static void put16(unsigned char *p, int v) { p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; }
static void put32(unsigned char *p, unsigned v) {
  p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}

/* A good region with the given number of rectangles, in exactly `bytes` bytes. */
static unsigned char *region(unsigned rects, int x, int y, int w, int h, unsigned bytes) {
  unsigned char *full = calloc(1, 12 + rects * 8 + 8), *exact = malloc(bytes ? bytes : 1);
  unsigned i;
  put32(full, rects);
  put16(full + 4, x); put16(full + 6, y); put16(full + 8, w); put16(full + 10, h);
  for (i = 0; i < rects; i++) {
    put16(full + 12 + i * 8, (int)i - 3); put16(full + 14 + i * 8, (int)i);
    put16(full + 16 + i * 8, 5); put16(full + 18 + i * 8, 7);
  }
  memset(exact, 0, bytes);
  memcpy(exact, full, bytes < 12 + rects * 8 ? bytes : 12 + rects * 8);
  free(full);
  return exact;
}

/* The verdict; a refused region must not touch the shape. */
static int check(unsigned options, unsigned index, unsigned char *r, unsigned length, XenosSurfaceShape *s) {
  XenosSurfaceShape mine, marker;
  int verdict;
  memset(&marker, 0xa5, sizeof marker);
  mine = marker;
  verdict = xenosSurfaceCheckShape(options, index, r, length, &mine);
  checks++;
  if ((memcmp(&mine, &marker, sizeof mine) == 0) != (verdict != kXenosSurfaceGood)) {
    failures++;
    printf("FAIL shape written or not, verdict %d\n", verdict);
  }
  if (verdict == kXenosSurfaceGood) *s = mine;
  return verdict;
}

int main(void) {
  /* WindowServer's empty shape, copied from CoreGraphics' data: one rectangle 0 x 0, bounds 1 x 1 */
  static const unsigned char empty[20] = {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1};
  XenosSurfaceShape shape, marker;
  unsigned char *r;
  unsigned i, rects;

  for (i = 0; i < 600; i++)
    expect(xenosSurfaceCheckID(i, 0x24), i >= 1 && i <= 256 ? kXenosSurfaceGood : kXenosSurfaceBadID, "ID", i, 0x24);
  expect(xenosSurfaceCheckID(0x584e0001, 0x24), kXenosSurfaceBadID, "ChatGPT's test ID", 0, 0);
  expect(xenosSurfaceCheckID(0xffffffffu, 0x24), kXenosSurfaceBadID, "ID -1", 0, 0);
  expect(xenosSurfaceCheckID(0x80000001u, 0x24), kXenosSurfaceBadID, "ID, high bit", 0, 0);
  for (i = 0; i < 0x10000; i++)
    expect(xenosSurfaceCheckID(1, i), i == 0x24 ? kXenosSurfaceGood : kXenosSurfaceBadMode, "mode", 1, i);
  expect(xenosSurfaceCheckID(1, 0x80000024u), kXenosSurfaceBadMode, "mode, high bit", 1, 0);

  memset(&marker, 0x5a, sizeof marker);
  shape = marker;
  expect(xenosSurfaceCheckShape(1, 0, empty, 20, &shape), kXenosSurfaceGood, "empty shape", 0, 0);
  expect(shape.rects == 1 && shape.options == 1 && shape.x == 0 && shape.y == 0 && shape.w == 1 && shape.h == 1, 1,
         "empty shape, values", 0, 0);

  /* values, negative origins included */
  r = region(2, -20, -30000, 1920, 32767, 28);
  shape = marker;
  expect(check(0x0d, 0, r, 28, &shape), kXenosSurfaceGood, "values", 0, 0);
  expect(shape.rects == 2 && shape.options == 0x0d && shape.x == -20 && shape.y == -30000 && shape.w == 1920 &&
         shape.h == 32767, 1, "values, contents", 0, 0);
  free(r);

  /* every count against its own length, and lengths around it */
  for (rects = 0; rects <= 515; rects++) {
    const unsigned good = 12 + rects * 8;
    unsigned length;
    for (length = good - 8; length != good + 9; length++) {
      int want = length < 12 || (length - 12) % 8 ? kXenosSurfaceBadLength
               : length != good || rects > 510 ? kXenosSurfaceBadCount : kXenosSurfaceGood;
      if (length > 100000) continue;
      r = region(rects, 0, 0, 10, 10, length);
      shape = marker;
      expect(check(5, 0, r, length, &shape), want, "count and length", rects, length);
      expect(memcmp(&shape, &marker, sizeof shape) == 0, want != kXenosSurfaceGood, "shape written", rects, length);
      free(r);
    }
  }
  for (i = 0; i < 12; i++) {            /* too short for the fixed part */
    r = region(0, 0, 0, 10, 10, i);
    expect(check(5, 0, r, i, &shape), kXenosSurfaceBadLength, "short", i, 0);
    free(r);
  }
  expect(check(5, 0, NULL, 12, &shape), kXenosSurfaceBadLength, "no region", 0, 0);
  /* counts whose length overflows 32 bits */
  {
    static const unsigned counts[] = {0x20000000u, 0x20000001u, 0x1fffffffu, 0x80000000u, 0xffffffffu, 0x40000000u, 511};
    for (i = 0; i < sizeof counts / sizeof *counts; i++) {
      unsigned length;
      for (length = 12; length <= 28; length += 8) {
        r = region(0, 0, 0, 10, 10, length);
        put32(r, counts[i]);
        expect(check(5, 0, r, length, &shape), kXenosSurfaceBadCount, "overflowing count", (long)counts[i], length);
        free(r);
      }
    }
  }

  /* each sent value wrong in turn; the rest good */
  for (i = 0; i < 40; i++) {
    r = region(1, 0, 0, 10, 10, 20);
    expect(check(5, i, r, 20, &shape), i == 0 ? kXenosSurfaceGood : kXenosSurfaceBadIndex, "index", i, 0);
    free(r);
  }
  r = region(1, 0, 0, 10, 10, 20);
  expect(check(5, 0xffffffffu, r, 20, &shape), kXenosSurfaceBadIndex, "index -1", 0, 0);
  for (i = 0; i < 32; i++)
    expect(check(1u << i, 0, r, 20, &shape), i < 8 ? kXenosSurfaceGood : kXenosSurfaceBadOptions, "option bit", i, 0);
  expect(check(0, 0, r, 20, &shape), kXenosSurfaceGood, "no options", 0, 0);
  free(r);
  {
    static const int sizes[] = {-32768, -1, 0, 1, 2, 32767};
    unsigned a, b, at;
    for (a = 0; a < 6; a++)
      for (b = 0; b < 6; b++) {
        r = region(1, 3, 4, sizes[a], sizes[b], 20);
        expect(check(5, 0, r, 20, &shape), sizes[a] >= 1 && sizes[b] >= 1 ? kXenosSurfaceGood : kXenosSurfaceBadBounds,
               "bounds", sizes[a], sizes[b]);
        free(r);
        for (at = 0; at < 3; at++) {    /* first, middle and last rectangle */
          r = region(3, 0, 0, 10, 10, 36);
          put16(r + 12 + at * 8 + 4, sizes[a]); put16(r + 12 + at * 8 + 6, sizes[b]);
          expect(check(5, 0, r, 36, &shape), sizes[a] >= 0 && sizes[b] >= 0 ? kXenosSurfaceGood : kXenosSurfaceBadRect,
                 "rectangle", sizes[a], sizes[b]);
          free(r);
        }
      }
  }
  /* the last rectangle of the largest region */
  r = region(510, 0, 0, 10, 10, 4092);
  expect(check(5, 0, r, 4092, &shape), kXenosSurfaceGood, "510 rectangles", 0, 0);
  put16(r + 4092 - 2, -1);
  expect(check(5, 0, r, 4092, &shape), kXenosSurfaceBadRect, "510 rectangles, last one bad", 0, 0);
  free(r);

  /* The answer of the query client: exactly the bytes it may use, nothing when it does not fit, for every count. */
  for (rects = 0; rects <= 511; rects = rects < 6 ? rects + 1 : rects < 500 ? rects + 37 : rects + 1) {
    const unsigned bytes = 12 + rects * 8, need = 28 + rects * 8;
    XenosSurfaceShape described;
    unsigned char *exact, *out;
    if (rects > 510) continue;
    r = region(rects, -7, 8, 90, 70, bytes);
    memset(&described, 0, sizeof described);
    described.rects = rects; described.options = 13; described.x = -7; described.y = 8; described.w = 90; described.h = 70;
    for (i = 0; i < 2; i++) {
      const unsigned size = i ? need : need - 1;
      exact = malloc(size ? size : 1);
      out = exact;
      memset(out, 0xa5, size);
      expect((int)xenosSurfaceDescribe(7, &described, r, bytes, out, size), rects >= 1 && rects <= 508 && i ? (int)need : 0, "describe", (long)rects, (long)size);
      if (rects >= 1 && rects <= 508 && i) {
        expect(out[3] == 7 && out[7] == 13 && out[10] == (unsigned char)(rects >> 8) && out[11] == (unsigned char)rects && out[12] == 0xff && out[15] == 0xf9 && out[19] == 8 && out[23] == 90 && out[27] == 70, 1, "header", (long)rects, 0);
        expect(memcmp(out + 28, r + 12, rects * 8) == 0, 1, "rectangles", (long)rects, 0);
      } else if (size) {
        unsigned k, changed = 0;
        for (k = 0; k < size; k++) changed += out[k] != 0xa5;
        expect((int)changed, 0, "a refused answer is written", (long)rects, (long)size);
      }
      free(exact);
    }
    expect((int)xenosSurfaceDescribe(7, &described, r, bytes + 8, (unsigned char *)&marker, 0), 0, "region length", (long)rects, 0);
    expect(xenosSurfaceIsFull(r), rects >= 1, "full", (long)rects, 0);
    if (rects >= 1) {
      static const int where[2] = {4, 6};
      for (i = 0; i < 2 * rects && i < 20; i++) {            /* one empty rectangle is enough */
        put16(r + 12 + (i / 2) * 8 + where[i & 1], 0);
        expect(xenosSurfaceIsFull(r), 0, "one empty rectangle", (long)rects, (long)i);
        put16(r + 12 + (i / 2) * 8 + where[i & 1], 5);
      }
      put16(r + 12 + (rects - 1) * 8 + 4, 0x8000);           /* negative */
      expect(xenosSurfaceIsFull(r), 0, "a negative width", (long)rects, 0);
    }
    free(r);
  }
  expect(xenosSurfaceIsFull(empty), 0, "WindowServer's empty shape", 0, 0);
  printf("%s test-surface: %u checks, %u failures\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
