/*
 * XenosFullScreen.h: the full-screen test of XenosGPU (docs/gpusys-fullscreen-test-plan.md). A test build only: the owner's
 * words of 16:37:54 on 2026-12-15 ("You can do the kernel work for full screen in parallel, just for a test, it doesn't
 * need to go live"). Nothing of it runs unless the personality key XenosGPUFullScreenTest is true; no default archive has it.
 *
 * A program attaches the screen surface with kXenosFullScreenAttach in the attach's argument (an administrator client, with
 * XenosGPUScreenTest and XenosGPUFullScreenTest both true; from 0.0.6d6 also a console user's client with
 * XenosGPUFullScreenUser: xenosFullScreenMayAttach). It then owns two buffers, the second scanout buffer and the
 * desktop's own, and draws whole frames into the one not shown: the "back" buffer, whose address the attach and every
 * present return. Present(fence) asks for a flip to the back buffer at the first vertical blank after the fence has
 * completed; the call returns once the flip happened (or after kXenosFullScreenPresentWaitMS). While attached the desktop
 * is not presented and no pointer is drawn.
 *
 * The way back (a detach, the client closing, or the watchdog: no present for the watchdog's time): the client loses its
 * buffers and calls at once; the desktop is presented into the buffer not shown and flipped in at a blank, once or twice,
 * until the desktop's own buffer shows the desktop; then the 15 ms present runs again. If that takes longer than
 * kXenosFullScreenReturnMS, the desktop's buffer is shown at once and the next 15 ms present fills it. A GPU hang or a
 * display change shows the desktop's buffer at once (the paths of the screen surface, B-01).
 *
 * The C part (the constants) is shared with fs-test.c; the C++ part is the state, without kernel headers, as
 * XenosLiveScanoutGrant.h, so that the host test test-full-screen.cpp runs the same code. Times are ticks of the 50 MHz
 * time base, compared by unsigned differences (wrap-safe for intervals under 85 s).
 */
#ifndef XenosFullScreen_h
#define XenosFullScreen_h

#include <stdint.h>

enum {
  kXenosFullScreenAttach        = 1,      /* the attach's argument, bit 0: the full-screen test */
  kXenosFullScreenCompare       = 2,      /* bit 1: before each flip, read the frame back (the plan's item 4) */
  kXenosFullScreenWatchdogMS    = 3000,   /* the default; key XenosGPUFullScreenWatchdogMS, clamped to the two below */
  kXenosFullScreenWatchdogMinMS = 500,
  kXenosFullScreenWatchdogMaxMS = 30000,
  kXenosFullScreenReturnMS      = 200,    /* the clean way back's limit */
  kXenosFullScreenPresentWaitMS = 250,    /* Present's wait for its flip */
  kXenosFullScreenLogFlips      = 600,    /* a counts line every this many flips */
  kXenosFullScreenPlaces        = 4,      /* the compare: 4 places of 4 words in the frame */
  kXenosFullScreenPlaceWords    = 4,
  kXenosFullScreenFrameBytes    = 1920 * 1080 * 4
};

/* The watchdog's milliseconds from the key: absent, the default; else clamped. */
static inline uint32_t xenosFullScreenWatchdogMS(int found, uint32_t value) {
  if (!found) return kXenosFullScreenWatchdogMS;
  if (value < kXenosFullScreenWatchdogMinMS) return kXenosFullScreenWatchdogMinMS;
  if (value > kXenosFullScreenWatchdogMaxMS) return kXenosFullScreenWatchdogMaxMS;
  return value;
}

/* 0.0.6d6: who may attach the full screen (XenosGPUClient::screen), besides the keys XenosGPUScreenTest and
   XenosGPUFullScreenTest. administrator: Tiger's kIOClientPrivilegeAdministrator, the client task's uid is 0 (root).
   consoleUser: Tiger's kIOClientPrivilegeLocalUser (xnu-792.25.20, IOUserClient::clientHasPrivilege): the task's uid has an
   entry (kIOConsoleSessionUIDKey) in the registry root's IOConsoleUsers list, that is a user logged in at the login window,
   on the console or switched out; any process of that uid passes, an SSH login of the same user too; root passes only if
   root has such an entry. userKey: the personality key XenosGPUFullScreenUser, absent in every archive but a test one. */
static inline int xenosFullScreenMayAttach(int administrator, int consoleUser, int userKey) {
  return administrator || (consoleUser && userKey);
}

/* 0.0.6d7: the fence wait's answer (XenosGPU::waitFence). The fence reached wins over everything; then a GPU declared lost
   (that fence will never complete); then a signal during the interruptible sleep of the full screen; else the time limit. */
enum { kXenosFenceWaitDone, kXenosFenceWaitLost, kXenosFenceWaitAborted, kXenosFenceWaitTimeout };
static inline int xenosFenceWaitAnswer(int done, int gpuLost, int aborted) {
  return done ? kXenosFenceWaitDone : gpuLost ? kXenosFenceWaitLost : aborted ? kXenosFenceWaitAborted
                                                                             : kXenosFenceWaitTimeout;
}

