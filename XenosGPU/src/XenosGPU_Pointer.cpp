//
// XenosGPU_Pointer.cpp
// Roadmap B-02, first form (build b03, 2026-12-04; b04: shared memory version 3 accepted): the mouse pointer while the screen surface (B-01) is attached.
//
// Tiger's pointer is IOFramebuffer's software cursor, drawn into the linear framebuffer (E-01 (a)); the display's cursor
// block keeps no value (E-01 (c)). In B-03's form the linear framebuffer always holds the whole desktop with the pointer, so
// when the pointer changes, the present timer resolves the framebuffer into the screen surface once more (the seed's
// sequence, exact since b02), on the tick that sees the change and on the next one (the drawing may finish after the
// shared memory says so).
//
// The pointer's state is read from IOFramebuffer's shared cursor memory (StdFBShmem_t, the protected member priv of the
// 10.4 SDK's IOFramebuffer) of XenonFramebufferTest, found by class name. Only data is read here: no IOFramebuffer function is
// called and no IOGraphics symbol is imported (b07's pointer hold, at the end of this file, calls one through the object). If the memory does not look like this screen's, the watch switches itself
// off for this attach (one log line) and nothing else changes.
//
#include "XenosGPU.hpp"
#include "XenosPointerHold.h"
#include "XenosSharedLock.h"
#define protected public          // priv and the framebuffer fields; the only function called is moveCursor (b07, below)
#include <IOKit/graphics/IOFramebuffer.h>
#undef protected

static const StdFBShmem_t *sharedCursor(IOService *framebuffer) {
  return framebuffer ? static_cast<IOFramebuffer *>(framebuffer)->priv : NULL;
}

bool XenosGPU::pointerMemoryPlausible(const void *memory) const {
  const StdFBShmem_t *shmem = (const StdFBShmem_t *)memory;
  return shmem != NULL && ((uintptr_t)shmem & 3) == 0 &&
         // The 10.4u SDK's header says version 2; Tiger 10.4.11's IOGraphics writes 3 (read with tools/gpu/cursor-shmem on
         // the b03 boot, 2026-12-04, where the fields this file reads sat at the header's offsets). b03 accepted 2 only and
         // switched the watch off on every attach.
         ((shmem->version & kIOFBShmemVersionMask) == kIOFBCurrentShmemVersion || (shmem->version & kIOFBShmemVersionMask) == 3) &&
         shmem->screenBounds.minx == 0 && shmem->screenBounds.miny == 0 &&
         shmem->screenBounds.maxx == (SInt32)_width && shmem->screenBounds.maxy == (SInt32)_height &&
         shmem->structSize >= (int)offsetof(StdFBShmem_t, hardwareCursorCapable) && shmem->structSize <= 1 << 20;
}

// At start, outside the work loop: the framebuffer, retained until stop (waitForService releases the matching dictionary).
void XenosGPU::pointerFind(void) {
  mach_timespec_t timeout = {1, 0};
  OSDictionary *matching = serviceMatching("XenonFramebufferTest");
  IOService *framebuffer = matching ? waitForService(matching, &timeout) : NULL;
  if (framebuffer != NULL) {
    framebuffer->retain();
    _pointerFramebuffer = framebuffer;
  }
  startLine(framebuffer ? "framebuffer for the pointer watch: found"     // b21: kept for frame 50
                        : "framebuffer for the pointer watch: not found");
}

void XenosGPU::pointerRelease(void) {
  if (_pointerFramebuffer != NULL) {
    _pointerFramebuffer->release();
    _pointerFramebuffer = NULL;
  }
}

static const UInt32 kTooFewLines = 3;  // decision 11: "too few" lines per attach (the count is in the watch's end line)
static const UInt32 kSeedTicks = 20;   // b11: re-presents after an attach (300 ms of 15 ms ticks)

void XenosGPU::pointerWatchStart(void) {
  drawnStop("new attach");          // b06: a stale period never outlives its surface
  _pointerOff = false;
  _pointerWatching = true;
  _pointerPending = 0;
  _pointerRepresents = 0;
  _staleNotShown = _staleBusy = _staleLockBusy = _staleMoved = _staleRepresents = _staleBehind = _staleTooFew = 0;
  const StdFBShmem_t *shmem = sharedCursor(_pointerFramebuffer);
  if (!pointerMemoryPlausible(shmem)) {
    _pointerOff = true;
    IOLog("XenosGPU: pointer watch off: %s\n", _pointerFramebuffer == NULL ? "no XenonFramebufferTest" :
          shmem == NULL ? "no shared cursor memory" : "the shared cursor memory does not match this screen");
    return;
  }
  pointerChanged();                 // the state at the attach (the seed has it)
  // b11: re-presented on each of the first ticks after the attach as after a pointer move: WindowServer's own drawing of
  // the update it was refused just before can reach the framebuffer after the seed (b09-6: the Dock at (382, 1006), 9 to
  // 17 per channel apart; Tiger flushes its updates at most 60 times a second [guess, not verified: the cause]).
  _pointerPending = kSeedTicks;
  IOLog("XenosGPU: pointer watch on (shared cursor memory version %d, %d bytes, pointer at %d, %d)\n", shmem->version,
        shmem->structSize, shmem->cursorLoc.x, shmem->cursorLoc.y);
}

