//
//  XenosGPU_Submit.cpp
//  Command submission from user programs with the address check (GPU plan step 1.4).
//
//  A client writes PM4 commands into one of its own allocations and asks for a submission. Under
//  the command gate, so submissions from all clients form one FIFO with the desktop present:
//    1. copy the words once into a kernel buffer (the client cannot change them afterwards),
//    2. check them against the client's allocations (XenosCommandCheck.c),
//    3. wait until the ring is drained (the present also only draws on a drained ring),
//       then the hold (0.0.6d12): note the fence sequence the batch will write on every allocation it
//       references, so none of them can be freed (or handed to someone else) before the GPU is done with
//       it, or refuse the batch if one of them was freed or closed since step 1,
//    4. write: wait for idle, zero all fetch constants, the client's words, wait for idle, the
//       display state the present relies on, the fence,
//    5. the fence of the fixed scanout reservation, if the batch uses it.
//  Through 0.0.6d11 the note of step 3 came only after step 4, and a free or a close of another thread in between went
//  through (the race K3). The bookkeeping is XenosSubmitHold.h's, with the host test test-submit-hold.cpp.
//
//  A1 (decision 50): a submission may have up to _submitLimit words, at most kXenosCheckLimitWords (7,680), so that
//  prefix, words and suffix fit in the drained ring (XenosSubmitLimit.h); the property XenosGPUSubmitWords says it.
//  0.0.6d11: with XenosGPUSubmitWordsFullScreenOnly, more than 7,680 only from the attached full-screen client.
//  0.0.6d14: with XenosGPUPresentPriority, after step 3 the desktop's present first when the present timer has fallen
//  K busy ticks behind (XenosPresentPriority.h, test-present-priority.cpp); off without the key.
//

#include "XenosGPU.hpp"
#include "XenosCommandCheck.h"
#include "XenosSubmitLimit.h"
#include "XenosSubmitHold.h"
#include "XenosPresentPriority.h"
#include <IOKit/IODeviceMemory.h>

static const UInt32 kFenceSwap8In32 = 2;
static const UInt32 kWaitUntil = 0x05C8;
static const UInt32 kWait3dIdleClean = 1 << 17;
static const UInt32 kSubmitDrainPolls = 10000;      // 10 us each: 100 ms
static const UInt32 kRefusalLogLimit = 20;
static bool gRingCountLogged = false;               // A1: a submission that wrote other than the limit's arithmetic

// 0.0.6d10: the 64 KiB ring's ceiling is the check's (decision 73), and both ceilings fit their rings.
typedef char XenosSubmitCeilingsMatch[((unsigned)kXenosSubmitCeiling64K == (unsigned)kXenosCheckLimitWords &&
                                       (unsigned)kXenosSubmitCeiling32K <= (unsigned)kXenosCheckLimitWords &&
                                       (unsigned)kXenosRingWords32K == (unsigned)kXenosRingbufferLength) ? 1 : -1];

// Registers a batch may change that initDisplayState does not set; restored to their values at load.
static const UInt16 kSavedRegisters[kXenosSavedRegisters] = {
  0x2007,           // COHER_DEST_BASE_1
  0x2203,           // HiZ control
  0x231D,           // RB_DEPTH_CLEAR
  0x231E, 0x231F    // RB_COLOR_CLEAR, RB_COLOR_CLEAR_LO
};

bool XenosGPU::fenceCompleted(UInt32 sequence) {
  return _fence == NULL || xenosFenceDone(_fence[kXenosGPUFenceWordSequence], sequence);
}

IOReturn XenosGPU::initSubmit(void) {
  for (UInt32 i = 0; i < kXenosSavedRegisters; i++) {
    _savedRegisters[i] = readReg(kSavedRegisters[i] * 4);
  }
  _submitLimit = xenosSubmitLimit(_ringWords, kXenosSavedRegisters, _displayStateWords);
  _submitCapacity = xenosSubmitCeiling(_ringWords);   // 0.0.6d10: 30 KiB as before, 60 KiB with the 64 KiB ring
  if (_submitLimit > _submitCapacity) _submitLimit = _submitCapacity;   // never: kXenosCheckMaxWords is below both
  _submitWords = (UInt32 *)IOMalloc(_submitCapacity * sizeof(UInt32));
  _submitRegions = IOMalloc(kXenosGPUMaxAllocations * sizeof(XenosCheckRegion));
  _submitSlots = (UInt16 *)IOMalloc(kXenosGPUMaxAllocations * sizeof(UInt16));
  _submitHandles = (uint32_t *)IOMalloc(kXenosGPUMaxAllocations * sizeof(uint32_t));
  _submitUsed = (UInt8 *)IOMalloc(kXenosGPUMaxAllocations);
  _submitted = _refused = 0;
  if (_submitWords == NULL || _submitRegions == NULL || _submitSlots == NULL || _submitHandles == NULL ||
      _submitUsed == NULL) {
    freeSubmit();
    return kIOReturnNoMemory;
  }
  return kIOReturnSuccess;
}

