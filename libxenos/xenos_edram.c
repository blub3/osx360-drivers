/*
 * xenos_edram.c
 * libxenos: first-fit EDRAM allocator. See xenos_edram.h.
 */

#include "xenos_edram.h"

void xenos_edram_init(XenosEdram *edram, uint32_t first, uint32_t count) {
  edram->freeCount = 0;
  edram->tiles = 0;
  if (first < XENOS_EDRAM_TILES && count <= XENOS_EDRAM_TILES - first && count != 0) {
    edram->free[0].first = (uint16_t)first;
    edram->free[0].count = (uint16_t)count;
    edram->freeCount = 1;
    edram->tiles = count;
  }
}

uint32_t xenos_edram_tiles(uint32_t width, uint32_t height, uint32_t *pitch) {
  uint32_t across = (width + XENOS_EDRAM_TILE_WIDTH - 1) / XENOS_EDRAM_TILE_WIDTH;
  uint32_t down = (height + XENOS_EDRAM_TILE_HEIGHT - 1) / XENOS_EDRAM_TILE_HEIGHT;
  if (pitch) *pitch = across * XENOS_EDRAM_TILE_WIDTH;
  return across * down;
}

int xenos_edram_alloc(XenosEdram *edram, uint32_t width, uint32_t height, XenosEdramSurface *surface) {
  uint32_t pitch, need;
  if (width == 0 || height == 0 || width > 8192 || height > 8192) return 0;
  need = xenos_edram_tiles(width, height, &pitch);
  for (uint32_t i = 0; i < edram->freeCount; i++) {
    XenosEdramRange *range = &edram->free[i];
    if (range->count < need) continue;
    surface->tile = range->first;
    surface->count = need;
    surface->pitch = pitch;
    range->first = (uint16_t)(range->first + need);
    range->count = (uint16_t)(range->count - need);
    if (range->count == 0) {
      for (uint32_t j = i + 1; j < edram->freeCount; j++) edram->free[j - 1] = edram->free[j];
      edram->freeCount--;
    }
    return 1;
  }
  return 0;
}

void xenos_edram_free(XenosEdram *edram, const XenosEdramSurface *surface) {
  uint32_t i = 0, first = surface->tile, count = surface->count;
  if (count == 0) return;
  while (i < edram->freeCount && edram->free[i].first < first) i++;
  int joinsPrevious = i > 0 && (uint32_t)edram->free[i - 1].first + edram->free[i - 1].count == first;
  int joinsNext = i < edram->freeCount && first + count == edram->free[i].first;
  if (joinsPrevious && joinsNext) {
    edram->free[i - 1].count = (uint16_t)(edram->free[i - 1].count + count + edram->free[i].count);
    for (uint32_t j = i + 1; j < edram->freeCount; j++) edram->free[j - 1] = edram->free[j];
    edram->freeCount--;
  } else if (joinsPrevious) {
    edram->free[i - 1].count = (uint16_t)(edram->free[i - 1].count + count);
  } else if (joinsNext) {
    edram->free[i].first = (uint16_t)first;
    edram->free[i].count = (uint16_t)(edram->free[i].count + count);
  } else if (edram->freeCount < XENOS_EDRAM_MAX_RANGES) {
    for (uint32_t j = edram->freeCount; j > i; j--) edram->free[j] = edram->free[j - 1];
    edram->free[i].first = (uint16_t)first;
    edram->free[i].count = (uint16_t)count;
    edram->freeCount++;
  }
  /* More than 64 separate free ranges: the tiles stay reserved until re-initialisation. */
}

uint32_t xenos_edram_free_tiles(const XenosEdram *edram) {
  uint32_t total = 0;
  for (uint32_t i = 0; i < edram->freeCount; i++) total += edram->free[i].count;
  return total;
}
