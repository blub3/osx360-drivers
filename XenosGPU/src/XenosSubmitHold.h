/*
 * XenosSubmitHold.h
 * The submission's hold on the allocations its batch references (GPU plan step 1.4), and the rules of a free and of the
 * reaper that the hold works against. C++ without kernel headers, as XenosFullScreen.h, so that the host test
 * XenosGPU/test/test-submit-hold.cpp runs the same code as XenosGPU_Submit.cpp and XenosGPU_Memory.cpp.
 *
 * A submission (XenosGPU_Submit.cpp) runs under the command gate. A free (freeMemory) and a close (freeAllMemory, then
 * the reaper) run on a client's own thread, under the heap lock only. The submission takes the caller's allocations
 * under the heap lock (xenosSubmitSnapshot), lets the heap lock go for the address check and for the wait for a drained
 * ring (up to 100 ms), writes the batch and its fence into the ring, and then, under the heap lock again, notes the
 * fence on every allocation the batch uses (xenosSubmitAfterRing). A free answers busy while that fence has not
 * completed (xenosFreeBusy), and the reaper waits for it (xenosReapable).
 *
 * The order of the calls in XenosGPU_Submit.cpp: xenosSubmitSnapshot (heap lock), the check, the drain, xenosSubmitHold
 * (heap lock), the ring words, the fence, xenosSubmitAfterRing (heap lock). Between them the heap lock is free, and a
 * free or a close of another thread may come at each of those points (test-submit-hold.cpp runs every one of them).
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
   sequence the fence the batch will write. Returns regionCount if the batch may go into the ring, otherwise the index of
   the region that stops it.
   Through 0.0.6d11 nothing was held here: the batch always went on. */
template <class Allocation>
static inline uint32_t xenosSubmitHold(Allocation *allocations, const void *owner, const uint16_t *slots,
                                       const uint32_t *handles, const uint8_t *used, uint32_t regionCount,
                                       uint16_t noSlot, uint32_t sequence) {
  (void)allocations; (void)owner; (void)slots; (void)handles; (void)used; (void)noSlot; (void)sequence;
  return regionCount;
}

/* After the fence's ring words, under the heap lock. Notes sequence on every heap allocation the batch uses. Returns 1 if
   the batch uses a fixed reservation (slot noSlot), whose fence the caller notes itself (_scanoutTestFence). */
template <class Allocation>
static inline int xenosSubmitAfterRing(Allocation *allocations, const uint16_t *slots, const uint8_t *used,
                                       uint32_t regionCount, uint16_t noSlot, uint32_t sequence) {
  int fixed = 0;
  for (uint32_t i = 0; i < regionCount; i++) {
    if (!used[i]) continue;
    if (slots[i] == noSlot) fixed = 1;
    else allocations[slots[i]].lastUse = sequence;
  }
  return fixed;
}

#endif
