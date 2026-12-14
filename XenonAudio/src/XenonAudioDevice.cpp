//
//  XenonAudioDevice.cpp
//  Xbox 360 audio device
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonAudioDevice.hpp"
#include "XenonAudioEngine.hpp"
#include "XenonAudio_Regs.hpp"

#include <IOKit/IOUserClient.h>

static inline UInt32 readTimeBaseLower(void) {
  UInt32 tb;
  __asm__ volatile ("mftb %0" : "=r" (tb));
  return tb;
}

// The whole time base, which is what AbsoluteTime counts on PowerPC.
static inline UInt64 readTimeBase(void) {
  UInt32 hi, lo, hi2;
  do {
    __asm__ volatile ("mftbu %0" : "=r" (hi));
    __asm__ volatile ("mftb %0" : "=r" (lo));
    __asm__ volatile ("mftbu %0" : "=r" (hi2));
  } while (hi != hi2);
  return ((UInt64) hi << 32) | lo;
}

OSDefineMetaClassAndStructors(XenonAudioDevice, super);

extern "C" vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);

//
// Performs driver startup.
// Overrides IOService::start().
//
bool XenonAudioDevice::start(IOService *provider) {
  XenonCheckDebugArgs();

  return super::start(provider);
}

//
// Releases resources used by the driver.
// Overrides IOService::free().
//
void XenonAudioDevice::free(void) {
  // AU-1 candidate A: never leave the channel reading buffers that are about to be freed.
  if (_idleRunning && (_mmioMem != NULL)) {
    _timerEventSource->cancelTimeout();
    writeReg32(kXenonAudioRegControl, readReg32(kXenonAudioRegControl) & ~(kXenonAudioRegControlRun));
    _idleRunning = false;
  }

  OSSafeReleaseNULL(_descBufferDesc);
  OSSafeReleaseNULL(_sampleBufferDesc);
  OSSafeReleaseNULL(_mmioMap);
  OSSafeReleaseNULL(_pciParent);

  super::free();
}

//
// Initializes the audio hardware. Called during super::start().
// Overrides IOAudioDevice::initHardware().
//
bool XenonAudioDevice::initHardware(IOService *provider) {
  XEDBGLOG("Starting Xenon audio controller");

  if (!super::initHardware(provider)) {
    XESYSLOG("super::initHardware() returned false");
    return false;
  }

  _pciParent = OSDynamicCast(IOPCIDevice, provider);
  if (_pciParent == NULL) {
    XESYSLOG("Provider is not IOPCIDevice");
    return false;
  }
  _pciParent->retain();

  // Ensure PCI device is ready.
  _pciParent->setBusMasterEnable(true);
  _pciParent->setMemoryEnable(true);
  _pciParent->setIOEnable(false);

  // Get device properties in order.
  setDeviceName("Built-in Audio");
  setDeviceShortName("Built-in");
  setManufacturerName("Microsoft");
  setProperty(kIOAudioDeviceTransportTypeKey, kIOAudioDeviceTransportTypeBuiltIn, 32);

  // Map in MMIO registers.
  _mmioMap = _pciParent->mapDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0);
  if (_mmioMap == NULL) {
    XESYSLOG("Failed to map audio registers");
    return false;
  }

  _mmioMem = (volatile UInt8*) _mmioMap->getVirtualAddress();
  XEDBGLOG("Mapped audio registers at 0x%X length 0x%X to %p", _mmioMap->getPhysicalAddress(),
    _mmioMap->getLength(), _mmioMem);

  if (!allocateSampleDescriptors()) {
    XESYSLOG("Failed to allocate sample descriptors");
    return false;
  }
  setupSampleDescriptors();

  _timerEventSource = IOTimerEventSource::timerEventSource(this, OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenonAudioDevice::handleTimer));
  if ((_timerEventSource == NULL) || (workLoop->addEventSource(_timerEventSource) != kIOReturnSuccess)) {
    XESYSLOG("Failed to create timer");
    return false;
  }

  // Optional interrupt-driven updates; falls back to the timer if anything fails.
  _useInterrupt = (getProperty("XenonAudioInterrupt") == kOSBooleanTrue) && setupInterrupt(provider);
  _wantInterrupt = _useInterrupt;
  _ackMask       = kXenonAudioRegControlAck;
  _testKnobs     = (getProperty("XenonAudioTestKnobs") == kOSBooleanTrue);
  // Both fixed in timer mode on hardware (2026-11-25): without them the start of a sound is lost
  // and the end of the buffer repeats. The test switches can still turn them off.
  _positionFix   = true;
  _resetOnStart  = true;

  // AU-1 candidates, both 0 (off) unless the profile's mkext sets the key; the test switches can
  // change them at run time. Mode 2 of KeepRunning needs the time base frequency.
  _keepRunning   = readKeyNumber("XenonAudioKeepRunning", kXenonAudioKeepRunningMax);
  _idleSignal    = readKeyNumber("XenonAudioIdleSignal", kXenonAudioIdleSignalMax);
  if ((_keepRunning != 0) || (_idleSignal != 0) || _testKnobs) {
    measureTimeBase();
    XESYSLOG("AU-1 candidates: keep running %u, idle signal %u LSB, time base from the audio clock",
             _keepRunning, _idleSignal);
  }

  // Timer study, 0 (as before) unless the profile's mkext sets the key.
  _timerWrap = readKeyNumber("XenonAudioTimerWrap", kXenonAudioTimerWrapMax);
  if (_timerWrap != 0) {
    measureTimeBase();
    XESYSLOG("Timer study: wrap mode %u, time base from the audio clock", _timerWrap);
  }

  // AU-3 candidate: the old volume table unless the key is a number from 0 to 60 (a missing key or
  // one of another type must not read as 0, which is full scale).
  _gainTop = kXenonAudioGainTopOff;
  if (OSDynamicCast(OSNumber, getProperty("XenonAudioGainTop")) != NULL) {
    _gainTop = readKeyNumber("XenonAudioGainTop", kXenonAudioGainTopOff);
  }
  if (_gainTop > kXenonAudioGainTopMax) {
    _gainTop = kXenonAudioGainTopOff;
  } else {
    XESYSLOG("AU-3 candidate: volume table with full volume at -%u dB", _gainTop);
  }

  // Byte-order candidate: the samples in the processor's order (as before) unless the key is 1.
  _sampleSwap = readKeyNumber("XenonAudioSampleSwap", kXenonAudioSampleSwapMax);
  if (_sampleSwap != 0) {
    XESYSLOG("Byte-order candidate: samples stored little-endian");
  }

  // Create audio engines for outputs.
  _audioOutputEngine = createAudioEngine(_sampleBuffer, kXenonSampleBufferLength, "Xbox 360 A/V");
  if (_audioOutputEngine == NULL) {
    XESYSLOG("Failed to create audio engine");
    return false;
  }
  if (!createAudioPorts(_audioOutputEngine, kIOAudioOutputPortSubTypeExternalSpeaker, "Xbox 360 A/V")) {
    XESYSLOG("Failed to create audio ports");
    return false;
  }

  // Unmute audio. Xell should have done this but make sure.
  setAudioMute(false);

  // Activate the engines.
  activateAudioEngine(_audioOutputEngine);

  XEDBGLOG("Started Xenon audio controller");
  return true;
}

