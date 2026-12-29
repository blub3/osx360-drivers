//
//  XenosGPU_Flip.cpp
//  Page flips at VBlank (GPU plan step 1.6 part 3b, docs/gpu-driver-plan.md). Off by default.
//
//  Frames are drawn into the buffer not on screen and shown at the next VBlank. The flip sequence is the one
//  ChatGPT's gpu-vblank-retry (commit 32d83c4) used on this hardware: in the first blank lines, with
//  interrupts off, write the two surface registers, commit with CRTC apply, check the result.
//

#include "XenosGPU.hpp"
#include <ppc/machine_routines.h>

static const UInt32 kRegDisplayBase     = 0x2840;
static const UInt32 kRegSurface         = 0x6110;
static const UInt32 kRegScanoutPitch    = 0x6120;
static const UInt32 kRegActiveHeight    = 0x6138;
static const UInt32 kRegCrtcUpdate      = 0x60E8;
static const UInt32 kRegCrtcApply       = 0x60EC;
static const UInt32 kRegSurfaceUpdate   = 0x6144;
static const UInt32 kRegScanline        = 0x6530;
static const UInt32 kRegScanStatus      = 0x6534;
static const UInt32 kRegScalerUpdate    = 0x65CC;
static const UInt32 kVBlankActive       = 1 << 12;
static const UInt32 kScanlineMask       = 0x1FFF;
static const UInt32 kEarlyBlankLines    = 12;
static const UInt32 kApplyPolls         = 32;
static const UInt32 kFlipTimeoutTicks   = 100 * 50000;   // 100 ms of the 50 MHz time base
static const UInt32 kLiveArmTicks       = 10000 * 50000;  // 10 s for the scene to reach WindowServer

static inline UInt32 flipTimeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}

UInt32 XenosGPU::flipAddress(UInt32 index) {
  return index ? _flipBuffer : (UInt32)_scanoutPhys;
}

bool XenosGPU::flipScanoutAt(UInt32 address) {
  return readReg(kRegSurface) == address && readReg(kRegDisplayBase) == address;
}

//
// Flips inside the first blank lines. Returns false to try again later.
//
bool XenosGPU::flipDuringVBlank(UInt32 address, bool *failed) {
  *failed = false;
  UInt32 height = readReg(kRegActiveHeight) & kScanlineMask;
  if (!(readReg(kRegScanStatus) & kVBlankActive)) {
    _flipNeedActive = false;          // a new frame is being scanned out: one flip per blank
    return false;
  }
  if (_flipNeedActive) {
    return false;
  }
  const bool busy = !fenceCompleted(_fenceSubmitted);   // 0.0.6d16: the GPU's state at the window's start
  const UInt32 windowStart = flipTimeBase();
  boolean_t interrupts = ml_set_interrupts_enabled(false);
  if (_where != NULL) _where[1] = 1;
  UInt32 before = readReg(kRegScanline) & kScanlineMask;
  if (!(readReg(kRegScanStatus) & kVBlankActive) || before < height || before >= height + kEarlyBlankLines ||
      readReg(kRegCrtcUpdate) != 0 || readReg(kRegCrtcApply) != 0 || (readReg(kRegSurfaceUpdate) & 1) != 0 ||
      (readReg(kRegScalerUpdate) & 0x10000) != 0) {
    ml_set_interrupts_enabled(interrupts);
    flipWindow(windowStart, busy);
    _flipRetries++;
    return false;
  }
  writeReg(kRegDisplayBase, address);
  writeReg(kRegSurface, address);
  writeReg(kRegCrtcApply, 1);
  UInt32 pending = readReg(kRegCrtcApply);
  for (UInt32 i = 0; pending != 0 && i < kApplyPolls; i++) {
    pending = readReg(kRegCrtcApply);
  }
  bool accepted = pending == 0 && flipScanoutAt(address);
  UInt32 after = readReg(kRegScanline) & kScanlineMask;
  bool inBlank = (readReg(kRegScanStatus) & kVBlankActive) != 0 && after >= before && after >= height;
  ml_set_interrupts_enabled(interrupts);
  flipWindow(windowStart, busy);
  _flipNeedActive = true;
  _flipLine = after;
  if (!accepted) {
    _flipFailed++;
    *failed = true;
    return false;
  }
  if (!inBlank) {
    _flipLate++;
  }
  _flips++;
  return true;
}

