/* Compile-time comparison of xenos_surface_check.h with the 10.4 SDK; nothing to run (compile with -c on the G5). */
#include <IOKit/IOKitLib.h>
#include <IOKit/graphics/IOAccelSurfaceConnect.h>
#include "../src/xenos_surface_check.h"

#define SAME(name, a, b) typedef char name[(a) == (b) ? 1 : -1]
SAME(type, kIOAccelSurfaceClientType, 0);
SAME(setIDMode, kIOAccelSurfaceSetIDMode, kXenosSurfaceMethodSetIDMode);
SAME(setShape, kIOAccelSurfaceSetShape, kXenosSurfaceMethodSetShape);
SAME(methods, kIOAccelNumSurfaceMethods, kXenosSurfaceMethods);
SAME(mode, kIOAccelSurfaceModeColorDepth8888 | kIOAccelSurfaceModeWindowedBit, kXenosSurfaceMode);
SAME(region, sizeof(IOAccelDeviceRegion), kXenosSurfaceRegionBytes);
SAME(rectangle, sizeof(IOAccelBounds), kXenosSurfaceRectBytes);
SAME(largest, (sizeof(io_struct_inband_t) - sizeof(IOAccelDeviceRegion)) / sizeof(IOAccelBounds), kXenosSurfaceMaxRects);
SAME(options, kIOAccelSurfaceShapeNonBlockingBit | kIOAccelSurfaceShapeNonSimpleBit |
     kIOAccelSurfaceShapeIdentityScaleBit | kIOAccelSurfaceShapeFrameSyncBit | kIOAccelSurfaceShapeBeamSyncBit |
     kIOAccelSurfaceShapeStaleBackingBit | kIOAccelSurfaceShapeAssemblyBit | kIOAccelSurfaceShapeWaitEnabledBit,
     kXenosSurfaceShapeOptions);
SAME(answer, kXenosSurfaceQueryHeader + kXenosSurfaceQueryMaxRects * kXenosSurfaceRectBytes <= sizeof(io_struct_inband_t), 1);
SAME(answerFull, kXenosSurfaceQueryHeader + (kXenosSurfaceQueryMaxRects + 1) * kXenosSurfaceRectBytes > sizeof(io_struct_inband_t), 1);