void XenosGPU::pointerWatchStop(void) {
  if (_pointerWatching) {
    IOLog("XenosGPU: pointer watch ended after %lu re-presents; stale asked later: %lu not shown, %lu ring busy, %lu pointer "
          "lock busy, %lu moved meanwhile, %lu too few to compare; %lu re-presented at the request (b10), %lu found behind (b11)\n",
          (unsigned long)_pointerRepresents, (unsigned long)_staleNotShown, (unsigned long)_staleBusy,
          (unsigned long)_staleLockBusy, (unsigned long)_staleMoved, (unsigned long)_staleTooFew,
          (unsigned long)_staleRepresents,
          (unsigned long)_staleBehind);
    _pointerWatching = false;
  }
}

// True on the tick that sees a change of the pointer and on the next one.
bool XenosGPU::pointerChanged(void) {
  if (_pointerOff || !_pointerWatching || _pointerFramebuffer == NULL) return false;
  const StdFBShmem_t *shmem = sharedCursor(_pointerFramebuffer);
  if (!pointerMemoryPlausible(shmem)) return false;
  const UInt32 now[kPointerWords] = {
    (UInt32)shmem->frame, (UInt32)shmem->cursorShow, (UInt32)shmem->cursorObscured, (UInt32)shmem->cursorLoc.x,
    (UInt32)shmem->cursorLoc.y, (UInt32)shmem->cursorRect.minx, (UInt32)shmem->cursorRect.miny,
    (UInt32)shmem->cursorRect.maxx, (UInt32)shmem->cursorRect.maxy
  };
  bool same = true;
  for (UInt32 i = 0; i < kPointerWords; i++) {
    if (_pointerLast[i] != now[i]) same = false;
    _pointerLast[i] = now[i];
  }
  if (!same && _pointerPending < 2) _pointerPending = 2;   // (b11: not shortening the re-presents after an attach)
  if (_pointerPending == 0) return false;
  _pointerPending--;
  return true;
}

// Called by the present timer with the ring drained, after the desktop's own present.
void XenosGPU::pointerTick(void) {
  if (!_screenAttached) {
    pointerWatchStop();
    drawnStop("surface detached");
    return;
  }
  if (_screenStale) {               // b06: the framebuffer is behind; the pointer is drawn, never re-presented
    drawnTick(false);
    return;
  }
  if (!pointerChanged()) return;
  ringPacket0(0x05C8, 1);           // WAIT_UNTIL: 3D idle and clean (as the seed)
  ring(1 << 17);
  ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _flipBuffer);
  recordPresent();
  ringPacket0(0x05C8, 1);
  ring(1 << 17);
  ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _scanoutPhys);
  _pointerRepresents++;
}

//
// B-02, second form (b06, 2026-12-04): the pointer drawn into the screen surface while the framebuffer is stale (B-03's
// next form), only after the surface's owner asked for it (kXenosGPUScreenStale). The CPU draws it as the classic software
// cursor does (XenosDrawnPointer.h): save the pixels under it, blend the image on top, put them back before the owner draws
// there (Lift) or when it moves. Everything runs on the work loop: the stale request and Lift through the gate, the
// redraws on the present timer with the ring drained, after the owner's update has completed. Read from IOFramebuffer: the
// shared cursor memory (as the watch), and, at the start only, its framebuffer and the pixels it saved under its own pointer
// (fields of the 10.4u SDK's IOFramebuffer, read only; used only if the fields next to them hold this screen's values).
//
static const UInt32 kSurfacePitch = 1920, kSurfaceRows = 1088;
static const UInt32 kDrawnFlightTicks = 250 * 50000;       // 250 ms of the 50 MHz time base
static const UInt32 kCursorSlotBytes = kXdpMaxSide * kXdpMaxSide * 4;
static const UInt32 kCursorFrames = 17;                    // read on the software desktop: 17 image slots of 64 x 64 x 4

static inline UInt32 drawnTimeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}

