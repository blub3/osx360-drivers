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
//  if it had none, both taken away at unload. It gives out no user clients and does not touch the GPU.
//
//  A running WindowServer picks the accelerator up with the next screen update and keeps it: end the GUI
//  (tools/host/xbox-gui.sh stop) before unloading if anything was drawn meanwhile.
//

#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/graphics/IOAccelerator.h>

extern "C" int proc_selfpid(void);      // com.apple.kpi.bsd

static const char kTypes[] = "IOAccelTypes";
static const char kIndex[] = "IOAccelIndex";
static const char kPlugInTypes[] = "IOCFPlugInTypes";
static const char kPlugInKey[] = "ACCF0000-0000-0000-0000-000a2789904e";  // exactly as Apple writes it
static const char kPlugInName[] = "XenosNull2D.plugin";
static const char kRevision[] = "IOAccelRevision";
static const char kCaps[] = "AccelCaps";
static const char kName[] = "IOGLBundleName";

class XenosAccel : public IOAccelerator {
  OSDeclareDefaultStructors(XenosAccel);
  typedef IOAccelerator super;

public:
  bool start(IOService *provider);
  void stop(IOService *provider);
  IOReturn newUserClient(task_t task, void *token, UInt32 type, OSDictionary *properties, IOUserClient **client);

private:
  static bool framebufferMatched(void *target, void *reference, IOService *service);
  bool keySet(const char *key);
  void associate(IOService *framebuffer);
  void withdraw(IOService *framebuffer);
  bool publishExtras(IOService *framebuffer);

  IONotifier *_notifier;
  IOService *_framebuffer;
  SInt32 _opens;                      // requests to open this service, all refused
  OSDictionary *_plugIns;             // set and still ours: the dictionary we published
  OSObject *_revision;
  char _path[512];
};

OSDefineMetaClassAndStructors(XenosAccel, IOAccelerator);

bool XenosAccel::keySet(const char *key) {
  return getProperty(key) == kOSBooleanTrue;
}

bool XenosAccel::start(IOService *provider) {
  _notifier = NULL;
  _framebuffer = NULL;
  _plugIns = NULL;
  _revision = NULL;
  _opens = 0;
  if (!super::start(provider))
    return false;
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
  super::stop(provider);
}

// Refuses everything, and says who asked for what (type 0 is kIOAccelSurfaceClientType, the accelerated surface).
IOReturn XenosAccel::newUserClient(task_t task, void *, UInt32 type, OSDictionary *, IOUserClient **client) {
  if (client != NULL)
    *client = NULL;
  const SInt32 number = ++_opens;     // not atomic: only for the bound of the log
  if (number <= 32)
    IOLog("XenosAccel: open %ld refused, type %lu, process %d, task %p\n", (long)number, (unsigned long)type,
          proc_selfpid(), task);
  return kIOReturnUnsupported;
}