//
// 0.0.6d16 (the test build of decision 135): one interrupts-off window ended (start: its time base before the interrupts
// went off; busy: the last submitted fence not done then). The where state back to 0.
//
void XenosGPU::flipWindow(UInt32 start, bool busy) {
  const UInt32 length = flipTimeBase() - start;
  if (_where != NULL) _where[1] = 0;
  if (busy) {
    _winBusy++;
    _winBusyBoot++;
    if (length > _winBusyMax) _winBusyMax = length;
    if (length > _winBusyMaxBoot) _winBusyMaxBoot = length;
  } else {
    _winIdle++;
    _winIdleBoot++;
    if (length > _winIdleMax) _winIdleMax = length;
    if (length > _winIdleMaxBoot) _winIdleMaxBoot = length;
  }
}

// The boot's numbers (ioreg -n XenosGPU); the time base runs at 50 MHz: ticks / 50 = us.
void XenosGPU::flipWindowPublish(void) {
  setProperty("XenosGPUFlipWindowBusyUS", (unsigned long long)(_winBusyMaxBoot / 50), 32);
  setProperty("XenosGPUFlipWindowIdleUS", (unsigned long long)(_winIdleMaxBoot / 50), 32);
  setProperty("XenosGPUFlipWindowsBusy", (unsigned long long)_winBusyBoot, 32);
  setProperty("XenosGPUFlipWindowsIdle", (unsigned long long)_winIdleBoot, 32);
  setProperty("XenosGPUFlipHeld", (unsigned long long)_fsHeldBoot, 32);
  setProperty("XenosGPUFlipForced", (unsigned long long)_fsForcedBoot, 32);
}

//
// Time until it is worth looking again: just before blanking, then in short steps.
//
UInt32 XenosGPU::flipPollUS(void) {
  UInt32 line = readReg(kRegScanline) & kScanlineMask, height = readReg(kRegActiveHeight) & kScanlineMask;
  if (line >= height) {
    return 1000;
  }
  UInt32 remaining = height - line;
  if (remaining > 24) {
    UInt32 delay = (remaining - 16) * 14;
    return delay < 4000 ? delay : 4000;
  }
  return 120;
}

//
// The present timer with flips on: draw into the buffer not on screen, flip it, repeat.
//
void XenosGPU::presentFlip(IOTimerEventSource *sender) {
  UInt32 delay = 1000;
  if (ringDrained()) {
    if (_flipFrameReady) {
      bool failed;
      if (flipDuringVBlank(flipAddress(_flipFront ^ 1), &failed)) {
        _flipFront ^= 1;
        _flipFrameReady = false;
        _flipLast = flipTimeBase();
      } else if (failed) {
        flipOff("the display did not take the address");
        sender->setTimeoutMS(_presentMS);
        return;
      }
    }
    if (!_flipFrameReady) {
      ringConstant(0x2319, flipAddress(_flipFront ^ 1));   // RB_COPY_DEST_BASE
      recordPresent();
      submit();
      _flipFrameReady = true;
      _frames++;
      if ((_frames & 31) == 0) {
        reapZombies();
      }
    } else {
      delay = flipPollUS();
    }
  } else {
    _busyTicks++;
  }
  if (flipTimeBase() - _flipLast >= kFlipTimeoutTicks) {
    flipOff("no flip for 100 ms");    // a hang is then measured by the normal present
    sender->setTimeoutMS(_presentMS);
    return;
  }
  sender->setTimeoutUS(delay);
}

//
bool XenosGPU::tiledTestMode(void) {
  return _width == kXenosGPUTiledTestWidth && _height == kXenosGPUTiledTestHeight &&
         readReg(kRegActiveHeight) == kXenosGPUTiledTestHeight && readReg(kRegScanoutPitch) == kXenosGPUTiledTestWidth;
}