// The pointer as IOFramebuffer shows it now: the image (premultiplied ARGB rows of w words) and its top left corner.
// Frame 0 uses the sizes of index 0, any other frame those of index 1 (kIOFBWaitCursorIndex) [guess: the 10.4u header's
// cursor indices; the animated wait cursor will show it]. False: not shown, or not drawable (counted as unknown).
struct DrawnPointer {
  const volatile uint32_t *image;
  UInt32 w, h;
  SInt32 x, y;
  UInt32 words[11];                 // as XenosGPU::kDrawnWords
};
static bool drawnPointer(const StdFBShmem_t *s, DrawnPointer *p, bool *unknown) {
  *unknown = false;
  const int frame = s->frame, index = frame == 0 ? 0 : 1;
  const UInt32 w = (UInt32)s->cursorSize[index].width, h = (UInt32)s->cursorSize[index].height;
  const UInt32 offset = (UInt32)offsetof(StdFBShmem_t, cursor) + (UInt32)frame * kCursorSlotBytes;
  p->words[0] = (UInt32)frame; p->words[1] = (UInt32)s->cursorShow; p->words[2] = (UInt32)s->cursorObscured;
  p->words[3] = (UInt32)s->shielded; p->words[4] = (UInt32)s->cursorLoc.x; p->words[5] = (UInt32)s->cursorLoc.y;
  p->words[6] = w; p->words[7] = h; p->words[8] = (UInt32)s->hotSpot[index].x; p->words[9] = (UInt32)s->hotSpot[index].y;
  p->words[10] = 0;
  if (s->cursorShow != 0 || s->cursorObscured || s->shielded) return false;
  if (frame < 0 || (UInt32)frame >= kCursorFrames || w == 0 || h == 0 || w > kXdpMaxSide || h > kXdpMaxSide ||
      s->structSize < 0 || offset + w * h * 4 > (UInt32)s->structSize) {
    *unknown = true;
    return false;
  }
  p->image = (const volatile uint32_t *)((const volatile UInt8 *)s + offset);
  p->w = w; p->h = h;
  p->x = s->cursorLoc.x - s->hotSpot[index].x;
  p->y = s->cursorLoc.y - s->hotSpot[index].y;
  UInt32 hash = 2166136261u;        // the image itself: a new shape may keep frame, size and hot spot
  for (UInt32 i = 0; i < w * h; i++) hash = (hash ^ p->image[i]) * 16777619u;
  p->words[10] = hash;
  return true;
}

// IOFramebuffer's framebuffer and saved pixels, if the fields around them are this screen's (rows of 7,680 bytes, 4 bytes a
// pixel, a plausible width and pointer size): otherwise the SDK's layout is not the running one and nothing is read.
struct FramebufferFields {
  const volatile uint32_t *pixels, *saved;
  UInt32 rowWords;
};
static bool framebufferFields(IOService *service, UInt32 width, FramebufferFields *f) {
  IOFramebuffer *fb = static_cast<IOFramebuffer *>(service);
  if (fb == NULL) return false;
  const UInt32 rowBytes = fb->rowBytes, bytes = fb->bytesPerPixel, total = fb->totalWidth;
  const SInt32 maxW = fb->maxCursorSize.width, maxH = fb->maxCursorSize.height;
  if (bytes != 4 || rowBytes != width * 4 || total < width || total > 4096 || maxW < 16 || maxW > 256 || maxH < 16 ||
      maxH > 256 || fb->frameBuffer == NULL || ((uintptr_t)fb->frameBuffer & 3) != 0 || fb->cursorSave == NULL ||
      ((uintptr_t)fb->cursorSave & 3) != 0) {
    IOLog("XenosGPU: drawn pointer: IOFramebuffer's fields do not look like this screen's (row %lu, pixel %lu, width %lu, "
          "pointer %ld x %ld)\n", (unsigned long)rowBytes, (unsigned long)bytes, (unsigned long)total, (long)maxW, (long)maxH);
    return false;
  }
  f->pixels = (const volatile uint32_t *)fb->frameBuffer;
  f->saved = (const volatile uint32_t *)fb->cursorSave;
  f->rowWords = rowBytes / 4;
  return true;
}

static bool cursorLock(StdFBShmem_t *shmem);   // b07's, below

// The pairs for the byte order: pixels on a sparse grid (1,024 at most), away from the pointer at (px, py), as the
// framebuffer and the surface hold them; returns how many.
static UInt32 drawnSample(const volatile uint32_t *pixels, UInt32 rowWords, const volatile uint32_t *surface, UInt32 width,
                          UInt32 height, SInt32 px, SInt32 py, uint32_t *framebufferPairs, uint32_t *surfacePairs,
                          uint16_t *pairX, uint16_t *pairY) {
  UInt32 pairs = 0;
  for (UInt32 y = 7; y < height && pairs < 1024; y += 37)
    for (UInt32 x = 11; x < width && pairs < 1024; x += 53) {
      if ((SInt32)x > px - 80 && (SInt32)x < px + 80 && (SInt32)y > py - 80 && (SInt32)y < py + 80) continue;
      framebufferPairs[pairs] = pixels[y * rowWords + x];
      surfacePairs[pairs] = surface[xdp_word(kSurfacePitch, x, y)];
      pairX[pairs] = (uint16_t)x;
      pairY[pairs] = (uint16_t)y;
      pairs++;
    }
  return pairs;
}

