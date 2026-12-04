/*
 * xenos_present.c: see xenos_present.h.
 */
#include "xenos_present.h"
#include "../../include/XenosSurfaceQuery.h"
#include <stddef.h>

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
  int held;
  if (b->w < 1 || b->h < 1 || b->x < -32768 || b->y < -32768 || b->x > 32767 || b->y > 32767 || b->w > 32767 || b->h > 32767 ||
      pictureRow < (uint32_t)b->w || screen->width > 32767 || screen->height > 32767 || screen->rowBytes % 4 ||
      screen->rowBytes / 4 < screen->width) return 0;
  held = screen->pointer != NULL && screen->pointer(b, 1);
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
  if (held) screen->pointer(NULL, 0);
  return done;
}

int xenos_pointer_take_out(int32_t *show, int32_t *obscured, int hardware, XenosBounds saveRect, const volatile uint32_t *save,
                           const XenosRect *area, const XenosScreen *screen) {
  const int32_t w = saveRect.maxx - saveRect.minx, h = saveRect.maxy - saveRect.miny;
  int32_t x, y;
  if (*show != 0 || hardware) return 0;                 /* not drawn into the screen now */
  if (area->w < 1 || area->h < 1 || w < 1 || h < 1) return 0;   /* nothing of it on the screen, or nothing to read or write */
  if (!(saveRect.minx < area->x + area->w && area->x < saveRect.maxx && saveRect.miny < area->y + area->h && area->y < saveRect.maxy))
    return 0;                                           /* touches, as IOFramebuffer's own test (strict) */
  if (save == NULL || screen == NULL || screen->base == NULL || screen->rowBytes % 4 || w < 1 || h < 1 || w > 64 || h > 64 ||
      saveRect.minx < 0 || saveRect.miny < 0 || saveRect.maxx > (int32_t)screen->width || saveRect.maxy > (int32_t)screen->height)
    return -1;
  for (y = 0; y < h; y++) {
    volatile uint32_t *to = screen->base + (uint32_t)(saveRect.miny + y) * (screen->rowBytes / 4) + (uint32_t)saveRect.minx;
    for (x = 0; x < w; x++) to[x] = save[y * w + x];
  }
  *show = 1;
  *obscured = 1;
  return 1;
}

int xenos_shape_clips(const XenosShape *shape, uint32_t width, uint32_t height, XenosRect *out, int *overlap) {
  const XenosRect *b = &shape->bounds;
  uint32_t i, j, n = 0;
  *overlap = 0;
  if (b->w < 1 || b->h < 1 || b->x < -32768 || b->y < -32768 || b->x > 32767 || b->y > 32767 || b->w > 32767 || b->h > 32767 ||
      width > 32767 || height > 32767 || shape->count > XP_MAX_RECTS) return -1;
  for (i = 0; i < shape->count; i++) {
    const XenosRect *r = &shape->rect[i];
    const int32_t left = larger(larger(r->x, b->x), 0), top = larger(larger(r->y, b->y), 0);
    const int32_t right = smaller(smaller(r->x + r->w, b->x + b->w), (int32_t)width);
    const int32_t bottom = smaller(smaller(r->y + r->h, b->y + b->h), (int32_t)height);
    if (left >= right || top >= bottom) continue;
    for (j = 0; j < n; j++)
      if (left < out[j].x + out[j].w && out[j].x < right && top < out[j].y + out[j].h && out[j].y < bottom) *overlap = 1;
    out[n].x = left; out[n].y = top; out[n].w = right - left; out[n].h = bottom - top;
    n++;
  }
  return (int)n;
}
