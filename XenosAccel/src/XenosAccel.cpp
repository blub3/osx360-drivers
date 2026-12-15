//
//  XenosAccel.cpp
//  The accelerator that a program's OpenGL finds for the display (GPU driver plan, step 4.1b, second
//  part; docs/gpu-driver-plan.md). GLEngine reads IOGLBundleName, the name of the GLD, from the IOAccelerator
//  that the framebuffer's IOAccelTypes names.
//
//  Loaded by hand, never at boot, and off by default: it changes nothing without the personality key
//  XenosAccelPublish. With it, XenonFramebufferTest gets IOAccelTypes (the path of this service) and
//  IOAccelIndex, and this service gets IOGLBundleName: GLDriverXenosNone, or GLDriverXenosLog with the key
//  XenosAccelLogGLD. Exactly these are taken away again at unload. AccelCaps (which lets CoreGraphics
//  initialise GL) is set to 1 only with XenosAccelCaps as well. With XenosAccelPlugIn the framebuffer also
//  gets IOCFPlugInTypes (the null 2D plug-in XenosNull2D), with XenosAccelRevision IOAccelRevision 2; both only
//  if it had none, both taken away at unload. It does not touch the GPU.
//  User clients: none, except with XenosAccelSurface one surface client at a time (type 0, XenosAccelSurface.cpp);
//  with XenosAccelSurfaceShape as well that client accepts shapes; with XenosAccelSurfaceQuery in addition one query client
//  (type kXenosSurfaceQueryClient, XenosAccelQuery.cpp), for the task that holds the surface client only.
//  The surface log (decision 54, docs/gpusys-app-present.md; only with XenosAccelSurfaceLog and XenosAccelSurface): a
//  surface client opened while one is held is taken as a further client, not refused. It accepts any ID and mode and
//  shapes as the held one does, refuses everything else, draws nothing and never becomes the held client (the query
//  client and the GLD see only the held one). Its open, calls and close are logged with the process's name, under a
//  budget of their own (XenosAccelSurfaceLogLines, 400 if absent) and at most kSurfaceLogPerSecond lines a second; the
//  held client's open, first ID and close are logged there too. Without the key every path below is the one before it.
//
//  A running WindowServer picks the accelerator up with the next screen update and keeps it: end the GUI
//  (tools/host/xbox-gui.sh stop) before unloading if anything was drawn meanwhile.
//

#include "XenosAccel.hpp"
#include <IOKit/graphics/IOAccelClientConnect.h>

extern "C" int proc_selfpid(void);      // com.apple.kpi.bsd

static const char kTypes[] = "IOAccelTypes";
static const char kIndex[] = "IOAccelIndex";
static const char kPlugInTypes[] = "IOCFPlugInTypes";
static const char kPlugInKey[] = "ACCF0000-0000-0000-0000-000a2789904e";  // exactly as Apple writes it
static const char kPlugInName[] = "XenosNull2D.plugin";
static const char kRevision[] = "IOAccelRevision";
static const char kCaps[] = "AccelCaps";
static const char kName[] = "IOGLBundleName";

typedef char SurfaceType[kIOAccelSurfaceClientType == 0 ? 1 : -1];

// The time base, 50 MHz on this machine (as XenosGPU's waitFence counts it); no kernel import.
#ifndef XENOS_ACCEL_TICKS
static inline UInt32 accelTicks(void) {
  UInt32 ticks;
  __asm__ volatile ("mftb %0" : "=r" (ticks));
  return ticks;
}
#endif
static const UInt32 kTicksPerSecond = 50000000;
enum { kSurfaceLogPerSecond = 10, kSurfaceLogLines = 400 };

OSDefineMetaClassAndStructors(XenosAccel, IOAccelerator);

bool XenosAccel::surfaceLogLine() {
  const UInt32 now = accelTicks();
  UInt32 skipped = 0;
  bool write = false, last = false;
  lock();
  if (now - _surfaceLogWindow >= kTicksPerSecond) {
    _surfaceLogWindow = now;
    _surfaceLogInWindow = 0;
  }
  if (_surfaceLogged >= _surfaceLogLines || _surfaceLogInWindow >= kSurfaceLogPerSecond) {
    if (_surfaceLogDropped < 0xffffffff)
      _surfaceLogDropped++;
    if (_surfaceLogged < _surfaceLogLines && _surfaceLogSkipped < 0xffffffff)
      _surfaceLogSkipped++;
  } else {
    write = true;
    _surfaceLogInWindow++;
    _surfaceLogged++;
    last = _surfaceLogged == _surfaceLogLines;
    skipped = _surfaceLogSkipped;
    _surfaceLogSkipped = 0;
  }
  unlock();
  if (skipped != 0)
    IOLog("XenosAccel: surface log: %lu lines left out (%d a second at most)\n", (unsigned long)skipped,
          (int)kSurfaceLogPerSecond);
  if (last)
    IOLog("XenosAccel: surface log: the next line is the last of %lu (XenosAccelSurfaceLogLines)\n",
          (unsigned long)_surfaceLogLines);
  return write;
}

bool XenosAccel::furtherClosed(XenosAccelSurface *surface) {
  lock();
  const bool first = surface->endFurther();
  if (first)
    _furtherClosed++;
  unlock();
  return first;
}

bool XenosAccel::logLine() {
  lock();
  const UInt32 number = _logged < 0xffffffff ? ++_logged : _logged;
  unlock();
  if (number == _logLines + 1)
    IOLog("XenosAccel: %lu per-client lines written, the rest left out (XenosAccelLogLines)\n", (unsigned long)_logLines);
  return number <= _logLines;
}

bool XenosAccel::keySet(const char *key) {
  return getProperty(key) == kOSBooleanTrue;
}

bool XenosAccel::start(IOService *provider) {
  _notifier = NULL;
  _framebuffer = NULL;
  _plugIns = NULL;
  _revision = NULL;
  _opens = 0;
  _surface = NULL;
  _query = NULL;
  _surfacesOpened = _surfacesClosed = 0;
  _queriesOpened = _queriesClosed = 0;
  _logSurfaces = false;
  _surfaceLogLines = _surfaceLogged = _surfaceLogDropped = _surfaceLogSkipped = 0;
  _surfaceLogWindow = _surfaceLogInWindow = 0;
  _furtherOpened = _furtherClosed = 0;
  if ((_lock = IOLockAlloc()) == NULL)
    return false;
  if (!super::start(provider))
    return false;
  _acceptSurface = keySet("XenosAccelSurface");
  _acceptShapes = _acceptSurface && keySet("XenosAccelSurfaceShape");
  _acceptQuery = _acceptShapes && keySet("XenosAccelSurfaceQuery");
  {
    OSNumber *lines = OSDynamicCast(OSNumber, getProperty("XenosAccelLogLines"));
    _logLines = lines != NULL ? lines->unsigned32BitValue() : 8;
    _logged = 0;
  }
  if (_acceptSurface)
    IOLog("XenosAccel: surface client on, shapes %s%s\n", _acceptShapes ? "accepted" : "refused", _acceptQuery ? ", query client on" : "");
  _logSurfaces = _acceptSurface && keySet("XenosAccelSurfaceLog");
  if (_logSurfaces) {
    OSNumber *lines = OSDynamicCast(OSNumber, getProperty("XenosAccelSurfaceLogLines"));
    _surfaceLogLines = lines != NULL ? lines->unsigned32BitValue() : (UInt32)kSurfaceLogLines;
    _surfaceLogWindow = accelTicks();
    IOLog("XenosAccel: surface log on: further surface clients taken with any ID and mode, %lu lines, %d a second\n",
          (unsigned long)_surfaceLogLines, (int)kSurfaceLogPerSecond);
  }
  if (!keySet("XenosAccelPublish")) {
    IOLog("XenosAccel: loaded, publishing nothing (XenosAccelPublish is not set)\n");
    return true;
  }

  int length = sizeof(_path);
  if (!getPath(_path, &length, gIOServicePlane)) {
    IOLog("XenosAccel: no registry path, publishing nothing\n");
    return true;
  }
  const char *name = keySet("XenosAccelLogGLD") ? "GLDriverXenosLog" : "GLDriverXenosNone";
  if (!setProperty(kName, name)) {
    IOLog("XenosAccel: could not set %s, publishing nothing\n", kName);
    return true;
  }
  if (keySet("XenosAccelCaps")) {
    UInt32 caps = 1;
    if (!setProperty(kCaps, &caps, sizeof(caps))) {
      IOLog("XenosAccel: could not set %s, publishing nothing\n", kCaps);
      return true;
    }
    IOLog("XenosAccel: %s is 1\n", kCaps);
  }
  OSDictionary *matching = serviceMatching("XenonFramebufferTest");
  if (matching != NULL)
    _notifier = addNotification(gIOMatchedNotification, matching, &XenosAccel::framebufferMatched, this);
  if (_notifier == NULL)
    IOLog("XenosAccel: no notification for the framebuffer, publishing nothing\n");
  else if (_framebuffer == NULL)
    IOLog("XenosAccel: not associated yet (framebuffer absent or refused)\n");
  return true;
}

bool XenosAccel::framebufferMatched(void *target, void *, IOService *service) {
  XenosAccel *self = (XenosAccel *)target;
  if (self->_framebuffer == NULL && service != NULL)
    self->associate(service);
  return true;
}

// The 2D plug-in and the revision, only with their keys and only if the framebuffer has none. False: nothing set.
bool XenosAccel::publishExtras(IOService *framebuffer) {
  const bool plugIn = keySet("XenosAccelPlugIn"), revision = keySet("XenosAccelRevision");
  if ((plugIn && framebuffer->getProperty(kPlugInTypes) != NULL) ||
      (revision && framebuffer->getProperty(kRevision) != NULL)) {
    IOLog("XenosAccel: the framebuffer already has a plug-in or a revision, left as it is\n");
    return false;
  }
  if (plugIn) {
    OSDictionary *types = OSDictionary::withCapacity(1);
    OSString *name = OSString::withCString(kPlugInName);
    const bool ok = types != NULL && name != NULL && types->setObject(kPlugInKey, name) &&
                    framebuffer->setProperty(kPlugInTypes, types);
    if (name != NULL)
      name->release();
    if (!ok) {
      if (types != NULL)
        types->release();
      IOLog("XenosAccel: could not set %s\n", kPlugInTypes);
      return false;
    }
    _plugIns = types;                  // keeps its reference
  }
  if (revision) {
    if (!framebuffer->setProperty(kRevision, 2ULL, 32)) {
      IOLog("XenosAccel: could not set %s\n", kRevision);
      return false;
    }
    _revision = framebuffer->getProperty(kRevision);
    if (_revision != NULL)
      _revision->retain();             // to know it again at unload
  }
  if (plugIn || revision)
    IOLog("XenosAccel: %s%s%s\n", plugIn ? "plug-in " : "", plugIn ? kPlugInName : "",
          revision ? (plugIn ? ", IOAccelRevision 2" : "IOAccelRevision 2") : "");
  return true;
}

// Takes away what publishExtras set, if it is still ours.
void XenosAccel::withdraw(IOService *framebuffer) {
  if (_plugIns != NULL) {
    if (framebuffer->getProperty(kPlugInTypes) == _plugIns)
      framebuffer->removeProperty(kPlugInTypes);
    _plugIns->release();
    _plugIns = NULL;
  }
  if (_revision != NULL) {
    if (framebuffer->getProperty(kRevision) == _revision)
      framebuffer->removeProperty(kRevision);
    _revision->release();
    _revision = NULL;
  }
}

