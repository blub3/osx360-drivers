/* xenos_tile_read.c: see xenos_tile_read.h. */
#include "xenos_tile_read.h"
#include "xenos_cmd.h"

enum { kTile = 32, kTileWords = kTile * kTile };

void xenos_tile_read(const Xenos2DSurface *surface, const volatile uint32_t *from, uint32_t *out, uint32_t stride) {
  static uint16_t tilePixel[kTileWords];  /* for each word of a 32 x 32 block, its pixel (y * 32 + x) */
  static int ready;
  uint32_t x, y, word;
  if (!ready) {
    for (y = 0; y < kTile; y++)
      for (x = 0; x < kTile; x++) tilePixel[xenos_tile_word(x, y)] = (uint16_t)(y * kTile + x);
    ready = 1;
  }
  for (y = 0; y < surface->height; y += kTile) {
    const uint32_t height = surface->height - y;
    /* the blocks of this row of blocks, pitch / 32 of them, of which the picture uses the first */
    const volatile uint32_t *block = from + (y / kTile) * (surface->pitch / kTile) * kTileWords;
    for (x = 0; x < surface->width; x += kTile, block += kTileWords) {
      const uint32_t width = surface->width - x;
      uint32_t *target = out + y * stride + x;
      if (width >= kTile && height >= kTile) {
        for (word = 0; word < kTileWords; word++) target[(tilePixel[word] >> 5) * stride + (tilePixel[word] & 31)] = block[word];
      } else {
        for (word = 0; word < kTileWords; word++)
          if ((uint32_t)(tilePixel[word] >> 5) < height && (uint32_t)(tilePixel[word] & 31) < width)
            target[(tilePixel[word] >> 5) * stride + (tilePixel[word] & 31)] = block[word];
      }
    }
  }
}
