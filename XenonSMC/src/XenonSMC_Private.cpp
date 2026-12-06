//
//  XenonSMC_Private.cpp
//  Xbox 360 system management controller driver
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonSMC.hpp"
#include "NativeHDMI.h"

//
// Interrupt filter handler.
// This function runs in the primary interrupt context.
//
bool XenonSMC::filterInterrupt(IOFilterInterruptEventSource *intEventSource) {
  XenonSMCMessage   message;
  IOInterruptState  ints;
  bool              needSecondary;

  //
  // Handle power button press here, need to notify SMC within a short
  // window otherwise the console will power off.
  //
  if (readMessage(&message) != kIOReturnSuccess) {
    writeLittleReg32(kXenonSMCRegIntAck, readLittleReg32(kXenonSMCRegIntStatus));
    return false;
  }

  needSecondary = false;
  switch (message.command) {
    // Async events.
    case kXenonSMCCommandAsync:
      // SC-3: a copy for handleInterrupt to log (no logging in the filter).
      if (_logAsync) {
        ints = IOSimpleLockLockDisableInterrupt(_lock);
        _asyncRing[_asyncWritten & (kXenonSMCAsyncRingSize - 1)] = message;
        _asyncWritten++;
        IOSimpleLockUnlockEnableInterrupt(_lock, ints);
        needSecondary = true;
      }
      switch (message.data[0]) {
        case kXenonSMCAsyncPowerButton:
          cancelPowerOff();
          _powerButtonPressed = true;
          needSecondary = true;
          break;

        case kXenonSMCAsyncSyncButton:
          _syncButtonPressed = true;
          needSecondary = true;
          break;

        case kXenonSMCAsyncTiltSwitch:
          _tiltState = message.tiltStatus != 0;
          _tiltStatePresent = true;
          needSecondary = true;
          break;

        default:
          break;
      }
      break;

    // Get RTC response.
    case kXenonSMCCommandGetRTC:
      _rtcValue = message.data[0] | ((UInt64)message.data[1] << 8) | ((UInt64)message.data[2] << 16)
        | ((UInt64)message.data[3] << 24) | ((UInt64)message.data[4] << 32);
      _rtcValuePresent = true;
      if (_rtcSyncer != NULL) {
        _rtcSyncer->signal();
      }
      break;

    // Get temperature response. Only the sensor poll asks for it; it reads these under _lock.
    case kXenonSMCCommandGetTemp:
      ints = IOSimpleLockLockDisableInterrupt(_lock);
      memcpy(&_tempStatus, &message.temp, sizeof(_tempStatus));
      _tempReply = message;
      _tempReplies++;
      _tempStatusPresent = true;
      IOSimpleLockUnlockEnableInterrupt(_lock, ints);
      break;

    case XENON_HDMI_I2C_COMMAND:
      receiveHdmiI2C(message);
      break;

    default:
      break;
  }

  writeLittleReg32(kXenonSMCRegIntAck, readLittleReg32(kXenonSMCRegIntStatus));

  // Defer to secondary handler.
  if (needSecondary) {
    _intEventSource->signalInterrupt();
  }
  return false;
}

//
// Interrupt handler.
// This function runs in the secondary workloop context.
//
void XenonSMC::handleInterrupt(IOInterruptEventSource *intEventSource, int count) {
  if (_powerButtonPressed) {
    XEDBGLOG("Power button pressed");
    _powerButtonPressed = false;
      rebootPowerOff(true);
  }

  if (_syncButtonPressed) {
    XEDBGLOG("Sync button pressed");
    _syncButtonPressed = false;
  }

  if (_tiltStatePresent) {
    XEDBGLOG("New tilt state: %u", _tiltState);
    _tiltStatePresent = false;
  }

  if (_logAsync) {
    logAsyncMessages();
  }
}

//
// SC-3: names of the controller's own messages (second byte of an 0x83 message).
//
static const char *XenonSMCAsyncName(UInt8 code) {
  switch (code) {
    case kXenonSMCAsyncPowerButton:     return "power button";
    case kXenonSMCAsyncSyncButton:      return "sync button";
    case kXenonSMCAsyncTiltSwitch:      return "tilt switch";
    case kXenonSMCAsyncInfraredButton:  return "infrared button";
    case kXenonSMCAsyncSoftResetAck:    return "soft reset acknowledged";
    case kXenonSMCAsyncAVChange:        return "AV cable change";
    case kXenonSMCAsyncEject:           return "eject button";
    case kXenonSMCAsyncThermalShutdown: return "THERMAL SHUTDOWN TRIGGERED: the system controller switches the console off within about 5 s";
    default:                            return "not known";
  }
}

