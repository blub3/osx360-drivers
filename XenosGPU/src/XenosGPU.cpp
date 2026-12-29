//
//  XenosGPU.cpp
//  Xenos GPU driver, start/stop and presentation (GPU plan step 1.1).
//

#include "XenosGPU.hpp"
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IODeviceMemory.h>
#include "XenosGPUDebugClient.hpp"
#include "XenosGPUClient.hpp"
#include "XenosSubmitLimit.h"
#include "XenosPresentPriority.h"
#include "XenosStallCheck.h"

OSDefineMetaClassAndStructors(XenosGPU, IOService);

static const UInt32 kPresentIntervalMS = 15;
// Step 1.5: queued work and the ring read pointer standing still this long is a GPU hang.
static const UInt32 kHangMS = 2000;
static const UInt32 kTimeBasePerMS = 50000;   // the Xenon time base runs at 50 MHz

// b21 (decision 9, term 3): the start's own lines (markers, command processor, CPU refresh, interrupts, heap,
// pointer watch) are kept and printed again at frame 50, like the training's. On 12-07 both starts lost them to
// the 4 KiB kernel message buffer before syslogd read it. One start per boot, so the store is filled once.
enum { kStartKeptLines = 12, kStartKeptLength = 224 };
static char gStartKept[kStartKeptLines][kStartKeptLength];
static UInt32 gStartKeptCount;
static UInt32 gStartNotKept;

static inline UInt32 timeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}
static const UInt32 kXenosMmioBase = 0xEC800000;
static const UInt32 kXenosMmioSize = 0x10000;

static inline UInt32 drawInitiator(pc_di_primtype prim, pc_di_src_sel source, pc_di_index_size size,
                                   pc_di_vis_cull_mode cull) {
  return (prim << 0) | (source << 6) | ((size & 1) << 11) | ((size >> 1) << 13) | (cull << 9) | (1 << 14);
}

IOReturn XenosGPU::callPlatform(const char *function) {
  const OSSymbol *symbol = OSSymbol::withCString(function);
  if (symbol == NULL) {
    return kIOReturnNoMemory;
  }
  IOReturn result = getPlatform()->callPlatformFunction(symbol, false, NULL, NULL, NULL, NULL);
  symbol->release();
  return result;
}

