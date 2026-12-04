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
// 10.4 SDK's IOFramebuffer) of XenonFramebufferTest, found by class name. Only data is read: no IOFramebuffer function is
// called and no IOGraphics symbol is imported. If the memory does not look like this screen's, the watch switches itself
// off for this attach (one log line) and nothing else changes.
//
#include "XenosGPU.hpp"
#define protected public          // priv only; nothing else of IOFramebuffer is used here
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
  IOLog("XenosGPU: framebuffer for the pointer watch: %s\n", framebuffer ? "found" : "not found");
}

void XenosGPU::pointerRelease(void) {
  if (_pointerFramebuffer != NULL) {
    _pointerFramebuffer->release();
    _pointerFramebuffer = NULL;
  }
}

void XenosGPU::pointerWatchStart(void) {
  _pointerOff = false;
  _pointerWatching = true;
  _pointerPending = 0;
  _pointerRepresents = 0;
  const StdFBShmem_t *shmem = sharedCursor(_pointerFramebuffer);
  if (!pointerMemoryPlausible(shmem)) {
    _pointerOff = true;
    IOLog("XenosGPU: pointer watch off: %s\n", _pointerFramebuffer == NULL ? "no XenonFramebufferTest" :
          shmem == NULL ? "no shared cursor memory" : "the shared cursor memory does not match this screen");
    return;
  }
  pointerChanged();                 // the state at the attach (the seed has it)
  _pointerPending = 0;
  IOLog("XenosGPU: pointer watch on (shared cursor memory version %d, %d bytes, pointer at %d, %d)\n", shmem->version,
        shmem->structSize, shmem->cursorLoc.x, shmem->cursorLoc.y);
}

void XenosGPU::pointerWatchStop(void) {
  if (_pointerWatching) {
    IOLog("XenosGPU: pointer watch ended after %lu re-presents\n", (unsigned long)_pointerRepresents);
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
  if (!same) _pointerPending = 2;
  if (_pointerPending == 0) return false;
  _pointerPending--;
  return true;
}

// Called by the present timer with the ring drained, after the desktop's own present.
void XenosGPU::pointerTick(void) {
  if (!_screenAttached) {
    pointerWatchStop();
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
