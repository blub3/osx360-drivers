//
//  XenosGPUClient.hpp
//  GPU client of XenosGPU for any process (GPU plan steps 1.3, 1.4). Interface in XenosGPUProtocol.h.
//

#ifndef XenosGPUClient_hpp
#define XenosGPUClient_hpp

#include <IOKit/IOUserClient.h>
#include "XenosGPUProtocol.h"
#include "XenosCachedReadbackPolicy.h"

class XenosGPU;

class XenosGPUClient : public IOUserClient {
  OSDeclareDefaultStructors(XenosGPUClient);
  typedef IOUserClient super;

public:
  bool initWithTask(task_t owningTask, void *securityToken, UInt32 type, OSDictionary *properties);
  bool start(IOService *provider);
  IOReturn clientClose(void);
  IOExternalMethod *getTargetAndMethodForIndex(IOService **target, UInt32 index);
  IOReturn clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory);
  IOMemoryMap *mapClientMemory(IOOptionBits type, task_t task, IOOptionBits flags, IOVirtualAddress address);

  IOReturn allocate(void *bytes, void *flags, void *handle, void *gpuAddress, void *allocated, void *);
  IOReturn release(void *handle, void *, void *, void *, void *, void *);
  IOReturn heapStatistics(void *heapBytes, void *freeBytes, void *allocations, void *largestFree, void *, void *);
  IOReturn submit(void *handle, void *offset, void *words, void *sequence, void *reason, void *word);
  IOReturn wait(void *sequence, void *timeoutMS, void *completed, void *elapsedUS, void *, void *);
  IOReturn lastRefusal(void *reason, void *word, void *detail, void *, void *, void *);
  IOReturn status(void *lost, void *frames, void *completed, void *, void *, void *);
  IOReturn screen(void *operation, void *argument, void *value, void *, void *, void *);
  IOReturn pointer(void *operation, void *xy, void *wh, void *value, void *, void *);   // b07
  IOReturn scanoutTest(void *operation, void *fence, void *, void *, void *, void *);

private:
  XenosGPU *_gpu;
  UInt32    _lastReason, _lastWord, _lastDetail;
  bool      _allowCachedReadback;
  bool      _allowScanoutTest;
  bool      _allowLiveArm;
  UInt32    _windowServerPID;
  UInt32    _screenWindowServerPID;   // B-01: set for the WindowServer process whatever the test keys say
  bool      _screenAdministrator;
  bool      _screenConsoleUser;       // 0.0.6d6: kIOClientPrivilegeLocalUser (XenosFullScreen.h, xenosFullScreenMayAttach)
  XenosCachedReadbackPolicy _cachedReadback;   /* who may allocate cached-readback memory (G4b, h5) */
};

#endif
