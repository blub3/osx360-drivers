//
//  XenosAccel.hpp
//  The accelerator nub of XenosAccel.cpp, and its surface client (XenosAccelSurface.cpp).
//

#ifndef XenosAccel_hpp
#define XenosAccel_hpp

#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/graphics/IOAccelerator.h>
#include "xenos_surface_check.h"

class XenosAccelSurface;

class XenosAccel : public IOAccelerator {
  OSDeclareDefaultStructors(XenosAccel);
  typedef IOAccelerator super;

public:
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free();
  IOReturn newUserClient(task_t task, void *token, UInt32 type, OSDictionary *properties, IOUserClient **client);

  // For the surface client.
  bool acceptsShapes() const { return _acceptShapes; }
  void lock() { IOLockLock(_lock); }
  void unlock() { IOLockUnlock(_lock); }
  bool surfaceClosed(XenosAccelSurface *surface);   // true the first time for this client

private:
  static bool framebufferMatched(void *target, void *reference, IOService *service);
  bool keySet(const char *key);
  void associate(IOService *framebuffer);
  void withdraw(IOService *framebuffer);
  bool publishExtras(IOService *framebuffer);
  IOReturn openSurface(task_t task, void *token, UInt32 type, OSDictionary *properties, SInt32 number,
                       IOUserClient **client);

  IONotifier *_notifier;
  IOService *_framebuffer;
  IOLock *_lock;                      // the members below and the state of the surface client
  XenosAccelSurface *_surface;        // the one open surface client (no reference: it says when it closes)
  SInt32 _opens;                      // requests to open this service
  SInt32 _surfacesOpened, _surfacesClosed;
  bool _acceptSurface, _acceptShapes; // the two keys, read at start
  OSDictionary *_plugIns;             // set and still ours: the dictionary we published
  OSObject *_revision;
  char _path[512];
};

// Type 0 (kIOAccelSurfaceClientType): takes WindowServer's ID and mode, and shapes with their key. No memory, no
// locks, no flush: whoever asks for those is refused and goes on in software.
class XenosAccelSurface : public IOUserClient {
  OSDeclareDefaultStructors(XenosAccelSurface);
  typedef IOUserClient super;

public:
  bool initWithTask(task_t task, void *token, UInt32 type, OSDictionary *properties);
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free();
  IOReturn clientClose();
  IOExternalMethod *getTargetAndMethodForIndex(IOService **target, UInt32 index);
  IOReturn clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory);

  IOReturn setIDMode(void *id, void *mode, void *, void *, void *, void *);
  IOReturn setShape(void *options, void *index, void *region, void *length, void *, void *);

private:
  UInt32 count(UInt32 method);
  void closed();

  task_t _task;                       // compared only, no reference
  int _process;
  XenosAccel *_accel;
  bool _identified;
  XenosSurfaceShape _shape;
  UInt32 _calls, _perMethod[kXenosSurfaceMethods + 1];  // the last one: all other numbers
};

#endif
