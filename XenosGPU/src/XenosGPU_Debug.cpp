//
//  XenosGPU_Debug.cpp
//  Debug access, fences and the GPU interrupt (GPU plan step 1.2).
//
//  Register reads: any 32-bit register in the 64 KiB MMIO window except data ports whose reads have
//  side effects (PFP and ME firmware data, CP state debug data). Register writes: only the CP and
//  RBBM interrupt control and acknowledge registers. Fences: a CP_MEM_WRITE of an increasing
//  sequence into the fence page (GPU heap + 0xB000), submitted under the work loop's command gate so
//  it never interleaves with a frame. Waiting polls the fence page (1 ms sleeps).
//
//  The GPU interrupt (vector 0x58, OpenBIOS gives xenos@2 "interrupts" = 0x58) is registered only on
//  request (kXenosGPUDebugInterrupt) and removed again on request or at stop. Registered but disabled
//  would be worse than unregistered: XenonPE silences an unclaimed 0x58, a registered one it leaves
//  to the driver.
//

#include "XenosGPU.hpp"
#include <IOKit/IOFilterInterruptEventSource.h>

static const UInt32 kRegCpIntCntl     = 0x1F2 * 4;
static const UInt32 kRegCpIntStatus   = 0x1F3 * 4;
static const UInt32 kRegCpIntAck      = 0x1F4 * 4;
static const UInt32 kRegRbbmIntCntl   = 0x3B4 * 4;
static const UInt32 kRegRbbmIntStatus = 0x3B5 * 4;
static const UInt32 kRegRbbmIntAck    = 0x3B6 * 4;
static const UInt32 kFenceSwap8In32   = 2;

IOReturn XenosGPU::debugRead(UInt32 offset, UInt32 *value) {
  if (offset >= 0x10000 || (offset & 3) != 0) {
    return kIOReturnBadArgument;
  }
  if (offset == kXenosRegCpPfpFirmwareData || offset == kXenosRegCpMeRamData || offset == 0x1ED * 4) {
    return kIOReturnNotPermitted;
  }
  *value = readReg(offset);
  return kIOReturnSuccess;
}

// Roadmap E-01 (c): the display's cursor block (D1CUR_*, named in Linux's r500_reg.h; read as all zero at this
// boot's start, E-01 (b)). Writable only while the XenosGPUCursorTest personality key is set, only the bits named
// there, and the surface only inside the managed GPU heap (a 64 x 64 x 4 picture). XenosGPU disables the cursor
// again at stop if a test left it on.
static const UInt32 kRegCursorControl  = 0x6400;   // D1CUR_CONTROL: bit 0 enable, bits 8-9 mode
static const UInt32 kRegCursorSurface  = 0x6408;   // D1CUR_SURFACE_ADDRESS
static const UInt32 kRegCursorSize     = 0x6410;   // D1CUR_SIZE: width - 1 << 16 | height - 1 (6 bits each)
static const UInt32 kRegCursorPosition = 0x6414;   // D1CUR_POSITION: x << 16 | y (13 bits each)
static const UInt32 kRegCursorHotSpot  = 0x6418;   // D1CUR_HOT_SPOT: x << 16 | y (6 bits each)
static const UInt32 kRegCursorUpdate   = 0x6424;   // D1CUR_UPDATE: bit 16 update lock

static bool cursorBitsNamed(UInt32 offset, UInt32 value, bool *known) {
  *known = true;
  switch (offset) {
  case kRegCursorControl:  return (value & ~0x00000301u) == 0;
  case kRegCursorSurface:  return (value & 0xFFFu) == 0;
  case kRegCursorSize:     return (value & ~0x003F003Fu) == 0;
  case kRegCursorPosition: return (value & ~0x1FFF1FFFu) == 0;
  case kRegCursorHotSpot:  return (value & ~0x003F003Fu) == 0;
  case kRegCursorUpdate:   return (value & ~0x00010000u) == 0;
  default: *known = false; return false;
  }
}

IOReturn XenosGPU::debugWrite(UInt32 offset, UInt32 value) {
  bool cursor = false;
  if (!cursorBitsNamed(offset, value, &cursor) && cursor) {
    return kIOReturnBadArgument;
  }
  if (cursor) {
    if (getProperty("XenosGPUCursorTest") != kOSBooleanTrue) {
      return kIOReturnNotPermitted;
    }
    if (offset == kRegCursorSurface && value != 0 &&
        (_heapPages == 0 || value < _heapBase || value - _heapBase > _heapPages * kXenosGPUPageSize - 64 * 64 * 4)) {
      return kIOReturnBadArgument;
    }
    if (offset == kRegCursorControl && (value & 1) != 0) {
      _cursorTestOn = true;
    }
  } else if (offset != kRegCpIntCntl && offset != kRegCpIntAck && offset != kRegRbbmIntCntl &&
             offset != kRegRbbmIntAck) {
    return kIOReturnNotPermitted;
  }
  writeReg(offset, value);
  IOLog("XenosGPU: debug write 0x%04lx = 0x%08lx\n", (unsigned long)offset, (unsigned long)value);
  return kIOReturnSuccess;
}

IOMemoryDescriptor *XenosGPU::fenceMemory(void) {
  return _fenceDesc;
}

UInt32 XenosGPU::recordFence(void) {
  UInt32 sequence = ++_fenceSubmitted;
  ringPacket3(CP_MEM_WRITE, 2);
  ring((UInt32)_fencePhys | kFenceSwap8In32);
  ring(sequence);
  return sequence;
}

IOReturn XenosGPU::fenceAction(OSObject *owner, void *sequence, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  if (self->_gpuLost) {
    return kIOReturnNotResponding;
  }
  if (!self->_presenting || self->_fence == NULL) {
    return kIOReturnNotReady;
  }
  if (!self->waitForRingRoom(3)) {
    return kIOReturnBusy;            // A1: the ring is full behind a large submission
  }
  *(UInt32 *)sequence = self->recordFence();
  self->submit();
  return kIOReturnSuccess;
}

IOReturn XenosGPU::submitFence(UInt32 *sequence) {
  if (_gate == NULL) {
    return kIOReturnNotReady;
  }
  return _gate->runAction(&XenosGPU::fenceAction, sequence);
}

IOReturn XenosGPU::waitFence(UInt32 sequence, UInt32 timeoutMS, UInt32 *elapsedUS, UInt32 *completed, void *client) {
  if (_fence == NULL) {
    return kIOReturnNotReady;
  }
  // Time base (50 MHz) rather than clock_get_uptime, to keep the kernel imports of the main6 boot set.
  UInt32 start, now;
  __asm__ volatile ("mftb %0" : "=r" (start));
  if (timeoutMS > 10000) {
    timeoutMS = 10000;
  }
  bool aborted = false;
  for (UInt32 slept = 0; ; ) {
    *completed = _fence[kXenosGPUFenceWordSequence];
    if ((SInt32)(*completed - sequence) >= 0 || slept >= timeoutMS || _gpuLost) {
      break;
    }
    const IOReturn sleep = fenceSleep();
    if (sleep == kIOReturnAborted) {
      aborted = true;                        // 0.0.6d7: a signal ends the wait
      break;
    }
    if (sleep != kIOReturnSuccess) {
      IOSleep(1);                            // 0.0.6d2's sleep, outside the full screen (uninterruptible)
    }                                        // else 0.0.6d7's: about 1 ms, interruptible
    __asm__ volatile ("mftb %0" : "=r" (now));
    slept = xenosTimeBaseMS(start, now);     // 0.0.6d9: the limit by the time base after either sleep (0.0.6d8 counted
                                             // the IOSleep(1) calls; their real length here is not known)
  }
  __asm__ volatile ("mftb %0" : "=r" (now));
  *elapsedUS = (now - start) / 50;
  IOReturn answer;
  switch (xenosFenceWaitAnswer((SInt32)(*completed - sequence) >= 0, _gpuLost, aborted)) {
    case kXenosFenceWaitDone:    answer = kIOReturnSuccess; break;
    case kXenosFenceWaitLost:    answer = kIOReturnNotResponding; break;   // step 1.5: this fence will never complete
    case kXenosFenceWaitAborted: answer = kIOReturnAborted; break;
    default:                     answer = kIOReturnTimeout; break;
  }
  // 0.0.6d8: the full screen's refusal log (XenosGPU_FullScreen.cpp); _fsRefusalClient is read again in the gate.
  if (answer != kIOReturnSuccess && client != NULL && client == _fsRefusalClient && _gate != NULL) {
    _gate->runAction(&XenosGPU::fullScreenRefusalAction, client, (void *)(uintptr_t)kXenosCallWait,
                     (void *)(uintptr_t)answer);
  }
  return answer;
}

//
// 0.0.6d7: the fence wait's 1 ms sleep while the full-screen test is on, interruptible (THREAD_INTERRUPTIBLE, as
// Present's wait): the stall logger saw the game in an uninterruptible wait four times on 12-15 (UWAIT), and the game's
// present thread waits for its frame's fence here before the copy (xenos_wait). The sleep is in the gate (commandSleep
// gives the gate up while it sleeps); the fence timer wakes every sleeper 1 ms after it was armed, and an earlier wake is
// only an earlier look at the fence. No new kernel import: the timer, commandSleep and commandWakeup are the ones
// XenosGPU calls already. Outside the full screen, without the timer or after stop: kIOReturnUnsupported, and the wait
// sleeps with IOSleep(1) as in 0.0.6d2. _fullScreen is read here without the gate: a stale answer costs one sleep of the
// other kind; the gated action reads it again.
//
IOReturn XenosGPU::fenceSleep(void) {
  if (!_fullScreen || _fenceTimer == NULL || _gate == NULL) return kIOReturnUnsupported;
  return _gate->runAction(&XenosGPU::fenceSleepAction);
}

IOReturn XenosGPU::fenceSleepAction(OSObject *owner, void *, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  if (!self->_fullScreen || self->_fenceTimerOff) return kIOReturnUnsupported;
  if (!self->_fenceTimerArmed) {
    self->_fenceTimerArmed = true;
    self->_fenceTimer->setTimeoutUS(1000);
  }
  self->_fenceSleepers++;
  const int result = (int)self->_gate->commandSleep(&self->_fenceSleepers, THREAD_INTERRUPTIBLE);
  self->_fenceSleepers--;
  return result == THREAD_INTERRUPTED ? kIOReturnAborted : kIOReturnSuccess;
}

void XenosGPU::fenceTimeout(IOTimerEventSource *) {
  _fenceTimerArmed = false;
  if (_fenceSleepers != 0 && _gate != NULL) _gate->commandWakeup(&_fenceSleepers, false);
}

IOReturn XenosGPU::fenceTimerOffAction(OSObject *owner, void *, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  self->_fenceTimerOff = true;
  self->_fenceTimerArmed = false;
  if (self->_fenceSleepers != 0) self->_gate->commandWakeup(&self->_fenceSleepers, false);
  return kIOReturnSuccess;
}

void XenosGPU::gpuStatus(UInt32 *lost, UInt32 *frames, UInt32 *completed) {
  *lost = _gpuLost ? 1 : 0;
  *frames = _frames;
  *completed = (_fence != NULL) ? _fence[kXenosGPUFenceWordSequence] : 0;
}

//
// Step 1.5 test trigger (root debug client, magic argument): the command processor waits for an
// RBBM_STATUS value that never occurs, then a fence. Nothing behind it runs; the present timer declares
// the hang after kHangMS and the GPU is lost for the rest of the boot.
//
IOReturn XenosGPU::injectHangAction(OSObject *owner, void *magic, void *sequence, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  if ((UInt32)(uintptr_t)magic != kXenosGPUHangMagic) {
    return kIOReturnBadArgument;
  }
  if (self->_gpuLost) {
    return kIOReturnNotResponding;
  }
  if (!self->_presenting || self->_fence == NULL) {
    return kIOReturnNotReady;
  }
  if (!self->waitForRingRoom(7)) {
    return kIOReturnBusy;            // A1: the ring is full behind a large submission
  }
  UInt32 seq = ++self->_fenceSubmitted;
  self->ringPacket3(CP_WAIT_REG_EQ, 4);
  self->ring(kXenosRegRbbmStatus / 4);
  self->ring(0x12345678);
  self->ring(0xFFFFFFFF);
  self->ring(1);
  self->ringPacket3(CP_MEM_WRITE, 2);
  self->ring((UInt32)self->_fencePhys | kFenceSwap8In32);
  self->ring(seq);
  self->submit();
  *(UInt32 *)sequence = seq;
  IOLog("XenosGPU: debug: hang injected (WAIT_REG_EQ for an RBBM_STATUS that never occurs) before fence %lu\n",
        (unsigned long)seq);
  return kIOReturnSuccess;
}

IOReturn XenosGPU::injectHang(UInt32 magic, UInt32 *sequence) {
  if (_gate == NULL) {
    return kIOReturnNotReady;
  }
  return _gate->runAction(&XenosGPU::injectHangAction, (void *)(uintptr_t)magic, sequence);
}

void XenosGPU::debugStatistics(UInt32 *frames, UInt32 *busyTicks, UInt32 *fencesSubmitted,
                               UInt32 *fenceCompleted, UInt32 *interrupts, UInt32 *lastStatus) {
  *frames = _frames;
  *busyTicks = _busyTicks;
  *fencesSubmitted = _fenceSubmitted;
  *fenceCompleted = (_fence != NULL) ? _fence[kXenosGPUFenceWordSequence] : 0;
  *interrupts = _interrupts;
  *lastStatus = _lastInterruptStatus;
}

//
// Primary interrupt context: acknowledge what the CP and RBBM report, count, never schedule work.
//
bool XenosGPU::interruptFilter(OSObject *owner, IOFilterInterruptEventSource *source) {
  XenosGPU *self = (XenosGPU *)owner;
  UInt32 cp = self->readReg(kRegCpIntStatus);
  UInt32 rbbm = self->readReg(kRegRbbmIntStatus);
  if (cp != 0) {
    self->writeReg(kRegCpIntAck, cp);
  }
  if (rbbm != 0) {
    self->writeReg(kRegRbbmIntAck, rbbm);
  }
  self->_interrupts++;
  self->_lastInterruptStatus = cp;
  self->_lastInterruptRbbm = rbbm;
  return false;
}

void XenosGPU::interruptHandler(OSObject *, IOInterruptEventSource *, int) {
}

IOReturn XenosGPU::setInterrupt(bool enable) {
  if (_workLoop == NULL) {
    return kIOReturnNotReady;
  }
  if (enable && _interruptSource == NULL) {
    _interruptSource = IOFilterInterruptEventSource::filterInterruptEventSource(this,
        &XenosGPU::interruptHandler, &XenosGPU::interruptFilter, getProvider(), 0);
    if (_interruptSource == NULL || _workLoop->addEventSource(_interruptSource) != kIOReturnSuccess) {
      IOLog("XenosGPU: cannot register the GPU interrupt\n");
      if (_interruptSource != NULL) {
        _interruptSource->release();
        _interruptSource = NULL;
      }
      return kIOReturnNoResources;
    }
    _interruptSource->enable();
    IOLog("XenosGPU: GPU interrupt registered and enabled (CP_INT_CNTL=0x%08lx RBBM_INT_CNTL=0x%08lx)\n",
          (unsigned long)readReg(kRegCpIntCntl), (unsigned long)readReg(kRegRbbmIntCntl));
  } else if (!enable && _interruptSource != NULL) {
    _interruptSource->disable();
    _workLoop->removeEventSource(_interruptSource);
    _interruptSource->release();
    _interruptSource = NULL;
    IOLog("XenosGPU: GPU interrupt removed after %lu interrupts (last CP 0x%08lx RBBM 0x%08lx)\n",
          (unsigned long)_interrupts, (unsigned long)_lastInterruptStatus,
          (unsigned long)_lastInterruptRbbm);
  }
  return kIOReturnSuccess;
}

//
// Step 1.6 display test: point the display at a framebuffer for a few seconds, then restore (debug client,
// root, magic argument). The values are whitelisted (XenosGPUDebugProtocol.h); the restore runs from a
// kernel timer, at stop and at a GPU hang, so the screen comes back even if the tool dies.
//
static const UInt32 kRegD1GrphControl   = 0x6104;
static const UInt32 kRegD1GrphSurface   = 0x6110;
static const UInt32 kRegD1GrphPitch     = 0x6120;
static const UInt32 kRegD1GrphUpdate    = 0x6144;
static const UInt32 kRegScalerUpdate    = 0x65CC;
static const UInt32 kRegSecondSurface   = 0x2840;
static const UInt32 kRegD1GrphSwap      = 0x610C;       // R600 D1GRPH_SWAP_CONTROL
static const UInt32 kControlChangeable  = 0x00710700;   // bits 8-10 (format), 16 (red/blue), 20-22 (array mode)
static const UInt32 kSwapChangeable     = 0x00000FF3;   // byte swap, colour crossbars

struct XenosDisplayRequest {
  UInt32 control, surface, pitch, seconds, flags, swap;
  UInt32 oldControl, oldSurface, oldPitch;
};

IOReturn XenosGPU::displayTestAction(OSObject *owner, void *requestArg, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)owner;
  XenosDisplayRequest *request = (XenosDisplayRequest *)requestArg;
  if (self->_gpuLost) {
    return kIOReturnNotResponding;
  }
  if (self->_displayChanged || self->_flipOn || self->_scanoutTestLeased) {
    return kIOReturnBusy;               // one test at a time
  }
  if (self->_displayTimer == NULL || self->_mmio == NULL) {
    return kIOReturnNotReady;
  }
  request->oldControl = self->readReg(kRegD1GrphControl);
  request->oldSurface = self->readReg(kRegD1GrphSurface);
  request->oldPitch = self->readReg(kRegD1GrphPitch);
  if ((request->oldControl & ~kControlChangeable) != (request->control & ~kControlChangeable)) {
    return kIOReturnBadArgument;        // only the whitelisted bits may change
  }
  self->_savedControl = request->oldControl;
  self->_savedSurface = request->oldSurface;
  self->_savedPitch = request->oldPitch;
  self->_savedSwap = self->readReg(kRegD1GrphSwap);
  self->_displaySecond = (request->flags & kXenosGPUDisplaySecondSurface) != 0;
  self->_displayChanged = true;
  self->writeReg(kRegD1GrphUpdate, 1);
  self->writeReg(kRegD1GrphControl, request->control);
  self->writeReg(kRegD1GrphSwap, request->swap);
  self->writeReg(kRegD1GrphPitch, request->pitch);
  self->writeReg(kRegD1GrphSurface, request->surface);
  self->writeReg(kRegD1GrphUpdate, 0);
  if (self->_displaySecond) {
    self->writeReg(kRegScalerUpdate, 1);
    self->writeReg(kRegSecondSurface, request->surface);
    self->writeReg(kRegScalerUpdate, 0);
  }
  self->_displayTimer->setTimeoutMS(request->seconds * 1000);
  IOLog("XenosGPU: display test: control 0x%08lx swap 0x%03lx surface 0x%08lx pitch %lu%s for %lu s (was 0x%08lx 0x%08lx %lu)\n",
        (unsigned long)request->control, (unsigned long)request->swap, (unsigned long)request->surface, (unsigned long)request->pitch,
        self->_displaySecond ? " (also 0x2840)" : "", (unsigned long)request->seconds,
        (unsigned long)request->oldControl, (unsigned long)request->oldSurface, (unsigned long)request->oldPitch);
  return kIOReturnSuccess;
}

IOReturn XenosGPU::displayTest(UInt32 magic, UInt32 control, UInt32 surface, UInt32 pitch, UInt32 seconds,
                               UInt32 flags, UInt32 swap, UInt32 *oldControl, UInt32 *oldSurface, UInt32 *oldPitch) {
  if (magic != kXenosGPUDisplayMagic) {
    return kIOReturnBadArgument;
  }
  if ((surface != (UInt32)_linearPhys && surface != (UInt32)_scanoutPhys) || (pitch != 1920 && pitch != 1280) ||
      (control & 3) != 2 || seconds < 1 || seconds > 10 || (flags & ~kXenosGPUDisplaySecondSurface) != 0 ||
      (swap & ~kSwapChangeable) != 0) {
    return kIOReturnBadArgument;
  }
  if (_gate == NULL) {
    return kIOReturnNotReady;
  }
  XenosDisplayRequest request = { control, surface, pitch, seconds, flags, swap, 0, 0, 0 };
  IOReturn status = _gate->runAction(&XenosGPU::displayTestAction, &request);
  *oldControl = request.oldControl;
  *oldSurface = request.oldSurface;
  *oldPitch = request.oldPitch;
  return status;
}

void XenosGPU::restoreDisplay(const char *why) {
  if (!_displayChanged || _mmio == NULL) {
    return;
  }
  if (_displayTimer != NULL) {
    _displayTimer->cancelTimeout();
  }
  writeReg(kRegD1GrphUpdate, 1);
  writeReg(kRegD1GrphControl, _savedControl);
  writeReg(kRegD1GrphSwap, _savedSwap);
  writeReg(kRegD1GrphPitch, _savedPitch);
  writeReg(kRegD1GrphSurface, _savedSurface);
  writeReg(kRegD1GrphUpdate, 0);
  if (_displaySecond) {
    writeReg(kRegScalerUpdate, 1);
    writeReg(kRegSecondSurface, _savedSurface);
    writeReg(kRegScalerUpdate, 0);
  }
  _displayChanged = false;
  IOLog("XenosGPU: display restored (%s): control 0x%08lx surface 0x%08lx pitch %lu\n", why,
        (unsigned long)readReg(kRegD1GrphControl), (unsigned long)readReg(kRegD1GrphSurface),
        (unsigned long)readReg(kRegD1GrphPitch));
}

void XenosGPU::displayTimeout(IOTimerEventSource *sender) {
  if (_flipOn) {
    const bool liveRestored = _flipTiledTest && _scanoutLive && _flipFront == 1 &&
                              _flips == 1 && _flipLate == 0 && _flipFailed == 0;
    flipOff("after the set time");
    if (liveRestored && !_scanoutTestLeased && flipScanoutAt((UInt32)_scanoutPhys)) _scanoutLiveGrant.restored();
    return;
  }
  restoreDisplay("after the test time");
}

IOReturn XenosGPU::restoreDisplayAction(OSObject *owner, void *, void *, void *, void *) {
  ((XenosGPU *)owner)->flipOff("stop");
  ((XenosGPU *)owner)->restoreDisplay("stop");
  return kIOReturnSuccess;
}

// At stop: a cursor test that did not finish leaves no cursor reading a heap that is about to be freed.
void XenosGPU::cursorTestOff(void) {
  if (_cursorTestOn && _mmio != NULL) {
    writeReg(kRegCursorUpdate, 0x00010000);
    writeReg(kRegCursorControl, 0);
    writeReg(kRegCursorSurface, 0);
    writeReg(kRegCursorUpdate, 0);
    IOLog("XenosGPU: cursor test left on; cursor disabled at stop\n");
  }
  _cursorTestOn = false;
}
