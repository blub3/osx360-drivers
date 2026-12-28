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
class XenosAccelQuery;

class XenosAccel : public IOAccelerator {
  OSDeclareDefaultStructors(XenosAccel);
  typedef IOAccelerator super;

public:
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free();
  IOReturn newUserClient(task_t task, void *token, UInt32 type, OSDictionary *properties, IOUserClient **client);

  // For the query client: the shape of the surface that this task holds (XenosSurfaceQuery.h).
  IOReturn shapeFor(task_t task, UInt32 id, unsigned char *out, UInt32 *size);
  bool queryClosed(XenosAccelQuery *query);

  // For the surface client.
  bool acceptsShapes() const { return _acceptShapes; }
  void lock() { IOLockLock(_lock); }
  void unlock() { IOLockUnlock(_lock); }
  bool surfaceClosed(XenosAccelSurface *surface);   // true the first time for this client
  // 2026-12-13 (decision 34: on a level 2 boot these lines pushed XenosGPU's gate and training lines and vm_page_bootstrap
  // out of the kernel buffer): one budget for every per-client line (opens, refusals, calls, queries, closes), the
  // personality's number XenosAccelLogLines (8 if absent); true while some is left, one line when it runs out.
  bool logLine();
  // 2026-12-15 (decision 54, the surface log; off unless XenosAccelSurfaceLog is set with XenosAccelSurface): further
  // surface clients are taken while one is held, with any ID and mode, and only logged. Their lines have a budget of
  // their own, XenosAccelSurfaceLogLines (400 if absent), at most kSurfaceLogPerSecond a second; true if this one may
  // be written (after a line that says how many the rate left out, if any).
  bool surfaceLog() const { return _logSurfaces; }
  bool surfaceLogLine();
  bool furtherClosed(XenosAccelSurface *surface);   // true the first time for this further client

private:
  static bool framebufferMatched(void *target, void *reference, IOService *service);
  bool keySet(const char *key);
  void associate(IOService *framebuffer);
  void withdraw(IOService *framebuffer);
  bool publishExtras(IOService *framebuffer);
  IOReturn openSurface(task_t task, void *token, UInt32 type, OSDictionary *properties, SInt32 number,
                       IOUserClient **client);
  IOReturn openQuery(task_t task, void *token, UInt32 type, OSDictionary *properties, IOUserClient **client);

  IONotifier *_notifier;
  IOService *_framebuffer;
  IOLock *_lock;                      // the members below and the state of the surface client
  XenosAccelSurface *_surface;        // the one open surface client (no reference: it says when it closes)
  XenosAccelQuery *_query;            // the one open query client (no reference)
  SInt32 _opens;                      // requests to open this service
  SInt32 _surfacesOpened, _surfacesClosed;
  SInt32 _queriesOpened, _queriesClosed;
  bool _acceptSurface, _acceptShapes, _acceptQuery; // the keys, read at start
  UInt32 _logLines, _logged;          // XenosAccelLogLines and the per-client lines written (under _lock)
  bool _logSurfaces;                  // XenosAccelSurfaceLog (with XenosAccelSurface), read at start
  UInt32 _surfaceLogLines, _surfaceLogged, _surfaceLogDropped, _surfaceLogSkipped;  // under _lock
  UInt32 _surfaceLogWindow, _surfaceLogInWindow;                                    // time base, lines in it
  SInt32 _furtherOpened, _furtherClosed;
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

  task_t owner() const { return _task; }
  // The surface log (only with the accelerator's XenosAccelSurfaceLog): called once, in the opening task, before the
  // client is given out. further: opened while another surface client is held.
  void logAs(SInt32 number, bool further);
  bool further() const { return _further; }
  const char *name() const { return _name; }
  int process() const { return _process; }
  bool endFurther();                    // with the accelerator's lock held: true the first time
  // With the accelerator's lock held: the answer for the query client. Its bytes, or 0.
  IOReturn describe(UInt32 id, unsigned char *out, UInt32 *size);

private:
  UInt32 count(UInt32 method);
  void closed();

  task_t _task;                       // compared only, no reference
  int _process;
  XenosAccel *_accel;
  bool _identified;
  UInt32 _id;
  unsigned char *_region;             // the last accepted region, kXenosSurfaceQueryHeader... (4,096 bytes)
  UInt32 _regionBytes, _sequence;
  XenosSurfaceShape _shape;
  UInt32 _calls, _perMethod[kXenosSurfaceMethods + 1];  // the last one: all other numbers
  bool _logged, _further, _furtherOpen, _idLogged;      // the surface log (all false without it)
  SInt32 _number;                       // the open's number
  char _name[17];                       // the opening process's name (p_comm, 16 characters at most)
};

// Type kXenosSurfaceQueryClient: says the shape of the surface that its own task holds. No memory, nothing is changed.
class XenosAccelQuery : public IOUserClient {
  OSDeclareDefaultStructors(XenosAccelQuery);
  typedef IOUserClient super;

public:
  bool initWithTask(task_t task, void *token, UInt32 type, OSDictionary *properties);
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free();
  IOReturn clientClose();
  IOExternalMethod *getTargetAndMethodForIndex(IOService **target, UInt32 index);
  IOReturn clientMemoryForType(UInt32 type, IOOptionBits *options, IOMemoryDescriptor **memory);

  IOReturn shape(void *id, void *out, void *size, void *, void *, void *);

private:
  void closed();

  task_t _task;                       // compared only, no reference
  int _process;
  XenosAccel *_accel;
  UInt32 _calls;
};

#endif