void XenosAccel::associate(IOService *framebuffer) {
  if (framebuffer->getProperty(kTypes) != NULL || framebuffer->getProperty(kIndex) != NULL) {
    IOLog("XenosAccel: the framebuffer already has an accelerator, left as it is\n");
    return;
  }
  if (!publishExtras(framebuffer)) {
    withdraw(framebuffer);
    return;
  }
  // IOAccelTypes last: it is what makes programs look at the accelerator.
  if (!framebuffer->setProperty(kIndex, 0ULL, 32)) {
    withdraw(framebuffer);
    IOLog("XenosAccel: could not set %s\n", kIndex);
    return;
  }
  if (!framebuffer->setProperty(kTypes, _path)) {
    framebuffer->removeProperty(kIndex);
    withdraw(framebuffer);
    IOLog("XenosAccel: could not set %s\n", kTypes);
    return;
  }
  framebuffer->retain();
  _framebuffer = framebuffer;
  IOLog("XenosAccel: published %s for %s\n", _path, framebuffer->getName());
}

void XenosAccel::stop(IOService *provider) {
  if (_notifier != NULL) {
    _notifier->remove();
    _notifier = NULL;
  }
  if (_framebuffer != NULL) {
    OSString *path = OSDynamicCast(OSString, _framebuffer->getProperty(kTypes));
    if (path != NULL && path->isEqualTo(_path)) {
      _framebuffer->removeProperty(kTypes);
      _framebuffer->removeProperty(kIndex);
      withdraw(_framebuffer);
      IOLog("XenosAccel: withdrawn\n");
    } else {
      IOLog("XenosAccel: the framebuffer's accelerator is not this one any more, left as it is\n");
      withdraw(_framebuffer);
    }
    _framebuffer->release();
    _framebuffer = NULL;
  }
  if (_acceptQuery)
    IOLog("XenosAccel: query clients opened %ld, closed %ld\n", (long)_queriesOpened, (long)_queriesClosed);
  if (_acceptSurface)
    IOLog("XenosAccel: surface clients opened %ld, closed %ld\n", (long)_surfacesOpened, (long)_surfacesClosed);
  if (_logSurfaces)
    IOLog("XenosAccel: surface log: further surface clients opened %ld, closed %ld; %lu lines written, %lu left out\n",
          (long)_furtherOpened, (long)_furtherClosed, (unsigned long)_surfaceLogged, (unsigned long)_surfaceLogDropped);
  super::stop(provider);
}

void XenosAccel::free() {
  if (_lock != NULL) {
    IOLockFree(_lock);
    _lock = NULL;
  }
  super::free();
}

bool XenosAccel::surfaceClosed(XenosAccelSurface *surface) {
  lock();
  const bool ours = _surface == surface;
  if (ours) {
    _surface = NULL;
    _surfacesClosed++;
  }
  unlock();
  return ours;
}

bool XenosAccel::queryClosed(XenosAccelQuery *query) {
  lock();
  const bool ours = _query == query;
  if (ours) {
    _query = NULL;
    _queriesClosed++;
  }
  unlock();
  return ours;
}

// The shape of the surface of this task. The lock covers the surface client's state; it cannot go away meanwhile,
// because it says so (surfaceClosed) under the same lock.
IOReturn XenosAccel::shapeFor(task_t task, UInt32 id, unsigned char *out, UInt32 *size) {
  IOReturn result;
  lock();
  if (_surface == NULL)
    result = kIOReturnNotReady;
  else if (_surface->owner() != task)
    result = kIOReturnNotPermitted;
  else
    result = _surface->describe(id, out, size);
  unlock();
  return result;
}