bool XenosGPU::start(IOService *provider) {
  _mmioMap = NULL;
  _ringDesc = _markerDesc = _texCoordsDesc = _quadDesc = NULL;
  _ring = NULL;
  _marker = NULL;
  _heapMap = NULL;
  _useHeap = false;
  _libxenonInit = (getProperty("XenosGPULibxenonInit") == kOSBooleanTrue);
  _pageCheck = (getProperty("XenosGPUNoPageCheck") != kOSBooleanTrue);
  _psEvent = (getProperty("XenosGPUPsEvent") == kOSBooleanTrue);
  _forceReset = (getProperty("XenosGPUForceReset") == kOSBooleanTrue);
  _xeGInit = (getProperty("XenosGPUXeGInit") == kOSBooleanTrue);     // decision 5 (2026-12-06), off by default
  _xeInit1 = (getProperty("XenosGPUXeInit1") == kOSBooleanTrue);
  _xeGInitFirst = (getProperty("XenosGPUXeGInitFirst") == kOSBooleanTrue);   // lead's remark of 18:55, off by default
  _edramInit = (getProperty("XenosGPUEdramInit") == kOSBooleanTrue);         // decision 7; on in Info.plist since b21 (decision 9), false = b11's start
  // 0.0.6d10 (decision 73): a 64 KiB ring, so that one submission may have 15,360 words; off by default (a test
  // archive's key). Without it the ring, the GPU heap's layout and the published limit are those of 0.0.6d9.
  _ring64K = (getProperty("XenosGPURing64K") == kOSBooleanTrue);
  // 0.0.6d11: with the 64 KiB ring, more than 7,680 words a submission only for the attached full-screen client (row 215's
  // finding: back-to-back large batches of a windowed client starve the desktop's present); off by default.
  _submitFullScreenOnly = (getProperty("XenosGPUSubmitWordsFullScreenOnly") == kOSBooleanTrue);
  _submitWideRefusals = 0;
  _submitLostRefusals = 0;
  _ringWords = kXenosRingWords32K;
  _reservedPhys = 0;
  _heapReserved = 0x10000;
  _workLoop = NULL;
  _timer = NULL;
  _gate = NULL;
  _fence = NULL;
  _fenceDesc = NULL;
  _fenceSubmitted = 0;
  _interruptSource = NULL;
  _interrupts = _lastInterruptStatus = _lastInterruptRbbm = 0;
  _pageMap = NULL;
  _allocations = NULL;
  _heapLock = NULL;
  _heapPages = _freePages = _allocationCount = 0;
  _submitWords = NULL;
  _submitRegions = NULL;
  _submitSlots = NULL;
  _submitHandles = NULL;
  _submitUsed = NULL;
  _submitted = _refused = 0;
  _displayStateWords = _submitLimit = 0;
  _presenting = _platformStopped = false;
  _frames = _busyTicks = _busyRun = 0;
  _presentPriority = _priorityPresents = 0;
  _stallLogged = false;
  _gpuLost = false;
  _displayTimer = NULL;
  _fenceTimer = NULL;                        // 0.0.6d7
  _fenceTimerArmed = _fenceTimerOff = false;
  _fenceSleepers = 0;
  _displayChanged = _displaySecond = false;
  _savedControl = _savedSurface = _savedPitch = _savedSwap = 0;
  _flipBuffer = _flipFront = _flipLast = 0;
  _flipOn = _flipFrameReady = _flipNeedActive = _flipTargetDirty = _flipTiledTest = false;
  _tiledTestFence = 0;
  _scanoutTestOwner = NULL;
  _scanoutTestFence = 0;
  _scanoutTestLeased = false;
  _scanoutLive = false;
  _scanoutLiveGrant.reset();
  _scanoutSeedFence = 0;
  _screenAttached = false;
  _fullScreen = false;                       // the full-screen test (XenosGPU_FullScreen.cpp)
  _fs.reset();
  _fsWhy = "";
  _fsWaiters = 0;
  _fsTicks = 0;
  _fsRefusalClient = NULL;                   // 0.0.6d8: the refusal log and the drain counters
  _fsAttaches = _fsRefusals = _fsRefusalTotal = 0;
  _fsFlipIdle = _fsHolding = _fsForcing = false;   // 0.0.6d16 (the test build of decision 135)
  _fsHeldSince = _fsHeld = _fsForced = _fsHeldBoot = _fsForcedBoot = 0;
  _winBusyMax = _winIdleMax = _winBusy = _winIdle = 0;
  _winBusyMaxBoot = _winIdleMaxBoot = _winBusyBoot = _winIdleBoot = 0;
  _where = NULL;
  xenosDrainClear(&_drainBoot);
  xenosDrainClear(&_drainAttach);
  _drainPublished = 0;
  _fsMap[0] = _fsMap[1] = NULL;
  _pointerFramebuffer = NULL;
  _pointerPending = _pointerRepresents = 0;
  _pointerOff = true;
  _pointerWatching = false;
  _surfaceMap = NULL;                         // B-02, second form (b06)
  _screenStale = _drawnInFlight = false;
  _drawnFence = _drawnFlightStart = 0;
  _drawnSaved.drawn = 0;
  _drawnDraws = _drawnLifts = _drawnDrops = _drawnLate = _drawnUnknown = 0;
  _holdOwner = _holdLastClient = NULL;        // b07: the pointer hold
  _holdTaken = _holdGiving = false;
  _holdX = _holdY = _holdW = _holdH = 0;
  _holdStart = 0;
  _holds = _holdTakes = _holdDrawn = _holdNextMove = _holdStillHidden = _holdBusy = _holdLate = _holdRaced = _holdOdd =
      _holdGiveRetries = 0;
  _cursorTestOn = false;
  _screenPresents = 0;
  _flips = _flipLate = _flipRetries = _flipFailed = _flipLine = 0;
  _lastReadPtr = 0xFFFFFFFF;
  _stillSince = 0;

  if (!super::start(provider)) {
    return false;
  }
  _presentMS = (getProperty("XenosGPUSlowPresent") == kOSBooleanTrue) ? 50 : kPresentIntervalMS;
  {
    // 0.0.6d14: present priority (XenosPresentPriority.h), off unless the personality key is a number from 1 to 10.
    OSObject *key = getProperty("XenosGPUPresentPriority");
    OSNumber *number = OSDynamicCast(OSNumber, key);
    _presentPriority = xenosPresentPriorityTicks(key != NULL, number != NULL, number != NULL ? number->unsigned32BitValue() : 0);
  }
  IOLog("XenosGPU: start (step 1.6: GPU presentation every %lu ms, debug client, fences, GPU memory, command submission, "
        "hang detection, page flips off)\n",
        (unsigned long)_presentMS);

  IODeviceMemory *mmio = IODeviceMemory::withRange(kXenosMmioBase, kXenosMmioSize);
  if (mmio != NULL) {
    _mmioMap = mmio->map();
    mmio->release();
  }
  if (_mmioMap == NULL) {
    IOLog("XenosGPU: cannot map registers\n");
    return false;
  }
  _mmio = (volatile void *)_mmioMap->getVirtualAddress();

  // The platform expert points the display at the second 8 MiB buffer and keeps Tiger's linear
  // framebuffer in the first (XenonPE::mapGPU).
  _scanoutPhys = readReg(kXenosRegD1GrphPriSurfaceAddr);
  _linearPhys = _scanoutPhys - kXenosFramebufferLength;
  PE_Video video;
  getPlatform()->getConsoleInfo(&video);
  _width = video.v_width;
  _height = video.v_height;
  IOLog("XenosGPU: display %lux%lu, linear 0x%08lx, scanout 0x%08lx\n", (unsigned long)_width,
        (unsigned long)_height, (unsigned long)_linearPhys, (unsigned long)_scanoutPhys);
  if (_width == 0 || _height == 0 || _width > 2048 || _height > 2048 ||
      _scanoutPhys != 0x1F800000) {
    IOLog("XenosGPU: unexpected display layout, not taking the GPU\n");
    return false;
  }

  keepNextDump();   // b20: kept for frame 30
  dumpRegisters("at load");
  if (startGPU() != kIOReturnSuccess) {
    IOLog("XenosGPU: GPU start failed, the CPU refresh keeps the display\n");
    releaseBuffers();
    return false;
  }

  _workLoop = IOWorkLoop::workLoop();
  _timer = IOTimerEventSource::timerEventSource(this,
      OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenosGPU::present));
  if (_workLoop == NULL || _timer == NULL || _workLoop->addEventSource(_timer) != kIOReturnSuccess) {
    IOLog("XenosGPU: no timer\n");
    haltCommandProcessor();
    return false;
  }

  // Take the display from the platform's CPU refresh, then present with the GPU.
  IOReturn status = callPlatform(kXenonFuncPlatformStopFB);
  _platformStopped = (status == kIOReturnSuccess);
  char line[kStartKeptLength];
  snprintf(line, sizeof(line), "CPU framebuffer refresh stopped: 0x%08lx", (unsigned long)status);
  startLine(line);
  snprintf(line, sizeof(line), "interrupts at start: CP_INT_CNTL=0x%08lx CP_INT_STATUS=0x%08lx RBBM_INT_CNTL=0x%08lx "
           "RBBM_INT_STATUS=0x%08lx MASTER_INT_SIGNAL=0x%08lx", (unsigned long)readReg(0x1F2 * 4),
           (unsigned long)readReg(0x1F3 * 4), (unsigned long)readReg(0x3B4 * 4),
           (unsigned long)readReg(0x3B5 * 4), (unsigned long)readReg(0x3B7 * 4));
  startLine(line);
  _presenting = true;
  _timer->enable();
  _timer->setTimeoutMS(_presentMS);
  _displayTimer = IOTimerEventSource::timerEventSource(this,
      OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenosGPU::displayTimeout));
  if (_displayTimer != NULL && _workLoop->addEventSource(_displayTimer) != kIOReturnSuccess) {
    _displayTimer->release();
    _displayTimer = NULL;
  }
  // 0.0.6d7: the fence wait's timer (waitFence); without it the fence wait sleeps with IOSleep(1) as before.
  _fenceTimer = IOTimerEventSource::timerEventSource(this,
      OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenosGPU::fenceTimeout));
  if (_fenceTimer != NULL && _workLoop->addEventSource(_fenceTimer) != kIOReturnSuccess) {
    _fenceTimer->release();
    _fenceTimer = NULL;
  }
  _gate = IOCommandGate::commandGate(this);
  if (_gate != NULL && _workLoop->addEventSource(_gate) != kIOReturnSuccess) {
    _gate->release();
    _gate = NULL;
  }
  if (initHeap() != kIOReturnSuccess) {
    IOLog("XenosGPU: no GPU memory manager (no heap)\n");
  } else if (initSubmit() != kIOReturnSuccess) {
    IOLog("XenosGPU: no command submission (no memory)\n");
  } else {
    // A1 (decision 50): what one submission may have. Programs that send more than kXenosCheckMaxWords read it here;
    // without it they send at most kXenosCheckMaxWords (docs/gpusys-larger-submission.md, section 6).
    // 0.0.6d11: with XenosGPUSubmitWordsFullScreenOnly, XenosGPUSubmitWords is what every client may submit, and
    // XenosGPUSubmitWordsFullScreen what the attached full-screen client may; without the key only the first, as before.
    const UInt32 others = xenosSubmitLimitFor(_submitLimit, _submitFullScreenOnly, false);
    setProperty("XenosGPUSubmitWords", (unsigned long long)others, 32);
    drainPublish();                  // 0.0.6d8: the drain counters at 0, readable from the start
    if (_submitFullScreenOnly) {
      setProperty("XenosGPUSubmitWordsFullScreen", (unsigned long long)_submitLimit, 32);
      snprintf(line, sizeof(line), "command submission: up to %lu words for the full-screen client, %lu for the others "
               "(XenosGPUSubmitWordsFullScreenOnly; display state %lu ring words)", (unsigned long)_submitLimit,
               (unsigned long)others, (unsigned long)_displayStateWords);
    } else {
      snprintf(line, sizeof(line), "command submission: up to %lu words (display state %lu ring words)",
               (unsigned long)_submitLimit, (unsigned long)_displayStateWords);
    }
    startLine(line);   // kept for frame 50
    if (_presentPriority != 0) {   // 0.0.6d14
      snprintf(line, sizeof(line), "present priority: a submission draws the desktop's present first when the timer is "
               "%lu busy ticks behind (XenosGPUPresentPriority)", (unsigned long)_presentPriority);
      startLine(line);
    }
  }
  pointerFind();                     // B-02: the framebuffer whose shared cursor memory the pointer watch reads
  registerService();
  return true;
}