//
// Starts audio playback on the specified engine.
//
IOReturn XenonAudioDevice::startAudio(XenonAudioEngine *audioEngine) {
  UInt32 reg;
  if (audioEngine == _audioOutputEngine) {
    reg = kXenonAudioRegControl;
  } else {
    return false;
  }
  XEDBGLOG("Start register 0x%X", reg);

  //
  // AU-1 candidate A: if the idle timer kept the channel running since the last stop, stop the idle
  // timer. In mode 2 the channel is not restarted: the engine's first time stamp is moved back to
  // the moment the hardware was at frame 0 of the buffer, so the engine writes where the hardware
  // plays. Mode 1 (and mode 2 without a time base) restarts the channel as below.
  //
  if (_idleRunning) {
    _timerEventSource->cancelTimeout();
    _idleRunning = false;
    if ((_keepRunning == 2) && (_ticksPerSecond != 0)) {
      alignToHardware();
      startTimer();
      return kIOReturnSuccess;
    }
  }

  //
  // IOAudioEngine assumes playback starts at frame 0 (performAudioEngineStart takes the first time
  // stamp just before this). Without a reset, the hardware continues at whatever descriptor it
  // stopped on, so the start of a sound is written behind the play head and lost, and after the
  // end the stale buffer keeps looping (owner, 2026-11-25). Re-initialize the channel: clear the
  // buffer, rewrite the descriptors and restart at descriptor 0, then forget the old read pointer
  // so the first timer tick does not count a wrap.
  //
  if (_resetOnStart) {
    setupSampleDescriptors();
    if (_idleSignal != 0) {
      // AU-1 candidate B: start from the idle signal instead of digital silence.
      XenonAudioFillIdle(_sampleBuffer, 0, kXenonSampleBufferLength / kXenonAudioBytesPerFrame, _idleSignal, _sampleSwap != 0);
    }
    _lastReadPtr = 0;
  }

  writeReg32(reg, readReg32(reg) | kXenonAudioRegControlRun);
  if (_useInterrupt && _wantInterrupt && !_intStorm) {
    // Make every descriptor but the one before the current valid, then take one interrupt per
    // descriptor. The hardware can only starve if 31 interrupts in a row are missed.
    // Start the wrap detection from the current position, so a restart does not count as a wrap.
    _lastReadPtr = readReg32(kXenonAudioRegState) & kXenonAudioRegStateReadPtrMask;
    updatePosition(true);
    writeReg32(kXenonAudioRegControl, (readReg32(kXenonAudioRegControl) & ~kXenonAudioRegControlStatusMask) | _ackMask);
    _intEventSource->enable();
    _intEnabled = true;
  } else {
    startTimer();
  }

  return kIOReturnSuccess;
}

//
// Stops audio playback on the specified engine.
//
IOReturn XenonAudioDevice::stopAudio(XenonAudioEngine *audioEngine) {
  UInt32 reg;
  if (audioEngine == _audioOutputEngine) {
    reg = kXenonAudioRegControl;
  } else {
    return kIOReturnUnsupported;
  }
  XEDBGLOG("Stop register 0x%X", reg);

  learnTimeBase();
  if (_testKnobs) {
    logTimerDiag();
  }
  if (_intEnabled) {
    _intEventSource->disable();
    _intEnabled = false;
  }
  _timerEventSource->disable();
  _timerEventSource->cancelTimeout();
  if ((_keepRunning != 0) && !_useInterrupt) {
    // AU-1 candidate A: keep the channel running on a silent buffer until the next start.
    startIdle();
  } else {
    writeReg32(reg, readReg32(reg) & ~(kXenonAudioRegControlRun));
  }

  return kIOReturnSuccess;
}

