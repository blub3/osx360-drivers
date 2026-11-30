/*
 * xenos_2d_catalog.h
 * libxenos: the 2D tests of the catalog (GPU plan step 2.5): Copy and Overlapping copy. Copy in tiles is a driver test.
 */

#ifndef xenos_2d_catalog_h
#define xenos_2d_catalog_h

#include "xenos_tests.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t xenos_build_Copy2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Copy2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);
uint32_t xenos_build_Scroll2D(const XenosTestMemory *memory, uint32_t seed, XenosCmd *cmd);
int xenos_verify_Scroll2D(const XenosTestMemory *memory, uint32_t seed, XenosTestReport *report);

/* The colour a picture starts with: which 0 the destination, 1 the source. 4 x 4 blocks of colour, pixel x, y of a side. */
uint32_t xenos_2d_pattern(uint32_t seed, uint32_t which, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif
