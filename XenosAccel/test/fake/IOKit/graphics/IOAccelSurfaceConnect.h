// Only what XenosAccel uses; the real numbers are compared by check-abi.c and in the kext itself.
#include "fakekit.h"
enum { kIOAccelSurfaceSetIDMode = 7, kIOAccelSurfaceSetShape = 9, kIOAccelNumSurfaceMethods = 18 };
typedef struct { SInt16 x, y, w, h; } IOAccelBounds;
typedef struct { UInt32 num_rects; IOAccelBounds bounds; } IOAccelDeviceRegion;
