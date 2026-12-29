/*
 * xenos_texture_place.h
 * r46 (2026-12-15, G-2, conf `texture cache N`): a frame's textures placed in a texture area kept between frames, so a level
 * whose texels are already there in the GPU's layout is not converted again. A placed copy is found by everything its texels
 * depend on: the container, the level number (or the chain's base and top), the base format, and every level's revision,
 * picture, size, row, format and type. GLEngine raises a level's revision whenever GL changes its texels, so the key decides;
 * the build still checks each revision against the container before it uses a level (XR_BUILD_REVISION). Never kept: the
 * drawable's picture (XR_BACKGROUND_ID, new every frame) and a level in client storage (the application may change its pixels
 * without GL). Copies are made from the bottom of the area; the frame's textures that are never kept from the top. When the
 * two meet, every copy is dropped and the frame is placed again from the bottom; a frame larger than the area alone is not
 * placed (its own layout, everything converted). Pure C99.
 */
#ifndef xenos_texture_place_h
#define xenos_texture_place_h
#include <stdint.h>
#include "xenos_raster.h"

enum { XTP_MAX = 1024 };

typedef struct {
  XenosRasterTexture key;            /* offset: the copy's place in the area */
  uint32_t bytes;
  int pending;                       /* made in this frame, kept only if xtp_done says its texels were written */
} XtpEntry;

typedef struct {
  uint32_t areaGpu, areaBytes;       /* the area the copies are in (another area: every copy dropped) */
  uint32_t low, lowBefore;           /* bytes taken from the bottom; before this frame's new copies */
  uint32_t count, countBefore;
  XtpEntry entry[XTP_MAX];
  uint32_t hits, misses, never, resets, unplaced;   /* textures found, made, never kept; times every copy was dropped; frames not placed */
  uint32_t frameHits, frameMisses, frameBytesKept;  /* the last frame's */
} XenosTexturePlace;

void xtp_init(XenosTexturePlace *p);
/* r56: 1 if a copy of the texture may be kept between frames (not the drawable's picture, no level in client storage); one
   that is not is written at the area's top in every frame. */
int xtp_keepable(const XenosRasterTexture *x);
/* The frame's textures placed in the area (areaGpu, areaBytes; 4 KiB aligned): each texture's offset set, and placed 1 if its
   texels are there already (the build does not convert it). 1: placed; 0: the frame's textures do not fit the area even
   alone, so the frame keeps the offsets it was recorded with (from 0, which overwrite copies: every copy is dropped). */
int xtp_place(XenosTexturePlace *p, XenosRaster *r, uint32_t areaGpu, uint32_t areaBytes);
/* After the frame's build: written 1 if the textures not placed were converted (the first part's uploads were done), so the
   copies made in this frame are kept; 0: they are forgotten. Call once after each xtp_place. */
void xtp_done(XenosTexturePlace *p, int written);
/* The bytes a texture of the frame takes in the area. */
uint32_t xtp_bytes(const XenosRasterTexture *x);
#endif
