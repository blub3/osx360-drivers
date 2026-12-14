/*
 * xenos_tile_read.h
 * Reading a tiled surface into a linear picture in the GPU's own order (GPU plan step 4.3, h6; G4a's tile-order loop):
 * consecutive words are read, so a cached mapping is read line by line. Pure C99.
 */
#ifndef xenos_tile_read_h
#define xenos_tile_read_h
#include "xenos_2d.h"
#include <stdint.h>

/* Puts surface's width x height pixels from the tiled words at from into out (rows of stride words). */
void xenos_tile_read(const Xenos2DSurface *surface, const volatile uint32_t *from, uint32_t *out, uint32_t stride);
#endif
