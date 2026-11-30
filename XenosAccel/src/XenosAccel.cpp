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
//  initialise GL) is set to 1 only with XenosAccelCaps as well. It gives out no user clients and does not
//  touch the GPU.
//
//  A running WindowServer picks the accelerator up with the next screen update and keeps it: end the GUI
//  (tools/host/xbox-gui.sh stop) before unloading if anything was drawn meanwhile.
//

#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/graphics/IOAccelerator.h>

static const char kTypes[] = "IOAccelTypes";
static const char kIndex[] = "IOAccelIndex";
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

  IONotifier *_notifier;
  IOService *_framebuffer;
  char _path[512];
};

OSDefineMetaClassAndStructors(XenosAccel, IOAccelerator);

bool XenosAccel::keySet(const char *key) {
  return getProperty(key) == kOSBooleanTrue;
}

bool XenosAccel::start(IOService *provider) {
  _notifier = NULL;
  _framebuffer = NULL;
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

void XenosAccel::associate(IOService *framebuffer) {
  if (framebuffer->getProperty(kTypes) != NULL || framebuffer->getProperty(kIndex) != NULL) {
    IOLog("XenosAccel: the framebuffer already has an accelerator, left as it is\n");
    return;
  }
  // IOAccelTypes last: it is what makes programs look at the accelerator.
  if (!framebuffer->setProperty(kIndex, 0ULL, 32)) {
    IOLog("XenosAccel: could not set %s\n", kIndex);
    return;
  }
  if (!framebuffer->setProperty(kTypes, _path)) {
    framebuffer->removeProperty(kIndex);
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
      IOLog("XenosAccel: withdrawn\n");
    } else {
      IOLog("XenosAccel: the framebuffer's accelerator is not this one any more, left as it is\n");
    }
    _framebuffer->release();
    _framebuffer = NULL;
  }
  super::stop(provider);
}

IOReturn XenosAccel::newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **client) {
  if (client != NULL)
    *client = NULL;
  return kIOReturnUnsupported;
}