const char *XenosGPU::tiledTestName(void) {
  if (_fullScreen) return "full screen test";
  if (_screenAttached) return "screen surface";
  if (_scanoutLive) return "live compositor scanout test";
  return _scanoutTestLeased ? "compositor scanout test" : "tiled scanout test";
}

// For G4c, render the kernel pattern first. For G4d, the compositor's frame is already in the buffer.
void XenosGPU::presentTiledTest(IOTimerEventSource *sender) {
  const char *failure = NULL;
  UInt32 delay = 1000;
  if (!tiledTestMode() || !flipScanoutAt((UInt32)_scanoutPhys)) {
    failure = "tiled scanout state changed before flip";
  } else if (flipTimeBase() - _flipLast >= kFlipTimeoutTicks) {
    failure = "tiled scanout did not flip within 100 ms";
  } else if (_flipFrameReady) {
    // b07 (B-09): the frame to show is ready once its fence has completed; the flip no longer waits for the whole ring to
    // drain. Before, a client drawing at the start of every blank (a screen wait for the blank) kept the ring busy through
    // the flip's lines, and the timer, polling once a millisecond while busy, never flipped ("did not flip within 100 ms",
    // b06-4 and the vblank eye run of 2026-12-04).
    if (fenceCompleted(_tiledTestFence)) {
      bool failed = false;
      if (flipDuringVBlank(_flipBuffer, &failed)) {
        if (_flipLate == 0) {
          _flipFront = 1;
          IOLog("XenosGPU: %s shown: fence %lu, address 0x%08lx, line %lu\n", tiledTestName(),
                (unsigned long)_tiledTestFence, (unsigned long)_flipBuffer, (unsigned long)_flipLine);
          sender->setTimeoutMS(_presentMS);
          return;
        }
        failure = "tiled scanout flip left VBlank";
      } else if (failed) {
        failure = "tiled scanout address was refused";
      }
    }
    delay = flipPollUS();
  } else if (ringDrained()) {
    recordTiledTest();
    _tiledTestFence = recordFence();
    submit();
    _flipFrameReady = true;
  }
  if (failure != NULL) {
    flipOff(failure);
    sender->setTimeoutMS(_presentMS);
  } else {
    sender->setTimeoutUS(delay);
  }
}

// Ends the flips and points the display back at the desktop's scanout buffer, without waiting for VBlank.
//
void XenosGPU::flipOff(const char *why) {
  if (!_flipOn) {
    return;
  }
  const bool tiledTest = _flipTiledTest;
  _flipOn = _flipTiledTest = false;
  _flipFrameReady = false;
  _flipTargetDirty = true;            // the next normal frame resolves to the scanout buffer again
  if (_displayTimer != NULL) {
    _displayTimer->cancelTimeout();
  }
  if (!flipScanoutAt((UInt32)_scanoutPhys)) {
    const bool busy = !fenceCompleted(_fenceSubmitted);   // 0.0.6d16: as in flipDuringVBlank
    const UInt32 windowStart = flipTimeBase();
    boolean_t interrupts = ml_set_interrupts_enabled(false);
    if (_where != NULL) _where[1] = 2;
    writeReg(kRegDisplayBase, (UInt32)_scanoutPhys);
    writeReg(kRegSurface, (UInt32)_scanoutPhys);
    writeReg(kRegCrtcApply, 1);
    for (UInt32 i = 0; readReg(kRegCrtcApply) != 0 && i < kApplyPolls; i++) {
    }
    ml_set_interrupts_enabled(interrupts);
    flipWindow(windowStart, busy);
  }
  _flipFront = 0;
  IOLog("XenosGPU: %s off (%s): %lu flips, %lu late, %lu failed, display at 0x%08lx/0x%08lx\n",
        tiledTest ? tiledTestName() : "page flips", why,
        (unsigned long)_flips, (unsigned long)_flipLate, (unsigned long)_flipFailed,
        (unsigned long)readReg(kRegSurface), (unsigned long)readReg(kRegDisplayBase));
  if (_fullScreen) fullScreenOff(why);   // the full-screen test (XenosGPU_FullScreen.cpp)
  if (tiledTest && _scanoutLive) {
    if (_screenAttached) {
      IOLog("XenosGPU: screen surface detached (%s) after %lu presents\n", why, (unsigned long)_screenPresents);
      _screenAttached = false;
    }
    _scanoutTestOwner = NULL;
    reapScanoutTest();
  }
}

