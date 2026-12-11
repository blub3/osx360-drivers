//
//  XenonPE_GPU.cpp
//  Xbox 360 platform expert
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include "XenonPE.hpp"
#include "XenosRegs.hpp"

//
// Candidates for the CPU refresh (the lead's finding of 2026-12-06 16:40: the whole-screen copy holds the one
// processor with interrupts off for about 0.29 s at 720p and 0.7 s at 1080p, every 0.5 s of rest). Each is off by
// default, behind its own boolean key of the XenonPE personality; with none of them set, the timer calls
// refreshFramebuffer() and rests 500 ms as before, and stopFramebuffer() is unchanged.
//   XenonFBRefreshInterrupts  the timer's copy runs with interrupts on (refreshFramebuffer() itself, used by the
//                             panic path and at start, keeps them off).
//   XenonFBRefreshBand32 / XenonFBRefreshBand16 / XenonFBRefreshBand8
//                             the timer copies 32 / 16 / 8 rows per tick, kRefreshBandGapMS apart; after the last
//                             band of the screen the usual 500 ms. The first key that is set wins.
//   XenonFBRefreshFastLoop    the per-row part of the tiling arithmetic once per row, four pixels per step; the
//                             same index for every pixel (tools/gpu/test-refresh-copy.sh).
//   XenonFBRefreshTiming      every 16 screens, one line: the copy time per screen and the longest burst.
// With the interrupts key or a band key set, stopFramebuffer() stops the timer under its work loop's gate, so it
// returns only after a copy in progress has ended (a timer action runs under that gate; IOTimerEventSource::disable() alone does
// not wait for it, xnu-792.24.17).
//
static const UInt32 kRefreshBandGapMS  = 10;
static const UInt32 kRefreshTimingEach = 16;
static bool   sRefreshCandidates;
static bool   sRefreshInterruptsOn;
static bool   sRefreshFastLoop;
static bool   sRefreshTiming;
static bool   sRefreshGated;
static UInt32 sRefreshBandRows;
static UInt32 sRefreshBandNext;
static UInt32 sTimingScreens, sTimingBursts, sTimingScreenTicks, sTimingTotalTicks, sTimingLongestTicks;

//
// XenonFBSwitchFirst (2026-12-07, off by default, the lead's decision 13): at start, the display shows the second buffer
// before prepGraphicsFramebuffer() writes Tiger's linear, host-order picture into the first. Without it the first buffer
// is converted while it is still shown, and for about a second the screen shows that picture through the tiled,
// little-endian scanout: grey without blue (yellow-green) and the apple as rows of dashes (the owner, 2026-12-07 17:24).
// The second buffer gets the shown buffer's bytes first, so the switch changes nothing on the screen; the conversion and
// the refresh afterwards write the same picture into it again. Without the key: the same writes in the same order.
//
static void switchScanout(volatile void *mmio, UInt32 physAddr) {
  OSWriteBigInt32(mmio, 0x6144, 1);
  OSWriteBigInt32(mmio, kXenosRegD1GrphPriSurfaceAddr, physAddr);
  OSWriteBigInt32(mmio, 0x6144, 0);

  OSWriteBigInt32(mmio, 0x65cc, 1);
  OSWriteBigInt32(mmio, 0x2840, physAddr);
  OSWriteBigInt32(mmio, 0x65cc, 0);
}

static inline UInt32 refreshTimeBase(void) {
  UInt32 now;
  __asm__ volatile ("mftb %0" : "=r" (now));
  return now;
}