IOReturn XenosGPU::screenStale(void *client, UInt32 on, UInt32 *value) {
  if (!_screenAttached || _scanoutTestOwner != client) return kIOReturnNotPermitted;
  if (on == 0) {
    drawnStop("asked by its owner");
    _pointerPending = 2;            // the framebuffer is re-presented again from the next tick
    return kIOReturnSuccess;
  }
  if (on != 1) return kIOReturnBadArgument;
  if (_screenStale) {
    *value = (UInt32)_drawnMap.rgb[0] | (UInt32)_drawnMap.rgb[1] << 4 | (UInt32)_drawnMap.rgb[2] << 8 |
             (UInt32)_drawnMap.other << 12;
    return kIOReturnSuccess;
  }
  if (_gpuLost) return kIOReturnNotResponding;
  if (_width != kSurfacePitch || _height > kSurfaceRows || offsetof(StdFBShmem_t, cursor) != 236) return kIOReturnUnsupported;
  const StdFBShmem_t *shmem = _pointerFramebuffer ? static_cast<IOFramebuffer *>(_pointerFramebuffer)->priv : NULL;
  FramebufferFields fb;
  if (_pointerOff || !pointerMemoryPlausible(shmem) || !framebufferFields(_pointerFramebuffer, _width, &fb)) {
    return kIOReturnUnsupported;
  }
  // Not yet: the surface not shown (the owner asks again after a later update).
  if (!_flipOn || _flipFront != 1) {
    _staleNotShown++;
    return kIOReturnNotReady;
  }
  if (_surfaceMap == NULL) {
    IODeviceMemory *memory = IODeviceMemory::withRange(_flipBuffer, kSurfacePitch * kSurfaceRows * 4);
    if (memory != NULL) {
      _surfaceMap = memory->map(kIOMapInhibitCache);
      memory->release();
    }
    if (_surfaceMap == NULL) return kIOReturnNoMemory;
  }
  volatile uint32_t *surface = (volatile uint32_t *)_surfaceMap->getVirtualAddress();
  if (!waitForRingDrain()) {           // nothing writes the surface while it is read and drawn into here
    _staleBusy++;
    return kIOReturnBusy;
  }
  // b10: the rest with IOFramebuffer's pointer held still by its shared lock (as b07's hold takes it), so that a pointer
  // that moved since the last re-present no longer means "later" (b09-6: 35 times "later", most while the mouse moved
  // [guess; the counts below decide]): it is re-presented here at once and cannot move until the end.
  StdFBShmem_t *held = const_cast<StdFBShmem_t *>(shmem);
  if (!cursorLock(held)) {
    _staleLockBusy++;
    return kIOReturnNotReady;
  }
  const IOReturn result = screenStaleHeld(shmem, &fb, surface, value);
  xenosSharedUnlock(&held->cursorSema);
  return result;
}