//
// SC-3: logs the 0x83 messages the interrupt filter copied, on the work loop. If more came at once
// than the ring holds, the oldest are counted as lost.
//
void XenonSMC::logAsyncMessages(void) {
  XenonSMCMessage   message;
  IOInterruptState  ints;
  UInt32            written;
  UInt32            lost;
  bool              any = false;

  for (;;) {
    ints    = IOSimpleLockLockDisableInterrupt(_lock);
    written = _asyncWritten;
    if (_asyncLogged == written) {
      IOSimpleLockUnlockEnableInterrupt(_lock, ints);
      break;
    }
    lost = 0;
    if (written - _asyncLogged > kXenonSMCAsyncRingSize) {
      lost = written - _asyncLogged - kXenonSMCAsyncRingSize;
      _asyncLogged = written - kXenonSMCAsyncRingSize;
    }
    message = _asyncRing[_asyncLogged & (kXenonSMCAsyncRingSize - 1)];
    _asyncLogged++;
    IOSimpleLockUnlockEnableInterrupt(_lock, ints);

    if (lost != 0) {
      XESYSLOG("%u messages of the system controller lost (more than %u at once)", (unsigned int) lost,
               (unsigned int) kXenonSMCAsyncRingSize);
    }
    XESYSLOG("System controller message %02X %02X %02X %02X %02X: %s", message.command, message.data[0],
             message.data[1], message.data[2], message.data[3], XenonSMCAsyncName(message.data[0]));
    any = true;
  }

  if (any) {
    setProperty("SMCAsyncMessages", written, 32);
    setProperty("SMCAsyncLast", (void *) &message, sizeof(message));
  }
}

//
// Writes a message to the SMC's FIFO buffer.
//
IOReturn XenonSMC::writeMessage(XenonSMCMessage *message, UInt32 timeout) {
  IOInterruptState  ints;

  //
  // Wait for the SMC without holding _lock (up to kXenonSMCTimeout, 10 s). Holding it here kept
  // interrupts off on this CPU for the whole wait, and with more than one CPU the SMC interrupt
  // filter and other writers spun on the lock meanwhile (docs/smp-driver-audit.md, finding 2).
  // The lock is taken only to claim the FIFO and write the message. Another CPU may have claimed
  // the FIFO between the unlocked check and the lock, so it is checked again under the lock.
  //
  for (;;) {
    while ((readLittleReg32(kXenonSMCRegFifoOutStatus) & kXenonSMCRegFifoOutStatusReady) == 0) {
      if (timeout == 0) {
        XEDBGLOG("Timed out waiting for SMC");
        return kIOReturnTimeout;
      }
      timeout--;
      IODelay(1);
    }

    ints = IOSimpleLockLockDisableInterrupt(_lock);
    if ((readLittleReg32(kXenonSMCRegFifoOutStatus) & kXenonSMCRegFifoOutStatusReady) != 0) {
      break;
    }
    IOSimpleLockUnlockEnableInterrupt(_lock, ints);
  }

  // Signal SMC and write it to the FIFO.
  writeLittleReg32(kXenonSMCRegFifoOutStatus, kXenonSMCRegFifoOutStatusReady);
  for (UInt32 i = 0; i < ARRSIZE(message->bytes32); i++) {
    writeBigReg32(kXenonSMCRegFifoOutData, message->bytes32[i]);
  }
  writeLittleReg32(kXenonSMCRegFifoOutStatus, 0);

  IOSimpleLockUnlockEnableInterrupt(_lock, ints);
  return kIOReturnSuccess;
}

void XenonSMC::receiveHdmiI2C(const XenonSMCMessage &message) {
  IOInterruptState ints = IOSimpleLockLockDisableInterrupt(_lock);
  if (_hdmiI2CDiscardLateReply) {
    _hdmiI2CDiscardLateReply = false;
  } else if (_hdmiI2CPending) {
    _hdmiI2CReply = message;
    _hdmiI2CReady = true;
  }
  IOSimpleLockUnlockEnableInterrupt(_lock, ints);
}

