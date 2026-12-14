//
//  XenosAccelQuery.cpp
//  The query client of XenosAccel (GPU driver plan, step 4.3, g2b): tells the task that holds the surface client what
//  shape it has, because the parameters of the drawable say only an ID (docs/gpu-tiger-gl-stack.md, "Drawing one update
//  with GL"). Off without the key XenosAccelSurfaceQuery.
//

#include "XenosAccel.hpp"
#include <kern/task.h>

extern "C" int proc_selfpid(void);      // com.apple.kpi.bsd

enum { kLoggedQueries = 16 };
static const UInt32 kAnySize = 0xffffffff;

OSDefineMetaClassAndStructors(XenosAccelQuery, IOUserClient);

bool XenosAccelQuery::initWithTask(task_t task, void *token, UInt32 type, OSDictionary *properties) {
  _task = NULL;
  _process = 0;
  _accel = NULL;
  _calls = 0;
  if (!super::initWithTask(task, token, type, properties))
    return false;
  _task = task;
  _process = proc_selfpid();
  return true;
}

bool XenosAccelQuery::start(IOService *provider) {
  XenosAccel *accel = OSDynamicCast(XenosAccel, provider);
  if (accel == NULL || !super::start(provider))
    return false;
  accel->retain();                      // clientClose can come after the accelerator is gone
  _accel = accel;
  return true;
}

void XenosAccelQuery::closed() {
  if (_accel != NULL && _accel->queryClosed(this) && _accel->logLine())
    IOLog("XenosAccel: query of process %d closed, %lu calls\n", _process, (unsigned long)_calls);
}

IOReturn XenosAccelQuery::clientClose() {
  closed();
  terminate();
  return kIOReturnSuccess;
}

void XenosAccelQuery::stop(IOService *provider) {
  closed();
  super::stop(provider);
}

void XenosAccelQuery::free() {
  if (_accel != NULL) {
    _accel->release();
    _accel = NULL;
  }
  super::free();
}

IOExternalMethod *XenosAccelQuery::getTargetAndMethodForIndex(IOService **target, UInt32 index) {
  static IOExternalMethod shapeMethod = {NULL, (IOMethod)&XenosAccelQuery::shape, kIOUCScalarIStructO, 1, kAnySize};
  if (_accel == NULL || current_task() != _task || isInactive() || index != kXenosSurfaceQueryMethod)
    return NULL;
  *target = this;
  return &shapeMethod;
}

// No memory is ever mapped.
IOReturn XenosAccelQuery::clientMemoryForType(UInt32, IOOptionBits *, IOMemoryDescriptor **memory) {
  if (memory != NULL)
    *memory = NULL;
  return kIOReturnUnsupported;
}

IOReturn XenosAccelQuery::shape(void *id, void *out, void *size, void *, void *, void *) {
  const UInt32 theID = (UInt32)(uintptr_t)id;
  UInt32 *bytes = (UInt32 *)size;
  if (out == NULL || bytes == NULL)
    return kIOReturnBadArgument;
  const IOReturn result = _accel->shapeFor(_task, theID, (unsigned char *)out, bytes);
  if (result != kIOReturnSuccess)
    *bytes = 0;
  if (_calls++ < kLoggedQueries && _accel->logLine())
    IOLog("XenosAccel: query of process %d, ID 0x%lx: 0x%x\n", _process, (unsigned long)theID, result);
  return result;
}