IOReturn XenosGPU::screenStaleHeld(const void *shmemArg, const void *fields, volatile uint32_t *surface, UInt32 *value) {
  const StdFBShmem_t *shmem = (const StdFBShmem_t *)shmemArg;
  const FramebufferFields &fb = *(const FramebufferFields *)fields;
  // The byte order: pixels on a sparse grid, away from the pointer, as the framebuffer and the surface hold them.
  static uint32_t framebufferPairs[1024], surfacePairs[1024];
  static uint16_t pairX[1024], pairY[1024];
  const SInt32 px = shmem->cursorLoc.x, py = shmem->cursorLoc.y;
  UInt32 pairs = drawnSample(fb.pixels, fb.rowWords, surface, _width, _height, px, py, framebufferPairs, surfacePairs, pairX, pairY);
  // b11: how far the surface is behind the framebuffer now (WindowServer's late own drawing, b09-6), logged; then the
  // framebuffer is re-presented into it in any case, so that the stale period starts from WindowServer's whole picture.
  {
    XdpFit before;
    XdpByteMap map = _drawnKnown, best;
    if (!_drawnKnownSet) xdp_learn_near(framebufferPairs, surfacePairs, pairs, kDrawnTolerance, &map, &before, &best);
    else xdp_fit(framebufferPairs, surfacePairs, pairs, &map, kDrawnTolerance, &before);
    if (!_drawnKnownSet) map = best;
    if (before.exact != pairs && pairs != 0) {
      const UInt32 first = before.first < pairs ? before.first : 0;
      _staleBehind++;
      IOLog("XenosGPU: stale request: the surface was behind the framebuffer in %lu of %lu pixels (%lu by more than %lu; "
            "map 0x%04lx; first at (%lu, %lu): framebuffer 0x%08lx, surface 0x%08lx); re-presented first\n",
            (unsigned long)(pairs - before.exact), (unsigned long)pairs, (unsigned long)before.far,
            (unsigned long)kDrawnTolerance, (unsigned long)xdp_map_code(&map), (unsigned long)pairX[first],
            (unsigned long)pairY[first], (unsigned long)framebufferPairs[first], (unsigned long)surfacePairs[first]);
    }
  }
  {
    const UInt32 words[kPointerWords] = {
      (UInt32)shmem->frame, (UInt32)shmem->cursorShow, (UInt32)shmem->cursorObscured, (UInt32)shmem->cursorLoc.x,
      (UInt32)shmem->cursorLoc.y, (UInt32)shmem->cursorRect.minx, (UInt32)shmem->cursorRect.miny,
      (UInt32)shmem->cursorRect.maxx, (UInt32)shmem->cursorRect.maxy
    };
    // The watch's re-present (pointerTick's words), now: the framebuffer with the pointer where it is into the surface.
    // The ring is drained, and every batch ends with the display state restored, as before each tick.
    ringPacket0(0x05C8, 1);           // WAIT_UNTIL: 3D idle and clean (as the seed)
    ring(1 << 17);
    ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _flipBuffer);
    recordPresent();
    ringPacket0(0x05C8, 1);
    ring(1 << 17);
    ringConstant(REG_A2XX_RB_COPY_DEST_BASE, _scanoutPhys);
    submit();
    _pointerRepresents++;
    _staleRepresents++;
    if (!waitForRingDrain()) {
      _staleBusy++;
      return kIOReturnBusy;
    }
    for (UInt32 i = 0; i < kPointerWords; i++) _pointerLast[i] = words[i];
    _pointerPending = 0;
  }
  pairs = drawnSample(fb.pixels, fb.rowWords, surface, _width, _height, px, py, framebufferPairs, surfacePairs, pairX, pairY);
  // b08: exact first (as b06); else within D-01's 2 per channel with three quarters exact: the one map of the 24 that
  // fits so, or the map learnt earlier in this load if it fits so. The first pair that is not exact is logged. (b11: after
  // the re-present above the pairs should be exact.)
  if (!xdp_learn(framebufferPairs, surfacePairs, pairs, &_drawnMap)) {
    XdpFit fit;
    XdpByteMap best = {{0, 1, 2}, 3};
    const char *how = NULL;
    if (xdp_learn_near(framebufferPairs, surfacePairs, pairs, kDrawnTolerance, &_drawnMap, &fit, &best)) {
      how = "the one map";
    } else if (_drawnKnownSet) {
      xdp_fit(framebufferPairs, surfacePairs, pairs, &_drawnKnown, kDrawnTolerance, &fit);
      best = _drawnKnown;
      if (xdp_fits(&fit, pairs)) { _drawnMap = _drawnKnown; how = "the map learnt before"; }
    }
    const UInt32 first = fit.first < pairs ? fit.first : 0;
    IOLog("XenosGPU: drawn pointer %s %lu pixels of the framebuffer and the surface (%s; map 0x%04lx: %lu exact, %lu "
          "within %lu, %lu beyond; first unlike at (%lu, %lu): framebuffer 0x%08lx, surface 0x%08lx)\n",
          how ? "byte order within the tolerance from" : "refused: no single byte order fits", (unsigned long)pairs,
          how ? how : "none taken", (unsigned long)xdp_map_code(&best), (unsigned long)fit.exact, (unsigned long)fit.near,
          (unsigned long)kDrawnTolerance, (unsigned long)fit.far, (unsigned long)pairX[first], (unsigned long)pairY[first],
          (unsigned long)framebufferPairs[first], (unsigned long)surfacePairs[first]);
    if (how == NULL) return kIOReturnUnsupported;
  }
  if (!_drawnKnownSet) { _drawnKnown = _drawnMap; _drawnKnownSet = true; }
  // IOFramebuffer's pointer is in the surface (the seed and the re-presents copied it): checked against the pixels it saved
  // under it and put back, so that the surface holds the desktop alone.
  DrawnPointer now, after;
  bool unknown, unknownAfter;
  static uint32_t backup[kXdpMaxSide * kXdpMaxSide];
  const bool shown = drawnPointer(shmem, &now, &unknown);
  SInt32 sx = 0, sy = 0, sw = 0, sh = 0;
  if (shown) {
    sx = shmem->saveRect.minx; sy = shmem->saveRect.miny;
    sw = shmem->saveRect.maxx - sx; sh = shmem->saveRect.maxy - sy;
    uint32_t compared = 0, wrong;
    if (sx < 0 || sy < 0 || sw <= 0 || sh <= 0 || sw > kXdpMaxSide || sh > kXdpMaxSide || sx + sw > (SInt32)_width ||
        sy + sh > (SInt32)_height) {
      IOLog("XenosGPU: drawn pointer refused: saveRect (%ld, %ld) %ld x %ld\n", (long)sx, (long)sy, (long)sw, (long)sh);
      return kIOReturnUnsupported;
    }
    wrong = xdp_check_saved(surface, kSurfacePitch, fb.saved, sx, sy, (UInt32)sw, (UInt32)sh, now.image, now.w, now.h,
                            now.x, now.y, &_drawnMap, kDrawnTolerance, &compared);
    const int answer = xdp_adopt_answer(wrong, compared);
    if (answer == XDP_REFUSE_WRONG) {
      IOLog("XenosGPU: drawn pointer refused: the saved pixels do not fit (%lu of %lu differ)\n", (unsigned long)wrong,
            (unsigned long)compared);
      return kIOReturnUnsupported;
    }
    if (answer == XDP_LATER_TOO_FEW) {   // decision 11: nothing in the surface changed yet; the GLD asks again later
      if (++_staleTooFew <= kTooFewLines)
        IOLog("XenosGPU: drawn pointer later: only %lu saved pixels to compare, none differ (too few, %lu so far)\n",
              (unsigned long)compared, (unsigned long)_staleTooFew);
      return kIOReturnNotReady;
    }
    for (SInt32 y = 0; y < sh; y++)
      for (SInt32 x = 0; x < sw; x++) backup[y * sw + x] = surface[xdp_word(kSurfacePitch, (UInt32)(sx + x), (UInt32)(sy + y))];
    xdp_put_saved(surface, kSurfacePitch, fb.saved, sx, sy, (UInt32)sw, (UInt32)sh, &_drawnMap);
  }
  // IOFramebuffer may have moved its pointer meanwhile (its saved pixels then changed under us): undone, asked again later.
  drawnPointer(shmem, &after, &unknownAfter);
  for (UInt32 i = 0; i < kDrawnWords; i++) {
    if (after.words[i] == now.words[i]) continue;
    for (SInt32 y = 0; shown && y < sh; y++)
      for (SInt32 x = 0; x < sw; x++) surface[xdp_word(kSurfacePitch, (UInt32)(sx + x), (UInt32)(sy + y))] = backup[y * sw + x];
    _staleMoved++;
    return kIOReturnNotReady;
  }
  _drawnSaved.drawn = 0;
  if (shown) {
    xdp_draw(&_drawnSaved, surface, kSurfacePitch, _width, _height, now.image, now.w, now.h, now.x, now.y, &_drawnMap);
    _drawnDraws++;
  }
  for (UInt32 i = 0; i < kDrawnWords; i++) _drawnLast[i] = now.words[i];
  _screenStale = true;
  _drawnInFlight = false;
  _drawnFence = 0;
  *value = (UInt32)_drawnMap.rgb[0] | (UInt32)_drawnMap.rgb[1] << 4 | (UInt32)_drawnMap.rgb[2] << 8 | (UInt32)_drawnMap.other << 12;
  IOLog("XenosGPU: framebuffer stale, pointer drawn by XenosGPU (byte map 0x%04lx from %lu pixels; pointer %s)\n",
        (unsigned long)*value, (unsigned long)pairs, shown ? "adopted" : unknown ? "not drawable" : "hidden");
  return kIOReturnSuccess;
}