//
// Gets the current audio playback position.
//
UInt32 XenonAudioDevice::getAudioPosition(XenonAudioEngine *audioEngine) {
  UInt32  reg;
  UInt32  state;
  UInt32  readPtr;
  UInt16  length;
  UInt32  position;

  if (audioEngine == _audioOutputEngine) {
    // The position is in the state register. The original code read the control register, which
    // hardly changes, so the engine never erased behind the play head and the buffer looped.
    reg = _positionFix ? kXenonAudioRegState : kXenonAudioRegControl;
  } else {
    return kIOReturnUnsupported;
  }

  state    = readReg32(reg);
  readPtr  = state & kXenonAudioRegStateReadPtrMask;
  length   = (UInt16)((state >> kXenonAudioRegStateLengthShift) & 0xFFFF);
  position = (readPtr * (kXenonSampleBufferLength / kXenonAudioDescCount)) + ((kXenonSampleBufferLength / kXenonAudioDescCount) - length);

  return position;
}

//
// Timer handler. The default; interrupt mode (XenonAudioInterrupt) is experimental, see
// docs/audio-interrupt.md.
//
void XenonAudioDevice::handleTimer(IOTimerEventSource *sender) {
  UInt32 readPtr;
  UInt32 now;
  UInt32 gap;

  // AU-1 candidate A: the engine is stopped and the channel kept running (every 50 ms).
  if (_idleRunning) {
    if (_keepRunning == 0) {
      // Switched off by the test switch: stop the channel as without the candidate.
      writeReg32(kXenonAudioRegControl, readReg32(kXenonAudioRegControl) & ~(kXenonAudioRegControlRun));
      _idleRunning = false;
      return;
    }
    if ((_idleFilled != _idleSignal) || (_idleFilledSwap != _sampleSwap)) {
      _idleFilled     = _idleSignal;
      _idleFilledSwap = _sampleSwap;
      XenonAudioFillIdle(_sampleBuffer, 0, kXenonSampleBufferLength / kXenonAudioBytesPerFrame, _idleFilled, _idleFilledSwap != 0);
    }
    keepIdleSupplied();
    _timerEventSource->setTimeoutUS(kXenonAudioIdleUpdateUS);
    return;
  }

  // Timer study counters: ticks and the longest gap between two, the first from startTimer (time
  // base ticks, 32 bits).
  now = readTimeBaseLower();
  gap = now - _diagLastTick;
  if (gap > _diagMaxGap) {
    _diagMaxGap = gap;
  }
  _diagLastTick = now;
  _diagTicks++;

  readPtr = readReg32(kXenonAudioRegState) & kXenonAudioRegStateReadPtrMask;

  // Timer study, wrap mode 1: as interrupt mode (any wrap is stamped, every descriptor but one valid).
  if (_timerWrap != 0) {
    if (readPtr < _lastReadPtr) {
      stampWrap();
      _diagWraps++;
      noteWrap(now);
    }
    _lastReadPtr = readPtr;
    writeReg32(kXenonAudioRegState, ((readPtr - 1) & kXenonAudioDescMask) << kXenonAudioRegStateWritePtrShift);
    _timerEventSource->setTimeoutUS(kXenonAudioTimerUpdateUS);
    return;
  }

  // Get new timestamp if the buffer has looped around.
  if (readPtr == 0 && _lastReadPtr != 0) {
    _audioOutputEngine->takeTimeStamp();
    _diagWraps++;
    noteWrap(now);
  } else if (readPtr < _lastReadPtr) {
    // A wrap that no tick saw at descriptor 0: no stamp in this mode, only counted.
    _diagLost++;
  }
  _lastReadPtr = readPtr;

  if ((readPtr % (kXenonAudioDescCount / 8)) == 0) {
    // Keep the buffer moving.
    readPtr += (kXenonAudioDescCount / 8);
    readPtr &= kXenonAudioDescMask;
    writeReg32(kXenonAudioRegState, readPtr << kXenonAudioRegStateWritePtrShift);
  }

  _timerEventSource->setTimeoutUS(kXenonAudioTimerUpdateUS);
}

//
// Starts the polling timer (default mode, and the fallback after an interrupt storm).
//
void XenonAudioDevice::startTimer(void) {
  _diagTicks    = 0;
  _diagMaxGap   = 0;
  _diagWraps    = 0;
  _diagLost     = 0;
  _diagLastTick = readTimeBaseLower();
  _wrapSeen     = 0;
  _wrapMin      = 0xFFFFFFFF;
  _wrapMax      = 0;
  _diagStart    = _diagLastTick;
  _timerEventSource->enable();
  _timerEventSource->setTimeoutUS(kXenonAudioTimerUpdateUS);
}

//
// Reads a number from a personality key, 0 if it is missing, at most max.
//
UInt32 XenonAudioDevice::readKeyNumber(const char *key, UInt32 max) {
  OSNumber  *number = OSDynamicCast(OSNumber, getProperty(key));
  UInt32    value;

  if (number == NULL) {
    return 0;
  }
  value = number->unsigned32BitValue();
  return (value > max) ? max : value;
}