void XenosGPU::freeSubmit(void) {
  if (_submitWords != NULL) {
    IOFree(_submitWords, _submitCapacity * sizeof(UInt32));
    _submitWords = NULL;
  }
  if (_submitRegions != NULL) {
    IOFree(_submitRegions, kXenosGPUMaxAllocations * sizeof(XenosCheckRegion));
    _submitRegions = NULL;
  }
  if (_submitSlots != NULL) {
    IOFree(_submitSlots, kXenosGPUMaxAllocations * sizeof(UInt16));
    _submitSlots = NULL;
  }
  if (_submitHandles != NULL) {
    IOFree(_submitHandles, kXenosGPUMaxAllocations * sizeof(uint32_t));
    _submitHandles = NULL;
  }
  if (_submitUsed != NULL) {
    IOFree(_submitUsed, kXenosGPUMaxAllocations);
    _submitUsed = NULL;
  }
}

struct XenosSubmitRequest {
  void   *owner;
  UInt32 handle, offset, words;
  UInt32 sequence, reason, word, detail;
};

static inline UInt32 submitTimeBase(void) {
  UInt32 value;
  __asm__ volatile ("mftb %0" : "=r" (value));
  return value;
}

// 0.0.6d8: the submit, then the full screen's refusal log of its answer (XenosGPU_FullScreen.cpp).
IOReturn XenosGPU::submitAction(OSObject *target, void *requestArg, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)target;
  XenosSubmitRequest *request = (XenosSubmitRequest *)requestArg;
  const IOReturn status = submitActionBody(target, requestArg, NULL, NULL, NULL);
  self->fullScreenRefusal(request->owner, kXenosCallSubmit, status, request->reason, request->word, request->detail);
  return status;
}

