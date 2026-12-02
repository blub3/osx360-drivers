/* xenos_cpu_paint.h: the layers of an update drawn by the CPU with libxenos' reference (xenos_2d_reference), for the
   GPU-alone build (GPU plan step 4.3, r1; the start of r3's CPU path). Only what the decision of g1c accepts. */
#ifndef xenos_cpu_paint_h
#define xenos_cpu_paint_h
#include "xenos_display.h"
int xenos_cpu_paint(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out);
#endif
