#ifndef XenosDrawnPointer_h
#define XenosDrawnPointer_h
/*
 * XenosDrawnPointer.h
 * Roadmap B-02, second form (2026-12-04, work-ahead for B-03's next form): the mouse pointer drawn by the CPU into the
 * screen surface (B-01), as a classic software cursor does: the pixels under it are saved, the image is blended on top,
 * and the saved pixels are put back before anything else draws there. Used by XenosGPU_Pointer.cpp while the GLD has
 * asked for "the framebuffer is stale"; tested on the host by XenosGPU/test/test-drawn-pointer.c. Pure C99 (and C++),
 * no allocation, no system call.
 *
 * The surface is tiled in 32 x 32 blocks of 1,024 words (the order of libxenos's xenos_2d_word and xenos_tile_word, written
 * here again so that the kernel needs no libxenos object). Its byte order is not assumed: it is learnt at run time from
 * pixels that Tiger's framebuffer and the surface hold alike (xdp_learn), and the pointer is not drawn if that fails.
 * Pointer images are IOFramebuffer's: 32-bit premultiplied ARGB, alpha in the high byte, rows packed at the image width.
 */
#include <stdint.h>

enum { kXdpMaxSide = 64, kXdpBlock = 32 };

/* Where each byte of a framebuffer pixel (byte 0 blue, 1 green, 2 red; 8 x n bits up) lies in a surface word, and which
   surface byte is the fourth (kept as it was when the pointer is drawn). */
typedef struct {
  uint8_t rgb[3];
  uint8_t other;
} XdpByteMap;

/* The pixels under the drawn pointer: the rectangle of the surface that holds it (clipped to the surface). */
typedef struct {
  int drawn;
  int32_t x, y;
  uint32_t w, h;
  uint32_t save[kXdpMaxSide * kXdpMaxSide];
} XdpSaved;

static inline uint32_t xdp_tile_word(uint32_t x, uint32_t y) {
  const uint32_t pipe = (x >> 3) ^ ((y & 8) >> 2);
  return ((y & 30) << 5) | (pipe << 4) | ((x & 4) << 1) | ((y & 1) << 2) | (x & 3);
}

/* The word of pixel (x, y) in a tiled surface whose pitch (pixels, a multiple of 32) is pitch. */
static inline uint32_t xdp_word(uint32_t pitch, uint32_t x, uint32_t y) {
  return ((y / kXdpBlock) * (pitch / kXdpBlock) + x / kXdpBlock) * 1024 + xdp_tile_word(x % kXdpBlock, y % kXdpBlock);
}

static inline uint32_t xdp_byte(uint32_t word, uint32_t n) { return word >> (8 * n) & 0xff; }

/* From n pairs (framebuffer pixel, the same pixel's surface word): the one byte map that fits every pair. 1 found;
   0 none or more than one (too little variety in the pairs: a refusal, never a guess). */
static inline int xdp_learn(const uint32_t *framebuffer, const uint32_t *surface, uint32_t n, XdpByteMap *map) {
  uint32_t candidates[3] = {15, 15, 15}, i, k, j, used = 0;
  if (n == 0) return 0;
  for (i = 0; i < n; i++)
    for (k = 0; k < 3; k++)
      for (j = 0; j < 4; j++)
        if (xdp_byte(framebuffer[i], k) != xdp_byte(surface[i], j)) candidates[k] &= ~(1u << j);
  for (k = 0; k < 3; k++) {
    uint32_t c = candidates[k];
    if (c == 0 || (c & (c - 1)) != 0 || (c & used) != 0) return 0;
    used |= c;
    for (j = 0; (c >> j) != 1; j++) {}
    map->rgb[k] = (uint8_t)j;
  }
  for (j = 0; j < 4 && (used >> j & 1); j++) {}
  map->other = (uint8_t)j;
  return 1;
}

/* A surface word as a framebuffer pixel's RGB (the fourth byte 0), and back (the fourth byte taken from keep). */
static inline uint32_t xdp_rgb(const XdpByteMap *m, uint32_t word) {
  return xdp_byte(word, m->rgb[2]) << 16 | xdp_byte(word, m->rgb[1]) << 8 | xdp_byte(word, m->rgb[0]);
}
static inline uint32_t xdp_word_of(const XdpByteMap *m, uint32_t rgb, uint32_t keep) {
  return (keep & (0xffu << (8 * m->other))) | xdp_byte(rgb, 2) << (8 * m->rgb[2]) | xdp_byte(rgb, 1) << (8 * m->rgb[1]) |
         xdp_byte(rgb, 0) << (8 * m->rgb[0]);
}

/* A premultiplied ARGB pixel over an RGB one: each channel c + u (255 - a) / 255, rounded, at most 255. */
static inline uint32_t xdp_blend(uint32_t under, uint32_t pixel) {
  const uint32_t a = pixel >> 24;
  uint32_t out = 0, k;
  if (a == 0 && (pixel & 0xffffff) == 0) return under & 0xffffff;
  for (k = 0; k < 24; k += 8) {
    uint32_t c = (pixel >> k & 0xff) + ((under >> k & 0xff) * (255 - a) + 127) / 255;
    out |= (c > 255 ? 255 : c) << k;
  }
  return out;
}

