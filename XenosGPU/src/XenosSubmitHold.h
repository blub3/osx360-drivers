/*
 * XenosSubmitHold.h
 * The submission's hold on the allocations its batch references (GPU plan step 1.4), and the rules of a free and of the
 * reaper that the hold works against. C++ without kernel headers, as XenosFullScreen.h, so that the host test
 * XenosGPU/test/test-submit-hold.cpp runs the same code as XenosGPU_Submit.cpp and XenosGPU_Memory.cpp.
 *
 * A submission (XenosGPU_Submit.cpp) runs under the command gate. A free (freeMemory) and a close (freeAllMemory, then
 * the reaper) run on a client's own thread, under the heap lock only. The submission takes the caller's allocations
 * under the heap lock (xenosSubmitSnapshot), lets the heap lock go for the address check and for the wait for a drained
 * ring (up to 100 ms), and then, under the heap lock again and before the first ring word, holds every allocation the
 * batch uses (xenosSubmitHold): it notes on each the fence the batch will write. A free answers busy while that fence
 * has not completed (xenosFreeBusy), and the reaper waits for it (xenosReapable). If one of them was freed or closed
 * since the snapshot, the hold refuses the batch, and nothing of it is written.
 *
 * Through 0.0.6d11 the fence was noted only after the ring words (now xenosSubmitAfterRing), so a free or a close at
 * any point from the snapshot to that note went through while the batch went into the ring with the freed allocation:
 * its pages free, or already another client's (the race K3 of docs/gpusys-log.md, there since step 1.4).
 *
 * The order of the calls in XenosGPU_Submit.cpp: xenosSubmitSnapshot (heap lock), the check, the drain, xenosSubmitHold
 * (heap lock), the ring words, the fence, xenosSubmitAfterRing. Between them the heap lock is free, and a free or a
 * close of another thread may come at each of those points (test-submit-hold.cpp runs every one of them).
 */
#ifndef XenosSubmitHold_h
#define XenosSubmitHold_h

#include <stdint.h>
#include "XenosCommandCheck.h"

/* The fence word current has passed sequence (wrap-safe); sequence 0 is always complete. */
static inline bool xenosFenceDone(uint32_t current, uint32_t sequence) {
  return sequence == 0 || (int32_t)(current - sequence) >= 0;
}

/* freeMemory's busy answer for an allocation of the caller: while a mapping holds it (retain count above 1) or while a
   batch that references it has not completed. force (the allocation's error path, the reaper) frees regardless. */
static inline bool xenosFreeBusy(bool force, bool mapped, bool lastUseDone) {
  return !force && (mapped || !lastUseDone);
}

/* The reaper frees a zombie (its client closed) once its last batch has completed and no mapping holds it. */
static inline bool xenosReapable(bool zombie, bool mapped, bool lastUseDone) {
  return zombie && lastUseDone && !mapped;
}

/* Under the heap lock: the owner's live allocations as the address check's regions, with each one's slot and handle.
   Allocation has the fields handle, phys, pages, owner and zombie of XenosGPUAllocation (XenosGPU.hpp). Returns how
   many regions it wrote, at most count. */
template <class Allocation>
static inline uint32_t xenosSubmitSnapshot(const Allocation *allocations, uint32_t count, const void *owner,
                                           uint32_t pageSize, XenosCheckRegion *regions, uint16_t *slots,
                                           uint32_t *handles) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < count; i++) {
    const Allocation *allocation = &allocations[i];
    if (allocation->handle != 0 && allocation->owner == owner && !allocation->zombie) {
      regions[n].base = (uint32_t)allocation->phys;
      regions[n].size = allocation->pages * pageSize;
      slots[n] = (uint16_t)i;
      handles[n] = allocation->handle;
      n++;
    }
  }
  return n;
}

/* After the check and the drain, before the first ring word, under the heap lock. slots and handles as the snapshot wrote
   them (a slot noSlot is a fixed reservation, the scanout buffers, not in the heap), used as the check marked them,
   sequence the fence the batch will write. If every heap allocation the batch uses still is the snapshot's (its slot
   holds the snapshot's handle, the caller is its owner, it is no zombie), holds each of them until sequence (lastUse)
   and returns regionCount: the batch may go into the ring. Otherwise holds none and returns the index of the first
   that is not: the caller refuses the batch. 0.0.6d12; through 0.0.6d11 nothing was held here. */
template <class Allocation>
static inline uint32_t xenosSubmitHold(Allocation *allocations, const void *owner, const uint16_t *slots,
                                       const uint32_t *handles, const uint8_t *used, uint32_t regionCount,
                                       uint16_t noSlot, uint32_t sequence) {
  for (uint32_t i = 0; i < regionCount; i++) {
    if (!used[i] || slots[i] == noSlot) continue;
    const Allocation *allocation = &allocations[slots[i]];
    if (allocation->handle != handles[i] || allocation->owner != owner || allocation->zombie) return i;
  }
  for (uint32_t i = 0; i < regionCount; i++) {
    if (used[i] && slots[i] != noSlot) allocations[slots[i]].lastUse = sequence;
  }
  return regionCount;
}

/* After the fence's ring words. Returns 1 if the batch uses a fixed reservation (slot noSlot), whose fence the caller
   notes itself (_scanoutTestFence). The heap's allocations are held since xenosSubmitHold (0.0.6d12); through 0.0.6d11
   they were noted only here, under the heap lock. */
template <class Allocation>
static inline int xenosSubmitAfterRing(Allocation *allocations, const uint16_t *slots, const uint8_t *used,
                                       uint32_t regionCount, uint16_t noSlot, uint32_t sequence) {
  (void)allocations; (void)sequence;
  for (uint32_t i = 0; i < regionCount; i++) {
    if (used[i] && slots[i] == noSlot) return 1;
  }
  return 0;
}

#endif