//
// The time base frequency by delay, logged only since au10: on the au8 boot it gave 625,813,000 and
// on the au9 boot 681,327,000 and then 50,513,000, so whether it is right depends on the load during
// initHardware. The time base the driver uses comes from the audio clock (learnTimeBase). The
// figures are kept for the success line of learnTimeBase.
//
void XenonAudioDevice::measureTimeBase(void) {
  UInt32 tb0;
  UInt32 ticks;
  UInt32 best = 0xFFFFFFFF;

  // Time base ticks during IODelay(1000), eight times; the shortest counts. A thread that loses the
  // processor during the spin only makes it longer: on the au1 boot one IODelay(10000) gave 6.6 times
  // the kernel's 50 MHz (docs/audio-interrupt.md, block A). No new kernel import (the kernel's clock
  // functions are not imported by this kext's libraries; osx360/CLAUDE.md, section 12).
  for (UInt32 i = 0; i < 8; i++) {
    tb0   = readTimeBaseLower();
    IODelay(1000);
    ticks = readTimeBaseLower() - tb0;
    if (ticks < best) {
      best = ticks;
    }
  }
  if (_delayTries < 2) {
    _delayTicksPerSecond[_delayTries] = best * 1000;
  }
  _delayTries++;
  XESYSLOG("Time base by delay, try %u: %u ticks/s (logged only)", _delayTries, best * 1000);
}

//
// AU-1 candidate A: called when the engine stops. Fills the whole buffer with silence (or the idle
// signal), keeps every descriptor but one valid and starts the idle timer, so the channel keeps
// running until the next engine start. The engine stops about one buffer after its last client,
// so nothing in the buffer is still to be played.
//
void XenonAudioDevice::startIdle(void) {
  _idleFilled     = _idleSignal;
  _idleFilledSwap = _sampleSwap;
  XenonAudioFillIdle(_sampleBuffer, 0, kXenonSampleBufferLength / kXenonAudioBytesPerFrame, _idleFilled, _idleFilledSwap != 0);
  keepIdleSupplied();
  _idleRunning = true;
  _timerEventSource->enable();
  _timerEventSource->setTimeoutUS(kXenonAudioIdleUpdateUS);
}

//
// Sets the write pointer ("last valid descriptor") to the descriptor before the read pointer.
//
void XenonAudioDevice::keepIdleSupplied(void) {
  UInt32 readPtr = readReg32(kXenonAudioRegState) & kXenonAudioRegStateReadPtrMask;
  writeReg32(kXenonAudioRegState, ((readPtr - 1) & kXenonAudioDescMask) << kXenonAudioRegStateWritePtrShift);
}

//
// AU-1 candidate A, mode 2: the channel is running at some frame of the buffer. Take the engine's
// first time stamp at the moment the hardware was at frame 0 (now minus the frames played since),
// so the engine's idea of the play position matches the hardware without restarting the channel.
// The position has the hardware's 16-frame steps (0.33 ms), less than the 64-frame sample offset.
//
void XenonAudioDevice::alignToHardware(void) {
  union {
    UInt64        ticks;
    AbsoluteTime  time;
  } stamp;
  UInt32 state;
  UInt32 readPtr;
  UInt32 left;
  UInt32 frame;

  state       = readReg32(kXenonAudioRegState);
  stamp.ticks = readTimeBase();

  readPtr = state & kXenonAudioRegStateReadPtrMask;
  left    = (state >> kXenonAudioRegStateLengthShift) & 0xFFFF;
  if (left > (kXenonSampleBufferLength / kXenonAudioDescCount)) {
    left = kXenonSampleBufferLength / kXenonAudioDescCount;
  }
  frame = ((readPtr * (kXenonSampleBufferLength / kXenonAudioDescCount)) +
           ((kXenonSampleBufferLength / kXenonAudioDescCount) - left)) / kXenonAudioBytesPerFrame;

  // Frames to time base ticks at 48 kHz, in 32 bits: at most 16383 * 200000 / 48.
  stamp.ticks -= (frame * (_ticksPerSecond / 1000)) / 48;

  _lastReadPtr = readPtr;
  _alignCount++;
  _audioOutputEngine->takeTimeStamp(false, &stamp.time);
  _audioOutputEngine->setEraseHead(frame);
}

//
// Timer study, wrap mode 1: stamps a wrap the timer saw late. The stamp is moved back by the frames
// played since frame 0 (16-frame steps), so a late tick does not make a late stamp; without a time
// base it is the time of the tick, as before.
//
void XenonAudioDevice::stampWrap(void) {
  union {
    UInt64        ticks;
    AbsoluteTime  time;
  } stamp;
  UInt32 state;
  UInt32 left;
  UInt32 frame;

  if (_ticksPerSecond == 0) {
    _audioOutputEngine->takeTimeStamp();
    return;
  }

  state       = readReg32(kXenonAudioRegState);
  stamp.ticks = readTimeBase();
  left        = (state >> kXenonAudioRegStateLengthShift) & 0xFFFF;
  if (left > (kXenonSampleBufferLength / kXenonAudioDescCount)) {
    left = kXenonSampleBufferLength / kXenonAudioDescCount;
  }
  frame = (((state & kXenonAudioRegStateReadPtrMask) * (kXenonSampleBufferLength / kXenonAudioDescCount)) +
           ((kXenonSampleBufferLength / kXenonAudioDescCount) - left)) / kXenonAudioBytesPerFrame;

  // Frames to time base ticks at 48 kHz, in 32 bits: at most 16383 * 200000 / 48.
  stamp.ticks -= (frame * (_ticksPerSecond / 1000)) / 48;
  _audioOutputEngine->takeTimeStamp(true, &stamp.time);
}

