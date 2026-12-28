//
//  XenosAccelSurface.cpp
//  The surface client of XenosAccel (GPU driver plan, step 4.4, s1; docs/gpu-tiger-gl-stack.md, "The display
//  surface"). It exists so that WindowServer gets as far as starting GL at an ordinary screen update. A write lock
//  is never given: what is drawn into it would have to be flushed to the screen.
//

#include "XenosAccel.hpp"
#include <IOKit/graphics/IOAccelSurfaceConnect.h>
#include <kern/task.h>

extern "C" int proc_selfpid(void);      // com.apple.kpi.bsd

typedef char SetIDModeNumber[(int)kIOAccelSurfaceSetIDMode == (int)kXenosSurfaceMethodSetIDMode ? 1 : -1];
typedef char SetShapeNumber[(int)kIOAccelSurfaceSetShape == (int)kXenosSurfaceMethodSetShape ? 1 : -1];
typedef char MethodCount[(int)kIOAccelNumSurfaceMethods == (int)kXenosSurfaceMethods ? 1 : -1];
typedef char RegionSize[sizeof(IOAccelDeviceRegion) == kXenosSurfaceRegionBytes ? 1 : -1];
typedef char RectSize[sizeof(IOAccelBounds) == kXenosSurfaceRectBytes ? 1 : -1];

enum { kLoggedCalls = 32, kRegionBytes = 4096 };
typedef char RegionFits[(int)kRegionBytes >= (int)kXenosSurfaceRegionBytes + kXenosSurfaceMaxRects * kXenosSurfaceRectBytes ? 1 : -1];
static const UInt32 kVariableSize = 0xffffffff;   // not in the 10.4 headers, but in its kernel's check

OSDefineMetaClassAndStructors(XenosAccelSurface, IOUserClient);

bool XenosAccelSurface::initWithTask(task_t task, void *token, UInt32 type, OSDictionary *properties) {
  _task = NULL;
  _process = 0;
  _accel = NULL;
  _identified = false;
  _id = 0;
  _region = NULL;
  _regionBytes = _sequence = 0;
  bzero(&_shape, sizeof(_shape));
  _calls = 0;
  bzero(_perMethod, sizeof(_perMethod));
  if (!super::initWithTask(task, token, type, properties))
    return false;
  _region = (unsigned char *)IOMalloc(kRegionBytes);
  if (_region == NULL)
    return false;
  _task = task;
  _process = proc_selfpid();
  return true;
}

bool XenosAccelSurface::start(IOService *provider) {
  XenosAccel *accel = OSDynamicCast(XenosAccel, provider);
  if (accel == NULL || !super::start(provider))
    return false;
  accel->retain();                      // clientClose can come after the accelerator is gone
  _accel = accel;
  return true;
}

// Ends this client's claim on the accelerator, from clientClose (also when the process dies) or from stop.
void XenosAccelSurface::closed() {
  if (_accel == NULL || !_accel->surfaceClosed(this) || !_accel->logLine())
    return;
  IOLog("XenosAccel: surface of process %d closed, %lu calls\n", _process, (unsigned long)_calls);
  for (UInt32 i = 0; i <= kXenosSurfaceMethods; i++)
    if (_perMethod[i] != 0 && _accel->logLine())
      IOLog("XenosAccel: surface of process %d, method %s%lu: %lu\n", _process,
            i == kXenosSurfaceMethods ? "above " : "",
            (unsigned long)(i == kXenosSurfaceMethods ? i - 1 : i), (unsigned long)_perMethod[i]);
}

IOReturn XenosAccelSurface::clientClose() {
  closed();
  terminate();
  return kIOReturnSuccess;
}

void XenosAccelSurface::stop(IOService *provider) {
  closed();
  super::stop(provider);
}

void XenosAccelSurface::free() {
  if (_region != NULL) {
    IOFree(_region, kRegionBytes);
    _region = NULL;
  }
  if (_accel != NULL) {
    _accel->release();
    _accel = NULL;
  }
  super::free();
}

// Counts a call; its number for this client (1 is the first).
UInt32 XenosAccelSurface::count(UInt32 method) {
  _accel->lock();
  const UInt32 number = ++_calls;
  _perMethod[method < kXenosSurfaceMethods ? method : (UInt32)kXenosSurfaceMethods]++;
  _accel->unlock();
  return number;
}

