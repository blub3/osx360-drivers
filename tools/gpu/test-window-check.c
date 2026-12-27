/* Tests window-check.h's judgement on made-up screens. Runs anywhere: gcc -std=c99 -Wall -o t test-window-check.c */
#include <stdlib.h>
#include <string.h>
#include "window-check.h"

enum { W = 700, H = 500 };
static uint32_t pic[4][W * H];
static unsigned failures, tests;

static void fill(uint32_t *p, uint32_t inside, uint32_t frame) {
  size_t x, y;
  for (y = (size_t)kTop; y < (size_t)(kTop + kHeight); y++)
    for (x = (size_t)kLeft; x < (size_t)(kLeft + kWidth); x++)
      p[y * W + x] = part(x, y) == 3 ? inside : frame;
}

static void good(void) {
  size_t i;
  int k;
  for (i = 0; i < W * H; i++)
    pic[0][i] = (uint32_t)(i * 2654435761u) & 0xffffff;
  for (k = 1; k < 4; k++)
    memcpy(pic[k], pic[0], sizeof pic[0]);
  fill(pic[1], 0xff00ff, 0x101010);
  fill(pic[2], 0x00ff00, 0x101010);
  for (k = 0; k < 4; k++)
    pic[k][5 * W + 600] = (uint32_t)k;    /* the clock */
}

static void expect(int want, const char *name) {
  Screen s = {NULL, W * 4, W, H};
  int got;
  tests++;
  got = judge(&s, pic[0], pic[1], pic[2], pic[3]);
  if (got != want) {
    failures++;
    printf("FAIL %s: %d\n", name, got);
  }
}

#define AT(k, x, y) pic[k][(y) * W + (x)]
static void everything(void) {
  int k;
  good(); expect(0, "good");
  good(); memcpy(pic[2], pic[1], sizeof pic[1]); expect(1, "repaint not shown");
  good(); for (k = 1; k < 4; k++) memcpy(pic[k], pic[0], sizeof pic[0]); expect(1, "the screen stands still");
  good(); memcpy(pic[1], pic[0], sizeof pic[0]); expect(1, "not shown at first");
  good(); memcpy(pic[3], pic[2], sizeof pic[2]); expect(1, "not closed");
  good(); memset(pic[1], 0, sizeof pic[1]); expect(1, "black with the window");
  good(); for (k = 0; k < 4; k++) memset(pic[k], 0, sizeof pic[k]); expect(1, "black all the time");
  good(); memset(pic[3], 0, sizeof pic[3]); expect(1, "black afterwards");
  for (k = 1; k < 4; k++) {
    good(); AT(k, 0, kMenuBar) ^= 1; expect(1, "one pixel below the menu bar");
    good(); AT(k, W - 1, H - 1) ^= 1; expect(1, "the last pixel");
    good(); AT(k, kLeft - kEdge - 1, kTop) ^= 1; expect(1, "left of the window");
    good(); AT(k, kLeft + kWidth + kEdge, kTop) ^= 1; expect(1, "right of it");
    good(); AT(k, W - 1, kMenuBar - 1) ^= 1; expect(0, "last row of the menu bar");
    good(); AT(k, kLeft + kEdge, kTop + kEdge) ^= 1; expect(1, "first pixel inside");
    good(); AT(k, kLeft + kWidth - kEdge - 1, kTop + kHeight - kEdge - 1) ^= 1; expect(1, "last pixel inside");
    good(); AT(k, kLeft - kEdge, kTop - kEdge) ^= 1; expect(k == 3, "frame");
  }
  good(); AT(2, kLeft + 20, kTop + 20) = AT(1, kLeft + 20, kTop + 20); expect(1, "one pixel not repainted");
  good(); fill(pic[1], 0xff00ff, 0); fill(pic[2], 0xff00ff, 0); expect(1, "same colour twice");
  /* a desktop that has the window's colours already: nothing can be told */
  good(); fill(pic[0], 0xff00ff, 0x101010); fill(pic[3], 0xff00ff, 0x101010); expect(1, "magenta desktop");
  good(); fill(pic[0], 0x00ff00, 0x101010); fill(pic[3], 0x00ff00, 0x101010); expect(1, "green desktop");
}

int main(void) {
  long x, y;
  for (y = 0; y < H; y++)
    for (x = 0; x < W; x++) {           /* a pointer of 32 x 32 at any place, with its point anywhere in it */
      tests++;
      choose(x, y);
      if (x - 32 < kLeft + kWidth + kEdge && x + 32 >= kLeft - kEdge && y - 32 < kTop + kHeight + kEdge && y + 32 >= kTop - kEdge) {
        if (failures++ < 5) printf("FAIL pointer at (%ld, %ld), window at (%ld, %ld)\n", x, y, kLeft, kTop);
      }
    }
  choose(0, 0); tests++; if (kTop != 180) failures++;
  everything();
  choose(250, 184); tests++; if (kTop != 380) failures++;      /* where it was on 2026-12-01 */
  everything();
  printf("%s test-window-check: %u tests, %u failures\n", failures ? "FAIL" : "PASS", tests, failures);
  return failures != 0;
}