//
// Timer study: one line per engine run with the test switches. Ticks, the longest gap between two
// ticks, wraps stamped and wraps no tick saw at descriptor 0 (wrap mode 0 only).
//
void XenonAudioDevice::logTimerDiag(void) {
  UInt32 perMS   = _ticksPerSecond / 1000;
  UInt32 elapsed = _diagLastTick - _diagStart;

  XESYSLOG("Timer: %u ticks in %u ms, longest gap %u time base ticks (%u us), wraps stamped %u, lost %u, wrap mode %u, wrap period shortest %u, longest %u, mean %u time base ticks",
           _diagTicks, (perMS != 0) ? (elapsed / perMS) : 0, _diagMaxGap,
           (perMS >= 1000) ? (_diagMaxGap / (perMS / 1000)) : 0, _diagWraps, _diagLost, _timerWrap,
           (_wrapSeen > 1) ? _wrapMin : 0, _wrapMax,
           ((_wrapSeen > 1) && (_wrapSeen <= kXenonAudioWrapsForMeanMax)) ? ((_wrapLast - _wrapFirst) / (_wrapSeen - 1)) : 0);
}

//
// The time between two stamped wraps, at the tick that saw each (so a late tick lengthens one
// period and shortens the next).
//
void XenonAudioDevice::noteWrap(UInt32 now) {
  UInt32 period;

  if (_wrapSeen == 0) {
    _wrapFirst = now;
  } else {
    period = now - _wrapLast;
    if (period < _wrapMin) {
      _wrapMin = period;
    }
    if (period > _wrapMax) {
      _wrapMax = period;
    }
  }
  _wrapLast = now;
  _wrapSeen++;
}

//
// The time base from the audio clock, the only source of the time base since au10 (the delay
// measurement at boot is right or wrong by chance: docs/audio-interrupt.md, "2026-12-11 13:59").
// At an engine stop in wrap mode 1 while no time base is known: one wrap is 16,384 frames at
// 48 kHz (341.333 ms), so ticks per second = mean wrap period * 375 / 128, the mean taken from the
// first and last stamped wrap of the run. A run counts only with 9 to kXenonAudioWrapsForMeanMax
// wraps (the 32-bit span stays below 2^32 at 50 MHz), no wrap missed (no period 1.5 times the
// shortest, none lost), the longest gap between two ticks at most 1 % of the span (each stamp is
// late by at most that gap, so the result is off by 1 % or less), and a result of 45 to 55
// million (the kernel's 50 MHz, +-10 %). Otherwise the time base stays 0: wraps are stamped at the
// tick that sees them (au8's mode 1, crackle 1 of 5 there), and the next run of 9 wraps or more
// tries again, every run until one counts; the first 8 refusals of a boot are logged with the
// reason. Once set, it holds for the boot. Mode 2 of KeepRunning uses it too (and needs mode 1 to
// learn it). 32-bit division only. The result is also published in the registry, so a look reads
// it without the log: XenonAudioTimeBase (ticks per second, in steps of 375) and
// XenonAudioTimeBaseWrapPeriod (the mean wrap period in ticks: ticks per second = period * 375 /
// 128, finer than the steps). Both are absent until a run counts.
//
void XenonAudioDevice::learnTimeBase(void) {
  UInt32 mean;
  UInt32 perSecond;

  UInt32 span;
  bool   quiet;

  if ((_ticksPerSecond != 0) || (_timerWrap == 0) || (_wrapSeen < 9) || (_wrapSeen > kXenonAudioWrapsForMeanMax)) {
    return;
  }
  _tbTries++;
  quiet     = (_tbTries > 8);
  span      = _wrapLast - _wrapFirst;
  mean      = span / (_wrapSeen - 1);
  perSecond = (mean / 128) * 375;
  // A wrap no tick saw makes one period about twice the others and the mean wrong.
  if ((_diagLost != 0) || (_wrapMax >= (_wrapMin + (_wrapMin / 2)))) {
    if (!quiet) {
      XESYSLOG("Time base from the audio clock: run %u not used, a wrap missed (periods %u to %u ticks, lost %u)",
               _tbTries, _wrapMin, _wrapMax, _diagLost);
    }
    return;
  }
  // Each stamp is late by at most the longest gap between two ticks, so the span is wrong by at
  // most that gap: used only if that is 1 % of the span or less.
  if (_diagMaxGap > (span / 100)) {
    if (!quiet) {
      XESYSLOG("Time base from the audio clock: run %u not used, longest tick gap %u ticks over a span of %u",
               _tbTries, _diagMaxGap, span);
    }
    return;
  }
  if ((perSecond < 45000000) || (perSecond > 55000000)) {
    if (!quiet) {
      XESYSLOG("Time base from the audio clock: run %u gave %u ticks/s, out of range, not used", _tbTries, perSecond);
    }
    return;
  }
  _ticksPerSecond = perSecond;
  setProperty("XenonAudioTimeBase", perSecond, 32);
  setProperty("XenonAudioTimeBaseWrapPeriod", mean, 32);
  XESYSLOG("Time base from the audio clock: %u ticks/s (run %u, %u wraps, mean period %u ticks, longest tick gap %u); the boot's delay figures %u and %u ticks/s",
           perSecond, _tbTries, _wrapSeen, mean, _diagMaxGap, _delayTicksPerSecond[0], _delayTicksPerSecond[1]);
}

