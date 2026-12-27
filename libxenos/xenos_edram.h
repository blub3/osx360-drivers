/*
 * xenos_edram.h
 * libxenos: EDRAM tile allocator (GPU plan step 2.1). A tile is 5,120 bytes: 80 x 16 pixels at 32 bits
 * without multisampling. There are 2,048. Contents do not survive a batch: the desktop present draws
 * from tile 0 in between. Larger targets than fit (1080p with depth) need tiling, step 2.4.
 */

#ifndef xenos_edram_h
#define xenos_edram_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  XENOS_EDRAM_TILES = 2048, XENOS_EDRAM_TILE_WIDTH = 80, XENOS_EDRAM_TILE_HEIGHT = 16,
  XENOS_EDRAM_DESKTOP_TILES = 1632,  /* 1920 x 1080 at 32 bits: 24 x 68 tiles */
  XENOS_EDRAM_MAX_RANGES = 64
};

typedef struct { uint16_t first, count; } XenosEdramRange;
typedef struct {
  XenosEdramRange free[XENOS_EDRAM_MAX_RANGES];    /* sorted, not adjacent */
  uint32_t freeCount, tiles;
} XenosEdram;

typedef struct { uint32_t tile, count, pitch; } XenosEdramSurface;   /* pitch in pixels */

/* Tiles first to first + count - 1 are available. */
void xenos_edram_init(XenosEdram *edram, uint32_t first, uint32_t count);
/* Tiles a 32-bit target (or depth buffer) needs, and its pitch in pixels. */
uint32_t xenos_edram_tiles(uint32_t width, uint32_t height, uint32_t *pitch);
/* 1 on success. */
int xenos_edram_alloc(XenosEdram *edram, uint32_t width, uint32_t height, XenosEdramSurface *surface);
void xenos_edram_free(XenosEdram *edram, const XenosEdramSurface *surface);
uint32_t xenos_edram_free_tiles(const XenosEdram *edram);

#ifdef __cplusplus
}
#endif

#endif
