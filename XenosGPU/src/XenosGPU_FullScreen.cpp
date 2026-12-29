//
//  XenosGPU_FullScreen.cpp
//  The full-screen test (docs/gpusys-fullscreen-test-plan.md; XenosFullScreen.h has the rules). A test build only, never for
//  the default: nothing here runs unless an administrator client (from 0.0.6d6 also a console user's, with the key
//  XenosGPUFullScreenUser: xenosFullScreenMayAttach) attaches with kXenosFullScreenAttach while the personality
//  keys XenosGPUScreenTest and XenosGPUFullScreenTest are both true (XenosGPUClient::screen). Until then _fullScreen stays
//  false, and every path of XenosGPU outside this file is the one of 0.0.6d2 (the places that test _fullScreen are listed
//  in docs/gpusys-log.md, 2026-12-15).
//
//  The state is the screen surface's (B-01: the lease, the owner, _flipOn with _flipTiledTest), so that every other user
//  of the second buffer stays out while attached, and flipOff(), which a GPU hang, a display change and the stop call,
//  ends this test as it ends B-01.
//

#include "XenosGPU.hpp"

static const UInt32 kTicksPerMS = 50000;    // the Xenon time base runs at 50 MHz (as XenosGPU.cpp)
static const UInt32 kFsHangMS = 2000;       // as kHangMS in XenosGPU.cpp: the present's hang measurement, kept here

// 0.0.6d8: the refusal log's answer numbers (XenosFullScreen.h) are IOKit's: checked against the SDK's names here.
typedef char XenosAnswerNumbersMatch[(kIOReturnNoMemory == (IOReturn)kXenosAnswerNoMemory &&
                                       kIOReturnBadArgument == (IOReturn)kXenosAnswerBadArgument &&
                                       kIOReturnBusy == (IOReturn)kXenosAnswerBusy &&
                                       kIOReturnTimeout == (IOReturn)kXenosAnswerTimeout &&
                                       kIOReturnNotReady == (IOReturn)kXenosAnswerNotReady &&
                                       kIOReturnNotPermitted == (IOReturn)kXenosAnswerNotPermitted &&
                                       kIOReturnAborted == (IOReturn)kXenosAnswerAborted &&
                                       kIOReturnNotResponding == (IOReturn)kXenosAnswerNotResponding &&
                                       kIOReturnNotFound == (IOReturn)kXenosAnswerNotFound) ? 1 : -1];

static inline UInt32 fsTimeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}

//
// Attach (gated). argument: kXenosFullScreenAttach, with kXenosFullScreenCompare for the read-back. out: the first back
// buffer (the second scanout buffer). The conditions are the screen surface's (screenAction's attach).
//
IOReturn XenosGPU::fullScreenAttach(void *client, UInt32 argument, UInt32 *value) {
  *value = 0;
  if (_gate == NULL) return kIOReturnNotReady;
  return _gate->runAction(&XenosGPU::fullScreenAttachAction, client, (void *)(uintptr_t)argument, value);
}

IOReturn XenosGPU::fullScreenAttachAction(OSObject *owner, void *client, void *argumentArg, void *valueArg, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  const UInt32 argument = (UInt32)(uintptr_t)argumentArg;
  UInt32 *value = (UInt32 *)valueArg;
  if (self->_gpuLost) return kIOReturnNotResponding;
  if (self->_flipOn || self->_displayChanged) return kIOReturnBusy;
  self->reapScanoutTest();
  if (self->_scanoutTestLeased) return kIOReturnBusy;
  if (!self->_presenting || self->_timer == NULL || self->_displayTimer == NULL || self->_fence == NULL ||
      self->_flipBuffer != kXenosGPUScreenAddress || !self->tiledTestMode() ||
      !self->flipScanoutAt((UInt32)self->_scanoutPhys)) {
    return kIOReturnNotReady;
  }
  OSNumber *number = OSDynamicCast(OSNumber, self->getProperty("XenosGPUFullScreenWatchdogMS"));
  const UInt32 watchdogMS = xenosFullScreenWatchdogMS(number != NULL, number != NULL ? number->unsigned32BitValue() : 0);
  const bool compare = (argument & kXenosFullScreenCompare) != 0;
  if (compare && !self->fullScreenMap()) return kIOReturnNoMemory;
  const UInt32 now = fsTimeBase();
  self->_scanoutTestLeased = true;
  self->_scanoutLive = true;                 // flipOff then clears the owner and reaps, as for the screen surface
  self->_screenAttached = true;
  self->_screenPresents = 0;
  self->_scanoutTestOwner = client;
  self->_scanoutTestFence = self->_fenceSubmitted;
  self->_fs.attach((UInt32)self->_scanoutPhys, self->_flipBuffer, now, watchdogMS * kTicksPerMS,
                   kXenosFullScreenReturnMS * kTicksPerMS, compare);
  self->_fsWhy = "not ended";
  self->_fsTicks = 0;
  self->_flips = self->_flipLate = self->_flipFailed = self->_flipRetries = self->_flipLine = 0;
  self->_flipFront = 0;                      // 1 once the program's first frame is shown (ScreenStatus 2)
  self->_flipFrameReady = false;
  self->_flipNeedActive = true;
  self->_flipLast = now;
  self->_flipTiledTest = true;
  self->_flipOn = true;
  self->_fullScreen = true;
  self->_fsAttaches++;                       // 0.0.6d8: the refusal log and the drain count start for this client
  // 0.0.6d16 (the test build of decision 135): the key, and the counts of this attach.
  self->_fsFlipIdle = self->getProperty("XenosGPUFullScreenFlipIdle") == kOSBooleanTrue;
  self->_fsHolding = self->_fsForcing = false;
  self->_fsHeld = self->_fsForced = 0;
  self->_winBusyMax = self->_winIdleMax = self->_winBusy = self->_winIdle = 0;
  self->_fsRefusalClient = client;
  self->_fsRefusals = 0;
  xenosDrainClear(&self->_drainAttach);
  self->drainPublish();
  *value = self->_fs.back();
  IOLog("XenosGPU: full screen test attached: the program draws into 0x%08lx and 0x%08lx, the desktop's present stops; "
        "watchdog %lu ms, compare %s, flip idle %s\n", (unsigned long)self->_fs.second, (unsigned long)self->_fs.desktop,
        (unsigned long)watchdogMS, compare ? "on" : "off", self->_fsFlipIdle ? "on" : "off");
  return kIOReturnSuccess;
}

//
// Present: asks for the flip, then waits for it inside the gate in an interruptible sleep (commandSleep gives the gate up
// while it sleeps), so that the client draws its next frame only into a buffer not shown. fs2 (2026-12-15): 0.0.6d3 waited
// outside the gate with IOSleep(1), an uninterruptible wait that the stall logger cannot tell from a stuck process (UWAIT).
// The work loop wakes the waiter at a flip, at the way back's start, at the end and at every tick (the 250 ms limit). A
// signal ends the wait with kIOReturnAborted; the flip asked for still comes, and a Present before it answers busy.
// commandSleep(event, interruptible) without a deadline: IOGraphicsFamily in the same archive calls it already; the
// deadline form is avoided (no kext of the archive uses it). out: the next back buffer, the buffer shown when the flip
// was asked for.
//
void XenosGPU::fullScreenWake(void) {
  if (_fsWaiters != 0 && _gate != NULL) _gate->commandWakeup(&_fs.flips, false);
}

// 0.0.6d8: the present, then the refusal log of its answer.
IOReturn XenosGPU::fullScreenPresentAction(OSObject *owner, void *client, void *fenceArg, void *nextArg, void *) {
  const IOReturn result = fullScreenPresentBody(owner, client, fenceArg, nextArg, NULL);
  ((XenosGPU *)owner)->fullScreenRefusal(client, kXenosCallPresent, result, 0, 0, 0);
  return result;
}

IOReturn XenosGPU::fullScreenPresentBody(OSObject *owner, void *client, void *fenceArg, void *nextArg, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  const UInt32 fence = (UInt32)(uintptr_t)fenceArg;
  if (!self->_fullScreen || self->_scanoutTestOwner != client) return kIOReturnNotPermitted;
  if (self->_gpuLost) return kIOReturnNotResponding;
  switch (self->_fs.present(fence, self->_fenceSubmitted, fsTimeBase())) {
    case XenosFullScreen::OK:
      break;
    case XenosFullScreen::Busy:
      return kIOReturnBusy;
    case XenosFullScreen::BadFence:
      return kIOReturnBadArgument;
    default:
      return kIOReturnNotPermitted;
  }
  self->_screenPresents++;
  const UInt32 flipsBefore = self->_fs.flips;
  const UInt32 next = self->_fs.front;
  self->_timer->setTimeoutUS(1);             // the flip is looked at now, not at the next 15 ms tick
  const UInt32 started = fsTimeBase();
  IOReturn result = kIOReturnSuccess;
  self->_fsWaiters++;
  while (self->_fs.flips == flipsBefore) {
    if (!self->_fullScreen || self->_fs.returning || self->_scanoutTestOwner != client) {
      result = kIOReturnAborted;
      break;
    }
    if ((int32_t)(fsTimeBase() - started) >= (int32_t)(kXenosFullScreenPresentWaitMS * kTicksPerMS)) {
      result = kIOReturnTimeout;
      break;
    }
    if ((int)self->_gate->commandSleep(&self->_fs.flips, THREAD_INTERRUPTIBLE) == THREAD_INTERRUPTED) {
      result = kIOReturnAborted;
      break;
    }
  }
  self->_fsWaiters--;
  if (result == kIOReturnSuccess) *(UInt32 *)nextArg = next;
  return result;
}

IOReturn XenosGPU::fullScreenPresent(void *client, UInt32 fence, UInt32 *value) {
  *value = 0;
  if (_gate == NULL) return kIOReturnNotReady;
  UInt32 next = 0;
  const IOReturn result = _gate->runAction(&XenosGPU::fullScreenPresentAction, client, (void *)(uintptr_t)fence, &next);
  if (result == kIOReturnSuccess) *value = next;
  return result;
}

//
// 0.0.6d8 (gated): the refusal log. A call of the client that attached last, answered other than success, is counted; the
// first kXenosFullScreenRefusalLogLimit of an attach are logged. Calls of any other client are not looked at.
//
void XenosGPU::fullScreenRefusal(void *client, int call, IOReturn answer, UInt32 reason, UInt32 word, UInt32 detail) {
  if (answer == kIOReturnSuccess || client == NULL || client != _fsRefusalClient) return;
  _fsRefusalTotal++;
  if (++_fsRefusals > kXenosFullScreenRefusalLogLimit) return;
  if (call == kXenosCallSubmit && answer == kIOReturnBadArgument && reason != 0) {
    IOLog("XenosGPU: full screen test refusal %lu of attach %lu: %s 0x%08x (%s: reason %lu at word %lu, detail 0x%08lx)%s\n",
          (unsigned long)_fsRefusals, (unsigned long)_fsAttaches, xenosFullScreenCallName(call), answer,
          xenosFullScreenRefusalText(call, (uint32_t)answer, reason), (unsigned long)reason, (unsigned long)word,
          (unsigned long)detail, xenosFullScreenEndMark(_fullScreen));   // 0.0.6d9: the end mark here too
  } else {
    IOLog("XenosGPU: full screen test refusal %lu of attach %lu: %s 0x%08x (%s)%s\n", (unsigned long)_fsRefusals,
          (unsigned long)_fsAttaches, xenosFullScreenCallName(call), answer,
          xenosFullScreenRefusalText(call, (uint32_t)answer, reason), xenosFullScreenEndMark(_fullScreen));
  }
}

// The fence wait's refusal (waitFence runs outside the gate).
IOReturn XenosGPU::fullScreenRefusalAction(OSObject *owner, void *client, void *callArg, void *answerArg, void *) {
  ((XenosGPU *)owner)->fullScreenRefusal(client, (int)(uintptr_t)callArg, (IOReturn)(uintptr_t)answerArg, 0, 0, 0);
  return kIOReturnSuccess;
}

//
// The way back starts (gated or on the work loop): the client loses its buffers and its calls at once.
//
void XenosGPU::fullScreenEnd(const char *why) {
  if (!_fullScreen || !_fs.end(fsTimeBase())) return;
  _fsWhy = why;
  _scanoutTestOwner = NULL;
  fullScreenWake();                          // a waiting Present answers aborted
  IOLog("XenosGPU: full screen test ends (%s) after %lu presents and %lu flips; the desktop comes back\n", why,
        (unsigned long)_fs.presents, (unsigned long)_fs.flips);
  if (_timer != NULL) _timer->setTimeoutUS(1);
}

// The desktop's present (the screen surface's seed, XenosGPU_Flip.cpp), resolved into the buffer not shown.
void XenosGPU::fullScreenRecordDesktop(void) {
  ringPacket0(0x05C8, 1);  // WAIT_UNTIL: 3D idle and clean
  ring(1 << 17);
  ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _fs.back());
  recordPresent();
  ringPacket0(0x05C8, 1);
  ring(1 << 17);
  ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _scanoutPhys);
  const UInt32 fence = recordFence();
  submit();
  _fs.recorded(fence);
}