IOReturn XenosGPU::screenLift(void *client, UInt32 span, UInt32 *value) {
  const UInt32 top = span >> 16, bottom = span & 0xFFFF;
  if (!_screenAttached || _scanoutTestOwner != client) return kIOReturnNotPermitted;
  if (top >= bottom || bottom > _height) return kIOReturnBadArgument;
  *value = 0;
  if (!_screenStale || _surfaceMap == NULL) return kIOReturnSuccess;
  _drawnInFlight = true;
  _drawnFence = 0;
  _drawnFlightStart = drawnTimeBase();
  if (xdp_meets_rows(&_drawnSaved, top, bottom)) {
    xdp_restore(&_drawnSaved, (volatile uint32_t *)_surfaceMap->getVirtualAddress(), kSurfacePitch);
    _drawnLifts++;
    *value = 1;
  }
  return kIOReturnSuccess;
}

IOReturn XenosGPU::screenPointerRect(UInt32 which, UInt32 *value) {
  const StdFBShmem_t *shmem = _pointerFramebuffer ? static_cast<IOFramebuffer *>(_pointerFramebuffer)->priv : NULL;
  if (which > 1) return kIOReturnBadArgument;
  *value = 0;
  if (_pointerOff || !pointerMemoryPlausible(shmem) || shmem->cursorShow != 0 || shmem->cursorObscured || shmem->shielded) {
    return kIOReturnSuccess;
  }
  const IOGBounds r = shmem->saveRect;
  if (r.minx < 0 || r.miny < 0 || r.maxx <= r.minx || r.maxy <= r.miny || r.maxx > (SInt32)_width || r.maxy > (SInt32)_height) {
    return kIOReturnSuccess;
  }
  *value = which == 0 ? (UInt32)r.minx << 16 | (UInt32)r.miny : (UInt32)r.maxx << 16 | (UInt32)r.maxy;
  return kIOReturnSuccess;
}

// The owner's present: the pointer comes back when that update has completed (at once if it has).
void XenosGPU::drawnPresent(UInt32 fence) {
  if (!_drawnInFlight) return;
  _drawnFence = fence;
  if (fence != 0 && fenceCompleted(fence)) drawnDrop();
}

void XenosGPU::drawnDrop(void) {
  _drawnInFlight = false;
  _drawnFence = 0;
  _drawnDrops++;
  drawnTick(true);
}

// On the present timer (ring drained) and at a drop: redraw if the pointer changed or was taken out.
void XenosGPU::drawnTick(bool force) {
  if (!_screenStale || _surfaceMap == NULL) return;
  if (_drawnInFlight) {
    if (_drawnFence != 0 && fenceCompleted(_drawnFence)) {
      drawnDrop();
    } else if (drawnTimeBase() - _drawnFlightStart > kDrawnFlightTicks) {
      _drawnLate++;                 // no present came (or it did not complete): the pointer back anyway
      drawnDrop();
    }
    return;
  }
  const StdFBShmem_t *shmem = _pointerFramebuffer ? static_cast<IOFramebuffer *>(_pointerFramebuffer)->priv : NULL;
  if (!pointerMemoryPlausible(shmem)) return;
  DrawnPointer now;
  bool unknown;
  const bool shown = drawnPointer(shmem, &now, &unknown);
  bool same = true;
  for (UInt32 i = 0; i < kDrawnWords; i++) same = same && _drawnLast[i] == now.words[i];
  if (same && !force && (_drawnSaved.drawn || !shown)) return;
  volatile uint32_t *surface = (volatile uint32_t *)_surfaceMap->getVirtualAddress();
  xdp_restore(&_drawnSaved, surface, kSurfacePitch);
  if (shown) {
    xdp_draw(&_drawnSaved, surface, kSurfacePitch, _width, _height, now.image, now.w, now.h, now.x, now.y, &_drawnMap);
    _drawnDraws++;
  } else if (unknown && !same) {
    _drawnUnknown++;
  }
  for (UInt32 i = 0; i < kDrawnWords; i++) _drawnLast[i] = now.words[i];
}

