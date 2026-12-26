//
//  XenosGPU_Submit.cpp
//  Command submission from user programs with the address check (GPU plan step 1.4).
//
//  A client writes PM4 commands into one of its own allocations and asks for a submission. Under
//  the command gate, so submissions from all clients form one FIFO with the desktop present:
//    1. copy the words once into a kernel buffer (the client cannot change them afterwards),
//    2. check them against the client's allocations (XenosCommandCheck.c),
//    3. wait until the ring is drained (the present also only draws on a drained ring),
//    4. write: wait for idle, zero all fetch constants, the client's words, wait for idle, the
//       display state the present relies on, the fence,
//    5. note the fence sequence on every allocation the batch references, so none of them can be
//       freed (or handed to someone else) before the GPU is done with it.
//
//  A1 (decision 50): a submission may have up to _submitLimit words, at most kXenosCheckLimitWords (7,680), so that
//  prefix, words and suffix fit in the drained ring (XenosSubmitLimit.h); the property XenosGPUSubmitWords says it.
//

#include "XenosGPU.hpp"
#include "XenosCommandCheck.h"
#include "XenosSubmitLimit.h"
#include <IOKit/IODeviceMemory.h>

static const UInt32 kFenceSwap8In32 = 2;
static const UInt32 kWaitUntil = 0x05C8;
static const UInt32 kWait3dIdleClean = 1 << 17;
static const UInt32 kSubmitDrainPolls = 10000;      // 10 us each: 100 ms
static const UInt32 kRefusalLogLimit = 20;
static bool gRingCountLogged = false;               // A1: a submission that wrote other than the limit's arithmetic

// Registers a batch may change that initDisplayState does not set; restored to their values at load.
static const UInt16 kSavedRegisters[kXenosSavedRegisters] = {
  0x2007,           // COHER_DEST_BASE_1
  0x2203,           // HiZ control
  0x231D,           // RB_DEPTH_CLEAR
  0x231E, 0x231F    // RB_COLOR_CLEAR, RB_COLOR_CLEAR_LO
};

bool XenosGPU::fenceCompleted(UInt32 sequence) {
  return sequence == 0 || _fence == NULL || (SInt32)(_fence[kXenosGPUFenceWordSequence] - sequence) >= 0;
}

IOReturn XenosGPU::initSubmit(void) {
  for (UInt32 i = 0; i < kXenosSavedRegisters; i++) {
    _savedRegisters[i] = readReg(kSavedRegisters[i] * 4);
  }
  _submitLimit = xenosSubmitLimit(kXenosRingbufferLength, kXenosSavedRegisters, _displayStateWords);
  _submitWords = (UInt32 *)IOMalloc(kXenosCheckLimitWords * sizeof(UInt32));
  _submitRegions = IOMalloc(kXenosGPUMaxAllocations * sizeof(XenosCheckRegion));
  _submitSlots = (UInt16 *)IOMalloc(kXenosGPUMaxAllocations * sizeof(UInt16));
  _submitUsed = (UInt8 *)IOMalloc(kXenosGPUMaxAllocations);
  _submitted = _refused = 0;
  if (_submitWords == NULL || _submitRegions == NULL || _submitSlots == NULL || _submitUsed == NULL) {
    freeSubmit();
    return kIOReturnNoMemory;
  }
  return kIOReturnSuccess;
}

void XenosGPU::freeSubmit(void) {
  if (_submitWords != NULL) {
    IOFree(_submitWords, kXenosCheckLimitWords * sizeof(UInt32));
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

IOReturn XenosGPU::submitAction(OSObject *target, void *requestArg, void *, void *, void *) {
  XenosGPU *self = (XenosGPU *)target;
  XenosSubmitRequest *request = (XenosSubmitRequest *)requestArg;
  if (self->_gpuLost) {
    return kIOReturnNotResponding;   // step 1.5: the GPU hung earlier in this boot
  }
  if (!self->_presenting || self->_fence == NULL || self->_allocations == NULL || self->_submitWords == NULL) {
    return kIOReturnNotReady;
  }
  if (request->words == 0 || request->words > self->_submitLimit || (request->offset & 3) != 0) {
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
  UInt32 regionCount = 0;
  IOLockLock(self->_heapLock);
  for (UInt32 i = 0; i < kXenosGPUMaxAllocations; i++) {
    XenosGPUAllocation *allocation = &self->_allocations[i];
    if (allocation->handle != 0 && allocation->owner == request->owner && !allocation->zombie) {
      regions[regionCount].base = (uint32_t)allocation->phys;
      regions[regionCount].size = allocation->pages * kXenosGPUPageSize;
      self->_submitSlots[regionCount++] = (UInt16)i;
    }
  }
  IOLockUnlock(self->_heapLock);
  // The scanout tests may draw into the second buffer only while it is not shown; the screen surface (B-01) is drawn
  // into while it is shown.
  if (self->_scanoutTestLeased && self->_scanoutTestOwner == request->owner && (!self->_flipOn || self->_screenAttached) &&
      regionCount < kXenosGPUMaxAllocations) {
    regions[regionCount].base = self->_flipBuffer;
    regions[regionCount].size = kXenosFramebufferLength;
    self->_submitSlots[regionCount++] = kXenosGPUMaxAllocations;  // fixed scanout reservation, no heap slot
  }
  // The full-screen test (XenosGPU_FullScreen.cpp): the desktop's own buffer is the program's other buffer.
  if (self->_fullScreen && self->_scanoutTestOwner == request->owner && regionCount < kXenosGPUMaxAllocations) {
    regions[regionCount].base = (uint32_t)self->_scanoutPhys;
    regions[regionCount].size = kXenosFramebufferLength;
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

  // 3. A drained ring.
  UInt32 poll;
  for (poll = 0; poll < kSubmitDrainPolls && !self->ringDrained(); poll++) {
    IODelay(10);
  }
  if (poll == kSubmitDrainPolls) {
    return kIOReturnBusy;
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
  UInt32 sequence = ++self->_fenceSubmitted;
  self->ringPacket3(CP_MEM_WRITE, 2);
  self->ring((UInt32)self->_fencePhys | kFenceSwap8In32);
  self->ring(sequence);
  self->submit();
  self->_submitted++;
  const UInt32 written = (self->_ringWrite - ringStart) & (kXenosRingbufferLength - 1);
  const UInt32 expected = kXenosSubmitPrefixWords + request->words + xenosSubmitSuffixWords(kXenosSavedRegisters) +
                          self->_displayStateWords;
  if (written != expected && !gRingCountLogged) {
    gRingCountLogged = true;
    IOLog("XenosGPU: a submission of %lu words wrote %lu ring words, the limit counts %lu\n",
          (unsigned long)request->words, (unsigned long)written, (unsigned long)expected);
  }

  // 5. Every referenced allocation stays allocated until this fence.
  IOLockLock(self->_heapLock);
  for (UInt32 i = 0; i < regionCount; i++) {
    if (self->_submitUsed[i]) {
      UInt16 slot = self->_submitSlots[i];
      if (slot == kXenosGPUMaxAllocations) self->_scanoutTestFence = sequence;
      else self->_allocations[slot].lastUse = sequence;
    }
  }
  IOLockUnlock(self->_heapLock);
  request->sequence = sequence;
  return kIOReturnSuccess;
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