//
// The present timer while attached (present() calls it in place of the desktop's present).
//
void XenosGPU::fullScreenTick(IOTimerEventSource *sender) {
  const UInt32 now = fsTimeBase();
  fullScreenWake();                          // a waiting Present looks at its 250 ms limit at every tick
  // 1. The present's hang measurement (XenosGPU.cpp): the ring's read pointer standing still while work is queued.
  const bool drained = ringDrained();
  if (!drained) {
    _busyTicks++;
    const UInt32 readPtr = readReg(kXenosRegCpRbReadPtr);
    if (readPtr != _lastReadPtr) {
      _lastReadPtr = readPtr;
      _stillSince = now;
    } else if (now - _stillSince >= kFsHangMS * kTicksPerMS) {
      declareHang((now - _stillSince) / kTicksPerMS);   // flipOff ends the test; the timer is not armed again
      return;
    }
  } else {
    _lastReadPtr = 0xFFFFFFFF;
  }
  // 2. The display as the test set it.
  if (!tiledTestMode() || !flipScanoutAt(_fs.front)) {
    flipOff("the display changed under it");
    sender->setTimeoutMS(_presentMS);
    return;
  }
  if ((++_fsTicks & 63) == 0) reapZombies();
  // 3. The step.
  UInt32 delayUS = _presentMS * 1000;
  for (int pass = 0; pass < 2; pass++) {
    const bool fenceDone = _fs.pending && fenceCompleted(_fs.fence);
    const XenosFullScreen::Step step = _fs.next(now, drained, fenceDone);
    if (step == XenosFullScreen::Watchdog) {
      IOLog("XenosGPU: full screen test: no present for %lu ms (the watchdog's %lu ms)\n",
            (unsigned long)((now - _fs.lastPresent) / kTicksPerMS), (unsigned long)(_fs.watchdog / kTicksPerMS));
      fullScreenEnd("the watchdog");
      continue;                              // the way back's first step in this tick
    }
    if (step == XenosFullScreen::ForceOff) {
      flipOff("the way back took too long: the desktop's buffer at once");
      sender->setTimeoutMS(_presentMS);
      return;
    }
    if (step == XenosFullScreen::Record) {
      fullScreenRecordDesktop();
      delayUS = 1000;
    } else if (step == XenosFullScreen::Flip && fullScreenHoldFlip(now)) {
      delayUS = 1000;                        // 0.0.6d16: held until the GPU has done all its work
    } else if (step == XenosFullScreen::Flip) {
      if (_fs.wantCompare()) fullScreenCompare();
      bool failed = false;
      if (flipDuringVBlank(_fs.target, &failed)) {
        _fsHolding = _fsForcing = false;     // 0.0.6d16: the next flip is held anew
        const bool returning = _fs.returning;
        const bool back = _fs.flipped(now);
        fullScreenWake();                    // the waiting Present returns at once
        if (back) {
          _scanoutTestFence = _fs.fence;
          flipOff(_fsWhy);                   // the desktop's buffer shows the desktop: the 15 ms present again
          sender->setTimeoutMS(_presentMS);
          return;
        }
        if (!returning) {
          _flipFront = 1;
          if (_fs.flips % kXenosFullScreenLogFlips == 0) {
            IOLog("XenosGPU: full screen test: %lu flips (%lu late, %lu retries), %lu presents, %lu busy; compared %lu, "
                  "%lu mixed, %lu stale; longest wait for a blank %lu us\n", (unsigned long)_fs.flips,
                  (unsigned long)_flipLate, (unsigned long)_flipRetries, (unsigned long)_fs.presents,
                  (unsigned long)_fs.busy, (unsigned long)_fs.comparisons, (unsigned long)_fs.mixed,
                  (unsigned long)_fs.stale, (unsigned long)(_fs.longestWait / (kTicksPerMS / 1000)));
            // 0.0.6d16 (the test build of decision 135): the flips' interrupts-off windows of this attach.
            IOLog("XenosGPU: full screen test flip windows: %lu flips; held %lu, forced %lu (flip idle %s); interrupts off: "
                  "the longest %lu us with the GPU busy (%lu windows), %lu us with it idle (%lu windows)\n",
                  (unsigned long)_fs.flips, (unsigned long)_fsHeld, (unsigned long)_fsForced, _fsFlipIdle ? "on" : "off",
                  (unsigned long)(_winBusyMax / 50), (unsigned long)_winBusy, (unsigned long)(_winIdleMax / 50),
                  (unsigned long)_winIdle);
            flipWindowPublish();
          }
        }
        delayUS = 1000;
      } else if (failed) {
        flipOff("the display did not take the address");
        sender->setTimeoutMS(_presentMS);
        return;
      } else {
        delayUS = flipPollUS();
      }
    } else if (_fs.pending || _fs.returning) {
      delayUS = 1000;                        // a fence or a drained ring to wait for
    }
    break;
  }
  sender->setTimeoutUS(delayUS);
}

//
// 0.0.6d16 (the test build of decision 135; docs/gpusys-inflight2-kernel.md, section 4): with XenosGPUFullScreenFlipIdle,
// the client's flip waits until the last submitted fence is done, so the flip's interrupts-off window runs with the GPU
// idle. The tick holds the gate, so no submit starts between this check and the flip. True: hold this tick (counted once
// per flip); after kFsFlipIdleHoldMS of holding the flip goes ahead anyway, counted once as forced. The way back is
// never held.
//
static const UInt32 kFsFlipIdleHoldMS = 100;

bool XenosGPU::fullScreenHoldFlip(UInt32 now) {
  if (!_fsFlipIdle || _fs.returning || fenceCompleted(_fenceSubmitted)) return false;
  if (!_fsHolding) {
    _fsHolding = true;
    _fsHeldSince = now;
    _fsHeld++;
    _fsHeldBoot++;
  }
  if ((int32_t)(now - _fsHeldSince) < (int32_t)(kFsFlipIdleHoldMS * kTicksPerMS)) return true;
  if (!_fsForcing) {
    _fsForcing = true;
    _fsForced++;
    _fsForcedBoot++;
  }
  return false;
}