IOExternalMethod *XenosAccelSurface::getTargetAndMethodForIndex(IOService **target, UInt32 index) {
  static IOExternalMethod setID = {NULL, (IOMethod)&XenosAccelSurface::setIDMode, kIOUCScalarIScalarO, 2, 0};
  static IOExternalMethod shape = {NULL, (IOMethod)&XenosAccelSurface::setShape, kIOUCScalarIStructI, 2,
                                   kVariableSize};
  if (_accel == NULL || current_task() != _task || isInactive())
    return NULL;
  if (index == kXenosSurfaceMethodSetIDMode || index == kXenosSurfaceMethodSetShape) {
    *target = this;
    return index == kXenosSurfaceMethodSetIDMode ? &setID : &shape;
  }
  const UInt32 number = count(index);
  if (number <= kLoggedCalls && _accel->logLine())
    IOLog("XenosAccel: surface call %lu: method %lu refused\n", (unsigned long)number, (unsigned long)index);
  return NULL;                          // the caller gets kIOReturnUnsupported
}

// No memory is ever mapped.
IOReturn XenosAccelSurface::clientMemoryForType(UInt32, IOOptionBits *, IOMemoryDescriptor **memory) {
  if (memory != NULL)
    *memory = NULL;
  return kIOReturnUnsupported;
}

IOReturn XenosAccelSurface::setIDMode(void *id, void *mode, void *, void *, void *, void *) {
  const UInt32 number = count(kXenosSurfaceMethodSetIDMode);
  const UInt32 theID = (UInt32)(uintptr_t)id, theMode = (UInt32)(uintptr_t)mode;
  IOReturn result = kIOReturnUnsupported;
  if (xenosSurfaceCheckID(theID, theMode) == kXenosSurfaceGood) {
    _accel->lock();
    result = _identified ? kIOReturnBusy : kIOReturnSuccess;
    if (!_identified)
      _id = theID;
    _identified = true;
    _accel->unlock();
  }
  if (number <= kLoggedCalls && _accel->logLine())
    IOLog("XenosAccel: surface call %lu: ID 0x%lx, mode 0x%lx: 0x%x\n", (unsigned long)number,
          (unsigned long)theID, (unsigned long)theMode, result);
  return result;
}

IOReturn XenosAccelSurface::describe(UInt32 id, unsigned char *out, UInt32 *size) {
  if (!_identified || id != _id)
    return kIOReturnBadArgument;
  if (_regionBytes == 0 || !xenosSurfaceIsFull(_region))
    return kIOReturnNotReady;
  const UInt32 bytes = xenosSurfaceDescribe(_sequence, &_shape, _region, _regionBytes, out, *size);
  if (bytes == 0)
    return kIOReturnNoSpace;
  *size = bytes;
  return kIOReturnSuccess;
}

IOReturn XenosAccelSurface::setShape(void *options, void *index, void *region, void *length, void *, void *) {
  const UInt32 number = count(kXenosSurfaceMethodSetShape);
  const UInt32 theOptions = (UInt32)(uintptr_t)options, theIndex = (UInt32)(uintptr_t)index;
  const UInt32 theLength = (UInt32)(uintptr_t)length;
  XenosSurfaceShape shape;
  bzero(&shape, sizeof(shape));
  const XenosSurfaceVerdict verdict =
      xenosSurfaceCheckShape(theOptions, theIndex, (const unsigned char *)region, theLength, &shape);
  IOReturn result;
  _accel->lock();
  if (!_identified) {
    result = kIOReturnNotReady;
  } else if (verdict != kXenosSurfaceGood) {
    result = kIOReturnBadArgument;
  } else if (!_accel->acceptsShapes()) {
    result = kIOReturnUnsupported;
  } else {
    _shape = shape;                     // remembered for the query client, nothing is drawn with it
    bcopy(region, _region, theLength);  // at most 4,092 bytes, checked above
    _regionBytes = theLength;
    _sequence++;
    result = kIOReturnSuccess;
  }
  _accel->unlock();
  if (number <= kLoggedCalls && _accel->logLine())
    IOLog("XenosAccel: surface call %lu: shape options 0x%lx, index %lu, %lu bytes, check %d, %u rectangles, "
          "(%d, %d) %d x %d: 0x%x\n", (unsigned long)number, (unsigned long)theOptions, (unsigned long)theIndex,
          (unsigned long)theLength, (int)verdict, shape.rects, shape.x, shape.y, shape.w, shape.h, result);
  return result;
}
