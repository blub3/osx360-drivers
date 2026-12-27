#ifndef XenosTiledTestPattern_h
#define XenosTiledTestPattern_h

#include <stdint.h>

enum { kXenosTiledPatternWidth = 64, kXenosTiledPatternHeight = 16 };

/* A 4 KiB linear texture with a 256-byte pitch. The GPU scales it to the whole display. */
static inline uint32_t xenos_tiled_test_pixel(unsigned x, unsigned y) {
  if (y >= kXenosTiledPatternHeight / 2) return x < kXenosTiledPatternWidth / 2 ? 0xff0000ffu : 0xffffffffu;
  if (x >= kXenosTiledPatternWidth / 2) return 0xff00ff00u;
  if (x >= 4 && x < 12 && y >= 2 && y < 4) return 0xffffff00u;
  return 0xffff0000u;
}

#endif