IOReturn XenosGPU::submitActionBody(OSObject *target, void *requestArg, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)target;
  XenosSubmitRequest *request = (XenosSubmitRequest *)requestArg;
  if (self->_gpuLost) {
    return kIOReturnNotResponding;   // step 1.5: the GPU hung earlier in this boot
  }
  if (!self->_presenting || self->_fence == NULL || self->_allocations == NULL || self->_submitWords == NULL) {
    return kIOReturnNotReady;
  }
  // 0.0.6d11: the attached full-screen client's limit, or the others' (XenosSubmitLimit.h, xenosSubmitLimitFor).
  const bool attached = self->_fullScreen && self->_scanoutTestOwner == request->owner;
  const UInt32 limit = xenosSubmitLimitFor(self->_submitLimit, self->_submitFullScreenOnly, attached);
  if (request->words == 0 || request->words > limit || (request->offset & 3) != 0) {
    if (request->words > limit && request->words <= self->_submitLimit && ++self->_submitWideRefusals <= 5) {
      IOLog("XenosGPU: refused a batch of %lu words: above %lu, the limit of a client not attached full screen "
            "(XenosGPUSubmitWordsFullScreenOnly; refusal %lu)\n", (unsigned long)request->words, (unsigned long)limit,
            (unsigned long)self->_submitWideRefusals);
    }
    return kIOReturnBadArgument;
  }

  // 1. The command words, copied once. Also the caller's regions, as the check sees them.
  bool cachedReadback = false;
  IODeviceMemory *source = self->memoryForHandle(request->owner, request->handle, &cachedReadback);
  if (source == NULL) {
    return kIOReturnNotFound;
  }
  // Command submission maps its source uncached. Keep it off the cached readback allocation.
  if (cachedReadback) {
    source->release();
    return kIOReturnNotPermitted;
  }
  UInt32 length = (UInt32)source->getLength();
  if (request->offset > length || request->words * 4 > length - request->offset) {
    source->release();
    return kIOReturnBadArgument;
  }
  IOMemoryMap *map = source->map(kIOMapInhibitCache);
  if (map == NULL) {
    source->release();
    return kIOReturnNoMemory;
  }
  volatile UInt32 *words = (volatile UInt32 *)(map->getVirtualAddress() + request->offset);
  for (UInt32 i = 0; i < request->words; i++) {
    self->_submitWords[i] = words[i];
  }
  map->release();
  source->release();

  XenosCheckRegion *regions = (XenosCheckRegion *)self->_submitRegions;
  IOLockLock(self->_heapLock);
  UInt32 regionCount = xenosSubmitSnapshot(self->_allocations, kXenosGPUMaxAllocations, request->owner, kXenosGPUPageSize,
                                           regions, self->_submitSlots, self->_submitHandles);
  IOLockUnlock(self->_heapLock);
  // The scanout tests may draw into the second buffer only while it is not shown; the screen surface (B-01) is drawn
  // into while it is shown.
  if (self->_scanoutTestLeased && self->_scanoutTestOwner == request->owner && (!self->_flipOn || self->_screenAttached) &&
      regionCount < kXenosGPUMaxAllocations) {
    regions[regionCount].base = self->_flipBuffer;
    regions[regionCount].size = kXenosFramebufferLength;
    self->_submitHandles[regionCount] = 0;
    self->_submitSlots[regionCount++] = kXenosGPUMaxAllocations;  // fixed scanout reservation, no heap slot
  }
  // The full-screen test (XenosGPU_FullScreen.cpp): the desktop's own buffer is the program's other buffer.
  if (self->_fullScreen && self->_scanoutTestOwner == request->owner && regionCount < kXenosGPUMaxAllocations) {
    regions[regionCount].base = (uint32_t)self->_scanoutPhys;
    regions[regionCount].size = kXenosFramebufferLength;
    self->_submitHandles[regionCount] = 0;
    self->_submitSlots[regionCount++] = kXenosGPUMaxAllocations;
  }

  // 2. The address check.
  XenosCheckContext context;
  XenosCheckResult result;
  context.displayWidth = self->_width;
  context.displayHeight = self->_height;
  context.regions = regions;
  context.regionCount = regionCount;
  context.used = self->_submitUsed;
  request->reason = xenosCheckCommands((const uint32_t *)self->_submitWords, request->words, &context, &result);
  request->word = result.word;
  request->detail = result.detail;
  if (request->reason != kXenosCheckOK) {
    if (++self->_refused <= kRefusalLogLimit) {
      IOLog("XenosGPU: refused a batch of %lu words: reason %lu at word %lu (detail 0x%08lx)\n",
            (unsigned long)request->words, (unsigned long)request->reason, (unsigned long)result.word,
            (unsigned long)result.detail);
    }
    return kIOReturnBadArgument;
  }

  // 3. A drained ring. 0.0.6d8: the wait counted (drainNote), the time by the time base only when there was a wait.
  UInt32 poll;
  const UInt32 waitStart = submitTimeBase();
  for (poll = 0; poll < kSubmitDrainPolls && !self->ringDrained(); poll++) {
    IODelay(10);
  }
  self->drainNote(request->owner, poll > 0, poll == kSubmitDrainPolls, poll > 0 ? (submitTimeBase() - waitStart) / 50 : 0);
  if (poll == kSubmitDrainPolls) {
    return kIOReturnBusy;
  }
  // 0.0.6d14: present priority (XenosPresentPriority.h). With XenosGPUPresentPriority, the desktop's present first when
  // the timer has found the ring busy at K ticks in a row; then the ring drained again. Before the hold, so the hold's
  // sequence is taken after the present's fence.
  if (xenosPresentDue(self->_presentPriority, self->_busyRun, !self->_fullScreen && !self->_flipOn)) {
    self->presentDesktop();
    self->_busyRun = 0;
    self->_priorityPresents++;
    for (poll = 0; poll < kSubmitDrainPolls && !self->ringDrained(); poll++) {
      IODelay(10);
    }
    if (poll == kSubmitDrainPolls) {
      return kIOReturnBusy;
    }
  }

  // The hold (XenosSubmitHold.h), right before the first ring word. sequence is the fence this batch writes: every fence
  // is taken under the command gate, and nothing between here and the fence takes one.
  const UInt32 sequence = self->_fenceSubmitted + 1;
  IOLockLock(self->_heapLock);
  const UInt32 stop = xenosSubmitHold(self->_allocations, request->owner, self->_submitSlots, self->_submitHandles,
                                      self->_submitUsed, regionCount, (UInt16)kXenosGPUMaxAllocations, sequence);
  IOLockUnlock(self->_heapLock);
  if (stop != regionCount) {
    request->detail = self->_submitHandles[stop];
    if (++self->_submitLostRefusals <= 5) {
      IOLog("XenosGPU: refused a batch of %lu words: allocation %lu was freed or closed during the submission "
            "(refusal %lu)\n", (unsigned long)request->words, (unsigned long)request->detail,
            (unsigned long)self->_submitLostRefusals);
    }
    return kIOReturnNotFound;
  }

  // 4. Prefix, batch, display state, fence.
  const UInt32 ringStart = self->_ringWrite;
  self->ringPacket0(kWaitUntil, 1);
  self->ring(kWait3dIdleClean);
  self->ringPacket3(CP_SET_CONSTANT, 1 + kXenosCheckFetchWords);
  self->ring(1 << 16);
  for (UInt32 i = 0; i < kXenosCheckFetchWords; i++) {
    self->ring(0);
  }
  for (UInt32 i = 0; i < request->words; i++) {
    self->ring(self->_submitWords[i]);
  }
  self->ringPacket0(kWaitUntil, 1);
  self->ring(kWait3dIdleClean);
  for (UInt32 i = 0; i < kXenosSavedRegisters; i++) {
    self->ringPacket0(kSavedRegisters[i], 1);
    self->ring(self->_savedRegisters[i]);
  }
  self->initDisplayState();
  self->_fenceSubmitted = sequence;
  self->ringPacket3(CP_MEM_WRITE, 2);
  self->ring((UInt32)self->_fencePhys | kFenceSwap8In32);
  self->ring(sequence);
  self->submit();
  self->_submitted++;
  const UInt32 written = (self->_ringWrite - ringStart) & (self->_ringWords - 1);
  const UInt32 expected = kXenosSubmitPrefixWords + request->words + xenosSubmitSuffixWords(kXenosSavedRegisters) +
                          self->_displayStateWords;
  if (written != expected && !gRingCountLogged) {
    gRingCountLogged = true;
    IOLog("XenosGPU: a submission of %lu words wrote %lu ring words, the limit counts %lu\n",
          (unsigned long)request->words, (unsigned long)written, (unsigned long)expected);
  }

  // 5. The fixed reservation's fence; the heap's allocations are held since the hold.
  if (xenosSubmitAfterRing(self->_allocations, self->_submitSlots, self->_submitUsed, regionCount,
                           (UInt16)kXenosGPUMaxAllocations, sequence)) {
    self->_scanoutTestFence = sequence;
  }
  request->sequence = sequence;
  return kIOReturnSuccess;
}

