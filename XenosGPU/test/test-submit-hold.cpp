/*
 * test-submit-hold.cpp: a free or a close of another thread against a submission (XenosSubmitHold.h), on the host. No
 * Xbox needed.
 *   c++ -Wall -Wextra -I XenosGPU/src -o /tmp/test-submit-hold XenosGPU/test/test-submit-hold.cpp && /tmp/test-submit-hold
 *
 * The model runs the submission's steps in XenosGPU_Submit.cpp's order (the snapshot, the check, the drain, the hold, the
 * ring words, the fence and the note after the ring, the return, the GPU's fence) on a heap of eight slots, and at each
 * point where the submission does not hold the heap lock it lets another thread of the same client free an allocation
 * the batch uses, free it and let another client take the pages, or close (the zombies, then the reaper; with a mapping
 * still held, or not). The free and the reaper take their rules from the header, as freeMemory and reapZombies do.
 *
 * The rule checked: a batch that goes into the ring has every allocation it uses still allocated (the snapshot's handle in
 * its slot, so nobody else can have the pages) from the first ring word until its fence has completed; a batch that
 * cannot have that is refused before the first ring word and holds nothing; a batch whose allocation was closed
 * (a zombie) before the hold is refused, as the snapshot refuses a zombie.
 */
#include <stdio.h>
#include <string.h>
#include "XenosSubmitHold.h"

namespace {

struct Allocation {        // XenosGPUAllocation's fields that the header reads; mapped for the retain count above 1
  uint32_t handle, phys, pages;
  void     *owner;
  bool     mapped;
  uint32_t lastUse;
  bool     zombie;
};

enum { kSlots = 8, kPage = 4096, kNoSlot = kSlots, kBase = 0x10000000u };
enum FreeAnswer { kFreed, kBusy, kNotFound, kNotPermitted };

unsigned checks, failures;

void check(bool ok, const char *what, int point, int act) {
  checks++;
  if (!ok) {
    failures++;
    printf("FAIL: %s (point %d, act %d)\n", what, point, act);
  }
}

struct Heap {
  Allocation a[kSlots + 1];      // a[kSlots] is a guard: a fixed reservation's slot must never be read or written
  uint32_t   nextHandle, fenceWord, fenceSubmitted;