//
// Sets up the audio interrupt (PCI bridge IRQ 12, vector 0x44). Stops channel 1 first: firmware
// leaves it stalled with Run set, and that holds the interrupt line active.
//
bool XenonAudioDevice::setupInterrupt(IOService *provider) {
  UInt32 control1 = readReg32(kXenonAudioRegControl1);
  UInt32 tb0;

  if (control1 & kXenonAudioRegControlRun) {
    writeReg32(kXenonAudioRegControl1, control1 & ~kXenonAudioRegControlRun);
  }

  // Time base ticks per second, for the storm guard (no extra kernel imports).
  tb0 = readTimeBaseLower();
  IODelay(10000);
  _stormTicksPerSecond = (readTimeBaseLower() - tb0) * 100;

  _intEventSource = IOFilterInterruptEventSource::filterInterruptEventSource(this,
    OSMemberFunctionCast(IOInterruptEventSource::Action, this, &XenonAudioDevice::handleInterrupt),
    OSMemberFunctionCast(IOFilterInterruptEventSource::Filter, this, &XenonAudioDevice::filterInterrupt),
    provider, 0);
  if ((_intEventSource == NULL) || (workLoop->addEventSource(_intEventSource) != kIOReturnSuccess)) {
    XESYSLOG("Failed to create audio interrupt, using the timer");
    OSSafeReleaseNULL(_intEventSource);
    return false;
  }

  XESYSLOG("Interrupt-driven position updates enabled (channel 1 control %08X -> %08X, %u ticks/s)",
           control1, readReg32(kXenonAudioRegControl1), _stormTicksPerSecond);
  return true;
}

//
// Primary interrupt filter, runs in interrupt context. Acknowledges the descriptor interrupt and
// counts interrupts for the storm guard.
//
bool XenonAudioDevice::filterInterrupt(IOFilterInterruptEventSource *source) {
  UInt32 now = readTimeBaseLower();

  writeReg32(kXenonAudioRegControl, (readReg32(kXenonAudioRegControl) & ~kXenonAudioRegControlStatusMask) | _ackMask);
  _intCount++;

  if ((now - _intWindowStart) >= _stormTicksPerSecond) {
    _intWindowStart = now;
    _intWindowCount = 0;
  }
  if ((++_intWindowCount > kXenonAudioIntStormPerSecond) && !_intStorm) {
    // Soft-disable at the controller; the next interrupt masks the line in the bridge.
    _intStorm = true;
    getProvider()->disableInterrupt(0);
  }
  return true;
}

//
// Secondary interrupt handler, runs on the work loop.
//
void XenonAudioDevice::handleInterrupt(IOInterruptEventSource *source, int count) {
  if (_intStorm) {
    if (_intEnabled) {
      _intEventSource->disable();
      _intEnabled = false;
      XESYSLOG("Audio interrupt storm (%u interrupts), falling back to the timer", _intCount);
      startTimer();
    }
    return;
  }
  updatePosition(true);
}

//
// Takes a time stamp when the read pointer wraps and keeps the hardware supplied. With
// keepAllValid, the write pointer ("last valid descriptor") is set to the descriptor before the
// read pointer; otherwise it moves in steps of a quarter buffer, as the timer always did.
//
void XenonAudioDevice::updatePosition(bool keepAllValid) {
  UInt32 readPtr = readReg32(kXenonAudioRegState) & kXenonAudioRegStateReadPtrMask;

  if (readPtr < _lastReadPtr) {
    _audioOutputEngine->takeTimeStamp();
  }
  _lastReadPtr = readPtr;

  if (keepAllValid) {
    writeReg32(kXenonAudioRegState, ((readPtr - 1) & kXenonAudioDescMask) << kXenonAudioRegStateWritePtrShift);
  }
}

