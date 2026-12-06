//
//  XenonSMC.cpp
//  Xbox 360 system management controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include <IOKit/IOPlatformExpert.h>
#include "XenonSMC.hpp"
#include "NativeHDMI.h"

OSDefineMetaClassAndStructors(XenonSMC, super);

//
// Performs driver startup.
// Overrides IOService::start().
//
bool XenonSMC::start(IOService *provider) {
  XenonCheckDebugArgs();
  XEDBGLOG("Starting Xenon SMC");

  if (!super::start(provider)) {
    XESYSLOG("super::start() returned false");
    return false;
  }

  _pciParent = OSDynamicCast(IOPCIDevice, provider);
  if (_pciParent == NULL) {
    XESYSLOG("Provider is not IOPCIDevice");
    return false;
  }
  _pciParent->retain();

  if (!_pciParent->open(this)) {
    return false;
  }

  _mmioMap = _pciParent->mapDeviceMemoryWithIndex(0);
  if (_mmioMap == NULL) {
    XESYSLOG("Failed to map SMC memory");
    return false;
  }

  _mmioMem = (volatile void*) _mmioMap->getVirtualAddress();
  XEDBGLOG("Mapped SMC registers at 0x%X length 0x%X to %p", _mmioMap->getPhysicalAddress(),
    _mmioMap->getLength(), _mmioMem);

  _lock = IOSimpleLockAlloc();
  if (_lock == NULL) {
    XESYSLOG("Failed to allocate lock");
    return false;
  }
  IOSimpleLockInit(_lock);

  _rtcLock = IOLockAlloc();
  if (_rtcLock == NULL) {
    XESYSLOG("Failed to allocate RTC lock");
    return false;
  }
  IOLockInit(_rtcLock);

  _hdmiI2CLock = IOLockAlloc();
  if (_hdmiI2CLock == NULL)
    return false;

  //
  // SC-3: the controller's own messages in system.log, off by default: only a test profile's
  // mkext sets the key. Set before the interrupt is enabled; nothing is sent for it.
  //
  _logAsync     = (getProperty(kXenonSMCLogAsyncKey) == kOSBooleanTrue);
  _asyncWritten = 0;
  _asyncLogged  = 0;
  if (_logAsync) {
    setProperty("SMCAsyncMessages", (unsigned long long) 0, 32);
    XESYSLOG("Logging the system controller's own messages (0x83)");
  }

  //
  // Configure interrupt.
  //
  _intEventSource = IOFilterInterruptEventSource::filterInterruptEventSource(this,
    OSMemberFunctionCast(IOInterruptEventSource::Action, this, &XenonSMC::handleInterrupt),
    OSMemberFunctionCast(IOFilterInterruptEventSource::Filter, this, &XenonSMC::filterInterrupt),
    provider, 0);
  if ((_intEventSource == NULL) || (getWorkLoop()->addEventSource(_intEventSource) != kIOReturnSuccess)) {
    XESYSLOG("Failed to create interrupt");
    return false;
  }
  _intEventSource->enable();

  //
  // Clear any pending interrupt and enable it.
  //
  writeLittleReg32(kXenonSMCRegIntAck, readLittleReg32(kXenonSMCRegIntStatus));
  writeLittleReg32(kXenonSMCRegIntEnabled, kXenonSMCRegIntEnabledBit);

  startLEDBootAnimation();

  //
  // Register platform hooks.
  //
  _gXenonSMC = this;
  PE_halt_restart           = XenonSMC::peHaltRestart;
  PE_read_write_time_of_day = XenonSMC::peReadWriteTimeDay;

  //
  // Sensor poll, off by default: only a test profile's mkext sets the key.
  //
  if (getProperty(kXenonSMCSensorPollKey) == kOSBooleanTrue) {
    startSensorPoll();
  }

  publishResource("IORTC", this);
  registerService();

  XEDBGLOG("Started Xenon SMC");
  return true;
}

//
// Releases driver resources.
// Overrides IOService::free().
//
void XenonSMC::free(void) {
  _gXenonSMC = NULL;

  if (_sensorTimer != NULL) {
    _sensorTimer->cancelTimeout();
    IOWorkLoop *workLoop = getWorkLoop();
    if (workLoop != NULL) {
      workLoop->removeEventSource(_sensorTimer);
    }
    OSSafeReleaseNULL(_sensorTimer);
  }
  OSSafeReleaseNULL(_intEventSource);
  if (_hdmiI2CLock != NULL)
    IOLockFree(_hdmiI2CLock);
  if (_rtcLock != NULL) {
    IOLockFree(_rtcLock);
    _rtcLock = NULL;
  }
  if (_lock != NULL) {
    IOSimpleLockFree(_lock);
    _lock = NULL;
  }

  OSSafeReleaseNULL(_mmioMap);
  OSSafeReleaseNULL(_pciParent);

  super::free();
}

//
// Overrides IOService::callPlatformFunction().
//
IOReturn XenonSMC::callPlatformFunction(const OSSymbol *functionName, bool waitForFunction,
                                        void *param1, void *param2, void *param3, void *param4) {
  if (functionName->isEqualTo(kXenonFuncSMCEject)) {
    return ejectTray();
  } else if (functionName->isEqualTo(kXenonFuncSMCMuteAudio)) {
    return muteAudio((bool)param1);
  } else if (functionName->isEqualTo(XENON_HDMI_I2C_FUNCTION)) {
    XenonSMCMessage *message = static_cast<XenonSMCMessage *>(param1);
    if (!message || message->command != XENON_HDMI_I2C_COMMAND ||
        (message->data[2] != 0xbd && message->data[2] != 0xf0))
      return kIOReturnBadArgument;
    return exchangeHdmiI2C(message);
  }

  return super::callPlatformFunction(functionName, waitForFunction, param1, param2, param3, param4);
}
