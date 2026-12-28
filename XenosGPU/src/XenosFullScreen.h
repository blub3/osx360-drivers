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
   XenosGPUFullScreenTest. userKey: the personality key XenosGPUFullScreenUser, absent in every archive but a test one.
   0.0.6d8: both privileges are read at the attach itself, for the calling task (current_task(); the external method runs
   in the caller's thread), no longer once at the client's open. Tiger's IOUserClient::clientHasPrivilege (xnu-792.24.17,
   the Xbox's kernel) takes the task's uid from TASK_SECURITY_TOKEN. administrator: "root", the uid is 0. consoleUser:
   "console" (kIOClientPrivilegeConsoleUser, IOKitKeysPrivate.h; 0.0.6d6-d7 used "local"): the uid has an entry
   (kCGSSessionUserIDKey) in the registry root's IOConsoleUsers list AND that entry's kCGSSessionOnConsoleKey is true, so
   the user is on the console now, not only logged in or switched out. Any process of that uid passes, an SSH login of
   the same user too: the kernel looks at the uid's session, not at the process's. */
static inline int xenosFullScreenMayAttach(int administrator, int consoleUser, int userKey) {
  return administrator || (consoleUser && userKey);
}

/* 0.0.6d13 (K10): where an attach goes in XenosGPUClient::screen. fullScreenBit: its argument has kXenosFullScreenAttach;
   fullScreenKey: XenosGPUFullScreenTest is true. Without the bit it is the screen surface's attach, as always. With the bit
   and the key it is the full screen's (who may: xenosFullScreenMayAttach). With the bit and without the key it is refused
   (kIOReturnNotPermitted): through 0.0.6d12 it went on to the screen surface's attach, which ignores the bit, so on an
   archive with XenosGPUScreenTest an administrator client asking for the full screen got the screen surface, and its seed
   fence where it expected a back buffer's address. */
enum { kXenosAttachScreenSurface = 0, kXenosAttachFullScreen = 1, kXenosAttachRefused = 2 };
static inline int xenosFullScreenAttachRoute(int fullScreenBit, int fullScreenKey) {
  if (!fullScreenBit) return kXenosAttachScreenSurface;
  return fullScreenKey ? kXenosAttachFullScreen : kXenosAttachRefused;
}

/* 0.0.6d9: the time base's milliseconds since start (50,000 ticks; the unsigned difference is right across one wrap of the
   32-bit time base, every 85.9 s). The fence wait's limit counts these in both of its sleeps; 0.0.6d2 to 0.0.6d8 counted
   the sleeps of IOSleep(1), whose real length on this machine is not known, so their limit could last longer. On l3t's
   49.875 MHz one such millisecond is 1.0025 ms, so a limit of 10,000 lasts 10.025 s. */
static inline uint32_t xenosTimeBaseMS(uint32_t start, uint32_t now) {
  return (now - start) / 50000u;
}

/* 0.0.6d7: the fence wait's answer (XenosGPU::waitFence). The fence reached wins over everything; then a GPU declared lost
   (that fence will never complete); then a signal during the interruptible sleep of the full screen; else the time limit. */
enum { kXenosFenceWaitDone, kXenosFenceWaitLost, kXenosFenceWaitAborted, kXenosFenceWaitTimeout };
static inline int xenosFenceWaitAnswer(int done, int gpuLost, int aborted) {
  return done ? kXenosFenceWaitDone : gpuLost ? kXenosFenceWaitLost : aborted ? kXenosFenceWaitAborted
                                                                             : kXenosFenceWaitTimeout;
}

/* 0.0.6d8: the submit's wait for a drained ring (XenosGPU_Submit.cpp, step 3), counted for the boot (the registry numbers
   XenosGPUDrain*) and for the attached client's submits of each full-screen attach (the attach's "drain" line at the off).
   waited: the ring was not drained at the first look; busy: still not drained after the 100 ms, answered busy; waitedUS:
   the wait by the time base (ticks / 50, so 0.25 % short on the 49.875 MHz of l3t: 0.0.6d8 said "long"). */
typedef struct {
  uint32_t submits, waited, busy, longestUS;
} XenosDrainCount;
static inline void xenosDrainClear(XenosDrainCount *count) {
  count->submits = count->waited = count->busy = count->longestUS = 0;
}
static inline void xenosDrainNote(XenosDrainCount *count, int waited, int busy, uint32_t waitedUS) {
  count->submits++;
  if (waited) count->waited++;
  if (busy) count->busy++;
  if (waited && waitedUS > count->longestUS) count->longestUS = waitedUS;
}

/* 0.0.6d8: the refusal log. Every call of the client that attached last (from its attach to its close or the next attach)
   answered other than success is counted; the first kXenosFullScreenRefusalLogLimit of each attach are logged with the
   call, the answer and what the answer means here. The answers are IOKit's (IOReturn.h; XenosGPU_FullScreen.cpp checks
   these numbers against the SDK's names at compile time). */
enum { kXenosFullScreenRefusalLogLimit = 8 };
/* 0.0.6d9: every logged refusal says whether it came after the attach's end (0.0.6d8 said so only for the lines without a
   check reason). From 0.0.6d9 a present of that client after the end, refused by the screen surface's own path, is
   counted and logged too (XenosGPU::screen; before, it was answered not permitted with no line). */
static inline const char *xenosFullScreenEndMark(int fullScreenOn) {
  return fullScreenOn ? "" : ", after the full screen's end";
}
enum { kXenosCallSubmit = 0, kXenosCallPresent = 1, kXenosCallWait = 2 };
/* Macros, not an enum: the numbers do not fit C's int, and fs-test.c includes this header as C. */
#define kXenosAnswerNoMemory      0xe00002bdu
#define kXenosAnswerBadArgument   0xe00002c2u
#define kXenosAnswerBusy          0xe00002d5u
#define kXenosAnswerTimeout       0xe00002d6u
#define kXenosAnswerNotReady      0xe00002d8u
#define kXenosAnswerNotPermitted  0xe00002e2u
#define kXenosAnswerAborted       0xe00002ebu
#define kXenosAnswerNotResponding 0xe00002edu
#define kXenosAnswerNotFound      0xe00002f0u
static inline const char *xenosFullScreenCallName(int call) {
  return call == kXenosCallSubmit ? "submit" : call == kXenosCallPresent ? "present" : call == kXenosCallWait ? "fence wait"
                                                                                                            : "call";
}
/* reason: the command check's reason of a submit (0: the check did not refuse it). */
static inline const char *xenosFullScreenRefusalText(int call, uint32_t answer, uint32_t reason) {
  if (answer == kXenosAnswerNotResponding) return "the GPU was declared lost";
  if (call == kXenosCallSubmit) {
    switch (answer) {
      case kXenosAnswerBusy:         return "the ring was not drained in 100 ms";
      case kXenosAnswerBadArgument:  return reason != 0 ? "the command check refused the batch" : "a bad length or offset";
      case kXenosAnswerNotFound:     return "no allocation of this client with that handle";
      case kXenosAnswerNotPermitted: return "the cached read-back allocation";
      case kXenosAnswerNotReady:     return "the GPU is not presenting";
      case kXenosAnswerNoMemory:     return "the batch could not be mapped";
      default:                       return "another answer";
    }
  }
  if (call == kXenosCallPresent) {
    switch (answer) {
      case kXenosAnswerBusy:         return "the flip asked for before has not happened";
      case kXenosAnswerBadArgument:  return "a fence that was not submitted";
      case kXenosAnswerNotPermitted: return "not attached (the full screen ended)";
      case kXenosAnswerTimeout:      return "no flip in 250 ms (the flip asked for still comes)";
      case kXenosAnswerAborted:      return "a signal, or the way back began";
      default:                       return "another answer";
    }
  }
  if (call == kXenosCallWait) {
    switch (answer) {
      case kXenosAnswerAborted:      return "a signal during the full screen's sleep";
      case kXenosAnswerTimeout:      return "the fence was not reached in the time limit";
      case kXenosAnswerNotReady:     return "no fence memory";
      default:                       return "another answer";
    }
  }
  return "another answer";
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