IOReturn XenonSMC::exchangeHdmiI2C(XenonSMCMessage *message) {
  const unsigned int timeoutMs = 100;
  IOLockLock(_hdmiI2CLock);

  // All replies to command 0x11 look alike. Drain a timed-out reply first.
  unsigned int elapsed = 0;
  IOInterruptState ints = IOSimpleLockLockDisableInterrupt(_lock);
  while (_hdmiI2CDiscardLateReply && elapsed < timeoutMs) {
    IOSimpleLockUnlockEnableInterrupt(_lock, ints);
    IOSleep(1);
    ++elapsed;
    ints = IOSimpleLockLockDisableInterrupt(_lock);
  }
  if (_hdmiI2CDiscardLateReply) {
    IOSimpleLockUnlockEnableInterrupt(_lock, ints);
    IOLockUnlock(_hdmiI2CLock);
    return kIOReturnTimeout;
  }
  _hdmiI2CPending = true;
  _hdmiI2CReady = false;
  IOSimpleLockUnlockEnableInterrupt(_lock, ints);

  IOReturn result = writeMessage(message, 10000);
  ints = IOSimpleLockLockDisableInterrupt(_lock);
  if (result == kIOReturnSuccess) {
    elapsed = 0;
    while (!_hdmiI2CReady && elapsed < timeoutMs) {
      IOSimpleLockUnlockEnableInterrupt(_lock, ints);
      IOSleep(1);
      ++elapsed;
      ints = IOSimpleLockLockDisableInterrupt(_lock);
    }
    if (_hdmiI2CReady) {
      *message = _hdmiI2CReply;
      result = message->data[0] == 0 ? kIOReturnSuccess : kIOReturnIOError;
    } else {
      _hdmiI2CDiscardLateReply = true;
      result = kIOReturnTimeout;
    }
  }
  _hdmiI2CPending = false;
  IOSimpleLockUnlockEnableInterrupt(_lock, ints);
  IOLockUnlock(_hdmiI2CLock);
  return result;
}

//
// Reads a message from the SMC's FIFO buffer.
//
IOReturn XenonSMC::readMessage(XenonSMCMessage *message) {
  IOInterruptState  ints;

  ints = IOSimpleLockLockDisableInterrupt(_lock);

  // Check if there is a message.
  if ((readLittleReg32(kXenonSMCRegFifoInStatus) & kXenonSMCRegFifoInStatusReady) == 0) {
    IOSimpleLockUnlockEnableInterrupt(_lock, ints);
    return kIOReturnNotReady;
  }

  // Signal SMC and read it from the FIFO.
  writeLittleReg32(kXenonSMCRegFifoInStatus, kXenonSMCRegFifoInStatusReady);
  for (UInt32 i = 0; i < ARRSIZE(message->bytes32); i++) {
    message->bytes32[i] = readBigReg32(kXenonSMCRegFifoInData);
  }
  writeLittleReg32(kXenonSMCRegFifoInStatus, 0);

  IOSimpleLockUnlockEnableInterrupt(_lock, ints);
  return kIOReturnSuccess;
}

//
// Gets the RTC Value.
//
IOReturn XenonSMC::getRTC(UInt64 *value) {
  XenonSMCMessage message;
  IOSyncer        *syncer;
  IOReturn        status;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandGetRTC;

  syncer = IOSyncer::create();
  if (syncer == NULL) {
    return kIOReturnNoResources;
  }

  IOLockLock(_rtcLock);

  _rtcSyncer = syncer;
  status = writeMessage(&message);
  if (status != kIOReturnSuccess) {
    _rtcSyncer = NULL;
    IOLockUnlock(_rtcLock);

    OSSafeReleaseNULL(syncer);
    return status;
  }

  _rtcSyncer->wait();
  status = _rtcValuePresent ? kIOReturnSuccess : kIOReturnIOError;
  if (_rtcValuePresent) {
    *value = _rtcValue;
    _rtcValuePresent = false;
    XEDBGLOG("Current RTC: %llu", *value);
  }

  IOLockUnlock(_rtcLock);

  return status;
}

//
// Sets the LED states.
//
IOReturn XenonSMC::setLEDState(bool override, UInt8 value) {
  XenonSMCMessage message;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandSetRingLED;
  message.data[0] = override ? 0x1 : 0x0;
  message.data[1] = value;

  return writeMessage(&message);
}

//
// Starts the ring LED boot animation.
//
IOReturn XenonSMC::startLEDBootAnimation(void) {
  XenonSMCMessage message;
  IOReturn        status;

  // Disable any ring LED overrides.
  status = setLEDState(false, 0);
  if (status != kIOReturnSuccess) {
    return status;
  }

  // Disable any power LED overrides.
  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandSetPowerLED;
  message.data[0] = 0x01;
  status = writeMessage(&message);
  if (status != kIOReturnSuccess) {
    return status;
  }

  // Start animation.
  message.data[1] = 0x01;
  return writeMessage(&message);
}

