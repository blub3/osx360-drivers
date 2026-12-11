/*
 * test-gld-raster: prints what xenos_gld_read_raster reads from each state on stdin (0x8000 bytes each, big endian, as the
 * measuring GLD recorded them), one line of name=value per state, for test-gld-raster.py (roadmap G-03, run g03r).
 *   gcc -std=c99 -Wall -I XenosGLD/src -o test-gld-raster XenosGLD/test/test-gld-raster.c XenosGLD/src/xenos_gld_state.c
 */
#include "xenos_gld_state.h"
#include <stdio.h>

static uint8_t state[0x8000];

int main(void) {
  while (fread(state, 1, sizeof state, stdin) == sizeof state) {
    XenosGLDRaster r;
    xenos_gld_read_raster(state, &r);
    printf("depthfunc=%u depthmask=%u near=%.6f far=%.6f front=%u cullon=%u cullmode=%u factor=%.4f units=%.4f offsetfill=%u offsetline=%u "
           "offsetpoint=%u stencilfunc=%u stencilref=%u stencilvaluemask=%u stencilwritemask=%u sfail=%u dpfail=%u dppass=%u backfunc=%u "
           "backsfail=%u backdpfail=%u backdppass=%u equation=%u equationalpha=%u blendr=%.6f blendg=%.6f blendb=%.6f blenda=%.6f "
           "linewidth=%.4f pointsize=%.4f dither=%u clearr=%.6f clearg=%.6f clearb=%.6f cleara=%.6f cleardepth=%.6f clearstencil=%u\n",
           (unsigned)r.depthFunc, (unsigned)r.depthMask, r.depthNear, r.depthFar, (unsigned)r.frontFace, (unsigned)r.cullOn,
           (unsigned)r.cullMode, r.offsetFactor, r.offsetUnits, (unsigned)r.offsetFill, (unsigned)r.offsetLine, (unsigned)r.offsetPoint,
           (unsigned)r.stencilFunc, (unsigned)r.stencilRef, (unsigned)r.stencilValueMask, (unsigned)r.stencilWriteMask,
           (unsigned)r.stencilFail, (unsigned)r.stencilDepthFail, (unsigned)r.stencilPass, (unsigned)r.backStencilFunc,
           (unsigned)r.backStencilFail, (unsigned)r.backStencilDepthFail, (unsigned)r.backStencilPass, (unsigned)r.equationRGB,
           (unsigned)r.equationAlpha, r.blendColor[0], r.blendColor[1], r.blendColor[2], r.blendColor[3], r.lineWidth, r.pointSize,
           (unsigned)r.dither, r.clearColor[0], r.clearColor[1], r.clearColor[2], r.clearColor[3], r.clearDepth, (unsigned)r.clearStencil);
  }
  return 0;
}
