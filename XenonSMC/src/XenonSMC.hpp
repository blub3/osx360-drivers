//
//  XenonSMC.hpp
//  Xbox 360 system management controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#ifndef XenonSMC_hpp
#define XenonSMC_hpp

#include <IOKit/IOService.h>
#include <IOKit/IOFilterInterruptEventSource.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOSyncer.h>
#include <IOKit/pci/IOPCIDevice.h>

#include "XenonCommon.hpp"
#include "XenonSMCRegs.hpp"

//
// Represents the Xbox 360 system management controller driver.
//
class XenonSMC : public IOService {
  OSDeclareDefaultStructors(XenonSMC);
  XenonDeclareLogFunctions("smc");
  typedef IOService super;

public:
  // IOService overrides.
  bool start(IOService *provider);
  void free(void);
  IOReturn callPlatformFunction(const OSSymbol *functionName, bool waitForFunction,
                                void *param1, void *param2, void *param3, void *param4);

private:
  IOPCIDevice                   *_pciParent;
  IOMemoryMap                   *_mmioMap;
  volatile void                 *_mmioMem;
  IOSimpleLock                  *_lock;
  IOFilterInterruptEventSource  *_intEventSource;
  static XenonSMC               *_gXenonSMC;

  // Async states.
  bool      _powerButtonPressed;
  bool      _syncButtonPressed;
  bool      _tiltState;
  bool      _tiltStatePresent;

  IOLock              *_rtcLock;
  IOSyncer            *_rtcSyncer;
  UInt64              _rtcValue;
  bool                _rtcValuePresent;
  XenonSMCTempStatus  _tempStatus;
  bool                _tempStatusPresent;

  // Sensor poll (off unless kXenonSMCSensorPollKey). _tempReply and _tempReplies are written by
  // the interrupt filter and read by the poll, both under _lock.
  IOTimerEventSource  *_sensorTimer;
  UInt32              _sensorIntervalMS;
  UInt32              _sensorRequests;
  UInt32              _sensorWriteFailures;
  UInt32              _tempReplies;
  XenonSMCMessage     _tempReply;

  // SC-3, the controller's own messages (off unless kXenonSMCLogAsyncKey). The interrupt filter
  // copies each 0x83 message into the ring under _lock; handleInterrupt logs them on the work loop.
  bool                _logAsync;
  XenonSMCMessage     _asyncRing[kXenonSMCAsyncRingSize];
  UInt32              _asyncWritten;
  UInt32              _asyncLogged;

  // SC-3, temperature limits for the sensor poll, in hundredths of a degree (0: none), and
  // whether each sensor is above its limit. Used only on the work loop.
  UInt32              _tempLimit[kXenonSMCTempSensors];
  bool                _tempOver[kXenonSMCTempSensors];
  UInt32              _tempLimitCrossings;

  IOLock           *_hdmiI2CLock;
  bool              _hdmiI2CPending;
  bool              _hdmiI2CReady;
  bool              _hdmiI2CDiscardLateReply;
  XenonSMCMessage   _hdmiI2CReply;

  // Register read/writes.
  inline void writeLittleReg32(UInt32 offset, UInt32 data) {
    OSWriteLittleInt32(_mmioMem, offset, data);
  }
  inline UInt32 readLittleReg32(UInt32 offset) {
    return OSReadLittleInt32(_mmioMem, offset);
  }
  inline void writeBigReg32(UInt32 offset, UInt32 data) {
    OSWriteBigInt32(_mmioMem, offset, data);
  }
  inline UInt32 readBigReg32(UInt32 offset) {
    return OSReadBigInt32(_mmioMem, offset);
  }

  // Interrupt handlers.
  bool filterInterrupt(IOFilterInterruptEventSource *intEventSource);
  void handleInterrupt(IOInterruptEventSource *intEventSource, int count);

  // Internal functions.
  IOReturn writeMessage(XenonSMCMessage *message, UInt32 timeout = kXenonSMCTimeout);
  IOReturn readMessage(XenonSMCMessage *message);
  IOReturn exchangeHdmiI2C(XenonSMCMessage *message);
  void receiveHdmiI2C(const XenonSMCMessage &message);
  IOReturn getRTC(UInt64 *value);
  IOReturn setLEDState(bool override, UInt8 value);
  IOReturn startLEDBootAnimation(void);
  IOReturn rebootPowerOff(bool reboot);
  IOReturn cancelPowerOff(void);
  IOReturn ejectTray(void);
  IOReturn muteAudio(bool mute);
  void startSensorPoll(void);
  void pollSensors(IOTimerEventSource *sender);
  void publishSensors(const XenonSMCMessage &reply);
  void readTempLimits(void);
  void checkTempLimits(const UInt32 centiCelsius[kXenonSMCTempSensors]);
  void logAsyncMessages(void);

  // Platform functions.
  static int peHaltRestart(unsigned int type);
  static int peReadWriteTimeDay(unsigned int options, long *secs);
};

#endif