//
// Test switches for listening comparisons, only with the XenonAudioTestKnobs personality key and
// only for administrators. Numbers only (no OSBoolean, which no booting kext imports):
//   XenonAudioAck          acknowledge bits written to control in interrupt mode (0x08 or 0x1C)
//   XenonAudioPositionFix  1 = report the position from the state register, 0 = original code
//   XenonAudioResetOnStart 1 = restart the DMA channel at descriptor 0 on every engine start
//   XenonAudioUseInterrupt 1 = interrupt mode, 0 = polling timer; applies at the next engine start
//   XenonAudioKeepRunning  AU-1 candidate A, 0 to 2 (XenonAudio_Regs.hpp)
//   XenonAudioIdleSignal   AU-1 candidate B, 0 to 256 LSB (XenonAudio_Regs.hpp)
//   XenonAudioGainTop      AU-3 candidate, 0 to 60 dB below full scale, 255 = old table; at most
//                          10 dB louder per step, below 50 only with the sample swap on
//   XenonAudioSampleSwap   byte-order candidate, 0 or 1; only while the gain top is 50 or more (or
//                          the old table) (XenonAudio_Regs.hpp)
//   XenonAudioTimerWrap    timer study, 0 or 1 (XenonAudio_Regs.hpp); at the next tick
// Overrides IORegistryEntry::setProperties().
//
IOReturn XenonAudioDevice::setProperties(OSObject *properties) {
  OSDictionary  *dict = OSDynamicCast(OSDictionary, properties);
  OSNumber      *number;
  bool          changed = false;

  if (!_testKnobs || (dict == NULL)) {
    return super::setProperties(properties);
  }
  if (IOUserClient::clientHasPrivilege(current_task(), kIOClientPrivilegeAdministrator) != kIOReturnSuccess) {
    return kIOReturnNotPrivileged;
  }

  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioAck"));
  if (number != NULL) {
    UInt32 mask = number->unsigned32BitValue() & kXenonAudioRegControlAck;
    if ((mask & 0x08) == 0) {
      return kIOReturnBadArgument;   // without bit 3 the descriptor interrupt is never cleared
    }
    _ackMask = mask;
    changed = true;
  }
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioPositionFix"));
  if (number != NULL) {
    _positionFix = (number->unsigned32BitValue() != 0);
    changed = true;
  }
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioResetOnStart"));
  if (number != NULL) {
    _resetOnStart = (number->unsigned32BitValue() != 0);
    changed = true;
  }
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioUseInterrupt"));
  if (number != NULL) {
    _wantInterrupt = _useInterrupt && (number->unsigned32BitValue() != 0);
    changed = true;
  }
  // AU-1 candidates. KeepRunning applies at the next engine stop (switched off, it also stops a
  // channel the idle timer keeps running); IdleSignal applies to the next samples and refills an
  // idle buffer at the next idle tick.
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioKeepRunning"));
  if (number != NULL) {
    if (number->unsigned32BitValue() > kXenonAudioKeepRunningMax) {
      return kIOReturnBadArgument;
    }
    _keepRunning = number->unsigned32BitValue();
    changed = true;
  }
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioIdleSignal"));
  if (number != NULL) {
    if (number->unsigned32BitValue() > kXenonAudioIdleSignalMax) {
      return kIOReturnBadArgument;
    }
    _idleSignal = number->unsigned32BitValue();
    changed = true;
  }
  // Byte-order candidate, before the gain, checked against the gain in force. Either way it changes
  // the level by 48 dB (and 0 at a gain top below 50 plays wrapped samples), so only while the
  // level is at most the old table's.
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioSampleSwap"));
  if (number != NULL) {
    UInt32 swap    = number->unsigned32BitValue();
    UInt32 current = (_gainTop > kXenonAudioGainTopMax) ? kXenonAudioGainTopOldEquivalent : _gainTop;
    if (swap > kXenonAudioSampleSwapMax) {
      return kIOReturnBadArgument;
    }
    if (current < kXenonAudioGainTopOldEquivalent) {
      XESYSLOG("Test switches: sample swap %u refused at gain top %u (below %u)", swap, current, kXenonAudioGainTopOldEquivalent);
      return kIOReturnBadArgument;
    }
    _sampleSwap = swap;
    changed = true;
  }
  // AU-3 candidate. 0 to 60: the corrected table lowered by that many dB; 255: the old table.
  // For the listener's ears and speakers, at most 10 dB louder than the setting in force, and below
  // 50 only with the sample swap on (without it those samples wrap around: loud and broken).
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioGainTop"));
  if (number != NULL) {
    UInt32 top     = number->unsigned32BitValue();
    UInt32 current = (_gainTop > kXenonAudioGainTopMax) ? kXenonAudioGainTopOldEquivalent : _gainTop;
    if ((top != kXenonAudioGainTopOff) && (top > kXenonAudioGainTopMax)) {
      return kIOReturnBadArgument;
    }
    if ((top != kXenonAudioGainTopOff) && ((top + kXenonAudioGainStepMax) < current)) {
      XESYSLOG("Test switches: gain top %u refused, more than %u dB louder than %u", top, kXenonAudioGainStepMax, current);
      return kIOReturnBadArgument;
    }
    if ((top != kXenonAudioGainTopOff) && (top < kXenonAudioGainTopOldEquivalent) && (_sampleSwap == 0)) {
      XESYSLOG("Test switches: gain top %u refused without the sample swap", top);
      return kIOReturnBadArgument;
    }
    _gainTop = top;
    changed = true;
  }
  // Timer study: 0 = as before, 1 = any wrap stamped, every descriptor but one valid.
  number = OSDynamicCast(OSNumber, dict->getObject("XenonAudioTimerWrap"));
  if (number != NULL) {
    if (number->unsigned32BitValue() > kXenonAudioTimerWrapMax) {
      return kIOReturnBadArgument;
    }
    _timerWrap = number->unsigned32BitValue();
    changed = true;
  }
  if (!changed) {
    return kIOReturnUnsupported;
  }

  XESYSLOG("Test switches: ack %02X, position fix %u, reset on start %u, interrupt mode %u (now %s), keep running %u, idle signal %u, aligned starts %u, gain top %u, sample swap %u, timer wrap %u",
           _ackMask, _positionFix, _resetOnStart, _wantInterrupt, _intEnabled ? "interrupt" : "timer", _keepRunning,
           _idleSignal, _alignCount, _gainTop, _sampleSwap, _timerWrap);
  return kIOReturnSuccess;
}

