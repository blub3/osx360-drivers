//
//  xenos_surface_check.h
//  What the surface client of XenosAccel accepts (GPU driver plan, step 4.4, s1). Plain C without kernel
//  calls, so that test/test-surface.c runs the same code on any computer. Numbers from the 10.4 headers
//  (IOAccelSurfaceConnect.h; test/check-abi.c compares them on the G5) and from CoreGraphics' code
//  (docs/gpu-tiger-gl-stack.md, "The display surface").
//

#ifndef xenos_surface_check_h
#define xenos_surface_check_h

#include "../../include/XenosSurfaceQuery.h"

enum {
  kXenosSurfaceMethodSetIDMode = 7,
  kXenosSurfaceMethodSetShape = 9,
  kXenosSurfaceMethods = 18,

  kXenosSurfaceMode = 0x24,             // 32 bits, windowed: WindowServer's display surface
  kXenosSurfaceMaxID = 256,             // MPAcquireSurfaceID: 1 to 256

  kXenosSurfaceRegionBytes = 12,        // rectangle count, bounds
  kXenosSurfaceRectBytes = 8,
  kXenosSurfaceMaxRects = 510,          // 4,096 bytes inline
  kXenosSurfaceShapeOptions = 0xff      // the options the 10.4 header names
};

enum XenosSurfaceVerdict {
  kXenosSurfaceGood,
  kXenosSurfaceBadID,
  kXenosSurfaceBadMode,
  kXenosSurfaceBadLength,
  kXenosSurfaceBadCount,
  kXenosSurfaceBadBounds,
  kXenosSurfaceBadRect,
  kXenosSurfaceBadIndex,
  kXenosSurfaceBadOptions
};

typedef struct {
  unsigned int rects, options;
  int x, y, w, h;
} XenosSurfaceShape;

static inline int xenosSurface16(const unsigned char *bytes) {
  const int value = bytes[0] << 8 | bytes[1];
  return value >= 0x8000 ? value - 0x10000 : value;
}

static inline enum XenosSurfaceVerdict xenosSurfaceCheckID(unsigned int id, unsigned int mode) {
  if (id < 1 || id > kXenosSurfaceMaxID)
    return kXenosSurfaceBadID;
  return mode == kXenosSurfaceMode ? kXenosSurfaceGood : kXenosSurfaceBadMode;
}

// A region as the caller sent it (big endian, 12 bytes and 8 per rectangle). Reads nothing beyond length.
// The shape is written only for a good one. Where a rectangle lies is not checked: nothing is drawn with it.
static inline enum XenosSurfaceVerdict xenosSurfaceCheckShape(unsigned int options, unsigned int index,
                                                              const unsigned char *region, unsigned int length,
                                                              XenosSurfaceShape *shape) {
  unsigned int rects, i;
  if (region == 0 || length < kXenosSurfaceRegionBytes ||
      (length - kXenosSurfaceRegionBytes) % kXenosSurfaceRectBytes != 0)
    return kXenosSurfaceBadLength;
  rects = (unsigned int)region[0] << 24 | (unsigned int)region[1] << 16 | (unsigned int)region[2] << 8 | region[3];
  if (rects > kXenosSurfaceMaxRects ||
      length != kXenosSurfaceRegionBytes + rects * kXenosSurfaceRectBytes)
    return kXenosSurfaceBadCount;
  if (index != 0)
    return kXenosSurfaceBadIndex;
  if ((options & ~(unsigned int)kXenosSurfaceShapeOptions) != 0)
    return kXenosSurfaceBadOptions;
  if (xenosSurface16(region + 8) < 1 || xenosSurface16(region + 10) < 1)
    return kXenosSurfaceBadBounds;
  for (i = 0; i < rects; i++) {         // an empty rectangle (0 x 0) is good: WindowServer's empty shape
    const unsigned char *rect = region + kXenosSurfaceRegionBytes + i * kXenosSurfaceRectBytes;
    if (xenosSurface16(rect + 4) < 0 || xenosSurface16(rect + 6) < 0)
      return kXenosSurfaceBadRect;
  }
  shape->rects = rects;
  shape->options = options;
  shape->x = xenosSurface16(region + 4);
  shape->y = xenosSurface16(region + 6);
  shape->w = xenosSurface16(region + 8);
  shape->h = xenosSurface16(region + 10);
  return kXenosSurfaceGood;
}

/* True for a shape a GLD can draw into: at least one rectangle and none of them empty. A region is as checked above. */
static inline int xenosSurfaceIsFull(const unsigned char *region) {
  const unsigned int rects = (unsigned int)region[0] << 24 | (unsigned int)region[1] << 16 | (unsigned int)region[2] << 8 | region[3];
  unsigned int i;
  if (rects < 1)
    return 0;
  for (i = 0; i < rects; i++) {
    const unsigned char *rect = region + kXenosSurfaceRegionBytes + i * kXenosSurfaceRectBytes;
    if (xenosSurface16(rect + 4) < 1 || xenosSurface16(rect + 6) < 1)
      return 0;
  }
  return 1;
}

static inline void xenosSurfacePut32(unsigned char *out, unsigned int value) {
  out[0] = (unsigned char)(value >> 24);
  out[1] = (unsigned char)(value >> 16);
  out[2] = (unsigned char)(value >> 8);
  out[3] = (unsigned char)value;
}

/* Writes the answer of the query client (include/XenosSurfaceQuery.h) and returns its bytes; 0 if it does not fit into
   size, if the shape is not full or if there are too many rectangles. Writes nothing then. */
static inline unsigned int xenosSurfaceDescribe(unsigned int sequence, const XenosSurfaceShape *shape,
                                                const unsigned char *region, unsigned int regionBytes,
                                                unsigned char *out, unsigned int size) {
  unsigned int i, bytes;
  if (!xenosSurfaceIsFull(region) || shape->rects > kXenosSurfaceQueryMaxRects ||
      regionBytes != kXenosSurfaceRegionBytes + shape->rects * kXenosSurfaceRectBytes)
    return 0;
  bytes = kXenosSurfaceQueryHeader + shape->rects * kXenosSurfaceRectBytes;
  if (size < bytes)
    return 0;
  xenosSurfacePut32(out, sequence);
  xenosSurfacePut32(out + 4, shape->options);
  xenosSurfacePut32(out + 8, shape->rects);
  xenosSurfacePut32(out + 12, (unsigned int)shape->x);
  xenosSurfacePut32(out + 16, (unsigned int)shape->y);
  xenosSurfacePut32(out + 20, (unsigned int)shape->w);
  xenosSurfacePut32(out + 24, (unsigned int)shape->h);
  for (i = 0; i < shape->rects * kXenosSurfaceRectBytes; i++)
    out[kXenosSurfaceQueryHeader + i] = region[kXenosSurfaceRegionBytes + i];
  return bytes;
}

#endif
