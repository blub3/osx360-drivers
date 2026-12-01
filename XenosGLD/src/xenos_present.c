/*
 * xenos_present.c: see xenos_present.h.
 */
#include "xenos_present.h"
#include "../../include/XenosSurfaceQuery.h"

static uint32_t word(const uint8_t *p) {
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int32_t half(const uint8_t *p) {
  const int32_t v = p[0] << 8 | p[1];
  return v >= 0x8000 ? v - 0x10000 : v;
}

int xenos_shape_read(const uint8_t *answer, uint32_t bytes, XenosShape *shape) {
  uint32_t count, i;
  int32_t w, h;
  if (bytes < kXenosSurfaceQueryHeader) return 0;
  count = word(answer + 8);
  if (count < 1 || count > kXenosSurfaceQueryMaxRects || bytes != kXenosSurfaceQueryHeader + count * 8) return 0;
  w = (int32_t)word(answer + 20);
  h = (int32_t)word(answer + 24);
  if (w < 1 || h < 1 || w > 32767 || h > 32767) return 0;
  for (i = 0; i < count; i++) {
    const uint8_t *r = answer + kXenosSurfaceQueryHeader + i * 8;
    if (half(r + 4) < 1 || half(r + 6) < 1) return 0;
  }
  shape->sequence = word(answer);
  shape->options = word(answer + 4);
  shape->bounds.x = (int32_t)word(answer + 12);
  shape->bounds.y = (int32_t)word(answer + 16);
  shape->bounds.w = w;
  shape->bounds.h = h;
  shape->count = count;
  for (i = 0; i < count; i++) {
    const uint8_t *r = answer + kXenosSurfaceQueryHeader + i * 8;
    shape->rect[i].x = half(r);
    shape->rect[i].y = half(r + 2);
    shape->rect[i].w = half(r + 4);
    shape->rect[i].h = half(r + 6);
  }
  return 1;
}

static int32_t larger(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t smaller(int32_t a, int32_t b) { return a < b ? a : b; }

uint32_t xenos_present(const XenosShape *shape, const uint32_t *picture, uint32_t pictureRow, const XenosScreen *screen) {
  const XenosRect *b = &shape->bounds;
  uint32_t done = 0, i;
  if (b->w < 1 || b->h < 1 || b->x < -32768 || b->y < -32768 || b->x > 32767 || b->y > 32767 || b->w > 32767 || b->h > 32767 ||
      pictureRow < (uint32_t)b->w || screen->width > 32767 || screen->height > 32767 || screen->rowBytes % 4 ||
      screen->rowBytes / 4 < screen->width) return 0;
  for (i = 0; i < shape->count; i++) {
    const XenosRect *r = &shape->rect[i];
    const int32_t left = larger(larger(r->x, b->x), 0), top = larger(larger(r->y, b->y), 0);
    const int32_t right = smaller(smaller(r->x + r->w, b->x + b->w), (int32_t)screen->width);
    const int32_t bottom = smaller(smaller(r->y + r->h, b->y + b->h), (int32_t)screen->height);
    int32_t x, y;
    for (y = top; y < bottom; y++) {
      const uint32_t *from = picture + (uint32_t)(y - b->y) * pictureRow + (uint32_t)(left - b->x);
      volatile uint32_t *to = screen->base + (uint32_t)y * (screen->rowBytes / 4) + (uint32_t)left;
      for (x = left; x < right; x++) {
        *to++ = *from++;
        done++;
      }
    }
  }
  return done;
}