void XenosGPU::stop(IOService *provider) {
  IOLog("XenosGPU: stop after %lu frames (%lu ticks waited for a busy ring)\n",
        (unsigned long)_frames, (unsigned long)_busyTicks);
  if (_mmio != NULL) {
    IOLog("XenosGPU: events at stop: PS_EVENT_ADDR=0x%08lx PS_EVENT_DATA=0x%08lx VS_EVENT_ADDR=0x%08lx "
          "CF_EVENT_ADDR=0x%08lx scratch word=0x%08lx\n", (unsigned long)readReg(0x1818),
          (unsigned long)readReg(0x181C), (unsigned long)readReg(0x1804), (unsigned long)readReg(0x182C),
          (unsigned long)(_marker != NULL ? _marker[0x100 / 4] : 0));
  }
  if (_interruptSource != NULL) {
    setInterrupt(false);
  }
  if (_gate != NULL) {
    _gate->runAction(&XenosGPU::restoreDisplayAction);
    _gate->runAction(&XenosGPU::stopPresentingAction);
  }
  pointerWatchStop();                        // B-02
  pointerRelease();
  if (_surfaceMap != NULL) {                 // b06
    _surfaceMap->release();
    _surfaceMap = NULL;
  }
  fullScreenUnmap();                         // the full-screen test's maps, if any (flipOff at stop released them)
  if (_mmio != NULL) {
    cursorTestOff();
    dumpRegisters("at stop");                // roadmap E-05
  }
  if (_displayTimer != NULL) {
    _displayTimer->cancelTimeout();
    _displayTimer->disable();
    if (_workLoop != NULL) {
      _workLoop->removeEventSource(_displayTimer);
    }
  }
  if (_fenceTimer != NULL) {                 // 0.0.6d7: no new fence sleep; the sleepers woken (they go on with IOSleep)
    if (_gate != NULL) _gate->runAction(&XenosGPU::fenceTimerOffAction);
    _fenceTimer->cancelTimeout();
    _fenceTimer->disable();
    if (_workLoop != NULL) {
      _workLoop->removeEventSource(_fenceTimer);
    }
  }
  _presenting = false;
  if (_timer != NULL) {
    _timer->cancelTimeout();
    _timer->disable();
    if (_workLoop != NULL) {
      _workLoop->removeEventSource(_timer);
    }
  }
  if (_mmio != NULL && _ring != NULL && _gpuLost) {
    // The command processor was halted when the hang was declared; the ring will never drain.
    haltCommandProcessor();
    IOLog("XenosGPU: unload after a GPU hang: command processor halted, RBBM_STATUS 0x%08lx; the CPU refresh "
          "keeps the display\n", (unsigned long)readReg(kXenosRegRbbmStatus));
  } else if (_mmio != NULL && _ring != NULL) {
    bool drained = waitForRingDrain();
    bool idle = drained && quiesce();
    haltCommandProcessor();
    IOLog("XenosGPU: ring %s, GPU %s, command processor halted, RBBM_STATUS 0x%08lx\n",
          drained ? "drained" : "NOT drained", idle ? "idle" : "NOT idle",
          (unsigned long)readReg(kXenosRegRbbmStatus));
  }
  if (_platformStopped) {
    IOReturn status = callPlatform(kXenonFuncPlatformStartFB);
    IOLog("XenosGPU: CPU framebuffer refresh started again: 0x%08lx\n", (unsigned long)status);
    _platformStopped = false;
  }
  super::stop(provider);
}

