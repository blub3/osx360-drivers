//
//  XenosGPUClient.cpp
//  GPU client of XenosGPU for any process: GPU memory (step 1.3), command submission with the
//  address check and fence waits (step 1.4).
//

#include "XenosGPUClient.hpp"
#include "XenosGPU.hpp"
#include <kern/task.h>

extern "C" int proc_selfpid(void);
extern "C" void proc_selfname(char *, int);

// 0.0.6d8: Tiger's kIOClientPrivilegeConsoleUser (IOKitKeysPrivate.h of xnu-792.24.17, not in the SDK's IOKitKeys.h).
static const char *const kXenosPrivilegeConsoleUser = "console";
static UInt32 gFullScreenAttachRefusals = 0;     // the refused full-screen attaches logged (at most 20 a boot)

OSDefineMetaClassAndStructors(XenosGPUClient, IOUserClient);

bool XenosGPUClient::initWithTask(task_t owningTask, void *securityToken, UInt32 type, OSDictionary *properties) {
  _gpu = NULL;
  _lastReason = _lastWord = _lastDetail = 0;
  _allowCachedReadback = _allowScanoutTest = _allowLiveArm =
      clientHasPrivilege(securityToken, kIOClientPrivilegeAdministrator) == kIOReturnSuccess;
  _windowServerPID = 0;
  _screenWindowServerPID = 0;
  _screenAdministrator = clientHasPrivilege(securityToken, kIOClientPrivilegeAdministrator) == kIOReturnSuccess;
  if (owningTask != NULL && owningTask == current_task()) {
    char name[32] = {0};
    proc_selfname(name, sizeof(name));
    const int pid = proc_selfpid();
    if (pid > 0 && !strcmp(name, "WindowServer")) _windowServerPID = _screenWindowServerPID = (UInt32)pid;
  }
  _cachedReadback.administrator = _allowCachedReadback;
  _cachedReadback.administratorKey = _cachedReadback.windowServerKey = false;
  _cachedReadback.windowServerPID = _windowServerPID;   /* kept apart from the scanout grant, which start() may clear */
  return super::initWithTask(owningTask, securityToken, type, properties);
}

bool XenosGPUClient::start(IOService *provider) {
  _gpu = OSDynamicCast(XenosGPU, provider);
  _allowCachedReadback = _allowCachedReadback && _gpu != NULL && _gpu->getProperty("XenosGPUCachedReadback") == kOSBooleanTrue;
  _cachedReadback.administratorKey = _gpu != NULL && _gpu->getProperty("XenosGPUCachedReadback") == kOSBooleanTrue;
  _cachedReadback.windowServerKey = _gpu != NULL && _gpu->getProperty("XenosGPUCachedReadbackWindowServer") == kOSBooleanTrue;
  _allowScanoutTest = _allowScanoutTest && _gpu != NULL && _gpu->getProperty("XenosGPUCompositorScanoutTest") == kOSBooleanTrue;
  const bool live = _gpu != NULL && _gpu->getProperty("XenosGPULiveScanoutTest") == kOSBooleanTrue;
  _allowLiveArm = _allowLiveArm && live;
  if (!live) _windowServerPID = 0;
  return _gpu != NULL && super::start(provider);
}

IOReturn XenosGPUClient::clientClose(void) {
  if (_gpu != NULL) _gpu->closeScanoutTest(this);    /* a scanout test or the screen surface (B-01) of this client */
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
    { NULL, (IOMethod)&XenosGPUClient::scanoutTest,    kIOUCScalarIScalarO, 2, 0 },
    { NULL, (IOMethod)&XenosGPUClient::screen,         kIOUCScalarIScalarO, 2, 1 },
    { NULL, (IOMethod)&XenosGPUClient::pointer,        kIOUCScalarIScalarO, 3, 1 },
  };
  if (index >= kXenosGPUClientMethodCount) {
    return NULL;
  }
  *target = this;
  return &methods[index];
}

IOReturn XenosGPUClient::scanoutTest(void *operation, void *fence, void *, void *, void *, void *) {
  const UInt32 op = (UInt32)(uintptr_t)operation;
  if (op == kXenosGPUScanoutArmLive) {
    if (!_allowLiveArm) return kIOReturnNotPermitted;
  } else if (op == kXenosGPUScanoutAcquire) {
    if (!_allowScanoutTest) return kIOReturnNotPermitted;
  } else if (op == kXenosGPUScanoutAcquireLive || op == kXenosGPUScanoutSecondArmed || !_allowScanoutTest) {
    if (_windowServerPID == 0 || _windowServerPID != (UInt32)proc_selfpid()) return kIOReturnNotPermitted;
  }
  return _gpu->scanoutTest(this, op, (UInt32)(uintptr_t)fence, _windowServerPID);
}