  void reset() {
    memset(a, 0, sizeof a);
    a[kSlots].handle = 0xDEADBEEFu;
    nextHandle = 1;
    fenceWord = fenceSubmitted = 100;
  }
  uint32_t alloc(void *owner, uint32_t page, uint32_t pages) {     // the first free slot, as allocateMemory
    for (uint32_t i = 0; i < kSlots; i++) {
      if (a[i].handle == 0) {
        a[i].handle = nextHandle++;
        a[i].phys = kBase + page * kPage;
        a[i].pages = pages;
        a[i].owner = owner;
        a[i].mapped = false;
        a[i].lastUse = 0;
        a[i].zombie = false;
        return a[i].handle;
      }
    }
    return 0;
  }
  int slotOf(uint32_t handle) const {
    for (int i = 0; i < kSlots; i++) if (a[i].handle == handle) return i;
    return -1;
  }
  FreeAnswer free(void *owner, uint32_t handle, bool force) {      // freeMemory
    const int i = slotOf(handle);
    if (i < 0) return kNotFound;
    if (a[i].owner != owner) return kNotPermitted;
    if (xenosFreeBusy(force, a[i].mapped, xenosFenceDone(fenceWord, a[i].lastUse))) return kBusy;
    memset(&a[i], 0, sizeof a[i]);
    return kFreed;
  }
  void reap() {                                                    // reapZombies
    for (;;) {
      uint32_t handle = 0;
      for (int i = 0; i < kSlots; i++) {
        if (a[i].handle != 0 && xenosReapable(a[i].zombie, a[i].mapped, xenosFenceDone(fenceWord, a[i].lastUse))) {
          handle = a[i].handle;
          break;
        }
      }
      if (handle == 0 || free(NULL, handle, true) != kFreed) return;
    }
  }
  void close(void *owner) {                                        // freeAllMemory
    for (int i = 0; i < kSlots; i++) {
      if (a[i].handle != 0 && a[i].owner == owner) {
        a[i].owner = NULL;
        a[i].zombie = true;
      }
    }
    reap();
  }
};

// The points between the submission's steps where the heap lock is free; the acts another thread does there.
enum Point { kAfterSnapshot, kAfterCheck, kAfterDrain, kAfterHold, kAfterRing, kAfterReturn, kAfterFence, kPoints };
enum Act { kFree, kFreeReuse, kClose, kCloseMapped, kFreeOther, kActs };
const char *const kPointNames[kPoints] = { "after the snapshot", "after the check", "after the drain", "after the hold",
                                           "after the ring words", "after the return", "after the fence" };

char clientA, clientB;

struct Run {
  bool     refused, intoRing, violated, refusedHeldNothing;
  uint32_t sequence;
};

// One submission of client A whose batch uses X (and Y if both), with act at point; Z is A's and unused by the batch.
Run submit(Heap &heap, int point, int act, bool both, bool fixedToo) {
  Run run;
  memset(&run, 0, sizeof run);
  const uint32_t x = heap.alloc(&clientA, 0, 2), y = heap.alloc(&clientA, 2, 1), z = heap.alloc(&clientA, 3, 1);
  XenosCheckRegion regions[kSlots + 1];
  uint16_t slots[kSlots + 1];
  uint32_t handles[kSlots + 1];
  uint8_t used[kSlots + 1];
  uint32_t n = xenosSubmitSnapshot(heap.a, kSlots, &clientA, kPage, regions, slots, handles);
  if (fixedToo) {                          // the scanout buffer, as XenosGPU_Submit.cpp adds it
    regions[n].base = 0x1E000000u;
    regions[n].size = 0x400000u;
    slots[n] = kNoSlot;
    handles[n] = 0;
    n++;
  }
  // The check: the batch references X, Y if both, and the fixed reservation if fixedToo.
  for (uint32_t i = 0; i < n; i++) {
    used[i] = (slots[i] != kNoSlot && (handles[i] == x || (both && handles[i] == y))) || (slots[i] == kNoSlot && fixedToo);
  }
  const uint32_t yLastUse = heap.a[heap.slotOf(y)].lastUse;
  bool inFlight = false;
  for (int p = 0; p < kPoints; p++) {
    // The submission's step before point p.
    if (p == kAfterHold && !run.refused) {
      run.sequence = heap.fenceSubmitted + 1;
      const uint32_t stop = xenosSubmitHold(heap.a, &clientA, slots, handles, used, n, (uint16_t)kNoSlot, run.sequence);
      if (stop != n) {
        run.refused = true;
        const int ys = heap.slotOf(y);
        run.refusedHeldNothing = ys < 0 || heap.a[ys].lastUse == yLastUse;
      }
    }
    if (p == kAfterRing && !run.refused) {
      run.intoRing = inFlight = true;      // the first ring word: everything the batch uses must be allocated now
      for (uint32_t i = 0; i < n; i++) {
        if (used[i] && slots[i] != kNoSlot && heap.a[slots[i]].handle != handles[i]) run.violated = true;
      }
    }
    if (p == kAfterReturn && !run.refused) {
      heap.fenceSubmitted = run.sequence;  // the fence's ring words, then the note after the ring
      xenosSubmitAfterRing(heap.a, slots, used, n, (uint16_t)kNoSlot, run.sequence);
    }
    if (p == kAfterFence && !run.refused) {
      heap.fenceWord = run.sequence;       // the GPU wrote the fence
      inFlight = false;
    }
    // Another thread at point p.
    if (p == point) {
      switch (act) {
        case kFree: heap.free(&clientA, x, false); break;
        case kFreeReuse:
          if (heap.free(&clientA, x, false) == kFreed) heap.alloc(&clientB, 0, 2);   // B gets X's slot and pages
          break;
        case kClose: heap.close(&clientA); break;
        case kCloseMapped:
          heap.a[heap.slotOf(x)].mapped = true;     // the mapping goes some time after the close
          heap.close(&clientA);
          break;
        case kFreeOther: heap.free(&clientA, z, false); break;
      }
    }
    // While the batch runs, every allocation it uses keeps its handle.
    if (inFlight) {
      for (uint32_t i = 0; i < n; i++) {
        if (used[i] && slots[i] != kNoSlot && heap.a[slots[i]].handle != handles[i]) run.violated = true;
      }
    }
  }
  return run;
}

}  // namespace