void XenosGPU::armFlip(UInt32 seconds, bool tiledTest, UInt32 readyFence) {
  _flips = _flipLate = _flipFailed = _flipRetries = _flipLine = 0;
  _flipFront = 0;
  _flipFrameReady = readyFence != 0;
  _tiledTestFence = readyFence;
  _flipNeedActive = true;
  _flipLast = flipTimeBase();
  _flipTiledTest = tiledTest;
  _flipOn = true;
  if (seconds != 0) _displayTimer->setTimeoutMS(seconds * 1000);   // 0: the screen surface (B-01), no time limit
  if (tiledTest) _timer->setTimeoutUS(1);
  IOLog("XenosGPU: %s on for %lu s, buffers 0x%08lx and 0x%08lx\n",
        tiledTest ? tiledTestName() : "page flips", (unsigned long)seconds,
        (unsigned long)_scanoutPhys, (unsigned long)_flipBuffer);
}

// A closed client cannot submit again. Keep the reservation until the GPU and display are both done.
void XenosGPU::reapScanoutTest(void) {
  _scanoutLiveGrant.expire(flipTimeBase(), kLiveArmTicks);
  if (_scanoutTestLeased && _scanoutTestOwner == NULL && !_flipOn && fenceCompleted(_scanoutTestFence) &&
      flipScanoutAt((UInt32)_scanoutPhys)) {
    _scanoutTestLeased = _scanoutLive = false;
  }
}

IOReturn XenosGPU::scanoutTestAction(OSObject *owner, void *client, void *operationArg, void *argument, void *pidArg) {
  XenosGPU *self = (XenosGPU *)owner;
  const UInt32 operation = (UInt32)(uintptr_t)operationArg, value = (UInt32)(uintptr_t)argument;
  const UInt32 pid = (UInt32)(uintptr_t)pidArg;
  if (self->_screenAttached) return kIOReturnBusy;     // B-01 holds the second buffer
  if ((operation == kXenosGPUScanoutShow || operation == kXenosGPUScanoutRelease) &&
      self->_scanoutTestOwner != client) return kIOReturnNotPermitted;
  if (self->_flipOn || self->_displayChanged) return kIOReturnBusy;
  if (operation == kXenosGPUScanoutRelease) {
    if (!self->fenceCompleted(self->_scanoutTestFence) || !self->flipScanoutAt((UInt32)self->_scanoutPhys)) {
      return kIOReturnBusy;
    }
    self->_scanoutTestOwner = NULL;
    self->_scanoutTestLeased = self->_scanoutLive = false;
    return kIOReturnSuccess;
  }
  if (self->_gpuLost) return kIOReturnNotResponding;
  if (!self->_presenting || self->_timer == NULL || self->_displayTimer == NULL || self->_fence == NULL ||
      self->_flipBuffer != kXenosGPUTiledTestScanout || !self->tiledTestMode() ||
      !self->flipScanoutAt((UInt32)self->_scanoutPhys)) {
    return kIOReturnNotReady;
  }
  if (operation == kXenosGPUScanoutShow) {
    if (value != self->_scanoutTestFence || (self->_scanoutLive && value == self->_scanoutSeedFence) ||
        !self->fenceCompleted(value)) return kIOReturnNotReady;
    self->armFlip(kXenosGPUTiledTestSeconds, true, value);
    return kIOReturnSuccess;
  }
  self->reapScanoutTest();
  if (self->_scanoutTestLeased) return kIOReturnBusy;
  if (operation == kXenosGPUScanoutSecondArmed) {
    return self->_scanoutLiveGrant.secondArmed(pid) ? kIOReturnSuccess : kIOReturnNotReady;
  }
  if (operation == kXenosGPUScanoutArmLive) {
    const bool repeat = self->getProperty("XenosGPULiveScanoutRepeatTest") == kOSBooleanTrue;
    if (!self->_scanoutLiveGrant.arm(value, flipTimeBase(), repeat)) return kIOReturnBusy;
    IOLog("XenosGPU: live compositor scanout armed for PID %lu\n", (unsigned long)value);
    return kIOReturnSuccess;
  }
  const bool live = operation == kXenosGPUScanoutAcquireLive;
  if (live) {
    // Consume this grant on the attempt, even if the ring is busy.
    if (!self->_scanoutLiveGrant.consume(pid)) return kIOReturnNotPermitted;
    if (!self->waitForRingDrain()) return kIOReturnBusy;
  }
  self->_scanoutTestLeased = true;
  self->_scanoutLive = live;
  self->_scanoutTestOwner = client;
  self->_scanoutTestFence = self->_scanoutSeedFence = 0;
  if (live) {
    // Use the ordinary desktop present packet with the second buffer as its resolve target.
    self->ringPacket0(0x05C8, 1);  // WAIT_UNTIL: 3D idle and clean
    self->ring(1 << 17);
    self->ringConstant(REG_A2XX_RB_COPY_DEST_BASE, self->_flipBuffer);
    self->recordPresent();
    self->ringPacket0(0x05C8, 1);
    self->ring(1 << 17);
    self->ringConstant(REG_A2XX_RB_COPY_DEST_BASE, self->_scanoutPhys);
    self->_scanoutTestFence = self->_scanoutSeedFence = self->recordFence();
    self->submit();
    IOLog("XenosGPU: live compositor scanout seeded for PID %lu, fence %lu\n",
          (unsigned long)pid, (unsigned long)self->_scanoutSeedFence);
  }
  return kIOReturnSuccess;
}