//
// Reboots or powers off the system.
//
IOReturn XenonSMC::rebootPowerOff(bool reboot) {
  XenonSMCMessage message;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandSetPower;
  message.power.type = reboot ? kXenonSMCPowerReboot : kXenonSMCPowerPowerOff;
  message.power.special = reboot ? kXenonSMCPowerRebootSoft : 0;

  XEDBGLOG("Reboot %u", reboot);
  return writeMessage(&message);
}

//
// Cancels the pending power off.
//
IOReturn XenonSMC::cancelPowerOff(void) {
  XenonSMCMessage message;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandSetPower;
  message.power.type = kXenonSMCPowerReboot;
  message.power.special = kXenonSMCPowerRebootCancel;

  return writeMessage(&message);
}

//
// Ejects the disc tray.
//
IOReturn XenonSMC::ejectTray(void) {
  XenonSMCMessage message;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandOpenCloseTray;
  message.data[0] = kXenonSMCTrayStatusOpen;

  return writeMessage(&message);
}

//
// Mutes or unmutes the console audio.
//
IOReturn XenonSMC::muteAudio(bool mute) {
  XenonSMCMessage message;

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandMuteAudio;
  message.data[0] = mute ? 0 : 1;

  return writeMessage(&message);
}

//
// Starts the sensor poll: a timer on the driver's work loop that asks for the temperatures at a
// fixed pace. Read only. A failure here leaves the driver running as before, without the poll.
//
void XenonSMC::startSensorPoll(void) {
  OSNumber  *number;
  UInt32    seconds;

  number  = OSDynamicCast(OSNumber, getProperty(kXenonSMCSensorSecondsKey));
  seconds = (number != NULL) ? number->unsigned32BitValue() : kXenonSMCSensorSecondsDefault;
  if (seconds < kXenonSMCSensorSecondsMin) {
    seconds = kXenonSMCSensorSecondsMin;
  } else if (seconds > kXenonSMCSensorSecondsMax) {
    seconds = kXenonSMCSensorSecondsMax;
  }
  _sensorIntervalMS = seconds * 1000;

  _sensorTimer = IOTimerEventSource::timerEventSource(this,
    OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenonSMC::pollSensors));
  if ((_sensorTimer == NULL) || (getWorkLoop()->addEventSource(_sensorTimer) != kIOReturnSuccess)) {
    XESYSLOG("Sensor poll not started");
    OSSafeReleaseNULL(_sensorTimer);
    return;
  }

  setProperty("SMCSensorSeconds", seconds, 32);
  readTempLimits();
  _sensorTimer->setTimeoutMS(kXenonSMCSensorFirstMS);
  XESYSLOG("Sensor poll every %u s (get temperature only)", (unsigned int) seconds);
}

static const char *const kXenonSMCSensorNames[kXenonSMCTempSensors] = { "CPU", "GPU", "eDRAM", "chassis" };

//
// SC-3: reads the temperature limits (whole degrees Celsius) from the personality. A missing key,
// or a value outside kXenonSMCTempLimitMin to kXenonSMCTempLimitMax, means no limit for that sensor.
//
void XenonSMC::readTempLimits(void) {
  static const char *const keys[kXenonSMCTempSensors] = {
    kXenonSMCTempLimitCPUKey, kXenonSMCTempLimitGPUKey, kXenonSMCTempLimitEDRAMKey, kXenonSMCTempLimitChassisKey
  };
  UInt32  whole[kXenonSMCTempSensors];
  bool    any = false;

  for (UInt32 i = 0; i < kXenonSMCTempSensors; i++) {
    OSNumber *number = OSDynamicCast(OSNumber, getProperty(keys[i]));
    whole[i] = (number != NULL) ? number->unsigned32BitValue() : 0;
    if ((whole[i] < kXenonSMCTempLimitMin) || (whole[i] > kXenonSMCTempLimitMax)) {
      whole[i] = 0;
    }
    _tempLimit[i] = whole[i] * 100;
    _tempOver[i]  = false;
    any = any || (whole[i] != 0);
  }
  _tempLimitCrossings = 0;

  if (any) {
    setProperty("SMCTempLimitCrossings", (unsigned long long) 0, 32);
    setProperty("SMCTempOverLimit", (unsigned long long) 0, 32);
    XESYSLOG("Temperature limits: CPU %u, GPU %u, eDRAM %u, chassis %u C (0: none); logged only, nothing sent",
             (unsigned int) whole[0], (unsigned int) whole[1], (unsigned int) whole[2], (unsigned int) whole[3]);
  }
}