void XenosGPU::drawnStop(const char *why) {
  if (_screenStale) {
    IOLog("XenosGPU: drawn pointer ended (%s): %lu draws, %lu lifts, %lu drops, %lu late, %lu not drawable\n", why,
          (unsigned long)_drawnDraws, (unsigned long)_drawnLifts, (unsigned long)_drawnDrops, (unsigned long)_drawnLate,
          (unsigned long)_drawnUnknown);
  }
  _screenStale = false;
  _drawnInFlight = false;
  _drawnFence = 0;
  _drawnSaved.drawn = 0;
  _drawnDraws = _drawnLifts = _drawnDrops = _drawnLate = _drawnUnknown = 0;
}

//
// b07 (2026-12-04): the pointer held out of an area of Tiger's framebuffer while a client (the GLD) writes there; b06-4's
// fault (XenosPointerHold.h has the rules and why). IOFramebuffer's own hideCursor and showCursor (IOGraphics-179.2, read
// for behaviour) do not fit: both only try the shared lock and return without a word when it is busy, so a hide that did not
// happen cannot be told from one that did, and an unpaired show would draw the pointer while another reason still hides it;
// and hideCursor hides it wherever it is (a blink at every write). So the take-out is done here under the same lock
// (Tiger's ev_try_lock and ev_unlock, as IOGraphicsFamily and IOHIDFamily take it; since b23 XenosGPU's own copy of them,
// XenosSharedLock.h, so that no kext of the boot mkext must import them), and the pointer is drawn again by
// IOFramebuffer itself: the reason given back leaves it obscured, and moveCursor (a virtual function of IOGraphicsDevice,
// called through the object: no import) to where it is draws it. If moveCursor finds the lock busy it does nothing, and the
// obscured pointer comes back at the next real move, as IOFramebuffer's own obscure does. On the work loop (the gate): the
// hold, the release, the 100 ms safety net (the present timer) and a closing client.
//
static const UInt32 kHoldTicks = 100 * 50000;              // 100 ms of the 50 MHz time base
static const UInt32 kHoldLockTries = 100;                  // with 10 us between: about 1 ms

static inline UInt32 holdTimeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}

static bool cursorLock(StdFBShmem_t *shmem) {
  for (UInt32 i = 0; i < kHoldLockTries; i++) {
    if (xenosSharedTryLock(&shmem->cursorSema)) return true;
    IODelay(10);
  }
  return false;
}

static XphBounds holdBounds(const IOGBounds &b) {
  XphBounds r;
  r.minx = b.minx; r.maxx = b.maxx; r.miny = b.miny; r.maxy = b.maxy;
  return r;
}

static XphBounds pointerAt(const StdFBShmem_t *s) {
  const int index = s->frame == 0 ? 0 : 1;
  return xph_pointer_bounds(s->cursorLoc.x, s->cursorLoc.y, s->hotSpot[index].x, s->hotSpot[index].y,
                            s->cursorSize[index].width, s->cursorSize[index].height);
}

IOReturn XenosGPU::pointerHold(void *client, UInt32 operation, UInt32 xy, UInt32 wh, UInt32 *value) {
  if (_gate == NULL) return kIOReturnNotReady;
  const UInt32 area[2] = {xy, wh};
  return _gate->runAction(&XenosGPU::pointerHoldAction, client, (void *)(uintptr_t)operation, (void *)area, value);
}