IOReturn XenosGPU::scanoutTest(void *client, UInt32 operation, UInt32 argument, UInt32 windowServerPID) {
  const bool needsValue = operation == kXenosGPUScanoutShow || operation == kXenosGPUScanoutArmLive;
  if (operation > kXenosGPUScanoutSecondArmed || needsValue != (argument != 0) ||
      (operation == kXenosGPUScanoutArmLive && argument > 0x7fffffffu)) {
    return kIOReturnBadArgument;
  }
  if (_gate == NULL) return kIOReturnNotReady;
  return _gate->runAction(&XenosGPU::scanoutTestAction, client, (void *)(uintptr_t)operation,
                          (void *)(uintptr_t)argument, (void *)(uintptr_t)windowServerPID);
}

IOReturn XenosGPU::closeScanoutTestAction(OSObject *owner, void *client, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  if (self->_holdOwner == client) {               // b07: the pointer back, and the counts in the log
    self->holdEnd("its client closed");
  } else if (self->_holdLastClient == client) {
    self->holdLog("its client closed");
  }
  if (self->_holdLastClient == client) self->_holdLastClient = NULL;
  if (self->_fsRefusalClient == client) self->_fsRefusalClient = NULL;   // 0.0.6d8: its refusal log ends here
  if (self->_scanoutTestOwner == client) {
    if (self->_fullScreen) {                         // the full-screen test: the way back (XenosGPU_FullScreen.cpp)
      self->fullScreenEnd("its client closed");
      return kIOReturnSuccess;
    }
    if (self->_screenAttached) {
      if (self->_flipOn) {
        self->flipOff("screen client closed");        // shows the desktop's buffer at once, clears the owner
      } else {
        IOLog("XenosGPU: screen surface detached (client closed before its first present)\n");
        self->_screenAttached = false;
      }
    }
    self->_scanoutTestOwner = NULL;
    self->reapScanoutTest();
  }
  return kIOReturnSuccess;
}

void XenosGPU::closeScanoutTest(void *client) {
  if (_gate != NULL) _gate->runAction(&XenosGPU::closeScanoutTestAction, client);
}