/* The compare's place p (0 to 3): byte offsets 1/16, 5/16, 9/16 and 13/16 into the frame, 16-byte aligned. Each word there
   is a pixel of the frame's 1,080 rows, not of the tiled surface's padding (test-full-screen.cpp checks it against libxenos'
   tiled layout), so a frame filled in one colour covers them. */
static inline uint32_t xenosFullScreenPlace(uint32_t p) {
  return ((p * 4 + 1) * (kXenosFullScreenFrameBytes / 16)) & ~15u;
}

#ifdef __cplusplus

struct XenosFullScreen {
  enum Step { None, Watchdog, Record, Flip, ForceOff };   // what the kernel does next
  enum Answer { OK, Busy, BadFence, Gone };              // Present's answers
  enum Compared { Same, Mixed, Stale };

  bool on, returning, pending, compare, compared, ready;
  uint32_t desktop, second;          // the desktop's own buffer and the second scanout buffer
  uint32_t front;                    // the buffer shown
  uint32_t target, fence;            // the flip asked for, and the fence it waits for
  uint32_t lastPresent, watchdog, returnStart, returnLimit, readySince;
  uint32_t presents, flips, busy, returnSteps, longestWait;
  uint32_t comparisons, mixed, stale;
  uint32_t seen[2];                  // the compare's first word per buffer (0 desktop, 1 second) at its last compare
  bool haveSeen[2];

  void reset() {
    on = returning = pending = compare = compared = ready = false;
    desktop = second = front = target = fence = 0;
    lastPresent = watchdog = returnStart = returnLimit = readySince = 0;
    presents = flips = busy = returnSteps = longestWait = 0;
    comparisons = mixed = stale = 0;
    seen[0] = seen[1] = 0;
    haveSeen[0] = haveSeen[1] = false;
  }

  // The desktop's buffer shows the desktop; the program draws its first frame into the second buffer.
  void attach(uint32_t desktopBuffer, uint32_t secondBuffer, uint32_t now, uint32_t watchdogTicks, uint32_t returnTicks,
              bool compareOn) {
    reset();
    on = true;
    desktop = desktopBuffer;
    second = secondBuffer;
    front = desktop;
    lastPresent = now;
    watchdog = watchdogTicks;
    returnLimit = returnTicks;
    compare = compareOn;
  }

  uint32_t back() const { return front == desktop ? second : desktop; }

  // fence: one the GPU has been given (1 to submitted). A second present before the first one's flip: Busy.
  Answer present(uint32_t f, uint32_t submitted, uint32_t now) {
    if (!on || returning) return Gone;
    if (pending) {
      busy++;
      return Busy;
    }
    if (f == 0 || f > submitted) return BadFence;
    pending = true;
    target = back();
    fence = f;
    lastPresent = now;
    presents++;
    compared = ready = false;
    return OK;
  }

  // The way back starts (detach, close, watchdog). A flip asked for and not done is dropped. False: nothing to do.
  bool end(uint32_t now) {
    if (!on || returning) return false;
    returning = true;
    pending = false;
    returnStart = now;
    return true;
  }

  // fenceDone: the fence of the flip asked for has completed (only read while pending).
  Step next(uint32_t now, bool ringDrained, bool fenceDone) {
    if (!on) return None;
    if (returning) {
      // Signed: the watchdog's end stamps returnStart after the tick read its own now (row 173's stall, 12-15 17:44:
      // unsigned, the difference wrapped and the way back was forced at once). Both limits are far below 2^31 ticks.
      if ((int32_t)(now - returnStart) >= (int32_t)returnLimit) return ForceOff;
      if (!pending) return ringDrained ? Record : None;
      return fenceDone ? Flip : None;
    }
    if ((int32_t)(now - lastPresent) >= (int32_t)watchdog) return Watchdog;
    if (!pending || !fenceDone) return None;
    if (!ready) {
      ready = true;
      readySince = now;
    }
    return Flip;
  }

  // The way back: the kernel presented the desktop into back() with this fence.
  void recorded(uint32_t f) {
    pending = true;
    target = back();
    fence = f;
    returnSteps++;
  }

  // The display took target. True when the way back is complete (the desktop's own buffer shows the desktop).
  bool flipped(uint32_t now) {
    front = target;
    pending = false;
    if (returning) {
      if (front != desktop) return false;
      on = false;
      return true;
    }
    flips++;
    if (now - readySince > longestWait) longestWait = now - readySince;
    return false;
  }

  bool wantCompare() const { return on && compare && !returning && pending && !compared; }

  // words: kXenosFullScreenPlaces x kXenosFullScreenPlaceWords words read from target before its flip. A frame of one
  // colour that has reached memory reads equal words, and other words than the frame that target held before (the test
  // program draws each frame in another colour than the frame two before).
  Compared compareWords(const uint32_t *words) {
    compared = true;
    comparisons++;
    for (uint32_t i = 1; i < kXenosFullScreenPlaces * kXenosFullScreenPlaceWords; i++) {
      if (words[i] != words[0]) {
        mixed++;
        return Mixed;
      }
    }
    const int index = target == desktop ? 0 : 1;
    if (haveSeen[index] && seen[index] == words[0]) {
      stale++;
      return Stale;
    }
    seen[index] = words[0];
    haveSeen[index] = true;
    return Same;
  }
};

#endif /* __cplusplus */
#endif /* XenosFullScreen_h */