int main() {
  // The rules the hold works against.
  check(xenosFenceDone(5, 0) && xenosFenceDone(5, 5) && !xenosFenceDone(4, 5), "fence done", -1, -1);
  check(xenosFenceDone(2, 0xFFFFFFFFu) && !xenosFenceDone(0xFFFFFFFFu, 2), "fence done across the wrap", -1, -1);
  check(!xenosFreeBusy(false, false, true) && xenosFreeBusy(false, true, true) && xenosFreeBusy(false, false, false) &&
        !xenosFreeBusy(true, true, false), "the free's busy rule", -1, -1);
  check(xenosReapable(true, false, true) && !xenosReapable(false, false, true) && !xenosReapable(true, true, true) &&
        !xenosReapable(true, false, false), "the reaper's rule", -1, -1);

  Heap heap;
  // Nothing in the way: the batch goes in, X is busy until its fence, then free.
  heap.reset();
  Run plain = submit(heap, -1, -1, true, true);
  check(!plain.refused && plain.intoRing && !plain.violated, "an undisturbed batch goes into the ring", -1, -1);
  check(heap.a[kSlots].handle == 0xDEADBEEFu && heap.a[kSlots].lastUse == 0, "the fixed reservation's slot is not touched", -1, -1);
  check(heap.free(&clientA, 1, false) == kFreed, "X frees once the fence has completed", -1, -1);

  // Every act at every point.
  unsigned violations = 0;
  for (int act = 0; act < kActs; act++) {
    for (int point = 0; point < kPoints; point++) {
      heap.reset();
      const Run run = submit(heap, point, act, act == kFree, false);
      if (run.violated) {
        violations++;
        printf("  the batch ran with X freed: act %d %s\n", act, kPointNames[point]);
      }
      check(!run.violated, "a batch in the ring keeps every allocation it uses until its fence", point, act);
      if (run.refused) check(run.refusedHeldNothing, "a refused batch holds nothing", point, act);
      const bool beforeHold = point <= kAfterDrain;
      if (act == kFreeOther) check(!run.refused, "a free of an allocation the batch does not use stops nothing", point, act);
      if (act == kCloseMapped && beforeHold) check(run.refused, "a batch of a closed client is refused at the hold", point, act);
      if (act == kFree && !beforeHold && point < kAfterFence) {
        heap.fenceWord = run.sequence;         // the free answered busy while the batch ran; it goes through now
        check(heap.free(&clientA, 1, false) == kFreed, "X frees after the fence", point, act);
      }
      if ((act == kClose || act == kCloseMapped) && !beforeHold && point < kAfterFence) {
        heap.fenceWord = run.sequence;
        if (act == kCloseMapped && heap.slotOf(1) >= 0) heap.a[heap.slotOf(1)].mapped = false;
        heap.reap();
        check(heap.slotOf(1) < 0, "the reaper frees X after the fence", point, act);
      }
    }
  }
  printf("test-submit-hold: %u checks, %u failures (%u batches ran with a freed allocation): %s\n", checks, failures,
         violations, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