// 0.0.6d8 (gated): the boot's count and the attached client's; published at a busy answer and at most once a second.
void XenosGPU::drainNote(void *owner, bool waited, bool busy, UInt32 waitedUS) {
  xenosDrainNote(&_drainBoot, waited, busy, waitedUS);
  if (_fullScreen && owner != NULL && owner == _scanoutTestOwner) xenosDrainNote(&_drainAttach, waited, busy, waitedUS);
  if (busy || submitTimeBase() - _drainPublished >= 50000000) drainPublish();
}

// The registry numbers (ioreg -n XenosGPU), boot totals. setProperty(key, number, bits) as XenosGPUSubmitWords.
void XenosGPU::drainPublish(void) {
  _drainPublished = submitTimeBase();
  setProperty("XenosGPUDrainSubmits", (unsigned long long)_drainBoot.submits, 32);
  setProperty("XenosGPUDrainWaited", (unsigned long long)_drainBoot.waited, 32);
  setProperty("XenosGPUDrainBusy", (unsigned long long)_drainBoot.busy, 32);
  setProperty("XenosGPUDrainLongestUS", (unsigned long long)_drainBoot.longestUS, 32);
  setProperty("XenosGPUFullScreenAttaches", (unsigned long long)_fsAttaches, 32);
  setProperty("XenosGPUFullScreenRefusals", (unsigned long long)_fsRefusalTotal, 32);
  if (_presentPriority != 0) setProperty("XenosGPUPriorityPresents", (unsigned long long)_priorityPresents, 32);   // 0.0.6d14
}

IOReturn XenosGPU::submitCommands(void *owner, UInt32 handle, UInt32 offset, UInt32 words, UInt32 *sequence,
                                  UInt32 *reason, UInt32 *word, UInt32 *detail) {
  XenosSubmitRequest request;
  request.owner = owner;
  request.handle = handle;
  request.offset = offset;
  request.words = words;
  request.sequence = request.reason = request.word = request.detail = 0;
  IOReturn status = _gate != NULL ? _gate->runAction(&XenosGPU::submitAction, &request) : kIOReturnNotReady;
  *sequence = request.sequence;
  *reason = request.reason;
  *word = request.word;
  *detail = request.detail;
  return status;
}