IOReturn XenosGPU::stopPresentingAction(OSObject *owner, void *, void *, void *, void *) {
  ((XenosGPU *)owner)->_presenting = false;
  return kIOReturnSuccess;
}

IOReturn XenosGPU::newUserClient(task_t owningTask, void *securityID, UInt32 type, IOUserClient **handler) {
  IOUserClient *client = NULL;
  if (type == kXenosGPUDebugClientType) {
    client = new XenosGPUDebugClient;
  } else if (type == kXenosGPUClientType) {
    client = new XenosGPUClient;
  } else {
    return kIOReturnUnsupported;
  }
  if (client == NULL) {
    return kIOReturnNoMemory;
  }
  if (!client->initWithTask(owningTask, securityID, type, NULL)) {
    client->release();
    return kIOReturnNotPermitted;
  }
  if (!client->attach(this)) {
    client->release();
    return kIOReturnError;
  }
  if (!client->start(this)) {
    client->detach(this);
    client->release();
    return kIOReturnError;
  }
  *handler = client;
  return kIOReturnSuccess;
}

void XenosGPU::free(void) {
  freeSubmit();
  freeHeap();
  if (_gate != NULL) {
    if (_workLoop != NULL) {
      _workLoop->removeEventSource(_gate);
    }
    _gate->release();
    _gate = NULL;
  }
  if (_timer != NULL) {
    _timer->release();
    _timer = NULL;
  }
  if (_displayTimer != NULL) {
    _displayTimer->release();
    _displayTimer = NULL;
  }
  if (_fenceTimer != NULL) {
    _fenceTimer->release();
    _fenceTimer = NULL;
  }
  if (_workLoop != NULL) {
    _workLoop->release();
    _workLoop = NULL;
  }
  releaseBuffers();
  if (_mmioMap != NULL) {
    _mmioMap->release();
    _mmioMap = NULL;
  }
  super::free();
}

//
// Step 1.5: the GPU made no progress for kHangMS. No known software reset brings a stalled Xenos back
// (step 1.1), so contain it for the rest of the boot: halt the command processor, give the display back
// to XenonPE's CPU refresh, and refuse further work. Runs on the work loop (present timer).
//
void XenosGPU::declareHang(UInt32 stillMS) {
  UInt32 readPtr = readReg(kXenosRegCpRbReadPtr), writePtr = readReg(kXenosRegCpRbWritePtr);
  UInt32 status = readReg(kXenosRegRbbmStatus), meStatus = readReg(kXenosRegCpMeStatus);
  _gpuLost = true;
  _presenting = false;
  flipOff("GPU hang");
  restoreDisplay("GPU hang");
  IOLog("XenosGPU: GPU hang: no progress for %lu ms after %lu frames: rptr=0x%04lx wptr=0x%04lx RBBM_STATUS=0x%08lx "
        "CP_ME_STATUS=0x%08lx, fence %lu of %lu completed\n", (unsigned long)stillMS,
        (unsigned long)_frames, (unsigned long)readPtr, (unsigned long)writePtr, (unsigned long)status,
        (unsigned long)meStatus, (unsigned long)(_fence != NULL ? _fence[0] : 0), (unsigned long)_fenceSubmitted);
  haltCommandProcessor();
  if (_platformStopped) {
    IOReturn result = callPlatform(kXenonFuncPlatformStartFB);
    _platformStopped = false;
    IOLog("XenosGPU: GPU hang: command processor halted, CPU framebuffer refresh started: 0x%08lx; GPU commands are "
          "refused until the next boot\n", (unsigned long)result);
  }
}

//
// One frame: draw the linear framebuffer into EDRAM, then resolve it into the tiled scanout buffer.
//
void XenosGPU::recordPresent(void) {
  ringConstant(REG_A2XX_RB_MODECONTROL, A2XX_RB_MODECONTROL_EDRAM_MODE(COLOR_DEPTH));
  ringPacket3(CP_DRAW_INDX, 2);
  ring(0x00000000);
  ring((4 << 16) | drawInitiator(DI_PT_TRISTRIP, DI_SRC_SEL_AUTO_INDEX, INDEX_SIZE_IGN, IGNORE_VISIBILITY));
  ringConstant(REG_A2XX_RB_MODECONTROL, A2XX_RB_MODECONTROL_EDRAM_MODE(EDRAM_COPY));
  ringPacket3(CP_DRAW_INDX, 2);
  ring(0x00000000);
  ring((3 << 16) | drawInitiator(DI_PT_RECTLIST, DI_SRC_SEL_AUTO_INDEX, INDEX_SIZE_IGN, IGNORE_VISIBILITY));
}

// The desktop's present on a drained ring: the timer's (present) and, with XenosGPUPresentPriority (0.0.6d14), a
// submission's when the timer has fallen behind (XenosGPU_Submit.cpp, XenosPresentPriority.h). Under the gate.
void XenosGPU::presentDesktop(void) {
  if (_flipTargetDirty) {
    ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _scanoutPhys);
    _flipTargetDirty = false;
  }
  recordPresent();
  if (_screenAttached || _pointerWatching) pointerTick();   // B-02: the pointer into the screen surface
  submit();
  _frames++;
  if ((_frames & 31) == 0) {
    reapZombies();
  }
  if (_frames == 30) {
    relogLoadDump();   // b20: the dump at load, lost to the 4 KiB message buffer at the start
  }
  if (_frames == 50 && _edramInit) {
    relogEdram("again at frame 50");   // the training's lines, lost to the 4 KiB message buffer at the start
  }
  if (_frames == 50) {
    // b21: the start's own lines, lost twice on 12-07. After the training's, so they are the newest lines
    // when the harness reads the kernel buffer about 1 s after the load (frame 50 is about 0.75 s in).
    relogStart("again at frame 50");
  }
  if (_frames == 100) {
    dumpRegisters("after 100 presents");   // roadmap E-05: the state at four moments
  }
  _stallLogged = false;
  _lastReadPtr = 0xFFFFFFFF;   // the next busy tick starts a new standstill measurement
}

void XenosGPU::present(IOTimerEventSource *sender) {
  if (!_presenting) {
    return;
  }
  if (_where != NULL) {             // 0.0.6d16: where this boot stood (claimBoot): the present timer's time base and ticks
    _where[2] = timeBase();
    _where[3] = _where[3] + 1;
  }
  reapScanoutTest();
  holdTick();                       // b07: a pointer hold never outlives 100 ms
  if (_fullScreen) {                // the full-screen test: no desktop present while attached (XenosGPU_FullScreen.cpp)
    fullScreenTick(sender);
    return;
  }
  if (_flipOn) {
    if (!_flipTiledTest) {
      presentFlip(sender);
      return;
    }
    if (_flipFront == 0) {
      presentTiledTest(sender);
      return;
    }
    if (!tiledTestMode() || !flipScanoutAt(_flipBuffer)) {
      flipOff("tiled scanout state changed");
    }
    // Keep resolving the live desktop into its original off-screen buffer during the test.
  }
  if (ringDrained()) {
    presentDesktop();
  } else {
    _busyTicks++;
    UInt32 readPtr = readReg(kXenosRegCpRbReadPtr), now = timeBase();
    if (readPtr != _lastReadPtr) {
      _lastReadPtr = readPtr;
      _stillSince = now;
    } else if (now - _stillSince >= kHangMS * kTimeBasePerMS) {
      declareHang((now - _stillSince) / kTimeBasePerMS);
      return;   // the timer is not armed again: no more GPU presentation in this boot
    }
    _busyRun++;   // busy ticks in a row, the ring moving or not: the present priority's count (XenosPresentPriority.h)
    // Log the first stall of each busy run: the read pointer still for kXenosStallMS (0.0.6d15, XenosStallCheck.h).
    // Through 0.0.6d14 the 10th busy tick wrote it, also on a moving ring (decision 99).
    if (xenosStallDue(now, _stillSince, kTimeBasePerMS, _stallLogged)) {
      _stallLogged = true;
      UInt32 writePtr = readReg(kXenosRegCpRbWritePtr), stillMS = (now - _stillSince) / kTimeBasePerMS;
      dumpRegisters("at a stall");             // roadmap E-05: the second start's stall
      // The tick's pointers first (decision 99's test reads "rptr=0xR wptr=0xW sw=0xS"), then the ones after the dump.
      IOLog("XenosGPU: stall after %lu frames: rptr=0x%04lx wptr=0x%04lx sw=0x%04lx RBBM_STATUS=0x%08lx "
            "CP_ME_STATUS=0x%08lx CP_STAT=0x%08lx; still %lu ms, busy run %lu, after the dump rptr=0x%04lx "
            "wptr=0x%04lx\n", (unsigned long)_frames, (unsigned long)readPtr, (unsigned long)writePtr,
            (unsigned long)_ringWrite, (unsigned long)readReg(kXenosRegRbbmStatus),
            (unsigned long)readReg(kXenosRegCpMeStatus), (unsigned long)readReg(0x47F * 4), (unsigned long)stillMS,
            (unsigned long)_busyRun, (unsigned long)readReg(kXenosRegCpRbReadPtr),
            (unsigned long)readReg(kXenosRegCpRbWritePtr));
      // Interrupt registers: XenonPE silences unclaimed GPU vector 0x58 by writing CP/RBBM_INT_CNTL.
      IOLog("XenosGPU: stall interrupts: CP_INT_CNTL=0x%08lx CP_INT_STATUS=0x%08lx RBBM_INT_CNTL=0x%08lx "
            "RBBM_INT_STATUS=0x%08lx MASTER_INT_SIGNAL=0x%08lx\n", (unsigned long)readReg(0x1F2 * 4),
            (unsigned long)readReg(0x1F3 * 4), (unsigned long)readReg(0x3B4 * 4),
            (unsigned long)readReg(0x3B5 * 4), (unsigned long)readReg(0x3B7 * 4));
    }
    sender->setTimeoutMS(_presentMS);
    return;
  }
  _busyRun = 0;
  sender->setTimeoutMS(_presentMS);
}

void XenosGPU::startLine(const char *line) {
  IOLog("XenosGPU: %s\n", line);
  if (gStartKeptCount < kStartKeptLines) {
    snprintf(gStartKept[gStartKeptCount], kStartKeptLength, "%s", line);   // snprintf: no new kernel import
    gStartKeptCount++;
  } else {
    gStartNotKept++;
  }
}

void XenosGPU::relogStart(const char *when) {
  for (UInt32 i = 0; i < gStartKeptCount; i++) {
    IOLog("XenosGPU: [%s] %s\n", when, gStartKept[i]);
  }
  if (gStartNotKept != 0) {
    IOLog("XenosGPU: [%s] %lu more start lines not kept\n", when, (unsigned long)gStartNotKept);
  }
}