//
// Mutes or unmutes the console audio.
//
bool XenonAudioDevice::setAudioMute(bool mute) {
  IOService       *xenonSMC;
  mach_timespec_t t;

  t.tv_sec = 30;
  t.tv_nsec = 0;

  xenonSMC = waitForService(serviceMatching("XenonSMC"), &t);
  if (xenonSMC != NULL) {
    return xenonSMC->callPlatformFunction(kXenonFuncSMCMuteAudio, false, (void*)false, NULL, NULL, NULL) == kIOReturnSuccess;
  } else {
    XESYSLOG("SMC services not available");
  }

  return false;
}

//
// Allocates the sample descriptors and sample buffer.
//
bool XenonAudioDevice::allocateSampleDescriptors(void) {
  IOByteCount length;

  // Allocate descriptor buffer. This assumes the buffer is within the first 512MB of memory.
  _descBufferDesc = IOBufferMemoryDescriptor::withOptions(kIOMemoryPhysicallyContiguous, kXenonAudioDescBufferLength, PAGE_SIZE);
  if (_descBufferDesc == NULL) {
    XESYSLOG("Failed to allocate descriptor buffer");
    return false;
  }
  _descBuffer = (UInt32*) _descBufferDesc->getBytesNoCopy();
  _descBufferPhysAddr = _descBufferDesc->getPhysicalSegment(0, &length);

  XEDBGLOG("Allocated descriptor buffer at 0x%X length 0x%X to %p", _descBufferPhysAddr,
    _descBufferDesc->getLength(), _descBuffer);

  // Allocate sample buffer. This assumes the buffer is within the first 512MB of memory.
  _sampleBufferDesc = IOBufferMemoryDescriptor::withOptions(kIOMemoryPhysicallyContiguous, kXenonSampleBufferLength, PAGE_SIZE);
  if (_sampleBufferDesc == NULL) {
    XESYSLOG("Failed to allocate sample buffer");
    return false;
  }

  // Map sample buffer as I/O, audio hardware doesn't seem to be cache coherent.
  // TODO: Is there a better way to do this? Attempting to use IOSetProcessorCache like others doesn't seem to work.
  _sampleBufferPhysAddr = _sampleBufferDesc->getPhysicalSegment(0, &length);
  _sampleBuffer = (void*) ml_io_map(_sampleBufferPhysAddr, kXenonSampleBufferLength);

  XEDBGLOG("Allocated sample buffer at 0x%X length 0x%X to %p", _sampleBufferPhysAddr,
    _sampleBufferDesc->getLength(), _sampleBuffer);

  return true;
}

//
// Fills and configure the sample descriptors.
//
void XenonAudioDevice::setupSampleDescriptors(void) {
  bzero(_sampleBuffer, kXenonSampleBufferLength);

  for (UInt32 i = 0; i < kXenonAudioDescCount; i++) {
    _descBuffer[i * 2]       = OSSwapHostToLittleInt32(_sampleBufferPhysAddr + ((kXenonSampleBufferLength / kXenonAudioDescCount) * i));
    _descBuffer[(i * 2) + 1] = OSSwapHostToLittleInt32(0x80000000 | (kXenonSampleBufferLength / kXenonAudioDescCount));
  }
  flush_dcache((vm_offset_t) _descBuffer, kXenonAudioDescBufferLength, 0);

  writeReg32(kXenonAudioRegControl, 0);
  writeReg32(kXenonAudioRegControl, 0x2000000);
  writeReg32(kXenonAudioRegDescAddr, _descBufferPhysAddr);
  writeReg32(kXenonAudioRegControl, 0x1c08001c);
 // writeReg32(kXenonAudioRegControl, 0x1c00001c);
  writeReg32(kXenonAudioRegFormat, 0x1c);
}

//
// Creates an audio engine.
//
XenonAudioEngine *XenonAudioDevice::createAudioEngine(void *buffer, IOByteCount bufferLength, const char *description) {
  XenonAudioEngine  *audioEngine;
  IOAudioControl    *control;

  // Create a new audio engine with the buffer.
  audioEngine = new XenonAudioEngine;
  if (audioEngine == NULL) {
    return NULL;
  }

  if (!audioEngine->init(this, buffer, bufferLength, description)) {
    OSSafeReleaseNULL(audioEngine);
    return NULL;
  }

  return audioEngine;
}

//
// Creates audio ports for an audio engine.
//
bool XenonAudioDevice::createAudioPorts(XenonAudioEngine *audioEngine, SInt32 type, const char *name) {
  IOAudioPort             *outputPort;
  IOAudioSelectorControl  *outputSelector;
  IOReturn                status;

  outputPort = IOAudioPort::withAttributes(kIOAudioPortTypeOutput, "Output port");
  if (outputPort == NULL) {
    return false;
  }

  outputSelector = IOAudioSelectorControl::createOutputSelector(type, kIOAudioControlChannelIDAll);
  if (outputSelector == NULL) {
    outputPort->release();
    return false;
  }

  // Add selector for nice name in System Preferences.
  audioEngine->addDefaultAudioControl(outputSelector);
  outputSelector->addAvailableSelection(type, name);
  outputSelector->release();

  // Add the port to the engine.
  status = attachAudioPort(outputPort, audioEngine, NULL);
  outputPort->release();

  return status == kIOReturnSuccess;
}