//
// SC-3: logs when a temperature reaches its limit, and when it is back more than 3.00 C below it.
// On the work loop, from publishSensors. Nothing is sent to the controller.
//
void XenonSMC::checkTempLimits(const UInt32 centiCelsius[kXenonSMCTempSensors]) {
  UInt32  overMask = 0;
  bool    changed  = false;

  for (UInt32 i = 0; i < kXenonSMCTempSensors; i++) {
    UInt32 limit = _tempLimit[i];
    UInt32 value = centiCelsius[i];
    if (limit == 0) {
      continue;
    }
    if (!_tempOver[i] && (value >= limit)) {
      _tempOver[i] = true;
      _tempLimitCrossings++;
      changed = true;
      XESYSLOG("%s temperature %u.%02u C reached its limit of %u C", kXenonSMCSensorNames[i],
               (unsigned int) (value / 100), (unsigned int) (value % 100), (unsigned int) (limit / 100));
    } else if (_tempOver[i] && (value + kXenonSMCTempLimitBack < limit)) {
      _tempOver[i] = false;
      changed = true;
      XESYSLOG("%s temperature %u.%02u C is back below its limit of %u C", kXenonSMCSensorNames[i],
               (unsigned int) (value / 100), (unsigned int) (value % 100), (unsigned int) (limit / 100));
    }
    if (_tempOver[i]) {
      overMask |= (1U << i);
    }
  }

  if (changed) {
    setProperty("SMCTempLimitCrossings", _tempLimitCrossings, 32);
    setProperty("SMCTempOverLimit", overMask, 32);
  }
}

//
// Sensor poll timer, on the work loop. Publishes the reply to the previous request, then sends
// the next "get temperature" message. Nothing else is ever sent from here.
//
void XenonSMC::pollSensors(IOTimerEventSource *sender) {
  XenonSMCMessage   message;
  XenonSMCMessage   reply;
  IOInterruptState  ints;
  UInt32            replies;
  bool              present;

  bzero(&reply, sizeof(reply));
  ints    = IOSimpleLockLockDisableInterrupt(_lock);
  present = _tempStatusPresent;
  if (present) {
    reply = _tempReply;
    _tempStatusPresent = false;
  }
  replies = _tempReplies;
  IOSimpleLockUnlockEnableInterrupt(_lock, ints);

  if (present) {
    publishSensors(reply);
  }

  bzero(&message, sizeof(message));
  message.command = kXenonSMCCommandGetTemp;
  if (writeMessage(&message, kXenonSMCSensorWriteTimeout) == kIOReturnSuccess) {
    _sensorRequests++;
  } else {
    _sensorWriteFailures++;
  }

  setProperty("SMCSensorRequests", _sensorRequests, 32);
  setProperty("SMCSensorReplies", replies, 32);
  setProperty("SMCSensorWriteFailures", _sensorWriteFailures, 32);

  sender->setTimeoutMS(_sensorIntervalMS);
}

//
// Hundredths of a degree Celsius from the reply's two bytes (whole degrees, 1/256 degree),
// as XenonSMCTempStatus names them. A shift, no division.
//
static inline UInt32 XenonSMCCentiCelsius(UInt8 whole, UInt8 fraction) {
  return ((((UInt32) whole << 8) | fraction) * 100) >> 8;
}

//
// Publishes one "get temperature" reply in the device registry: the four temperatures in
// hundredths of a degree Celsius, the byte XenonSMCTempStatus calls the fan's target speed
// (as it is, unit unknown), and the whole reply as it came.
//
void XenonSMC::publishSensors(const XenonSMCMessage &reply) {
  const XenonSMCTempStatus &temp = reply.temp;
  UInt32 centiCelsius[kXenonSMCTempSensors];

  centiCelsius[0] = XenonSMCCentiCelsius(temp.cpuTemp, temp.cpuTempFraction);
  centiCelsius[1] = XenonSMCCentiCelsius(temp.gpuTemp, temp.gpuTempFraction);
  centiCelsius[2] = XenonSMCCentiCelsius(temp.edramTemp, temp.edramTempFraction);
  centiCelsius[3] = XenonSMCCentiCelsius(temp.chassisTemp, temp.chassisTempFraction);

  setProperty("SMCTempCPU",     centiCelsius[0], 32);
  setProperty("SMCTempGPU",     centiCelsius[1], 32);
  setProperty("SMCTempEDRAM",   centiCelsius[2], 32);
  setProperty("SMCTempChassis", centiCelsius[3], 32);
  setProperty("SMCFanTargetRaw", temp.fanTargetSpeed, 8);
  setProperty("SMCTempReply", (void *) &reply, sizeof(reply));

  checkTempLimits(centiCelsius);
}