IOReturn XenosGPU::flipAction(OSObject *owner, void *enableArg, void *secondsArg, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  UInt32 operation = (UInt32)(uintptr_t)enableArg, seconds = (UInt32)(uintptr_t)secondsArg;
  if (operation == kXenosGPUFlipOff) {
    self->flipOff("by request");
    return kIOReturnSuccess;
  }
  if (self->_gpuLost) {
    return kIOReturnNotResponding;
  }
  if (!self->_presenting || self->_flipBuffer == 0 || self->_displayTimer == NULL) {
    return kIOReturnNotReady;
  }
  if (self->_flipOn || self->_displayChanged || self->_scanoutTestLeased) {
    return kIOReturnBusy;
  }
  UInt32 height = self->readReg(kRegActiveHeight);
  if (seconds < 1 || seconds > 120 || (height != 1080 && height != 720) ||
      !self->flipScanoutAt((UInt32)self->_scanoutPhys)) {
    return kIOReturnBadArgument;
  }
  const bool tiledTest = operation == kXenosGPUFlipTiledTest;
  if (tiledTest) {
    if (self->getProperty("XenosGPUTiledScanoutTest") != kOSBooleanTrue) {
      return kIOReturnNotPermitted;
    }
    if (seconds != kXenosGPUTiledTestSeconds || !self->tiledTestMode()) {
      return kIOReturnBadArgument;
    }
    if (self->_flipBuffer != kXenosGPUTiledTestScanout || self->_heapMap == NULL || self->_fence == NULL ||
        self->_timer == NULL) {
      return kIOReturnNotReady;
    }
  }
  self->armFlip(seconds, tiledTest, 0);
  return kIOReturnSuccess;
}

IOReturn XenosGPU::setFlip(UInt32 magic, UInt32 operation, UInt32 seconds) {
  if (magic != kXenosGPUFlipMagic || operation > kXenosGPUFlipTiledTest) {
    return kIOReturnBadArgument;
  }
  if (_gate == NULL) {
    return kIOReturnNotReady;
  }
  return _gate->runAction(&XenosGPU::flipAction, (void *)(uintptr_t)operation, (void *)(uintptr_t)seconds);
}

void XenosGPU::flipStatistics(UInt32 *on, UInt32 *flips, UInt32 *late, UInt32 *retries, UInt32 *failed,
                              UInt32 *line) {
  *on = _flipOn ? 1 : 0;
  *flips = _flips;
  *late = _flipLate;
  *retries = _flipRetries;
  *failed = _flipFailed;
  *line = _flipLine;
}