// refresh-copy begin (tools/gpu/test-refresh-copy.sh compiles this part on the host)
//
// Copies rows [first, end) of Tiger's linear framebuffer into the scanout's tiled layout.
// Calculation pulled from libxenon.
//
static void refreshCopyRows(volatile UInt32 *srcFB, volatile UInt32 *destFB, UInt32 width, UInt32 rowBytes,
                            UInt32 first, UInt32 end, bool fast) {
  UInt32 rowWords = rowBytes / sizeof (*srcFB);
  if (!fast) {
    for (unsigned long y = first; y < end; y++) {
      for (unsigned long x = 0; x < width; x++) {
        UInt32 index = (((y >> 5) * 32 * width
          + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) + (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
        destFB[index] = OSSwapHostToLittleInt32(srcFB[x + (y * rowWords)]);
      }
    }
    return;
  }

  //
  // The same index: the row's terms once per row. Four pixels x..x+3 (x a multiple of 4) differ only in (x & 3),
  // the index's two lowest bits, which no other term sets and the flip ((y & 8) << 2, bit 5) does not touch, so they
  // land in four consecutive words.
  //
  for (UInt32 y = first; y < end; y++) {
    UInt32 rowBase = (y >> 5) * 32 * width + ((y & 1) << 2) + (((y & 31) >> 1) << 6);
    UInt32 flip = (y & 8) << 2;
    volatile UInt32 *src = srcFB + y * rowWords;
    UInt32 x = 0;
    for (; x + 4 <= width; x += 4) {
      volatile UInt32 *dest = destFB + ((rowBase + ((x >> 5) << 10) + (((x & 31) >> 2) << 3)) ^ flip);
      dest[0] = OSSwapHostToLittleInt32(src[x]);
      dest[1] = OSSwapHostToLittleInt32(src[x + 1]);
      dest[2] = OSSwapHostToLittleInt32(src[x + 2]);
      dest[3] = OSSwapHostToLittleInt32(src[x + 3]);
    }
    for (; x < width; x++) {
      destFB[(rowBase + ((x >> 5) << 10) + (x & 3) + (((x & 31) >> 2) << 3)) ^ flip] = OSSwapHostToLittleInt32(src[x]);
    }
  }
}
// refresh-copy end

//
// Handles the framebuffer timer refresh.
//
void XenonPE::handleFramebufferTimer(IOTimerEventSource *sender) {
  if (!sRefreshCandidates) {
    refreshFramebuffer();
    _gpuTimerEventSource->setTimeoutMS(500);
    return;
  }

  PE_Video videoInfo;
  getConsoleInfo(&videoInfo);
  UInt32 height = videoInfo.v_height;
  UInt32 first = 0;
  UInt32 end = height;
  if (sRefreshBandRows != 0) {
    first = (sRefreshBandNext < height) ? sRefreshBandNext : 0;
    end = (height - first > sRefreshBandRows) ? first + sRefreshBandRows : height;
  }

  // platform's hang watch (XenonHangWatch, d17): once its status row is drawn, the copy leaves the row's rows
  // alone (XenonPE_Panic.cpp, hangWatchCopyRanges). Without the watch it answers false and the copy is as before.
  unsigned int keep[4], keepCount = 0;
  bool keepRow = hangWatchCopyRanges(height, first, end, keep, &keepCount);

  UInt32 start = refreshTimeBase();
  boolean_t ints = false;
  if (!sRefreshInterruptsOn) {
    ints = ml_set_interrupts_enabled(false);
  }
  // platform's hang watch d18: the live row's copy cell shows the processor that began this band until it
  // ends ('.' between bands); a no-op until the watch's status row is drawn, and without the watch.
  hangWatchCopyMark(true);
  if (!keepRow) {
    refreshCopyRows((volatile UInt32*)_fbMem, (volatile UInt32*)_gpuMem, videoInfo.v_width, videoInfo.v_rowBytes,
                    first, end, sRefreshFastLoop);
  } else {
    for (unsigned int k = 0; k < keepCount; k++) {
      refreshCopyRows((volatile UInt32*)_fbMem, (volatile UInt32*)_gpuMem, videoInfo.v_width, videoInfo.v_rowBytes,
                      keep[2 * k], keep[2 * k + 1], sRefreshFastLoop);
    }
  }
  hangWatchCopyMark(false);
  if (!sRefreshInterruptsOn) {
    ml_set_interrupts_enabled(ints);
  }
  UInt32 burst = refreshTimeBase() - start;

  bool screenDone = (end >= height);
  sRefreshBandNext = screenDone ? 0 : end;

  if (sRefreshTiming) {
    // Time base 50 MHz (49.875 MHz measured on this console, 0.25% apart): ticks / 50 = microseconds.
    sTimingBursts++;
    sTimingScreenTicks += burst;
    if (burst > sTimingLongestTicks) {
      sTimingLongestTicks = burst;
    }
    if (screenDone) {
      sTimingTotalTicks += sTimingScreenTicks;
      sTimingScreenTicks = 0;
      if (++sTimingScreens == kRefreshTimingEach) {
        XESYSLOG("refresh: %lu screens %lux%lu, copy %lu us per screen in %lu bursts, longest burst %lu us "
                 "(interrupts %s, band %lu rows, fast loop %s)", (unsigned long)sTimingScreens,
                 (unsigned long)videoInfo.v_width, (unsigned long)height,
                 (unsigned long)(sTimingTotalTicks / sTimingScreens / 50), (unsigned long)(sTimingBursts / sTimingScreens),
                 (unsigned long)(sTimingLongestTicks / 50), sRefreshInterruptsOn ? "on" : "off",
                 (unsigned long)sRefreshBandRows, sRefreshFastLoop ? "on" : "off");
        sTimingScreens = sTimingBursts = sTimingTotalTicks = sTimingLongestTicks = 0;
      }
    }
  }

  _gpuTimerEventSource->setTimeoutMS(screenDone ? 500 : kRefreshBandGapMS);
}

//
// Prepares any existing framebuffer image for new display.
//
void XenonPE::prepGraphicsFramebuffer(void) {
  PE_Video videoInfo;
  volatile UInt32 *srcFB = (volatile UInt32*)_gpuMem;
  volatile UInt32 *destFB = (volatile UInt32*)_fbMem;

  getConsoleInfo(&videoInfo);

  // Only handle graphics mode.
  if (PE_state.video.v_display) {
    memcpy((void*)_gpuMem, (void*)_fbMem, kXenosFramebufferLength);

    //
    // Convert each pixel from GPU format to ARGB.
    // Calculation pulled from libxenon.
    //
    for (unsigned long y = 0; y < videoInfo.v_height; y++) {
      for (unsigned long x = 0; x < videoInfo.v_width; x++) {
        UInt32 index = (((y >> 5) * 32 * videoInfo.v_width
          + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) + (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
        destFB[x + (y * (videoInfo.v_rowBytes / sizeof (*srcFB)))] = OSSwapLittleToHostInt32(srcFB[index]);
      }
    }
  }

  refreshFramebuffer();
}

//
// Refreshes the framebuffer image.
//
void XenonPE::refreshFramebuffer(void) {
  PE_Video videoInfo;
  volatile UInt32 *srcFB = (volatile UInt32*)_fbMem;
  volatile UInt32 *destFB = (volatile UInt32*)_gpuMem;

  getConsoleInfo(&videoInfo);

  boolean_t ints = ml_set_interrupts_enabled(false);

  //
  // Convert each pixel over (the whole screen, interrupts off: also the panic path's copy).
  //
  refreshCopyRows(srcFB, destFB, videoInfo.v_width, videoInfo.v_rowBytes, 0, videoInfo.v_height, sRefreshFastLoop);

  ml_set_interrupts_enabled(ints);
}

//
// Prepares the GPU and simple copy structures.
//
bool XenonPE::mapGPU(void) {
  _gpuMmioDeviceMemory = IODeviceMemory::withRange(kXenosMmioAddress, kXenosMmioLength);
  if (_gpuMmioDeviceMemory == NULL) {
    XESYSLOG("Failed to get display adapter registers");
    return false;
  }

  _gpuMmioMap = _gpuMmioDeviceMemory->map();
  if (_gpuMmioMap == NULL) {
    XESYSLOG("Failed to map display adapter registers");
    return false;
  }
  _gpuMmioMem = (volatile void*) _gpuMmioMap->getVirtualAddress();

  _fbPhysAddr = OSReadBigInt32(_gpuMmioMem, kXenosRegD1GrphPriSurfaceAddr);
  _fbDeviceMemory = IODeviceMemory::withRange(_fbPhysAddr, kXenosFramebufferLength);
  if (_fbDeviceMemory == NULL) {
    XESYSLOG("Failed to get framebuffer memory");
    return false;
  }

  _fbMap = _fbDeviceMemory->map();
  if (_fbMap == NULL) {
    XESYSLOG("Failed to map framebuffer memory");
    return false;
  }
  _fbMem = (volatile void*) _fbMap->getVirtualAddress();

  _gpuPhysAddr = _fbPhysAddr + kXenosFramebufferLength;
  _gpuDeviceMemory = IODeviceMemory::withRange(_gpuPhysAddr, kXenosFramebufferLength);
  if (_gpuDeviceMemory == NULL) {
    XESYSLOG("Failed to get GPU memory");
    return false;
  }

  _gpuMap = _gpuDeviceMemory->map();
  if (_gpuMap == NULL) {
    XESYSLOG("Failed to map GPU memory");
    return false;
  }
  _gpuMem = (volatile void*) _gpuMap->getVirtualAddress();

  XEDBGLOG("Framebuffer at %p (%ux%ux%u) phys 0%X", _fbMem, PE_state.video.v_width,
    PE_state.video.v_height, PE_state.video.v_depth, _fbPhysAddr);

  _gpuTimerWorkLoop = IOWorkLoop::workLoop();
  if (_gpuTimerWorkLoop == NULL) {
    XESYSLOG("Failed to initialize GPU timer workloop");
    return false;
  }

  _gpuTimerEventSource = IOTimerEventSource::timerEventSource(this,
    OSMemberFunctionCast(IOTimerEventSource::Action, this, &XenonPE::handleFramebufferTimer));
  if (_gpuTimerEventSource == NULL) {
    XESYSLOG("Failed to initialize GPU timer");
    return false;
  }
  _gpuTimerWorkLoop->addEventSource(_gpuTimerEventSource);
  _gpuTimerEventSource->enable();

  // The refresh candidates (above handleFramebufferTimer), all off without their keys.
  sRefreshInterruptsOn = (getProperty("XenonFBRefreshInterrupts") == kOSBooleanTrue);
  sRefreshFastLoop     = (getProperty("XenonFBRefreshFastLoop") == kOSBooleanTrue);
  sRefreshTiming       = (getProperty("XenonFBRefreshTiming") == kOSBooleanTrue);
  sRefreshBandRows     = (getProperty("XenonFBRefreshBand32") == kOSBooleanTrue) ? 32
                       : (getProperty("XenonFBRefreshBand16") == kOSBooleanTrue) ? 16
                       : (getProperty("XenonFBRefreshBand8") == kOSBooleanTrue) ? 8 : 0;
  sRefreshBandNext     = 0;
  sRefreshGated        = sRefreshInterruptsOn || (sRefreshBandRows != 0);
  sRefreshCandidates   = sRefreshGated || sRefreshFastLoop || sRefreshTiming;
  if (sRefreshCandidates) {
    XESYSLOG("refresh candidates: interrupts %s, band %lu rows (%lu ms apart), fast loop %s, timing %s",
             sRefreshInterruptsOn ? "on" : "off", (unsigned long)sRefreshBandRows, (unsigned long)kRefreshBandGapMS,
             sRefreshFastLoop ? "on" : "off", sRefreshTiming ? "on" : "off");
  }

  bool switchFirst = (getProperty("XenonFBSwitchFirst") == kOSBooleanTrue);
  if (switchFirst) {
    // The second buffer as the screen shows it, then shown; nothing on the screen changes.
    memcpy((void*)_gpuMem, (void*)_fbMem, kXenosFramebufferLength);
    switchScanout(_gpuMmioMem, _gpuPhysAddr);
    XESYSLOG("framebuffer: switch first: the second buffer shown before the conversion");
  }

  prepGraphicsFramebuffer();

  // Switch GPU surface.
  if (!switchFirst) {
    switchScanout(_gpuMmioMem, _gpuPhysAddr);
  }

  return true;
}

//
// Starts the simple framebuffer copy timer.
//
void XenonPE::startFramebuffer(void) {
  sRefreshBandNext = 0;
  _gpuTimerEventSource->setTimeoutMS(20);
  _gpuTimerEventSource->enable();
}

//
// The timer's stop, run by the work loop with its gate closed (stopFramebuffer with a candidate key).
//
static IOReturn stopRefreshUnderGate(OSObject *target, void *, void *, void *, void *) {
  IOTimerEventSource *timer = (IOTimerEventSource *)target;
  timer->disable();
  timer->cancelTimeout();
  return kIOReturnSuccess;
}

//
// Stops the simple framebuffer copy timer.
//
void XenonPE::stopFramebuffer(void) {
  if (!sRefreshGated) {
    _gpuTimerEventSource->disable();
    _gpuTimerEventSource->cancelTimeout();
    return;
  }

  // A copy with interrupts on, or between bands, may be running or due: stop the timer under the work loop's gate
  // (runAction waits until a running timer action has ended; closeGate itself is protected in Tiger's IOWorkLoop).
  _gpuTimerWorkLoop->runAction(&stopRefreshUnderGate, _gpuTimerEventSource);
}
