/*
 * xenos_bands.c
 * libxenos: drawing in bands. See xenos_bands.h.
 */

#include "xenos_bands.h"
#include "xenos_edram.h"

static uint32_t roundUp(uint32_t value, uint32_t unit) {
  return (value + unit - 1) / unit * unit;
}

int xenos_bands_plan(XenosBands *plan, uint32_t width, uint32_t height, int depth) {
  uint32_t across, rowsThatFit, bands;
  if (width == 0 || height == 0 || width > XENOS_BANDS_MAX_SIDE || height > XENOS_BANDS_MAX_SIDE) return 0;
  across = roundUp(width, XENOS_EDRAM_TILE_WIDTH) / XENOS_EDRAM_TILE_WIDTH;
  /* Rows of one band that fit, as whole blocks of 32. */
  rowsThatFit = XENOS_EDRAM_TILES / (across * (depth ? 2 : 1)) * XENOS_EDRAM_TILE_HEIGHT;
  rowsThatFit = rowsThatFit / XENOS_BAND_ALIGN * XENOS_BAND_ALIGN;
  if (rowsThatFit == 0) return 0;
  bands = (height + rowsThatFit - 1) / rowsThatFit;
  plan->width = width;
  plan->height = height;
  plan->depth = depth ? 1 : 0;
  plan->edramPitch = across * XENOS_EDRAM_TILE_WIDTH;
  plan->bands = bands;
  /* Bands of about the same height, a multiple of 32 each. */
  plan->bandRows = roundUp((height + bands - 1) / bands, XENOS_BAND_ALIGN);
  plan->bands = (height + plan->bandRows - 1) / plan->bandRows;
  plan->tilesPerBand = across * (plan->bandRows / XENOS_EDRAM_TILE_HEIGHT);
  plan->colorTile = 0;
  plan->depthTile = depth ? plan->tilesPerBand : 0;
  plan->destPitch = roundUp(width, 32);
  plan->destRows = roundUp(height, 32);
  plan->destBytes = plan->destPitch * plan->destRows * 4;
  return 1;
}

int xenos_bands_plan_forced(XenosBands *plan, uint32_t width, uint32_t height, int depth, uint32_t bands) {
  if (bands == 0 || !xenos_bands_plan(plan, width, height, depth)) return 0;
  plan->bandRows = roundUp((height + bands - 1) / bands, XENOS_BAND_ALIGN);
  plan->bands = (height + plan->bandRows - 1) / plan->bandRows;
  plan->tilesPerBand = plan->edramPitch / XENOS_EDRAM_TILE_WIDTH * (plan->bandRows / XENOS_EDRAM_TILE_HEIGHT);
  plan->depthTile = depth ? plan->tilesPerBand : 0;
  return (depth ? 2 : 1) * plan->tilesPerBand <= XENOS_EDRAM_TILES;
}

uint32_t xenos_band_top(const XenosBands *plan, uint32_t band) {
  return band * plan->bandRows;
}

uint32_t xenos_band_height(const XenosBands *plan, uint32_t band) {
  uint32_t top = xenos_band_top(plan, band), rest = plan->height - top;
  return rest < plan->bandRows ? rest : plan->bandRows;
}

void xenos_band_begin(XenosCmd *cmd, const XenosBands *plan, uint32_t band) {
  float halfWidth = plan->width * 0.5f, halfHeight = plan->height * 0.5f, top = (float)xenos_band_top(plan, band);
  xenos_type0(cmd, XENOS_REG_RB_SURFACE_INFO, plan->depth ? 3 : 2);
  xenos_put(cmd, plan->edramPitch | (plan->depth ? plan->edramPitch << 18 : 0));
  xenos_put(cmd, plan->colorTile);
  if (plan->depth) xenos_put(cmd, plan->depthTile);
  /* The full picture's viewport, moved up by the band's first row. */
  xenos_type3(cmd, XENOS_OP_SET_CONSTANT, 5);
  xenos_put(cmd, (4 << 16) | (XENOS_REG_PA_CL_VPORT_XSCALE - 0x2000));
  xenos_put(cmd, xenos_float(halfWidth));
  xenos_put(cmd, xenos_float(halfWidth));
  xenos_put(cmd, xenos_float(-halfHeight));
  xenos_put(cmd, xenos_float(halfHeight - top));
  xenos_scissors(cmd, plan->width, xenos_band_height(plan, band));
  xenos_edram_mode(cmd, XENOS_EDRAM_COLOR_DEPTH);
}

void xenos_band_resolve(XenosCmd *cmd, const XenosBands *plan, uint32_t band, uint32_t dest) {
  uint32_t rows = roundUp(xenos_band_height(plan, band), XENOS_RESOLVE_ALIGN);
  uint32_t columns = roundUp(plan->width, XENOS_RESOLVE_ALIGN);
  /* The resolve rectangle covers the band, in whole blocks of 8 x 8: its own viewport. The EDRAM pitch is a multiple of
     80 and a band's tiles of 16 rows, so the extra pixels exist. */
  xenos_viewport(cmd, columns, rows);
  xenos_scissors(cmd, columns, rows);
  xenos_edram_mode(cmd, XENOS_EDRAM_COPY);
  xenos_resolve_target(cmd, dest + xenos_band_top(plan, band) * plan->destPitch * 4, plan->destPitch,
                       (rows + XENOS_BAND_ALIGN - 1) / XENOS_BAND_ALIGN * XENOS_BAND_ALIGN, XENOS_RESOLVE_CONVERT,
                       XENOS_RESOLVE_FORMAT);
  xenos_draw(cmd, XENOS_PRIM_RECTLIST, 3);
  xenos_wait_idle(cmd);
}