//
// B-01 (roadmap): the screen surface, on the work loop. The mechanism of the live compositor scanout test (G4e to G4g:
// seed the second buffer with the desktop's present, grant it to one client, flip at a VBlank) without its time limit
// and its one-time grant. Nothing here writes a register the flips and the scanout tests do not already write.
//
IOReturn XenosGPU::screenAction(OSObject *owner, void *client, void *operationArg, void *argument, void *valueArg) {
  XenosGPU *self = (XenosGPU *)owner;
  const UInt32 operation = (UInt32)(uintptr_t)operationArg, fence = (UInt32)(uintptr_t)argument;
  UInt32 *value = (UInt32 *)valueArg;
  if (operation == kXenosGPUScreenStatus) {
    *value = !self->_screenAttached ? 0 : (self->_flipOn && self->_flipFront == 1 ? 2 : 1);
    return kIOReturnSuccess;
  }
  if (operation == kXenosGPUScreenDetach && self->_fullScreen) {   // the full-screen test (XenosGPU_FullScreen.cpp)
    if (self->_scanoutTestOwner != client) return kIOReturnNotPermitted;
    self->fullScreenEnd("detached by its client");
    return kIOReturnSuccess;
  }
  if (operation == kXenosGPUScreenDetach) {
    if (!self->_screenAttached || self->_scanoutTestOwner != client) return kIOReturnNotPermitted;
    if (self->_flipOn) {
      self->flipOff("detached by its client");
    } else {
      self->_screenAttached = false;
      self->_scanoutTestOwner = NULL;
      self->reapScanoutTest();
      IOLog("XenosGPU: screen surface detached by its client before its first present\n");
    }
    return kIOReturnSuccess;
  }
  if (self->_fullScreen && (operation == kXenosGPUScreenPresent || operation == kXenosGPUScreenStale ||
                            operation == kXenosGPUScreenLift)) {
    return operation == kXenosGPUScreenPresent ? kIOReturnNotPermitted : kIOReturnUnsupported;   // Present: screen()
  }
  if (operation == kXenosGPUScreenPresent) {
    if (!self->_screenAttached || self->_scanoutTestOwner != client) return kIOReturnNotPermitted;
    if (self->_gpuLost) return kIOReturnNotResponding;
    if (self->_flipOn) {                       // shown already, or the flip is pending: the client draws into it
      self->_screenPresents++;
      if (self->_screenStale) self->drawnPresent(fence);   // b06: the pointer back once this update has completed
      return kIOReturnSuccess;
    }
    if (fence == 0 || fence < self->_scanoutSeedFence || !self->fenceCompleted(fence)) return kIOReturnNotReady;
    if (!self->tiledTestMode() || !self->flipScanoutAt((UInt32)self->_scanoutPhys) || self->_displayChanged) {
      return kIOReturnNotReady;
    }
    self->_screenPresents = 1;
    self->armFlip(0, true, fence);
    IOLog("XenosGPU: screen surface shown from fence %lu\n", (unsigned long)fence);
    return kIOReturnSuccess;
  }
  if (operation == kXenosGPUScreenStale) return self->screenStale(client, fence, value);      // b06 (fence: the argument)
  if (operation == kXenosGPUScreenLift) return self->screenLift(client, fence, value);
  if (operation == kXenosGPUScreenPointerRect) return self->screenPointerRect(fence, value);
  if (operation != kXenosGPUScreenAttach) return kIOReturnBadArgument;
  if (self->_gpuLost) return kIOReturnNotResponding;
  if (self->_flipOn || self->_displayChanged) return kIOReturnBusy;
  self->reapScanoutTest();
  if (self->_scanoutTestLeased) return kIOReturnBusy;
  if (!self->_presenting || self->_timer == NULL || self->_displayTimer == NULL || self->_fence == NULL ||
      self->_flipBuffer != kXenosGPUScreenAddress || !self->tiledTestMode() ||
      !self->flipScanoutAt((UInt32)self->_scanoutPhys)) {
    return kIOReturnNotReady;
  }
  if (!self->waitForRingDrain()) return kIOReturnBusy;
  self->_scanoutTestLeased = true;
  self->_scanoutLive = true;                  // flipOff then clears the owner and reaps, as for the live test
  self->_screenAttached = true;
  self->_screenPresents = 0;
  self->_scanoutTestOwner = client;
  // The desktop's own present, resolved into the second buffer (as the live test's seed).
  self->ringPacket0(0x05C8, 1);  // WAIT_UNTIL: 3D idle and clean
  self->ring(1 << 17);
  self->ringConstant(REG_A2XX_RB_COPY_DEST_BASE, self->_flipBuffer);
  self->recordPresent();
  self->ringPacket0(0x05C8, 1);
  self->ring(1 << 17);
  self->ringConstant(REG_A2XX_RB_COPY_DEST_BASE, self->_scanoutPhys);
  self->_scanoutTestFence = self->_scanoutSeedFence = self->recordFence();
  self->submit();
  *value = self->_scanoutSeedFence;
  IOLog("XenosGPU: screen surface attached, seeded at fence %lu\n", (unsigned long)self->_scanoutSeedFence);
  self->pointerWatchStart();
  return kIOReturnSuccess;
}

