//
// XenonClassCodeTest: a test kext, loaded by hand, never packaged.
//
// System Profiler's graphics pane lists a display-class PCI device only if its "class-code"
// property is not 0x00038000, and the Xenos nub (1414:5841) carries exactly that value (the
// hardware's class register, as the firmware copies it). On start this kext sets the property
// of its provider, the Xenos nub, to the value of the personality's XenonClassCode; on stop it
// puts the original bytes back. It matches in a category of its own, so the framebuffer and
// the GPU driver keep their nub. Nothing else is touched.
//

#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>

class XenonClassCodeTest : public IOService {
  OSDeclareDefaultStructors(XenonClassCodeTest);
  typedef IOService super;

private:
  IOService *_nub;
  OSData    *_original;

public:
  virtual bool start(IOService *provider);
  virtual void stop(IOService *provider);
};

OSDefineMetaClassAndStructors(XenonClassCodeTest, IOService);

static UInt32 classCodeWord(OSData *data) {
  const UInt8 *b;

  if ((data == NULL) || (data->getLength() != 4)) {
    return 0xFFFFFFFF;
  }
  b = (const UInt8 *) data->getBytesNoCopy();
  return ((UInt32) b[0] << 24) | ((UInt32) b[1] << 16) | ((UInt32) b[2] << 8) | (UInt32) b[3];
}

bool XenonClassCodeTest::start(IOService *provider) {
  OSNumber  *want;
  OSData    *current;
  OSData    *data;
  UInt32    value;
  UInt8     bytes[4];

  _nub      = NULL;
  _original = NULL;

  if (!super::start(provider)) {
    return false;
  }

  want    = OSDynamicCast(OSNumber, getProperty("XenonClassCode"));
  current = OSDynamicCast(OSData, provider->getProperty("class-code"));
  if ((want == NULL) || (current == NULL) || (current->getLength() != 4)) {
    IOLog("XenonClassCodeTest: no change (key %s, class-code %s)\n",
          (want != NULL) ? "present" : "missing", (current != NULL) ? "not 4 bytes" : "missing");
    return false;
  }

  value    = want->unsigned32BitValue();
  bytes[0] = (UInt8) (value >> 24);
  bytes[1] = (UInt8) (value >> 16);
  bytes[2] = (UInt8) (value >> 8);
  bytes[3] = (UInt8) value;
  data     = OSData::withBytes(bytes, 4);
  if (data == NULL) {
    return false;
  }

  _original = OSData::withBytes(current->getBytesNoCopy(), 4);
  if (_original == NULL) {
    data->release();
    return false;
  }

  _nub = provider;
  _nub->setProperty("class-code", data);
  data->release();

  IOLog("XenonClassCodeTest: class-code 0x%08lx -> 0x%08lx on %s\n", (unsigned long) classCodeWord(_original),
        (unsigned long) classCodeWord(OSDynamicCast(OSData, _nub->getProperty("class-code"))), _nub->getName());
  return true;
}

void XenonClassCodeTest::stop(IOService *provider) {
  if ((_nub != NULL) && (_original != NULL)) {
    _nub->setProperty("class-code", _original);
    IOLog("XenonClassCodeTest: class-code back to 0x%08lx on %s\n",
          (unsigned long) classCodeWord(OSDynamicCast(OSData, _nub->getProperty("class-code"))), _nub->getName());
  }
  if (_original != NULL) {
    _original->release();
    _original = NULL;
  }
  _nub = NULL;
  super::stop(provider);
}