// B-01: attach only from the WindowServer process with XenosGPUScreen, or from an administrator client with
// XenosGPUScreenTest; the other operations are checked against the owner in the kernel.
IOReturn XenosGPUClient::screen(void *operation, void *argument, void *value, void *, void *, void *) {
  const UInt32 op = (UInt32)(uintptr_t)operation;
  // The full-screen test (XenosGPU_FullScreen.cpp): only with XenosGPUFullScreenTest. 0.0.6d13 (K10): without the key a
  // full-screen attach is refused, no longer taken as the screen surface's (XenosFullScreen.h, xenosFullScreenAttachRoute).
  const int route = op != kXenosGPUScreenAttach ? kXenosAttachScreenSurface :
      xenosFullScreenAttachRoute(((UInt32)(uintptr_t)argument & kXenosFullScreenAttach) != 0,
                                 _gpu->getProperty("XenosGPUFullScreenTest") == kOSBooleanTrue);
  if (route == kXenosAttachRefused) {
    if (gFullScreenAttachRefusals < 20) {
      gFullScreenAttachRefusals++;
      IOLog("XenosGPU: full screen attach refused for pid %d: XenosGPUFullScreenTest is not true\n", proc_selfpid());
    }
    *(UInt32 *)value = 0;
    return kIOReturnNotPermitted;
  }
  if (route == kXenosAttachFullScreen) {
    *(UInt32 *)value = 0;
    const bool userKey = _gpu->getProperty("XenosGPUFullScreenUser") == kOSBooleanTrue;
    // 0.0.6d8: the right read now, for the calling task (XenosFullScreen.h, xenosFullScreenMayAttach).
    const bool administrator = clientHasPrivilege(current_task(), kIOClientPrivilegeAdministrator) == kIOReturnSuccess;
    const bool consoleUser = !administrator && userKey &&
                             clientHasPrivilege(current_task(), kXenosPrivilegeConsoleUser) == kIOReturnSuccess;
    const bool screenTest = _gpu->getProperty("XenosGPUScreenTest") == kOSBooleanTrue;
    if (!xenosFullScreenMayAttach(administrator, consoleUser, userKey) || !screenTest) {
      if (gFullScreenAttachRefusals < 20) {
        gFullScreenAttachRefusals++;
        IOLog("XenosGPU: full screen attach refused for pid %d: %s\n", proc_selfpid(),
              !screenTest ? "XenosGPUScreenTest is not true" :
              !userKey ? "not root (no XenosGPUFullScreenUser)" : "not root, and its user is not the console's user now");
      }
      return kIOReturnNotPermitted;
    }
    const IOReturn result = _gpu->fullScreenAttach(this, (UInt32)(uintptr_t)argument, (UInt32 *)value);
    if (!administrator)
      IOLog("XenosGPU: full screen attach by a console user's process (pid %d, XenosGPUFullScreenUser): 0x%08x\n",
            proc_selfpid(), result);
    return result;
  }
  bool allowed = false;
  if (op == kXenosGPUScreenAttach) {
    const bool windowServer = _screenWindowServerPID != 0 && _screenWindowServerPID == (UInt32)proc_selfpid() &&
                              _gpu->getProperty("XenosGPUScreen") == kOSBooleanTrue;
    const bool test = _screenAdministrator && _gpu->getProperty("XenosGPUScreenTest") == kOSBooleanTrue;
    allowed = windowServer || test;
  }
  *(UInt32 *)value = 0;
  return _gpu->screen(this, op, (UInt32)(uintptr_t)argument, (UInt32 *)value, allowed);
}

// b07: the pointer hold, for the clients that may attach the screen surface (XenosGPUProtocol.h, XenosPointerHold.h).
IOReturn XenosGPUClient::pointer(void *operation, void *xy, void *wh, void *value, void *, void *) {
  const bool windowServer = _screenWindowServerPID != 0 && _screenWindowServerPID == (UInt32)proc_selfpid() &&
                            _gpu->getProperty("XenosGPUScreen") == kOSBooleanTrue;
  const bool test = _screenAdministrator && _gpu->getProperty("XenosGPUScreenTest") == kOSBooleanTrue;
  *(UInt32 *)value = 0;
  if (!windowServer && !test) return kIOReturnNotPermitted;
  return _gpu->pointerHold(this, (UInt32)(uintptr_t)operation, (UInt32)(uintptr_t)xy, (UInt32)(uintptr_t)wh, (UInt32 *)value);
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
  bool cachedReadback = false;
  *memory = _gpu->memoryForHandle(this, type, &cachedReadback);
  if (*memory == NULL) {
    return kIOReturnNotFound;
  }
  *options |= cachedReadback ? kIOMapCopybackCache | kIOMapReadOnly : kIOMapInhibitCache;
  return kIOReturnSuccess;
}

IOMemoryMap *XenosGPUClient::mapClientMemory(IOOptionBits type, task_t task, IOOptionBits flags, IOVirtualAddress address) {
  IOOptionBits options = 0;
  IOMemoryDescriptor *memory = NULL;
  if (clientMemoryForType(type, &options, &memory) != kIOReturnSuccess) return NULL;
  IOOptionBits userOptions = flags & kIOMapUserOptionsMask;
  // Tiger normally takes cache flags from the caller. A G4b allocation must never acquire
  // an uncached alias. Its read-only flag is already outside the user option mask.
  if ((options & kIOMapCacheMask) == kIOMapCopybackCache)
    userOptions = (userOptions & ~kIOMapCacheMask) | kIOMapCopybackCache;
  IOMemoryMap *mapping = memory->map(task, address, (options & ~kIOMapUserOptionsMask) | userOptions);
  memory->release();
  return mapping;
}

IOReturn XenosGPUClient::allocate(void *bytes, void *flags, void *handle, void *gpuAddress, void *allocated, void *) {
  const UInt32 requested = (UInt32)(uintptr_t)flags;
  if (requested != 0 && requested != kXenosGPUAllocateCachedReadback) return kIOReturnBadArgument;
  if (requested && !_cachedReadback.allowed((UInt32)proc_selfpid())) return kIOReturnNotPermitted;   /* G4b and h5 */
  const bool logTail = requested == 0 && _allowCachedReadback && _gpu->getProperty("XenosGPULogAllocationTail") == kOSBooleanTrue;
  return _gpu->allocateMemory(this, (UInt32)(uintptr_t)bytes, requested != 0, logTail, (UInt32 *)handle,
                              (UInt32 *)gpuAddress, (UInt32 *)allocated);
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
                         (UInt32 *)completed, this);
}
