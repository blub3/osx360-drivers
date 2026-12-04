/*
 * test-present: host test of xenos_present.c (GPU plan step 4.3, g2b): the answer's reader against every length, and the copy
 * against a simple reference, with the pictures in memory between two pages that must not be touched.
 *   gcc -std=c99 -Wall -I XenosGLD/src -I include -o test-present XenosGLD/test/test-present.c XenosGLD/src/xenos_present.c
 */
#define _GNU_SOURCE
#include "xenos_present.h"
#include "XenosSurfaceQuery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON            /* Mac OS X */
#endif

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static uint32_t state = 3;
static uint32_t rnd(uint32_t limit) {
  state = state * 1664525u + 1013904223u;
  return (state >> 8) % limit;
}

/* bytes of memory with an inaccessible page right before and right after it. */
static uint8_t *guarded(size_t bytes, int atEnd) {
  const size_t page = 4096, size = (bytes + page - 1) / page * page;
  uint8_t *m = mmap(NULL, size + 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  mprotect(m, page, PROT_NONE);
  mprotect(m + page + size, page, PROT_NONE);
  return m + page + (atEnd ? size - bytes : 0);
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put16(uint8_t *p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static uint32_t answer(uint8_t *a, uint32_t count) {
  uint32_t i;
  put32(a, 9); put32(a + 4, 13); put32(a + 8, count); put32(a + 12, (uint32_t)-5); put32(a + 16, 6); put32(a + 20, 70); put32(a + 24, 80);
  for (i = 0; i < count; i++) { uint8_t *r = a + 28 + i * 8; put16(r, -3 - (int)i); put16(r + 2, 4); put16(r + 4, 10 + (int)(i % 5)); put16(r + 6, 20); }
  return 28 + count * 8;
}

static void reader(void) {
  static uint8_t a[28 + 512 * 8];
  XenosShape s, marker;
  uint32_t counts[] = {1, 2, 3, 100, 507, 508}, i, n;
  for (i = 0; i < 6; i++) {
    const uint32_t bytes = answer(a, counts[i]);
    uint8_t *exact = guarded(bytes, 1);
    memcpy(exact, a, bytes);
    for (n = 0; n <= bytes + 9 && n < sizeof a; n += n < 60 || n + 20 > bytes ? 1 : 97) {
      uint8_t *part = n <= bytes ? guarded(n ? n : 1, 1) : a;
      if (n <= bytes) memcpy(part, a, n);
      memset(&s, 0xa5, sizeof s);
      marker = s;
      if (n == bytes) {
        expect(xenos_shape_read(part, n, &s) == 1, "a whole answer", counts[i], n);
        expect(s.sequence == 9 && s.options == 13 && s.count == counts[i] && s.bounds.x == -5 && s.bounds.y == 6 && s.bounds.w == 70 && s.bounds.h == 80, "header", counts[i], 0);
        expect(s.rect[0].x == -3 && s.rect[0].y == 4 && s.rect[0].w == 10 && s.rect[0].h == 20, "first rectangle", 0, 0);
        expect(s.rect[counts[i] - 1].x == -3 - (int)(counts[i] - 1) && s.rect[counts[i] - 1].w == 10 + (int)((counts[i] - 1) % 5), "last rectangle", 0, 0);
      } else {
        expect(xenos_shape_read(part, n, &s) == 0 && memcmp(&s, &marker, sizeof s) == 0, "a wrong length", counts[i], n);
      }
      if (n <= bytes) munmap((uint8_t *)((uintptr_t)part / 4096 * 4096 - 4096), 4096);
    }
  }
  {                                      /* counts that are wrong with the length that fits them */
    uint32_t bytes = answer(a, 1);
    put32(a + 8, 0);
    expect(xenos_shape_read(a, 28, &s) == 0, "no rectangle", 0, 0);
    bytes = 28 + 509 * 8;
    answer(a, 509);
    expect(xenos_shape_read(a, bytes, &s) == 0, "509 rectangles", 0, 0);
  }
  for (i = 0; i < 14; i++) {
    uint32_t bytes = answer(a, 3);
    memset(&s, 0xa5, sizeof s);
    marker = s;
    switch (i) {
      case 0: put32(a + 8, 0); break;
      case 1: put32(a + 8, 4); break;
      case 2: put32(a + 20, 0); break;
      case 3: put32(a + 24, 0); break;
      case 4: put32(a + 20, (uint32_t)-1); break;
      case 5: put32(a + 24, (uint32_t)-1); break;
      case 6: put32(a + 20, 32768); break;
      case 7: put32(a + 24, 32768); break;
      case 8: put16(a + 28 + 8 + 4, 0); break;
      case 9: put16(a + 28 + 16 + 6, 0); break;
      case 10: put16(a + 28 + 4, -1); break;
      case 11: put16(a + 28 + 6, -1); break;
      case 12: put32(a + 8, 0xffffffff); break;
      case 13: put32(a + 8, 509); break;
    }
    expect(xenos_shape_read(a, bytes, &s) == 0 && memcmp(&s, &marker, sizeof s) == 0, "a wrong answer", i, 0);
  }
}

static void copies(unsigned rounds) {
  for (unsigned round = 0; round < rounds; round++) {
    const uint32_t sw = 1 + rnd(90), sh = 1 + rnd(70), pad = rnd(4), rowBytes = (sw + pad) * 4;
    const uint32_t bw = 1 + rnd(60), bh = 1 + rnd(50), prow = bw + rnd(5);
    const size_t screenBytes = (size_t)rowBytes * sh, pictureBytes = (size_t)prow * 4 * bh;
    const int atEnd = (int)rnd(2);
    uint8_t *screenMemory = guarded(screenBytes, atEnd), *pictureMemory = guarded(pictureBytes, (int)rnd(2));
    uint32_t *want = malloc(screenBytes), *pic = (uint32_t *)(void *)pictureMemory, *scr = (uint32_t *)(void *)screenMemory;
    XenosScreen screen = { scr, rowBytes, sw, sh, NULL };
    XenosShape shape;
    uint32_t i, expected = 0;
    memset(&shape, 0, sizeof shape);
    for (i = 0; i < screenBytes / 4; i++) scr[i] = want[i] = 0x11000000u + i;
    for (i = 0; i < pictureBytes / 4; i++) pic[i] = 0x77000000u + i;
    shape.bounds.x = (int32_t)rnd(100) - 30;
    shape.bounds.y = (int32_t)rnd(80) - 25;
    shape.bounds.w = (int32_t)bw;
    shape.bounds.h = (int32_t)bh;
    shape.count = 1 + rnd(12);
    for (i = 0; i < shape.count; i++) {
      shape.rect[i].x = shape.bounds.x - 8 + (int32_t)rnd(bw + 16);
      shape.rect[i].y = shape.bounds.y - 8 + (int32_t)rnd(bh + 16);
      shape.rect[i].w = 1 + (int32_t)rnd(bw);
      shape.rect[i].h = 1 + (int32_t)rnd(bh);
      for (int32_t y = 0; y < (int32_t)sh; y++)
        for (int32_t x = 0; x < (int32_t)sw; x++) {
          const XenosRect *r = &shape.rect[i], *b = &shape.bounds;
          if (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) {
            want[(uint32_t)y * (rowBytes / 4) + (uint32_t)x] = pic[(uint32_t)(y - b->y) * prow + (uint32_t)(x - b->x)];
            expected++;
          }
        }
    }
    expect(xenos_present(&shape, pic, prow, &screen) == expected, "pixels copied", round, expected);
    expect(memcmp(scr, want, screenBytes) == 0, "the screen", round, 0);
    for (i = 0; i < pictureBytes / 4; i++) if (pic[i] != 0x77000000u + i) { expect(0, "the picture is written", round, i); break; }
    free(want);
    munmap((uint8_t *)((uintptr_t)screenMemory / 4096 * 4096 - 4096), screenBytes / 4096 * 4096 + 3 * 4096 + 4096 - 4096);
    munmap((uint8_t *)((uintptr_t)pictureMemory / 4096 * 4096 - 4096), pictureBytes / 4096 * 4096 + 2 * 4096);
  }
}

static void refusedSizes(void) {
  static uint32_t screenMemory[100], picture[100];
  XenosScreen screen = { screenMemory, 40, 10, 10, NULL };
  XenosShape shape;
  unsigned i;
  for (i = 0; i < 15; i++) {
    memset(&shape, 0, sizeof shape);
    shape.bounds.w = shape.bounds.h = 4;
    shape.count = 1;
    shape.rect[0].w = shape.rect[0].h = 4;
    XenosScreen s = screen;
    uint32_t row = 10;
    switch (i) {
      case 0: shape.bounds.w = 0; break;
      case 1: shape.bounds.h = 0; break;
      case 2: shape.bounds.w = 40000; break;
      case 3: shape.bounds.x = 40000; break;
      case 4: shape.bounds.y = -40000; break;
      case 5: row = 3; break;
      case 6: s.rowBytes = 41; break;
      case 7: s.rowBytes = 36; break;
      case 9: shape.bounds.x = 0x7fffffff; break;
      case 10: shape.bounds.y = 0x7fffffff; break;
      case 11: shape.bounds.x = 1; shape.bounds.w = 0x7fffffff; row = 0x7fffffff; break;
      case 12: shape.bounds.y = 1; shape.bounds.h = 0x7fffffff; break;
      case 13: shape.bounds.x = -1; shape.bounds.w = -0x7fffffff - 1; row = 0xffffffffu; break;
      case 14: shape.bounds.y = -1; shape.bounds.h = -0x7fffffff - 1; break;
      case 8: s.width = 40000; s.rowBytes = 160000; break;
    }
    expect(xenos_present(&shape, picture, row, &s) == 0, "a wrong size", i, 0);
  }
  /* Right at the edge of what is allowed: nothing overflows and nothing is copied. */
  memset(&shape, 0, sizeof shape);
  shape.bounds.x = shape.bounds.y = 32767;
  shape.bounds.w = shape.bounds.h = 32767;
  shape.count = 1;
  shape.rect[0].x = shape.rect[0].y = 32767;
  shape.rect[0].w = shape.rect[0].h = 32767;
  expect(xenos_present(&shape, picture, 32767, &screen) == 0, "far away", 0, 0);
  shape.bounds.x = shape.rect[0].x = -32768;
  shape.bounds.y = shape.rect[0].y = -32768;
  expect(xenos_present(&shape, picture, 32767, &screen) == 0, "far away to the left", 0, 0);
}

int main(int argc, char **argv) {
  reader();
  refusedSizes();
  copies(argc > 1 ? (unsigned)atoi(argv[1]) : 3000);
  printf("test-present: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
