/*
 * XenosSurfaceQuery.h
 * What XenosAccel's query client (key XenosAccelSurfaceQuery, GPU plan step 4.3, g2b) says about the shape of the surface
 * of the same task. The client is opened like any other of the accelerator, type kXenosSurfaceQueryClient; the only
 * method, 0 (one scalar in, structure out): the surface ID in, the answer below out. Plain C for kernel and programs.
 */
#ifndef xenos_surface_query_h
#define xenos_surface_query_h

enum {
  kXenosSurfaceQueryClient = 0x584e4753,   /* 'XNGS' */
  kXenosSurfaceQueryMethod = 0,
  kXenosSurfaceQueryHeader = 28,           /* bytes before the rectangles */
  kXenosSurfaceQueryMaxRects = 508         /* what fits into 4,096 bytes */
};
/* The answer, big endian: 4 bytes each sequence (one more with every accepted shape), options, rectangle count, x, y,
   width, height of the bounds; then 8 bytes per rectangle (x, y, width, height, 16 bits, as the caller of the shape sent
   them). Only for a full shape: at least one rectangle, none of them empty. */
#endif
