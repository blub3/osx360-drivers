/*
 * xenos_band_tests.h
 * libxenos: a scene of rectangles with depth, drawn in bands (GPU plan step 2.4). Used by the host model and
 * by the test on the Xbox.
 */

#ifndef xenos_band_tests_h
#define xenos_band_tests_h

#include "xenos_bands.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { XENOS_BAND_RECTS = 48, XENOS_BAND_VERTEX_BYTES = 32 * 6 * (XENOS_BAND_RECTS + 1) };

/* A rectangle in pixels (right and bottom exclusive), its depth in 1/1024 and its colour. Rectangles are drawn in
   order; the nearer one wins wherever they overlap. */
typedef struct { uint32_t left, top, right, bottom, depth, color; } XenosBandRect;

typedef struct { uint32_t count; XenosBandRect rects[XENOS_BAND_RECTS]; uint32_t background; } XenosBandScene;

typedef struct {
  uint32_t gpu;                      /* of one allocation */
  volatile uint32_t *cpu;
  uint32_t rectOffset, vertexOffset, destOffset;   /* bytes, 4 KiB aligned; sizes: 4 KiB, 64 KiB, plan.destBytes */
} XenosBandMemory;

/* A scene for a seed: random rectangles with different depths. Seed 1 has few, large ones that cross the band borders. */
void xenos_band_scene(XenosBandScene *scene, const XenosBands *plan, uint32_t seed);
/* Writes the vertices and the whole batch. Returns the number of words, 0 on overflow. */
uint32_t xenos_band_build(const XenosBandMemory *m, const XenosBands *plan, const XenosBandScene *scene, XenosCmd *cmd);
/* The expected colour of a pixel (ARGB): the nearest rectangle, or without depth the last drawn. */
uint32_t xenos_band_expected(const XenosBands *plan, const XenosBandScene *scene, uint32_t x, uint32_t y);
/* Word of a pixel in the resolved picture. */
uint32_t xenos_band_word(const XenosBands *plan, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif
