//
//  XenosGPU.hpp
//  Xenos GPU driver for Mac OS X 10.4 on the Xbox 360 (GPU plan, docs/gpu-driver-plan.md).
//
//  Step 1.1: loaded by hand (tools/host/gpu-dev.sh), never at boot. It takes the GPU from the
//  platform's CPU framebuffer refresh, starts the command processor with the checked reset sequence
//  from XenonCoreGraphics 0.0.5d46, presents the desktop with the GPU every 15 ms, and gives the
//  display back to the platform on unload. Ring, firmware and display code follow XenonCoreGraphics
//  (Copyright (c) 2026 John Davis and contributors), which ran on hardware.
//

#ifndef XenosGPU_hpp
#define XenosGPU_hpp

#include <IOKit/IOService.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOCommandGate.h>
#include <IOKit/IOFilterInterruptEventSource.h>

#include "XenonCommon.hpp"
#include "XenosRegs.hpp"
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"
#include "XenosLiveScanoutGrant.h"
#include "XenosFullScreen.h"
#include "XenosDrawnPointer.h"

class IODeviceMemory;

// One GPU memory allocation (XenosGPU_Memory.cpp, step 1.3).
struct XenosGPUAllocation {
  UInt32            handle;
  IOPhysicalAddress phys;
  UInt32            pages;
  void              *owner;
  IODeviceMemory    *memory;
  UInt32            lastUse;      // fence sequence of the last batch that referenced it (step 1.4)
  bool              zombie;       // owner gone; freed once the GPU and every mapping are done
  bool              cachedReadback;
};

enum { kXenosSavedRegisters = 5 };

static inline UInt32 XenosFloatBits(float f) {
  union {
    float f;
    UInt32 u;
  } value;
  value.f = f;
  return value.u;
}
#define fui XenosFloatBits

#include "../../XenonCoreGraphics/src/adreno_pm4.xml.h"
#include "../../XenonCoreGraphics/src/adreno_common.xml.h"
#include "../../XenonCoreGraphics/src/a2xx.xml.h"

#define XENOS_CP_REG(reg) ((0x4 << 16) | ((unsigned int)((reg) - (0x2000))))

class XenosGPU : public IOService {
  OSDeclareDefaultStructors(XenosGPU);
  typedef IOService super;

public:
  bool start(IOService *provider);
  void stop(IOService *provider);
  void free(void);

  // Debug client (XenosGPU_Debug.cpp, step 1.2).
  IOReturn debugRead(UInt32 offset, UInt32 *value);
  IOReturn debugWrite(UInt32 offset, UInt32 value);
  void cursorTestOff(void);                         // E-01 (c): at stop
  IOReturn submitFence(UInt32 *sequence);
  // 0.0.6d8: client, the GPU client that waits (XenosGPUClient::wait), for the full screen's refusal log; NULL for the debug
  // client.
  IOReturn waitFence(UInt32 sequence, UInt32 timeoutMS, UInt32 *elapsedUS, UInt32 *completed, void *client = NULL);
  void debugStatistics(UInt32 *frames, UInt32 *busyTicks, UInt32 *fencesSubmitted, UInt32 *fenceCompleted,
                       UInt32 *interrupts, UInt32 *lastStatus);
  IOReturn setInterrupt(bool enable);
  IOMemoryDescriptor *fenceMemory(void);
  IOReturn debugGPUWrite(UInt32 address, UInt32 value);

  // GPU memory (XenosGPU_Memory.cpp, step 1.3).
  IOReturn allocateMemory(void *owner, UInt32 bytes, bool cachedReadback, bool logTail, UInt32 *handle, UInt32 *gpuAddress,
                          UInt32 *allocated);
  IOReturn freeMemory(void *owner, UInt32 handle, bool force = false);
  UInt32 freeAllMemory(void *owner);
  IODeviceMemory *memoryForHandle(void *owner, UInt32 handle, bool *cachedReadback);
  void heapStatistics(UInt32 *heapBytes, UInt32 *freeBytes, UInt32 *allocations, UInt32 *largestFree);
  IOReturn scanoutTest(void *client, UInt32 operation, UInt32 argument, UInt32 windowServerPID);
  IOReturn screen(void *client, UInt32 operation, UInt32 argument, UInt32 *value, bool allowed);
  IOReturn screenWait(void *client, UInt32 span, UInt32 *value);
  // The full-screen test (XenosGPU_FullScreen.cpp; only with XenosGPUFullScreenTest, never in a default archive).
  IOReturn fullScreenAttach(void *client, UInt32 argument, UInt32 *value);
  IOReturn pointerHold(void *client, UInt32 operation, UInt32 xy, UInt32 wh, UInt32 *value);   // b07
  void closeScanoutTest(void *client);

  // Command submission (XenosGPU_Submit.cpp, step 1.4).
  IOReturn submitCommands(void *owner, UInt32 handle, UInt32 offset, UInt32 words, UInt32 *sequence,
                          UInt32 *reason, UInt32 *word, UInt32 *detail);

  // Display test (XenosGPU_Debug.cpp, step 1.6).
  IOReturn displayTest(UInt32 magic, UInt32 control, UInt32 surface, UInt32 pitch, UInt32 seconds, UInt32 flags,
                       UInt32 swap, UInt32 *oldControl, UInt32 *oldSurface, UInt32 *oldPitch);

  // Page flips (XenosGPU_Flip.cpp, step 1.6).
  IOReturn setFlip(UInt32 magic, UInt32 enable, UInt32 seconds);
  void flipStatistics(UInt32 *on, UInt32 *flips, UInt32 *late, UInt32 *retries, UInt32 *failed, UInt32 *line);

  // Hang detection (XenosGPU.cpp, step 1.5).
  void gpuStatus(UInt32 *lost, UInt32 *frames, UInt32 *completed);
  IOReturn injectHang(UInt32 magic, UInt32 *sequence);

  // Client type 0: debug client (root), type 1: GPU client.
  IOReturn newUserClient(task_t owningTask, void *securityID, UInt32 type, IOUserClient **handler);

private:
  // MMIO and display.
  IOMemoryMap               *_mmioMap;
  volatile void             *_mmio;
  IOPhysicalAddress         _scanoutPhys;
  IOPhysicalAddress         _linearPhys;
  UInt32                    _width;
  UInt32                    _height;

  // Command ring and helpers.
  IOBufferMemoryDescriptor  *_ringDesc;
  volatile UInt8            *_ring;
  IOPhysicalAddress         _ringPhys;
  UInt32                    _ringWrite;
  UInt32                    _ringWords;     // 0.0.6d10: 8,192 (32 KiB), or 16,384 with XenosGPURing64K (XenosSubmitLimit.h)
  bool                      _ring64K;       // 0.0.6d10: the personality key XenosGPURing64K (decision 73), off by default
  bool                      _submitFullScreenOnly;   // 0.0.6d11: the key XenosGPUSubmitWordsFullScreenOnly, off by default
  UInt32                    _submitWideRefusals;     // 0.0.6d11: submits refused above the others' limit (5 logged a boot)
  UInt32                    _submitLostRefusals;     // 0.0.6d12: submits refused at the hold (XenosSubmitHold.h; 5 logged a boot)
  IOPhysicalAddress         _reservedPhys;  // 0.0.6d10: the GPU heap's reserved part (marker, vertices, fence, ...)
  UInt32                    _heapReserved;  // 0.0.6d10: its bytes, which the GPU memory manager leaves out
  IOBufferMemoryDescriptor  *_markerDesc;
  volatile UInt32           *_marker;
  IOPhysicalAddress         _markerPhys;
  IOMemoryMap               *_heapMap;
  bool                      _useHeap;
  bool                      _libxenonInit;
  bool                      _pageCheck;
  bool                      _psEvent;
  bool                      _forceReset;
  bool                      _xeGInit;      // XenosGPUXeGInit: libxenon Xe_pGInit in place of our ME_INIT
  bool                      _xeInit1;      // XenosGPUXeInit1: libxenon Xe_pInit1 after a 3D-block reset
  bool                      _xeGInitFirst; // XenosGPUXeGInitFirst: libxenon Xe_pGInit, then our own whole CP start
  bool                      _edramInit;    // XenosGPUEdramInit: libxenon edram_init after the stream (decision 7)
  IOBufferMemoryDescriptor  *_texCoordsDesc;
  IOPhysicalAddress         _texCoordsPhys;
  IOBufferMemoryDescriptor  *_quadDesc;
  IOPhysicalAddress         _quadPhys;

  // Fences, command gate and the GPU interrupt (step 1.2).
  IOCommandGate             *_gate;
  volatile UInt32           *_fence;
  IOPhysicalAddress         _fencePhys;
  IOMemoryDescriptor        *_fenceDesc;
  UInt32                    _fenceSubmitted;
  IOFilterInterruptEventSource *_interruptSource;
  volatile UInt32           _interrupts;
  volatile UInt32           _lastInterruptStatus;
  volatile UInt32           _lastInterruptRbbm;
  static IOReturn fenceAction(OSObject *owner, void *sequence, void *, void *, void *);
  UInt32 recordFence(void);
  static IOReturn stopPresentingAction(OSObject *owner, void *, void *, void *, void *);
  static bool interruptFilter(OSObject *owner, IOFilterInterruptEventSource *source);
  static void interruptHandler(OSObject *owner, IOInterruptEventSource *source, int count);

  // GPU memory manager.
  IOPhysicalAddress         _heapBase;
  UInt32                    _heapPages;
  UInt32                    _heapMapBytes;
  UInt32                    _freePages;
  UInt32                    _allocationCount;
  UInt32                    _nextHandle;
  UInt8                     *_pageMap;
  XenosGPUAllocation        *_allocations;
  IOLock                    *_heapLock;
  IOReturn initHeap(void);
  void freeHeap(void);
  static IOReturn gpuWriteAction(OSObject *owner, void *address, void *value, void *, void *);
  void reapZombies(void);
  bool fenceCompleted(UInt32 sequence);

  // Command submission.
  UInt32                    _savedRegisters[kXenosSavedRegisters];
  UInt32                    *_submitWords;
  void                      *_submitRegions;
  UInt16                    *_submitSlots;
  uint32_t                  *_submitHandles;      // 0.0.6d12: each region's handle at the snapshot (XenosSubmitHold.h)
  UInt8                     *_submitUsed;
  UInt32                    _submitted;
  UInt32                    _refused;
  UInt32                    _displayStateWords;   // A1: initDisplayState's ring words, counted at the start
  UInt32                    _submitLimit;         // A1: the most words a submission may have (XenosSubmitLimit.h)
  UInt32                    _submitCapacity;      // 0.0.6d10: _submitWords' size in words (xenosSubmitCeiling)
  IOReturn initSubmit(void);
  void freeSubmit(void);
  static IOReturn submitAction(OSObject *target, void *request, void *, void *, void *);
  static IOReturn submitActionBody(OSObject *target, void *request, void *, void *, void *);
  // 0.0.6d8: the submit's wait for a drained ring, counted (XenosFullScreen.h, XenosDrainCount) and published at most once
  // a second, at a busy answer and at the full screen's off as the registry numbers XenosGPUDrain*.
  XenosDrainCount           _drainBoot;
  XenosDrainCount           _drainAttach;          // the attached client's submits of the current or last attach
  UInt32                    _drainPublished;       // the time base at the last publication
  void drainNote(void *owner, bool waited, bool busy, UInt32 waitedUS);
  void drainPublish(void);

  // Presentation.
  IOWorkLoop                *_workLoop;
  IOTimerEventSource        *_timer;
  bool                      _presenting;
  bool                      _platformStopped;
  UInt32                    _frames;
  UInt32                    _presentMS;
  UInt32                    _busyTicks;
  UInt32                    _busyRun;
  UInt32                    _presentPriority;      // 0.0.6d14: K of XenosGPUPresentPriority, 0 off (XenosPresentPriority.h)
  UInt32                    _priorityPresents;     // 0.0.6d14: the desktop presents drawn by a submission this boot
  bool                      _stallLogged;          // the stall line written in this busy run (XenosStallCheck.h, 0.0.6d15)

  // Hang detection: the ring read pointer standing still for kHangMS while work is queued, measured
  // with the time base (50 MHz): present ticks come late while the ring is busy (step 1.5 run 1).
  bool                      _gpuLost;
  UInt32                    _lastReadPtr;
  UInt32                    _stillSince;
  void declareHang(UInt32 stillMS);

  // Display test: the values to restore, and the timer that restores them.
  IOTimerEventSource        *_displayTimer;
  bool                      _displayChanged;
  bool                      _displaySecond;
  UInt32                    _savedControl;
  UInt32                    _savedSurface;
  UInt32                    _savedPitch;
  UInt32                    _savedSwap;

  // Page flips, off by default: the second buffer is the top 8 MiB of the GPU heap.
  UInt32                    _flipBuffer;
  bool                      _flipOn, _flipFrameReady, _flipNeedActive, _flipTargetDirty, _flipTiledTest;
  UInt32                    _flipFront, _flipLast;
  UInt32                    _flips, _flipLate, _flipRetries, _flipFailed, _flipLine;
  // 0.0.6d16 (the test build of decision 135): the interrupts-off windows of the flips and of flipOff, by the time base,
  // the longest with the GPU busy (the last submitted fence not done at the window's start) and with it idle, and their
  // counts: of the current or last attach (reset at the attach) and of the boot (the registry). XenosGPU_Flip.cpp.
  UInt32                    _winBusyMax, _winIdleMax, _winBusy, _winIdle;
  UInt32                    _winBusyMaxBoot, _winIdleMaxBoot, _winBusyBoot, _winIdleBoot;
  void flipWindow(UInt32 start, bool busy);
  void flipWindowPublish(void);
  // 0.0.6d16: the "where" words beside the boot mark (claimBoot, XenosGPU_Ring.cpp): 0 the magic, 1 the state (1 inside
  // a flip's interrupts-off window, 2 inside flipOff's, 0 outside), 2 the present timer's last time base, 3 its ticks.
  // Written uncached, so that the next start reads where this boot stood if the memory kept its words.
  volatile UInt32           *_where;
  UInt32                    _tiledTestFence;
  void                      *_scanoutTestOwner;
  UInt32                    _scanoutTestFence;
  bool                      _scanoutTestLeased;
  bool                      _scanoutLive;
  XenosLiveScanoutGrant     _scanoutLiveGrant;
  UInt32                    _scanoutSeedFence;
  bool                      _cursorTestOn;           // E-01 (c): a cursor test enabled the cursor
  bool                      _screenAttached;         // B-01: the lease above is the screen surface
  // The full-screen test (XenosFullScreen.h, XenosGPU_FullScreen.cpp): the lease above with both buffers the program's.
  bool                      _fullScreen;
  XenosFullScreen           _fs;
  const char                *_fsWhy;
  UInt32                    _fsTicks;
  UInt32                    _fsWaiters;      // Presents asleep in the gate (fs2)
  // 0.0.6d7: the fence wait's interruptible 1 ms sleep while the full screen is on (XenosGPU_Debug.cpp, waitFence).
  IOTimerEventSource        *_fenceTimer;    // wakes every fence sleeper 1 ms after it was armed
  bool                      _fenceTimerArmed;
  bool                      _fenceTimerOff;  // at stop: no new sleep, the sleepers woken
  UInt32                    _fenceSleepers;  // fence waits asleep in the gate
  IOReturn fenceSleep(void);
  static IOReturn fenceSleepAction(OSObject *owner, void *, void *, void *, void *);
  static IOReturn fenceTimerOffAction(OSObject *owner, void *, void *, void *, void *);
  void fenceTimeout(IOTimerEventSource *sender);
  IOMemoryMap               *_fsMap[2];              // the compare's uncached maps: the desktop's buffer, the second buffer
  static IOReturn fullScreenAttachAction(OSObject *owner, void *client, void *argument, void *value, void *);
  static IOReturn fullScreenPresentAction(OSObject *owner, void *client, void *fence, void *next, void *);
  static IOReturn fullScreenPresentBody(OSObject *owner, void *client, void *fence, void *next, void *);
  // 0.0.6d8: the refusal log of the client that attached last (XenosFullScreen.h, kXenosFullScreenRefusalLogLimit).
  void                      *_fsRefusalClient;     // compared only, never used; cleared at its close
  // 0.0.6d16 (the test build of decision 135): XenosGPUFullScreenFlipIdle, read at each attach (absent: off). The
  // client's flip waits until the GPU has done all its work (the last submitted fence), at most 100 ms, then goes ahead
  // ("forced"). Held and forced flips counted per attach and for the boot.
  bool                      _fsFlipIdle, _fsHolding, _fsForcing;
  UInt32                    _fsHeldSince, _fsHeld, _fsForced, _fsHeldBoot, _fsForcedBoot;
  bool fullScreenHoldFlip(UInt32 now);
  UInt32                    _fsAttaches;           // full-screen attaches of this boot
  UInt32                    _fsRefusals;           // refused calls of the current or last attach
  UInt32                    _fsRefusalTotal;       // of this boot
  void fullScreenRefusal(void *client, int call, IOReturn answer, UInt32 reason, UInt32 word, UInt32 detail);
  static IOReturn fullScreenRefusalAction(OSObject *owner, void *client, void *call, void *answer, void *);
  IOReturn fullScreenPresent(void *client, UInt32 fence, UInt32 *value);
  void fullScreenWake(void);
  void fullScreenEnd(const char *why);
  void fullScreenTick(IOTimerEventSource *sender);
  void fullScreenRecordDesktop(void);
  void fullScreenCompare(void);
  bool fullScreenMap(void);
  void fullScreenUnmap(void);
  void fullScreenOff(const char *why);
  UInt32                    _screenPresents;
  // B-02, first form (b03): the pointer watch while the screen surface is attached (XenosGPU_Pointer.cpp)
  enum { kPointerWords = 9 };
  IOService                *_pointerFramebuffer;     // XenonFramebufferTest, found at start, retained until stop
  bool                      _pointerWatching;
  UInt32                    _pointerLast[kPointerWords];
  UInt32                    _pointerPending;
  UInt32                    _pointerRepresents;
  bool                      _pointerOff;
  bool pointerMemoryPlausible(const void *memory) const;
  void pointerFind(void);
  void pointerRelease(void);
  void pointerWatchStart(void);
  void pointerWatchStop(void);
  bool pointerChanged(void);
  void pointerTick(void);
  // B-02, second form (b06): the pointer drawn into the screen surface while the framebuffer is stale (B-03's next form;
  // only when the owner asks, kXenosGPUScreenStale). XenosDrawnPointer.h does the pixels.
  enum { kDrawnWords = 11, kDrawnTolerance = 2 };   // b08: D-01's largest (faded 2) for the byte-order learning
  IOMemoryMap              *_surfaceMap;             // the screen surface, uncached, mapped at the first stale request
  bool                      _screenStale;
  bool                      _drawnInFlight;          // the owner is drawing: the pointer stays as it is until the drop
  UInt32                    _drawnFence, _drawnFlightStart;
  XdpByteMap                _drawnMap;
  XdpByteMap                _drawnKnown;             // b08: the first map learnt in this load, kept (it never changed)
  bool                      _drawnKnownSet;
  XdpSaved                  _drawnSaved;
  UInt32                    _drawnLast[kDrawnWords];
  UInt32                    _drawnDraws, _drawnLifts, _drawnDrops, _drawnLate, _drawnUnknown;
  IOReturn screenStale(void *client, UInt32 on, UInt32 *value);
  IOReturn screenStaleHeld(const void *shmem, const void *fields, volatile uint32_t *surface, UInt32 *value);   // b10
  UInt32                    _staleNotShown, _staleBusy, _staleLockBusy, _staleMoved, _staleRepresents;   // b10: why "later"
  UInt32                    _staleBehind;            // b11: stale requests that found the surface behind the framebuffer
  UInt32                    _staleTooFew;            // decision 11: "later", fewer than 8 saved pixels to compare
  IOReturn screenLift(void *client, UInt32 span, UInt32 *value);
  IOReturn screenPointerRect(UInt32 which, UInt32 *value);
  void drawnPresent(UInt32 fence);
  void drawnDrop(void);
  void drawnTick(bool force);
  void drawnStop(const char *why);
  // b07: the pointer held out of an area of the framebuffer while a client writes there (XenosPointerHold.h).
  void                     *_holdOwner;              // the client holding, NULL: none
  void                     *_holdLastClient;         // the last client that held: its close logs the counts
  bool                      _holdTaken;              // a reason to hide counted in IOFramebuffer's cursorShow
  bool                      _holdGiving;             // ended, but the shared lock was busy: given back on the next tick
  SInt32                    _holdX, _holdY, _holdW, _holdH;
  UInt32                    _holdStart;
  UInt32                    _holds, _holdTakes, _holdDrawn, _holdNextMove, _holdStillHidden, _holdBusy, _holdLate,
                            _holdRaced, _holdOdd, _holdGiveRetries;
  static IOReturn pointerHoldAction(OSObject *owner, void *client, void *operation, void *area, void *value);
  UInt32 holdEnd(const char *why);
  void holdTick(void);
  void holdLog(const char *why);
  UInt32 flipAddress(UInt32 index);
  bool flipScanoutAt(UInt32 address);
  bool flipDuringVBlank(UInt32 address, bool *failed);
  UInt32 flipPollUS(void);
  void presentFlip(IOTimerEventSource *sender);
  bool tiledTestMode(void);
  void presentTiledTest(IOTimerEventSource *sender);
  const char *tiledTestName(void);
  void armFlip(UInt32 seconds, bool tiledTest, UInt32 readyFence);
  void reapScanoutTest(void);
  static IOReturn scanoutTestAction(OSObject *owner, void *client, void *operation, void *argument, void *windowServerPID);
  static IOReturn screenAction(OSObject *owner, void *client, void *operation, void *argument, void *value);
  static IOReturn closeScanoutTestAction(OSObject *owner, void *client, void *, void *, void *);
  void flipOff(const char *why);
  static IOReturn flipAction(OSObject *owner, void *enable, void *seconds, void *, void *);
  void restoreDisplay(const char *why);
  void displayTimeout(IOTimerEventSource *sender);
  static IOReturn displayTestAction(OSObject *owner, void *request, void *, void *, void *);
  static IOReturn restoreDisplayAction(OSObject *owner, void *, void *, void *, void *);
  static IOReturn injectHangAction(OSObject *owner, void *magic, void *sequence, void *, void *);

  inline void writeReg(UInt32 offset, UInt32 value) { OSWriteBigInt32(_mmio, offset, value); }
  inline UInt32 readReg(UInt32 offset) { return OSReadBigInt32(_mmio, offset); }
  inline void ring(UInt32 value) {
    *(volatile UInt32 *)(_ring + _ringWrite * 4) = value;
    if (++_ringWrite == _ringWords) {
      _ringWrite = 0;
    }
  }
  inline void ringPacket0(UInt16 index, UInt16 count) {
    ring(CP_TYPE0_PKT | ((count - 1) << 16) | (index & 0x7FFF));
  }
  inline void ringPacket3(UInt8 opcode, UInt16 count) {
    ring(CP_TYPE3_PKT | ((count - 1) << 16) | ((opcode & 0xFF) << 8));
  }
  void ringConstant(UInt32 reg, UInt32 value);

  // XenosGPU_Ring.cpp
  IOReturn allocateBuffers(void);
  IOReturn allocateHeapBuffers(void);
  void releaseBuffers(void);
  IOReturn loadFirmware(void);
  void haltCommandProcessor(void);
  bool quiesce(void);
  void dumpRegisters(const char *when);
  void keepNextDump(void);                  // the next dump is kept for relogLoadDump (b20)
  void relogLoadDump(void);                 // the dump at load again, at frame 30 (b20)
  void libxenonCPRegisters(void);
  void libxenonMasterInit(void);
  bool libxenonGInit(void);
  void libxenonInit1(void);
  void dumpPartRegisters(const char *when);
  bool libxenonEdramInit(void);             // XenosGPU_Edram.cpp
  bool edramGateOpen(void);                 // b20: train only in the eject route state (XenosGPU_Edram.cpp)
  void dumpEdramRegisters(const char *when);
  void relogEdram(const char *when);        // the training's kept lines again (XenosGPU_Edram.cpp)
  void startLine(const char *line);         // b21: a line of the start, logged now and kept (XenosGPU.cpp)
  void relogStart(const char *when);        // b21: the start's kept lines again, at frame 50 (XenosGPU.cpp)
  friend struct XenosEdramPort;
  bool waitEdramIdle(UInt32 *value);
  bool resetGraphicsBlocks(const char *when);
  bool ringDrained(void);
  bool waitForRingDrain(void);
  bool waitForRingRoom(UInt32 words);       // A1: for the writers that do not wait for a drained ring
  void submit(void);
  bool runMarker(const char *phase);
  void initMicroEngine(void);
  void initDisplayState(void);
  void setPresentTexture(IOPhysicalAddress address, UInt32 width, UInt32 height, bool smooth);
  void recordTiledTest(void);
  const char *startCommandProcessor(void);
  IOReturn startGPU(void);
  bool claimBoot(void);

  // XenosGPU.cpp
  void present(IOTimerEventSource *sender);
  void recordPresent(void);
  void presentDesktop(void);                        // 0.0.6d14: the timer's present on a drained ring, also for a submission
  IOReturn callPlatform(const char *function);
};

#endif