IOReturn XenosGPU::pointerHoldAction(OSObject *owner, void *client, void *operationArg, void *areaArg, void *valueArg) {
  XenosGPU *self = (XenosGPU *)owner;
  const UInt32 operation = (UInt32)(uintptr_t)operationArg, *area = (const UInt32 *)areaArg;
  UInt32 *value = (UInt32 *)valueArg;
  *value = 0;
  if (operation == kXenosGPUPointerRelease) {
    if (self->_holdOwner != client || self->_holdGiving) return kIOReturnNotPermitted;   // ended by the safety net already
    *value = self->holdEnd(NULL);
    return kIOReturnSuccess;
  }
  if (operation != kXenosGPUPointerHold) return kIOReturnBadArgument;
  const SInt32 x = (SInt16)(area[0] >> 16), y = (SInt16)(area[0] & 0xFFFF), w = (SInt32)(area[1] >> 16), h = (SInt32)(area[1] & 0xFFFF);
  if (w < 1 || h < 1) return kIOReturnBadArgument;
  if (self->_holdOwner != NULL) {
    self->_holdBusy++;
    return kIOReturnBusy;
  }
  if (!self->_presenting) return kIOReturnNotReady;       // the safety net runs on the present timer
  StdFBShmem_t *shmem = self->_pointerFramebuffer ? static_cast<IOFramebuffer *>(self->_pointerFramebuffer)->priv : NULL;
  FramebufferFields fb;
  if (!self->pointerMemoryPlausible(shmem) || !framebufferFields(self->_pointerFramebuffer, self->_width, &fb) ||
      shmem->hardwareCursorActive != 0) {
    return kIOReturnUnsupported;
  }
  XphArea a;
  a.x = x; a.y = y; a.w = w; a.h = h;
  bool taken = false;
  if (xph_near(shmem->cursorShow, holdBounds(shmem->saveRect), pointerAt(shmem), a)) {
    if (!cursorLock(shmem)) {
      self->_holdBusy++;
      return kIOReturnBusy;
    }
    // Looked at again under the lock: IOFramebuffer may have moved or drawn it meanwhile.
    int result = 0;
    if (shmem->hardwareCursorActive == 0 && xph_near(shmem->cursorShow, holdBounds(shmem->saveRect), pointerAt(shmem), a)) {
      int32_t show = shmem->cursorShow;     // a byte in Tiger's header
      result = xph_take(&show, holdBounds(shmem->saveRect), fb.saved, (volatile uint32_t *)fb.pixels, fb.rowWords,
                        self->_width, self->_height);
      if (result == 1) shmem->cursorShow = (char)show;
    }
    xenosSharedUnlock(&shmem->cursorSema);
    if (result < 0) {
      self->_holdOdd++;
      return kIOReturnUnsupported;
    }
    taken = result == 1;
  }
  self->_holdOwner = self->_holdLastClient = client;
  self->_holdTaken = taken;
  self->_holdGiving = false;
  self->_holdX = x; self->_holdY = y; self->_holdW = w; self->_holdH = h;
  self->_holdStart = holdTimeBase();
  self->_holds++;
  if (taken) self->_holdTakes++;
  *value = taken ? 1 : 0;
  return kIOReturnSuccess;
}

// The hold ended (by its client, the safety net or a closing client). Returns the release's answer (XenosGPUProtocol.h).
UInt32 XenosGPU::holdEnd(const char *why) {
  StdFBShmem_t *shmem = _pointerFramebuffer ? static_cast<IOFramebuffer *>(_pointerFramebuffer)->priv : NULL;
  UInt32 answer = kXenosGPUPointerNotTaken;
  if (shmem == NULL) {                 // cannot happen while a hold runs (the framebuffer is kept until stop)
    _holdOwner = NULL;
    return answer;
  }
  if (_holdTaken) {
    if (!cursorLock(shmem)) {          // tried again on the next ticks; the pointer stays hidden until then
      _holdGiving = true;
      _holdGiveRetries++;
      return kXenosGPUPointerNextMove;
    }
    int32_t show = shmem->cursorShow, obscured = shmem->cursorObscured;   // bytes in Tiger's header
    const int given = xph_give(&show, &obscured);
    if (given >= 0) {
      shmem->cursorShow = (char)show;
      shmem->cursorObscured = (char)obscured;
    }
    xenosSharedUnlock(&shmem->cursorSema);
    if (given == 1) {
      Point at = shmem->cursorLoc;
      static_cast<IOFramebuffer *>(_pointerFramebuffer)->moveCursor(&at, shmem->frame);
      if (shmem->cursorShow == 0) {
        answer = kXenosGPUPointerDrawn;
        _holdDrawn++;
      } else {
        answer = kXenosGPUPointerNextMove;
        _holdNextMove++;
      }
    } else if (given == 0) {
      answer = kXenosGPUPointerStillHidden;
      _holdStillHidden++;
    } else {
      answer = kXenosGPUPointerOdd;
      _holdOdd++;
    }
  } else {
    XphArea a;
    a.x = _holdX; a.y = _holdY; a.w = _holdW; a.h = _holdH;
    if (shmem->cursorShow == 0 && xph_touch(holdBounds(shmem->saveRect), a, 0)) {
      answer |= kXenosGPUPointerRaced;
      _holdRaced++;
    }
  }
  _holdOwner = NULL;
  _holdTaken = _holdGiving = false;
  if (why != NULL || (_holds % 1000) == 0) holdLog(why != NULL ? why : "every 1,000");
  return answer;
}

// On the present timer: a hold older than 100 ms ends here, and a give-back that found the lock busy is tried again.
void XenosGPU::holdTick(void) {
  if (_holdOwner == NULL) return;
  if (_holdGiving) {
    _holdGiving = false;
    holdEnd(NULL);
    return;
  }
  if (holdTimeBase() - _holdStart > kHoldTicks) {
    _holdLate++;
    holdEnd("100 ms passed");
  }
}

void XenosGPU::holdLog(const char *why) {
  IOLog("XenosGPU: pointer holds (%s): %lu holds, %lu taken, %lu drawn again, %lu at the next move, %lu still hidden, "
        "%lu busy, %lu ended late, %lu raced, %lu odd, %lu give retries\n", why, (unsigned long)_holds,
        (unsigned long)_holdTakes, (unsigned long)_holdDrawn, (unsigned long)_holdNextMove, (unsigned long)_holdStillHidden,
        (unsigned long)_holdBusy, (unsigned long)_holdLate, (unsigned long)_holdRaced, (unsigned long)_holdOdd,
        (unsigned long)_holdGiveRetries);
}