// One query client at a time, for the task that holds the surface client. On any failure nothing stays claimed.
IOReturn XenosAccel::openQuery(task_t task, void *token, UInt32 type, OSDictionary *properties,
                               IOUserClient **client) {
  XenosAccelQuery *query = new XenosAccelQuery;
  if (query == NULL)
    return kIOReturnNoMemory;
  if (!query->initWithTask(task, token, type, properties)) {
    query->release();
    return kIOReturnNotPermitted;
  }
  IOReturn result = kIOReturnSuccess;
  lock();
  if (_query != NULL || isInactive())
    result = kIOReturnExclusiveAccess;
  else if (_surface == NULL || _surface->owner() != task || current_task() != task)
    result = kIOReturnNotPermitted;
  else {
    _query = query;
    _queriesOpened++;
  }
  unlock();
  if (result != kIOReturnSuccess) {
    query->release();
    return result;
  }
  if (!query->attach(this)) {
    queryClosed(query);
    query->release();
    return kIOReturnError;
  }
  if (!query->start(this)) {
    queryClosed(query);
    query->detach(this);
    query->release();
    return kIOReturnError;
  }
  if (logLine())
    IOLog("XenosAccel: query client for process %d\n", proc_selfpid());
  *client = query;
  return kIOReturnSuccess;
}

// One surface client at a time (with the surface log, further ones beside it). On any failure nothing stays claimed.
IOReturn XenosAccel::openSurface(task_t task, void *token, UInt32 type, OSDictionary *properties, SInt32 number,
                                 IOUserClient **client) {
  XenosAccelSurface *surface = new XenosAccelSurface;
  if (surface == NULL)
    return kIOReturnNoMemory;
  if (!surface->initWithTask(task, token, type, properties)) {
    surface->release();
    return kIOReturnNotPermitted;
  }
  lock();
  const bool further = _logSurfaces && _surface != NULL && !isInactive();   // false without the surface log
  const bool taken = !further && (_surface != NULL || isInactive());
  SInt32 furtherOpen = 0;
  if (further) {
    _furtherOpened++;
    furtherOpen = _furtherOpened - _furtherClosed;
  } else if (!taken) {
    _surface = surface;
    _surfacesOpened++;
  }
  unlock();
  if (taken) {
    surface->release();
    return kIOReturnExclusiveAccess;
  }
  if (_logSurfaces)
    surface->logAs(number, further);    // not given out yet: nobody else sees it
  if (!surface->attach(this)) {
    if (further)
      furtherClosed(surface);
    else
      surfaceClosed(surface);
    surface->release();
    return kIOReturnError;
  }
  if (!surface->start(this)) {
    if (further)
      furtherClosed(surface);
    else
      surfaceClosed(surface);
    surface->detach(this);
    surface->release();
    return kIOReturnError;
  }
  if (further) {
    if (surfaceLogLine())
      IOLog("XenosAccel: surface log: open %ld, %s %d: a further surface client (%ld open)\n", (long)number,
            surface->name(), surface->process(), (long)furtherOpen);
  } else {
    if (number <= 32 && logLine())
      IOLog("XenosAccel: open %ld, surface client for process %d\n", (long)number, proc_selfpid());
    if (_logSurfaces && surfaceLogLine())
      IOLog("XenosAccel: surface log: open %ld, %s %d: the held surface client\n", (long)number, surface->name(),
            surface->process());
  }
  *client = surface;
  return kIOReturnSuccess;
}

// Refuses everything but the surface client with its key, and says who asked for what (type 0 is
// kIOAccelSurfaceClientType, the accelerated surface).
IOReturn XenosAccel::newUserClient(task_t task, void *token, UInt32 type, OSDictionary *properties,
                                   IOUserClient **client) {
  if (client == NULL)
    return kIOReturnBadArgument;
  *client = NULL;
  lock();
  const SInt32 number = ++_opens;
  unlock();
  IOReturn result = kIOReturnUnsupported;
  if (type == kIOAccelSurfaceClientType && _acceptSurface)
    result = openSurface(task, token, type, properties, number, client);
  else if (type == (UInt32)kXenosSurfaceQueryClient && _acceptQuery)
    result = openQuery(task, token, type, properties, client);
  if (result != kIOReturnSuccess && number <= 32 && logLine())
    IOLog("XenosAccel: open %ld refused, type %lu, process %d, task %p: 0x%x\n", (long)number, (unsigned long)type,
          proc_selfpid(), task, result);
  return result;
}
