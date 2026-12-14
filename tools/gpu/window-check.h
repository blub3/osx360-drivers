/*
 * window-check.h
 * How window-check.c judges its four copies of the screen. Plain C; test-window-check.c runs it anywhere.
 */

#ifndef window_check_h
#define window_check_h

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static long kLeft = 240, kTop = 180;   /* or another place, away from the mouse pointer (choose) */
enum { kWidth = 112, kHeight = 72, kMenuBar = 23,
       kEdge = 2 };                     /* the window's own frame: judged neither as inside nor as outside */

typedef struct { const uint8_t *base; size_t rowBytes, width, height; } Screen;

/* The pointer is drawn into the screen: a place it does not touch. 64 pixels around it are kept free. */
static void choose(long mouseX, long mouseY) {
  kLeft = 240;
  kTop = 180;
  if (mouseX >= kLeft - 64 && mouseX < kLeft + kWidth + 64 && mouseY >= kTop - 64 && mouseY < kTop + kHeight + 64)
    kTop = 380;
}

static int part(size_t x, size_t y) {   /* 0 menu bar, 1 outside, 2 frame, 3 inside */
  const long l = (long)x - kLeft, t = (long)y - kTop;
  if (y < kMenuBar)
    return 0;
  if (l < -kEdge || t < -kEdge || l >= kWidth + kEdge || t >= kHeight + kEdge)
    return 1;
  return l < kEdge || t < kEdge || l >= kWidth - kEdge || t >= kHeight - kEdge ? 2 : 3;
}

/* Pixels that differ, by part. */
static void count(const Screen *s, const uint32_t *a, const uint32_t *b, unsigned long *n) {
  size_t x, y;
  n[0] = n[1] = n[2] = n[3] = 0;
  for (y = 0; y < s->height; y++)
    for (x = 0; x < s->width; x++)
      n[part(x, y)] += a[y * s->width + x] != b[y * s->width + x];
}

/* 1 if the inside is one colour. */
static int uniform(const Screen *s, const uint32_t *a, uint32_t *color) {
  size_t x, y;
  *color = a[(kTop + kHeight / 2) * s->width + kLeft + kWidth / 2];
  for (y = kTop + kEdge; (long)y < kTop + kHeight - kEdge; y++)
    for (x = kLeft + kEdge; (long)x < kLeft + kWidth - kEdge; x++)
      if (a[y * s->width + x] != *color)
        return 0;
  return 1;
}

static int judge(const Screen *s, const uint32_t *before, const uint32_t *first, const uint32_t *second,
                 const uint32_t *after) {
  const unsigned long inside = (unsigned long)(kWidth - 2 * kEdge) * (kHeight - 2 * kEdge);
  unsigned long n[4], m[4], o[4], p[4];
  uint32_t one = 0, two = 0;
  const int uniformOne = uniform(s, first, &one), uniformTwo = uniform(s, second, &two);
  int bad = 0;
  count(s, before, first, n);
  count(s, first, second, m);
  count(s, second, after, o);
  count(s, before, after, p);
  printf("first colour 0x%08x%s, second 0x%08x%s\n", (unsigned)one, uniformOne ? "" : " (not one colour)",
         (unsigned)two, uniformTwo ? "" : " (not one colour)");
  printf("changed (menu bar, outside, frame, inside of %lu): shown %lu %lu %lu %lu, repainted %lu %lu %lu %lu, "
         "closed %lu %lu %lu %lu, before to after %lu %lu %lu %lu\n", inside, n[0], n[1], n[2], n[3], m[0], m[1], m[2],
         m[3], o[0], o[1], o[2], o[3], p[0], p[1], p[2], p[3]);
  bad |= !uniformOne || !uniformTwo;
  bad |= m[3] != inside;                /* every pixel got the second colour: the picture moves */
  bad |= n[3] == 0 || o[3] == 0;        /* shown and closed */
  bad |= n[1] != 0 || m[1] != 0 || o[1] != 0 || p[1] != 0;
  bad |= p[2] != 0 || p[3] != 0;        /* the old picture is back */
  return bad;
}

#endif
