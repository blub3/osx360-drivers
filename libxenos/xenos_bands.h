/*
 * xenos_bands.h
 * libxenos: drawing a picture larger than EDRAM in horizontal bands (GPU plan step 2.4). Portable C99.
 *
 * xenos_bands_plan splits the picture. For each band: xenos_band_begin (target, viewport, scissor), draw the whole
 * scene (full-picture clip coordinates), xenos_band_resolve (copies the band to its place in the picture).
 * A band is normally drawn and resolved in one batch. EDRAM does keep its contents between two submissions of the same
 * client while the full screen is attached and no other client submits in between: colour (queue row 216) and depth with
 * HiZ off (row 221), 600 of 600 frames each, measured by gpusys on XenosGPU 0.0.6d8 (2026-12-27). Outside the full screen
 * the kernel's present draws through EDRAM between submissions, and nothing guards against another client's batch; the App
 * GLD's `split` (r50f) relies on the measured case only and counts gaps in the fence sequence. The kernel's own presents
 * take no fence (only a client's submission moves it), so that count cannot see them: since App GLD r52 (decision 94)
 * `split` runs only while the full screen is attached.
 */

#ifndef xenos_bands_h
#define xenos_bands_h

#include <stdint.h>
#include "xenos_cmd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A resolve copies blocks of 8 x 8 pixels (GPU_RESOLVE_ALIGNMENT in Xenia's xenos.h). An unaligned one, 100 x 90, came
   before a GPU hang (2026-11-30), so every resolve is rounded up to whole blocks. */
enum { XENOS_BAND_ALIGN = 32, XENOS_BANDS_MAX_SIDE = 8192, XENOS_RESOLVE_ALIGN = 8 };

typedef struct {
  uint32_t width, height;
  uint32_t depth;                    /* 1: with a depth and stencil buffer */
  uint32_t edramPitch;               /* pixels, a multiple of 80 */
  uint32_t bandRows, bands;          /* rows of a full band (a multiple of 32), number of bands */
  uint32_t colorTile, depthTile;     /* first EDRAM tiles; tilesPerBand each */
  uint32_t tilesPerBand;             /* of one buffer */
  uint32_t destPitch, destRows;      /* of the resolved picture, multiples of 32 */
  uint32_t destBytes;
} XenosBands;

/* Plans a 32-bit target. Returns 1, or 0 if the size is 0 or too large, or a single row of tiles does not fit. */
int xenos_bands_plan(XenosBands *plan, uint32_t width, uint32_t height, int depth);
/* As xenos_bands_plan, but divided into about this many bands (for tests); 0 if the bands do not fit in EDRAM. */
int xenos_bands_plan_forced(XenosBands *plan, uint32_t width, uint32_t height, int depth, uint32_t bands);
/* First row and number of rows of a band; the last band may be shorter. */
uint32_t xenos_band_top(const XenosBands *plan, uint32_t band);
uint32_t xenos_band_height(const XenosBands *plan, uint32_t band);

/* Sets EDRAM target, viewport and scissor of a band and the colour and depth draw mode. */
void xenos_band_begin(XenosCmd *cmd, const XenosBands *plan, uint32_t band);
/* Resolves the band to its place in the picture at dest. The caller has set the resolve rectangle's vertices (the full clip
   square, as for every resolve) and the display shaders; draws it and waits. */
void xenos_band_resolve(XenosCmd *cmd, const XenosBands *plan, uint32_t band, uint32_t dest);

#ifdef __cplusplus
}
#endif

#endif