//
// The compare (the plan's item 4): kXenosFullScreenPlaces x kXenosFullScreenPlaceWords words of the frame to be shown,
// read uncached after its fence and before its flip. Counted, not repaired.
//
void XenosGPU::fullScreenCompare(void) {
  IOMemoryMap *map = _fsMap[_fs.target == _fs.desktop ? 0 : 1];
  if (map == NULL) return;
  volatile const UInt32 *base = (volatile const UInt32 *)map->getVirtualAddress();
  uint32_t words[kXenosFullScreenPlaces * kXenosFullScreenPlaceWords];   // uint32_t: the kernel's UInt32 is a long
  for (UInt32 p = 0; p < kXenosFullScreenPlaces; p++) {
    for (UInt32 w = 0; w < kXenosFullScreenPlaceWords; w++) {
      words[p * kXenosFullScreenPlaceWords + w] = base[xenosFullScreenPlace(p) / 4 + w];
    }
  }
  _fs.compareWords(words);
}

bool XenosGPU::fullScreenMap(void) {
  const UInt32 address[2] = { (UInt32)_scanoutPhys, _flipBuffer };
  for (int i = 0; i < 2; i++) {
    if (_fsMap[i] != NULL) continue;
    IODeviceMemory *memory = IODeviceMemory::withRange(address[i], kXenosFullScreenFrameBytes);
    if (memory != NULL) {
      _fsMap[i] = memory->map(kIOMapInhibitCache);
      memory->release();
    }
    if (_fsMap[i] == NULL) {
      fullScreenUnmap();
      return false;
    }
  }
  return true;
}

void XenosGPU::fullScreenUnmap(void) {
  for (int i = 0; i < 2; i++) {
    if (_fsMap[i] != NULL) {
      _fsMap[i]->release();
      _fsMap[i] = NULL;
    }
  }
}

//
// From flipOff(), whatever ended the test (the way back's last flip, a forced return, a GPU hang, a display change, the
// stop): the counts, and the read-back's maps.
//
void XenosGPU::fullScreenOff(const char *why) {
  _fullScreen = false;
  _fs.on = false;
  fullScreenWake();
  IOLog("XenosGPU: full screen test off (%s): %lu presents, %lu flips, %lu busy, %lu steps back; compared %lu, %lu mixed, "
        "%lu stale; longest wait for a blank %lu us\n", why, (unsigned long)_fs.presents, (unsigned long)_fs.flips,
        (unsigned long)_fs.busy, (unsigned long)_fs.returnSteps, (unsigned long)_fs.comparisons, (unsigned long)_fs.mixed,
        (unsigned long)_fs.stale, (unsigned long)(_fs.longestWait / (kTicksPerMS / 1000)));
  // 0.0.6d8: the attached client's submits and refused calls of this attach (refusals after this line are counted on).
  IOLog("XenosGPU: full screen test drain (attach %lu): %lu submits, %lu waited for the drained ring, the longest %lu us, "
        "%lu busy; %lu refused calls, %lu logged\n", (unsigned long)_fsAttaches, (unsigned long)_drainAttach.submits,
        (unsigned long)_drainAttach.waited, (unsigned long)_drainAttach.longestUS, (unsigned long)_drainAttach.busy,
        (unsigned long)_fsRefusals,
        (unsigned long)(_fsRefusals < kXenosFullScreenRefusalLogLimit ? _fsRefusals : kXenosFullScreenRefusalLogLimit));
  drainPublish();
  // 0.0.6d16 (the test build of decision 135): the flips' interrupts-off windows of this attach (flipOff's included).
  IOLog("XenosGPU: full screen test flip windows (attach %lu): held %lu, forced %lu (flip idle %s); interrupts off: the "
        "longest %lu us with the GPU busy (%lu windows), %lu us with it idle (%lu windows)\n", (unsigned long)_fsAttaches,
        (unsigned long)_fsHeld, (unsigned long)_fsForced, _fsFlipIdle ? "on" : "off", (unsigned long)(_winBusyMax / 50),
        (unsigned long)_winBusy, (unsigned long)(_winIdleMax / 50), (unsigned long)_winIdle);
  flipWindowPublish();
  fullScreenUnmap();
}