//
// B-09, simplest form (b05): wait until the scanout has just passed the rows [top, bottom) (XenosGPUProtocol.h). Not on the
// work loop: it only reads the three display registers the flips read, sleeps and spins with interrupts on. The owner
// check reads two fields without the gate; a wrong answer there costs one wait, nothing else. The line time (14.8 us at
// 1080p and 60 Hz) only shortens the sleep; the decision is always the register's.
//
// b07: the window after the rows is XENOS_GPU_WAIT_WINDOW lines (16 before: b06's 60 s watch had 5 waits time out, each at
// line 0); a scan line that stands still for 2 ms ends the wait at once (kXenosGPUWaitStill) instead of after 40 ms [guess,
// not verified: the timed-out waits of b06 read a counter that stood at 0]; and before the surface is shown the wait
// returns at once (kXenosGPUWaitNotShown): nothing of the client's drawing is on the screen yet, and a wait spinning in the
// blank lines then only competes with the first flip.
static const UInt32 kWaitTimeoutTicks = 40 * 50000;
static const UInt32 kWaitStillTicks = 2 * 50000;
IOReturn XenosGPU::screenWait(void *client, UInt32 span, UInt32 *value) {
  const UInt32 top = span >> 16, bottom = span & 0xFFFF;
  if (!_screenAttached || _scanoutTestOwner != client) return kIOReturnNotPermitted;
  if (_gpuLost || !_presenting) return kIOReturnNotResponding;
  const UInt32 height = readReg(kRegActiveHeight) & kScanlineMask;
  if (height == 0 || top >= bottom || bottom > height) return kIOReturnBadArgument;
  if (!_flipOn || _flipFront != 1) {
    *value = (readReg(kRegScanline) & kScanlineMask) | kXenosGPUWaitNotShown;
    return kIOReturnSuccess;
  }
  const UInt32 window = XENOS_GPU_WAIT_WINDOW(height, top, bottom);
  const UInt32 started = flipTimeBase();
  UInt32 lastLine = 0xFFFFFFFF, lastChange = started;
  for (;;) {
    const UInt32 line = readReg(kRegScanline) & kScanlineMask;
    const bool blank = (readReg(kRegScanStatus) & kVBlankActive) != 0;
    const UInt32 now = flipTimeBase();
    if (bottom == height ? blank && line >= height && line < height + window
                         : line >= bottom && line < bottom + window) {
      *value = line;
      return kIOReturnSuccess;
    }
    if (line != lastLine) {
      lastLine = line;
      lastChange = now;
    } else if (now - lastChange > kWaitStillTicks) {
      *value = line | kXenosGPUWaitStill;
      return kIOReturnTimeout;
    }
    if (now - started > kWaitTimeoutTicks) {
      *value = line;
      return kIOReturnTimeout;
    }
    // Lines to go before the window, as far as the active area tells (past the bottom: the blank's 45 lines are a guess
    // that only sets the sleep).
    const UInt32 ahead = line < bottom ? bottom - line : (line < height ? height - line : 0) + 45 + bottom;
    if (ahead >= 200) {
      IOSleep((ahead - 100) * 15 / 1000);     // to about 100 lines before (1.5 ms); at least 1 ms
    } else {
      IODelay(20);
    }
  }
}

IOReturn XenosGPU::screen(void *client, UInt32 operation, UInt32 argument, UInt32 *value, bool allowed) {
  if (operation == kXenosGPUScreenAttach && !allowed) return kIOReturnNotPermitted;
  if (operation == kXenosGPUScreenWait) return screenWait(client, argument, value);
  if (operation == kXenosGPUScreenPresent && _fullScreen) return fullScreenPresent(client, argument, value);
  if (_gate == NULL) return kIOReturnNotReady;
  const IOReturn result = _gate->runAction(&XenosGPU::screenAction, client, (void *)(uintptr_t)operation,
                                           (void *)(uintptr_t)argument, value);
  // 0.0.6d9: a present of the client that attached the full screen last, after its end, is refused here (screenAction:
  // not the screen surface's owner); the refusal log counts it as well (XenosFullScreen.h, xenosFullScreenEndMark).
  // _fsRefusalClient is read again in the gate.
  if (operation == kXenosGPUScreenPresent && result != kIOReturnSuccess && client != NULL && client == _fsRefusalClient) {
    _gate->runAction(&XenosGPU::fullScreenRefusalAction, client, (void *)(uintptr_t)kXenosCallPresent,
                     (void *)(uintptr_t)result);
  }
  return result;
}
