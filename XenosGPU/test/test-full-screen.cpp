/*
 * test-full-screen.cpp: the full-screen test's state (XenosFullScreen.h) on the host. No Xbox needed.
 *   c++ -Wall -Wextra -I XenosGPU/src -o /tmp/test-full-screen XenosGPU/test/test-full-screen.cpp && /tmp/test-full-screen
 * Covers: the watchdog key's clamp; the compare's places; attach; Present's answers (bad fence, busy, after the way back
 * began); flips alternate the two buffers; the watchdog exactly at its time, also with a flip pending and across the time
 * base's wrap; the way back in one step (the second buffer shown) and in two (the desktop's buffer shown), waiting for a
 * drained ring and for each fence; the forced end after the limit; the compare's three answers; the longest wait for a
 * blank. The kernel's own glue (XenosGPU_FullScreen.cpp) is checked by the G5's build and on the Xbox.
 * 0.0.6d9: the end mark of the refusal log; the time base's milliseconds (the fence wait's limit), also across the wrap.
 */
#include "../src/XenosFullScreen.h"
#include <stdio.h>
#include <string.h>

static unsigned failures, checks;

static void check(bool ok, const char *what) {
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

static const uint32_t T = 50000;              // ticks a millisecond
static const uint32_t kDesktop = 0x1F800000u, kSecond = 0x0F800000u;

int main() {
  XenosFullScreen fs;

  // The key.
  check(xenosFullScreenWatchdogMS(0, 0) == 3000, "no key: 3000 ms");
  check(xenosFullScreenWatchdogMS(0, 99999) == 3000, "no key, any value: 3000 ms");
  check(xenosFullScreenWatchdogMS(1, 0) == 500 && xenosFullScreenWatchdogMS(1, 499) == 500, "below 500: 500");
  check(xenosFullScreenWatchdogMS(1, 500) == 500 && xenosFullScreenWatchdogMS(1, 1234) == 1234, "in range: as given");
  check(xenosFullScreenWatchdogMS(1, 30000) == 30000 && xenosFullScreenWatchdogMS(1, 30001) == 30000, "above 30000: 30000");

  // 0.0.6d6: who may attach (XenosGPUClient::screen; the two test keys are checked beside it).
  check(xenosFullScreenMayAttach(1, 0, 0) && xenosFullScreenMayAttach(1, 1, 0), "root: with or without the user key");
  check(!xenosFullScreenMayAttach(0, 1, 0), "a console user without XenosGPUFullScreenUser: refused (0.0.6d5's rule)");
  check(xenosFullScreenMayAttach(0, 1, 1), "a console user with XenosGPUFullScreenUser: admitted");
  // 0.0.6d7: the fence wait's answer.
  check(xenosFenceWaitAnswer(1, 1, 1) == kXenosFenceWaitDone, "fence wait: the fence reached wins over a loss and a signal");
  check(xenosFenceWaitAnswer(0, 1, 1) == kXenosFenceWaitLost, "fence wait: a lost GPU before a signal");
  check(xenosFenceWaitAnswer(0, 0, 1) == kXenosFenceWaitAborted, "fence wait: a signal (the full screen's sleep)");
  check(xenosFenceWaitAnswer(0, 0, 0) == kXenosFenceWaitTimeout, "fence wait: the time limit");
  check(!xenosFullScreenMayAttach(0, 0, 1) && !xenosFullScreenMayAttach(0, 0, 0), "any other uid: refused, key or not");
  // 0.0.6d13 (K10): where an attach goes. Through 0.0.6d12 the bit without the key went to the screen surface.
  check(xenosFullScreenAttachRoute(0, 0) == kXenosAttachScreenSurface && xenosFullScreenAttachRoute(0, 1) == kXenosAttachScreenSurface,
        "the screen surface's attach (bit clear): the screen surface's, key or not");
  check(xenosFullScreenAttachRoute(1, 1) == kXenosAttachFullScreen, "the bit with XenosGPUFullScreenTest: the full screen's");
  check(xenosFullScreenAttachRoute(1, 0) == kXenosAttachRefused, "the bit without XenosGPUFullScreenTest: refused, not the screen surface's");

  // The places.
  check(xenosFullScreenPlace(0) == 518400 && xenosFullScreenPlace(1) == 2592000 && xenosFullScreenPlace(2) == 4665600 &&
        xenosFullScreenPlace(3) == 6739200, "places at 1/16, 5/16, 9/16, 13/16");
  for (uint32_t p = 0; p < kXenosFullScreenPlaces; p++) {
    check(xenosFullScreenPlace(p) % 16 == 0 &&
          xenosFullScreenPlace(p) + 4 * kXenosFullScreenPlaceWords <= kXenosFullScreenFrameBytes, "a place inside the frame");
  }

  // Attach and present.
  fs.reset();
  check(fs.present(1, 1, 0) == XenosFullScreen::Gone, "present before attach: gone");
  check(fs.next(0, true, true) == XenosFullScreen::None, "off: nothing to do");
  uint32_t now = 1000;
  fs.attach(kDesktop, kSecond, now, 3000 * T, 200 * T, false);
  check(fs.on && fs.front == kDesktop && fs.back() == kSecond, "attach: the desktop shown, the second buffer back");
  check(fs.present(0, 5, now) == XenosFullScreen::BadFence, "fence 0: bad");
  check(fs.present(6, 5, now) == XenosFullScreen::BadFence, "a fence not yet given: bad");
  check(!fs.pending && fs.presents == 0, "bad fences change nothing");
  check(fs.next(now, true, false) == XenosFullScreen::None, "nothing pending: nothing to do");
  now += 16 * T;
  check(fs.present(5, 5, now) == XenosFullScreen::OK && fs.pending && fs.target == kSecond, "present: a flip to the second");
  check(fs.present(5, 5, now) == XenosFullScreen::Busy && fs.busy == 1, "a second present before the flip: busy");
  check(fs.next(now, false, false) == XenosFullScreen::None, "fence not done: wait");
  check(fs.next(now + T, false, true) == XenosFullScreen::Flip, "fence done: flip");
  check(fs.next(now + 3 * T, false, true) == XenosFullScreen::Flip, "flip not yet taken: flip again");
  check(!fs.flipped(now + 6 * T) && fs.front == kSecond && fs.back() == kDesktop && fs.flips == 1, "flipped to the second");
  check(fs.longestWait == 5 * T, "the wait for a blank, from the fence seen done to the flip: 5 ms");
  now += 20 * T;
  check(fs.present(6, 6, now) == XenosFullScreen::OK && fs.target == kDesktop, "next present: a flip to the desktop's buffer");
  check(fs.next(now, true, true) == XenosFullScreen::Flip, "flip");
  check(!fs.flipped(now + T) && fs.front == kDesktop && fs.flips == 2, "flipped back to the desktop's buffer");
  check(fs.longestWait == 5 * T, "a shorter wait does not replace the longest");

  // The watchdog: from the last present, exactly at its time.
  const uint32_t last = now;
  check(fs.next(last + 3000 * T - 1, true, false) == XenosFullScreen::None, "watchdog: not a tick early");
  check(fs.next(last + 3000 * T, true, false) == XenosFullScreen::Watchdog, "watchdog: at 3000 ms");
  check(fs.present(7, 7, last + 100 * T) == XenosFullScreen::OK, "a present (the fence never completes)");
  check(fs.next(last + 100 * T + 2999 * T, false, false) == XenosFullScreen::None, "watchdog with a flip pending: not yet");
  check(fs.next(last + 100 * T + 3000 * T, false, false) == XenosFullScreen::Watchdog, "watchdog with a flip pending");

  // The way back from the desktop's buffer shown: two steps.
  now = last + 3100 * T;
  check(fs.end(now) && fs.returning && !fs.pending, "end: the way back begins, the pending flip dropped");
  check(!fs.end(now), "end twice: nothing");
  check(fs.present(8, 8, now) == XenosFullScreen::Gone, "present on the way back: gone");
  check(fs.next(now, false, false) == XenosFullScreen::None, "way back: the ring not drained, wait");
  check(fs.next(now + T, true, false) == XenosFullScreen::Record, "way back: drained, record the desktop");
  fs.recorded(9);
  check(fs.pending && fs.target == kSecond && fs.fence == 9, "step 1: the desktop into the second buffer");
  check(fs.next(now + 2 * T, true, false) == XenosFullScreen::None, "step 1: its fence not done");
  check(fs.next(now + 3 * T, true, true) == XenosFullScreen::Flip, "step 1: flip");
  check(!fs.flipped(now + 10 * T) && fs.front == kSecond && fs.on, "step 1 done: the second buffer shows the desktop");
  check(fs.flips == 2, "the way back's flips are not the program's");
  check(fs.next(now + 11 * T, true, false) == XenosFullScreen::Record, "step 2: record");
  fs.recorded(10);
  check(fs.target == kDesktop, "step 2: the desktop into its own buffer");
  check(fs.next(now + 13 * T, true, true) == XenosFullScreen::Flip, "step 2: flip");
  check(fs.flipped(now + 27 * T) && !fs.on && fs.front == kDesktop && fs.returnSteps == 2, "the way back done in two steps");
  check(fs.next(now + 28 * T, true, true) == XenosFullScreen::None, "after the way back: nothing");

  // The way back from the second buffer shown: one step; across the time base's wrap.
  now = 0xFFFFFFFFu - 1000 * T;
  fs.attach(kDesktop, kSecond, now, 3000 * T, 200 * T, false);
  check(fs.present(3, 3, now) == XenosFullScreen::OK && fs.next(now, true, true) == XenosFullScreen::Flip, "present, flip");
  fs.flipped(now + T);
  check(fs.next(now + 2999 * T, true, false) == XenosFullScreen::None, "wrap: not early");
  check(fs.next(now + 3000 * T, true, false) == XenosFullScreen::Watchdog, "wrap: the watchdog at 3000 ms");
  now += 3000 * T;
  fs.end(now);
  check(fs.next(now, true, false) == XenosFullScreen::Record, "record");
  fs.recorded(4);
  check(fs.target == kDesktop, "one step: the desktop into its own buffer");
  check(fs.next(now + T, true, true) == XenosFullScreen::Flip && fs.flipped(now + 2 * T) && !fs.on, "the way back in one step");

  // The forced end.
  now = 5000;
  fs.attach(kDesktop, kSecond, now, 3000 * T, 200 * T, false);
  fs.end(now);
  check(fs.next(now + 199 * T, false, false) == XenosFullScreen::None, "forced: not before 200 ms");
  check(fs.next(now + 200 * T, false, false) == XenosFullScreen::ForceOff, "forced: at 200 ms, ring busy");
  fs.recorded(2);
  check(fs.next(now + 250 * T, true, false) == XenosFullScreen::ForceOff, "forced: at 250 ms, a step pending");

  // The kernel's order (row 173's stall): the tick reads now, the watchdog's end stamps a later time, the same tick
  // asks next() with its older now. The way back must record, not force; and a present stamped after the tick's now
  // must not fire the watchdog.
  now = 0xFFFFFFFFu - 2 * T;
  fs.attach(kDesktop, kSecond, now - 3000 * T, 3000 * T, 200 * T, false);
  check(fs.next(now, true, false) == XenosFullScreen::Watchdog, "kernel order: the watchdog");
  fs.end(now + 5 * T);
  check(fs.next(now, true, false) == XenosFullScreen::Record, "kernel order: the end stamped later records, not forced");
  check(fs.next(now + 5 * T + 199 * T, false, false) == XenosFullScreen::None, "kernel order: not forced before 200 ms");
  check(fs.next(now + 5 * T + 200 * T, false, false) == XenosFullScreen::ForceOff, "kernel order: forced at 200 ms");
  fs.attach(kDesktop, kSecond, now, 3000 * T, 200 * T, false);
  check(fs.present(1, 1, now + 3 * T) == XenosFullScreen::OK && fs.next(now, true, false) == XenosFullScreen::None,
        "kernel order: a present stamped later is no watchdog");

  // The compare.
  uint32_t words[16];
  fs.attach(kDesktop, kSecond, 0, 3000 * T, 200 * T, true);
  check(!fs.wantCompare(), "compare: nothing pending, nothing to read");
  fs.present(1, 1, 0);
  check(fs.wantCompare(), "compare: a flip pending, read it");
  for (int i = 0; i < 16; i++) words[i] = 0x11223344;
  check(fs.compareWords(words) == XenosFullScreen::Same && !fs.wantCompare(), "one colour: same; read once per flip");
  fs.flipped(T);
  fs.present(2, 2, 2 * T);
  for (int i = 0; i < 16; i++) words[i] = 0x55667788;
  check(fs.compareWords(words) == XenosFullScreen::Same, "the desktop's buffer: its own first word");
  fs.flipped(3 * T);
  fs.present(3, 3, 4 * T);
  for (int i = 0; i < 16; i++) words[i] = 0x11223344;
  check(fs.compareWords(words) == XenosFullScreen::Stale && fs.stale == 1, "the second buffer's colour of two flips ago: stale");
  fs.flipped(5 * T);
  fs.present(4, 4, 6 * T);
  for (int i = 0; i < 16; i++) words[i] = 0x99AABBCC;
  words[13] = 0x55667788;
  check(fs.compareWords(words) == XenosFullScreen::Mixed && fs.mixed == 1, "one word of another colour: mixed");
  check(fs.comparisons == 4, "four compares counted");
  fs.end(7 * T);
  check(!fs.wantCompare(), "compare: not on the way back");
  fs.attach(kDesktop, kSecond, 0, 3000 * T, 200 * T, false);
  fs.present(1, 1, 0);
  check(!fs.wantCompare(), "compare off: never");

  // 0.0.6d8: the drain count.
  {
    XenosDrainCount c;
    c.submits = 9; c.longestUS = 9;
    xenosDrainClear(&c);
    check(c.submits == 0 && c.waited == 0 && c.busy == 0 && c.longestUS == 0, "drain: cleared");
    xenosDrainNote(&c, 0, 0, 0);
    check(c.submits == 1 && c.waited == 0 && c.longestUS == 0, "drain: a submit with a drained ring: counted, no wait");
    xenosDrainNote(&c, 1, 0, 350);
    xenosDrainNote(&c, 1, 0, 120);
    check(c.submits == 3 && c.waited == 2 && c.longestUS == 350, "drain: two waits, the longest kept");
    xenosDrainNote(&c, 1, 1, 100400);
    check(c.busy == 1 && c.waited == 3 && c.longestUS == 100400, "drain: a busy answer is a wait and counts as busy");
    xenosDrainNote(&c, 0, 0, 999999);
    check(c.longestUS == 100400, "drain: no wait, no longest (a time without a wait is ignored)");
  }
  // 0.0.6d8: the refusal log's texts.
  check(!strcmp(xenosFullScreenCallName(kXenosCallSubmit), "submit") &&
        !strcmp(xenosFullScreenCallName(kXenosCallPresent), "present") &&
        !strcmp(xenosFullScreenCallName(kXenosCallWait), "fence wait"), "refusal: the call names");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallSubmit, 0xe00002d5u, 0), "the ring was not drained in 100 ms"),
        "refusal: a submit's busy is the drain");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallSubmit, 0xe00002c2u, 7), "the command check refused the batch") &&
        !strcmp(xenosFullScreenRefusalText(kXenosCallSubmit, 0xe00002c2u, 0), "a bad length or offset"),
        "refusal: a submit's bad argument, by the check or not");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallPresent, 0xe00002d6u, 0),
                "no flip in 250 ms (the flip asked for still comes)"), "refusal: a present's timeout");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallPresent, 0xe00002e2u, 0), "not attached (the full screen ended)"),
        "refusal: a present after the end");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallWait, 0xe00002ebu, 0), "a signal during the full screen's sleep"),
        "refusal: a fence wait's new answer of 0.0.6d7");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallWait, 0xe00002edu, 0), "the GPU was declared lost") &&
        !strcmp(xenosFullScreenRefusalText(kXenosCallSubmit, 0xe00002edu, 0), "the GPU was declared lost"),
        "refusal: a lost GPU, whatever the call");
  check(!strcmp(xenosFullScreenRefusalText(kXenosCallWait, 0xe00002bcu, 0), "another answer") &&
        !strcmp(xenosFullScreenRefusalText(9, 0xe00002d5u, 0), "another answer"), "refusal: anything else named so");
  check(kXenosFullScreenRefusalLogLimit == 8, "refusal: 8 logged per attach");

  // 0.0.6d9: the end mark on every logged refusal; the fence wait's limit by the time base.
  check(!strcmp(xenosFullScreenEndMark(1), "") && !strcmp(xenosFullScreenEndMark(0), ", after the full screen's end"),
        "refusal: the end mark only after the end");
  check(xenosTimeBaseMS(1000, 1000) == 0 && xenosTimeBaseMS(1000, 1000 + 49999) == 0 &&
        xenosTimeBaseMS(1000, 1000 + 50000) == 1, "time base: 50,000 ticks a millisecond, rounded down");
  check(xenosTimeBaseMS(1000, 1000 + 10000u * 50000u) == 10000, "time base: the 10 s limit");
  check(xenosTimeBaseMS(0xFFFFFFFFu - 25000u, 25000u) == 1 &&
        xenosTimeBaseMS(0xFFFFFFFFu - 4999999u, 0xFFFFFFFFu - 4999999u + 500000000u) == 10000,
        "time base: right across the 32-bit wrap");

  printf("test-full-screen: %u checks, %u failed: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures != 0;
}