/* Does the drawn pointer share a 32-row band of blocks with rows [top, bottom)? (a resolve writes whole blocks back) */
static inline int xdp_meets_rows(const XdpSaved *s, uint32_t top, uint32_t bottom) {
  uint32_t first, last;
  if (!s->drawn || s->h == 0) return 0;
  first = (uint32_t)s->y / kXdpBlock * kXdpBlock;
  last = ((uint32_t)s->y + s->h + kXdpBlock - 1) / kXdpBlock * kXdpBlock;
  return top < last && bottom > first;
}

/* The saved pixels back into the surface; the pointer is gone from it. */
static inline void xdp_restore(XdpSaved *s, volatile uint32_t *surface, uint32_t pitch) {
  uint32_t x, y;
  if (!s->drawn) return;
  for (y = 0; y < s->h; y++)
    for (x = 0; x < s->w; x++) surface[xdp_word(pitch, (uint32_t)s->x + x, (uint32_t)s->y + y)] = s->save[y * s->w + x];
  s->drawn = 0;
}

/* The image (iw x ih, at most 64 x 64, its top left at ix, iy, possibly partly off the surface) saved under and drawn into a
   width x height surface. Nothing is drawn if the image is too big or wholly off the surface. */
static inline void xdp_draw(XdpSaved *s, volatile uint32_t *surface, uint32_t pitch, uint32_t width, uint32_t height,
                            const volatile uint32_t *image, uint32_t iw, uint32_t ih, int32_t ix, int32_t iy,
                            const XdpByteMap *m) {
  int32_t x0 = ix < 0 ? 0 : ix, y0 = iy < 0 ? 0 : iy, x1 = ix + (int32_t)iw, y1 = iy + (int32_t)ih, x, y;
  s->drawn = 0;
  if (iw == 0 || ih == 0 || iw > kXdpMaxSide || ih > kXdpMaxSide) return;
  if (x1 > (int32_t)width) x1 = (int32_t)width;
  if (y1 > (int32_t)height) y1 = (int32_t)height;
  if (x0 >= x1 || y0 >= y1) return;
  s->x = x0; s->y = y0; s->w = (uint32_t)(x1 - x0); s->h = (uint32_t)(y1 - y0);
  for (y = y0; y < y1; y++)
    for (x = x0; x < x1; x++) {
      const uint32_t at = xdp_word(pitch, (uint32_t)x, (uint32_t)y), under = surface[at];
      const uint32_t pixel = image[(uint32_t)(y - iy) * iw + (uint32_t)(x - ix)];
      s->save[(uint32_t)(y - y0) * s->w + (uint32_t)(x - x0)] = under;
      if (pixel != 0) surface[at] = xdp_word_of(m, xdp_blend(xdp_rgb(m, under), pixel), under);
    }
  s->drawn = 1;
}

/* Adopting the framebuffer's own pointer (at the start of a stale period the surface holds IOFramebuffer's software cursor,
   copied from the framebuffer): the pixels IOFramebuffer saved under it (cursorSave, rows of the clipped saveRect's width,
   framebuffer pixels) are compared with the surface where the image left the pixels alone (pixel 0); returns how many of
   those differ in RGB and counts the compared ones. A layout guessed wrong shows as differences. */
static inline uint32_t xdp_check_saved(const volatile uint32_t *surface, uint32_t pitch, const volatile uint32_t *saved,
                                       int32_t sx, int32_t sy, uint32_t sw, uint32_t sh, const volatile uint32_t *image,
                                       uint32_t iw, uint32_t ih, int32_t ix, int32_t iy, const XdpByteMap *m,
                                       uint32_t *compared) {
  uint32_t x, y, wrong = 0;
  *compared = 0;
  for (y = 0; y < sh; y++)
    for (x = 0; x < sw; x++) {
      const int32_t px = sx + (int32_t)x, py = sy + (int32_t)y;
      if (px < ix || py < iy || px >= ix + (int32_t)iw || py >= iy + (int32_t)ih) continue;
      if (image[(uint32_t)(py - iy) * iw + (uint32_t)(px - ix)] != 0) continue;
      (*compared)++;
      if (xdp_rgb(m, surface[xdp_word(pitch, (uint32_t)px, (uint32_t)py)]) != (saved[y * sw + x] & 0xffffff)) wrong++;
    }
  return wrong;
}

/* ... and put back where the image covered them (the surface is then without the pointer). */
static inline void xdp_put_saved(volatile uint32_t *surface, uint32_t pitch, const volatile uint32_t *saved, int32_t sx,
                                 int32_t sy, uint32_t sw, uint32_t sh, const XdpByteMap *m) {
  uint32_t x, y;
  for (y = 0; y < sh; y++)
    for (x = 0; x < sw; x++) {
      const uint32_t at = xdp_word(pitch, (uint32_t)(sx + (int32_t)x), (uint32_t)(sy + (int32_t)y));
      surface[at] = xdp_word_of(m, saved[y * sw + x] & 0xffffff, surface[at]);
    }
}

#endif
