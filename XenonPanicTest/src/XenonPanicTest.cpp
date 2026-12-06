//
//  XenonPanicTest.cpp
//  Test of the panic sinks (CP-6, include/XenonPanicSink.h).
//
//  Not part of any mkext: it is loaded by hand with kextload, only in a sitting with the owner.
//  What it does on start is set by the personality key XenonPanicTestAction:
//    "none"   (the default) logs and does nothing else;
//    "sinks"  asks XenonPE to call every registered panic sink with its sample text, without a
//             panic (callPlatformFunction XenonPanicSinkTest), and shows the result in the registry;
//    "panic"  provokes a kernel panic, only if XenonPanicTestConfirm is also "panic on purpose".
//             The console then hangs on the panic screen and needs a restart through Aurora.
//

#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOPlatformExpert.h>

#include "XenonPanicSink.h"

#define kXenonPanicTestActionKey    "XenonPanicTestAction"
#define kXenonPanicTestConfirmKey   "XenonPanicTestConfirm"
#define kXenonPanicTestConfirmText  "panic on purpose"

class XenonPanicTest : public IOService {
  OSDeclareDefaultStructors(XenonPanicTest);
  typedef IOService super;

public:
  bool start(IOService *provider);

private:
  bool propertyIs(const char *key, const char *text);
};

OSDefineMetaClassAndStructors(XenonPanicTest, IOService);

// Compares through an OSSymbol (OSString::isEqualTo with an object): no OSDynamicCast, so no import
// of OSString's metaclass, which no kext of the booting mkext imports.
bool XenonPanicTest::propertyIs(const char *key, const char *text) {
  OSObject *value = getProperty(key);
  const OSSymbol *expected = OSSymbol::withCString(text);
  bool equal = (value != NULL) && (expected != NULL) && value->isEqualTo(expected);
  if (expected != NULL) {
    expected->release();
  }
  return equal;
}

bool XenonPanicTest::start(IOService *provider) {
  if (!super::start(provider)) {
    return false;
  }

  if (propertyIs(kXenonPanicTestActionKey, "sinks")) {
    // Through IOService: IOPlatformExpert overrides only the OSSymbol form, which hides the C string one.
    IOService *platform = getPlatform();
    IOReturn result = kIOReturnNotFound;
    if (platform != NULL) {
      result = platform->callPlatformFunction(kXenonFuncPanicSinkTest, false, NULL, NULL, NULL, NULL);
    }
    setProperty("XenonPanicTestResult", (unsigned long long) result, 32);
    IOLog("XenonPanicTest: XenonPanicSinkTest returned 0x%08X (0 = sinks called, 0xE00002F0 = no "
          "sink registered, 0xE00002D8 = XenonPanicSinks off, 0xE00002C7 = the platform does not "
          "know the function)\n", result);
    registerService();
    return true;
  }

  if (propertyIs(kXenonPanicTestActionKey, "panic")) {
    if (!propertyIs(kXenonPanicTestConfirmKey, kXenonPanicTestConfirmText)) {
      IOLog("XenonPanicTest: action \"panic\" without the confirmation, no panic\n");
      registerService();
      return true;
    }
    IOLog("XenonPanicTest: provoking a kernel panic in 2 s on purpose (CP-6 test)\n");
    IOSleep(2000);
    panic("XenonPanicTest: panic provoked on purpose for the CP-6 test; no fault in the system");
    return false;
  }

  IOLog("XenonPanicTest: action none, nothing done\n");
  registerService();
  return true;
}
