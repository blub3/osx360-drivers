//
//  XenosGPUClient.cpp
//  GPU client of XenosGPU for any process: GPU memory (step 1.3), command submission with the
//  address check and fence waits (step 1.4).
//

#include "XenosGPUClient.hpp"
#include "XenosGPU.hpp"

OSDefineMetaClassAndStructors(XenosGPUClient, IOUserClient);

bool XenosGPUClient::initWithTask(task_t owningTask, void *securityToken, UInt32 type, OSDictionary *properties) {
  _gpu = NULL;
  _lastReason = _lastWord = _lastDetail = 0;
  return super::initWithTask(owningTask, securityToken, type, properties);
}

bool XenosGPUClient::start(IOService *provider) {
  _gpu = OSDynamicCast(XenosGPU, provider);
  return _gpu != NULL && super::start(provider);
}

IOReturn XenosGPUClient::clientClose(void) {
  UInt32 freed = _gpu != NULL ? _gpu->freeAllMemory(this) : 0;
  if (freed != 0) {
    IOLog("XenosGPU: client closed holding %lu allocations; freed once idle and unmapped\n",
          (unsigned long)freed);
  }
  terminate();
  return kIOReturnSuccess;
}

IOExternalMethod *XenosGPUClient::getTargetAndMethodForIndex(IOService **target, UInt32 index) {
  static IOExternalMethod methods[kXenosGPUClientMethodCount] = {
    { NULL, (IOMethod)&XenosGPUClient::allocate,       kIOUCScalarIScalarO, 2, 3 },
    { NULL, (IOMethod)&XenosGPUClient::release,        kIOUCScalarIScalarO, 1, 0 },
    { NULL, (IOMethod)&XenosGPUClient::heapStatistics, kIOUCScalarIScalarO, 0, 4 },
    { NULL, (IOMethod)&XenosGPUClient::submit,         kIOUCScalarIScalarO, 3, 3 },
    { NULL, (IOMethod)&XenosGPUClient::wait,           kIOUCScalarIScalarO, 2, 2 },
    { NULL, (IOMethod)&XenosGPUClient::lastRefusal,    kIOUCScalarIScalarO, 0, 3 },
    { NULL, (IOMethod)&XenosGPUClient::status,         kIOUCScalarIScalarO, 0, 3 },
  };
  if (index >= kXenosGPUClientMethodCount) {
    return NULL;
  }
  *target = this;
  return &methods[index];
}

IOReturn XenosGPUClient::clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory) {
  if (type == kXenosGPUFenceMemory) {
    IOMemoryDescriptor *page = _gpu->fenceMemory();
    if (page == NULL) {
      *memory = NULL;
      return kIOReturnNotReady;
    }
    page->retain();
    *memory = page;
    *options |= kIOMapReadOnly | kIOMapInhibitCache;
    return kIOReturnSuccess;
  }
  *memory = _gpu->memoryForHandle(this, type);
  if (*memory == NULL) {
    return kIOReturnNotFound;
  }
  *options |= kIOMapInhibitCache;
  return kIOReturnSuccess;
}

IOReturn XenosGPUClient::allocate(void *bytes, void *flags, void *handle, void *gpuAddress, void *allocated, void *) {
  if (flags != NULL) {
    return kIOReturnBadArgument;
  }
  return _gpu->allocateMemory(this, (UInt32)(uintptr_t)bytes, (UInt32 *)handle, (UInt32 *)gpuAddress,
                              (UInt32 *)allocated);
}

IOReturn XenosGPUClient::release(void *handle, void *, void *, void *, void *, void *) {
  return _gpu->freeMemory(this, (UInt32)(uintptr_t)handle);
}

IOReturn XenosGPUClient::heapStatistics(void *heapBytes, void *freeBytes, void *allocations, void *largestFree,
                                        void *, void *) {
  _gpu->heapStatistics((UInt32 *)heapBytes, (UInt32 *)freeBytes, (UInt32 *)allocations, (UInt32 *)largestFree);
  return kIOReturnSuccess;
}

IOReturn XenosGPUClient::submit(void *handle, void *offset, void *words, void *sequence, void *reason, void *word) {
  UInt32 detail = 0;
  IOReturn status = _gpu->submitCommands(this, (UInt32)(uintptr_t)handle, (UInt32)(uintptr_t)offset,
                                         (UInt32)(uintptr_t)words, (UInt32 *)sequence, (UInt32 *)reason,
                                         (UInt32 *)word, &detail);
  if (*(UInt32 *)reason != 0) {
    _lastReason = *(UInt32 *)reason;
    _lastWord = *(UInt32 *)word;
    _lastDetail = detail;
  }
  return status;
}

IOReturn XenosGPUClient::lastRefusal(void *reason, void *word, void *detail, void *, void *, void *) {
  *(UInt32 *)reason = _lastReason;
  *(UInt32 *)word = _lastWord;
  *(UInt32 *)detail = _lastDetail;
  return kIOReturnSuccess;
}

IOReturn XenosGPUClient::status(void *lost, void *frames, void *completed, void *, void *, void *) {
  _gpu->gpuStatus((UInt32 *)lost, (UInt32 *)frames, (UInt32 *)completed);
  return kIOReturnSuccess;
}

IOReturn XenosGPUClient::wait(void *sequence, void *timeoutMS, void *completed, void *elapsedUS, void *, void *) {
  return _gpu->waitFence((UInt32)(uintptr_t)sequence, (UInt32)(uintptr_t)timeoutMS, (UInt32 *)elapsedUS,
                         (UInt32 *)completed);
}
