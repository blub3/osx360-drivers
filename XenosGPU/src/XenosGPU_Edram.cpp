//
//  XenosGPU_Edram.cpp
//  Decision 7 (coordination/decisions.md, 2026-12-06): the functions libxenon's edram.c calls, for
//  XenosEdram.c (edram.c's text unchanged; see its header for the mapping), and XenosGPU's entry
//  libxenonEdramInit (key XenosGPUEdramInit, off until b20, on in Info.plist since b21 by decision 9; plan log, entry of 22:10).
//
#include "XenosGPU.hpp"
#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOPlatformExpert.h>

extern "C" {
struct XenosDevice;
void edram_init(struct XenosDevice *xe);
UInt32 xeEdramR32(int reg);
void xeEdramW32(int reg, UInt32 value);
void xeEdramPut(UInt32 word);
void xeEdramDebugSync(void);
void *xeEdramAlloc(unsigned int *base, UInt32 size, UInt32 align);
void xeEdramDelay(UInt32 us);
void xeEdramFail(const char *why);
void xeEdramBarrier(void);
void xeEdramMemset(void *p, int value, UInt32 bytes);
void xeEdramMemcpy(void *d, const void *s, UInt32 bytes);
}

static const UInt32 kSpinLimit      = 100000;      // reads of one register in a row: far beyond any wait seen
static const UInt32 kSyncPolls      = 50000;       // 10 us each: 500 ms for one training draw
static const UInt32 kBufferOffset   = 0x100000;    // from the GPU heap's base
static const UInt32 kTokenBase      = 0xED0A0000;  // scratch 0 tokens (libxenon: its frame index)


// The state of one training run; XenosGPU's friend, so the functions above can reach its registers and ring.
struct XenosEdramPort {
  static XenosGPU     *gpu;
  static const char   *failure;
  static UInt32        failReg;
  static UInt32        spinReg, spinCount;
  static UInt32        reads, writes, words, syncs, batch, token;
  static UInt32        last3c5c, last3cb4;
  static IOMemoryMap  *map;
  static UInt32 r32(int reg);
  static void w32(int reg, UInt32 value);
  static void put(UInt32 word);
  static void debugSync(void);
  static void *alloc(unsigned int *base, UInt32 size, UInt32 align);
};
XenosGPU    *XenosEdramPort::gpu;
const char  *XenosEdramPort::failure;
UInt32       XenosEdramPort::failReg;
UInt32       XenosEdramPort::spinReg, XenosEdramPort::spinCount;
UInt32       XenosEdramPort::reads, XenosEdramPort::writes, XenosEdramPort::words, XenosEdramPort::syncs;
UInt32       XenosEdramPort::batch, XenosEdramPort::token;
UInt32       XenosEdramPort::last3c5c, XenosEdramPort::last3cb4;
IOMemoryMap *XenosEdramPort::map;

UInt32 XenosEdramPort::r32(int reg) {
  typedef XenosEdramPort P;
  if (P::failure != NULL) {
    return (reg == 0x3c00) ? 0xFFFFFFFF : 0;   // ends edram.c's waits: 0x3c4c (busy) and 0x3c00 & 0x600
  }
  if ((UInt32)reg == P::spinReg) {
    if (++P::spinCount >= kSpinLimit) {
      P::failReg = reg;
      xeEdramFail("a busy wait did not end");
      return (reg == 0x3c00) ? 0xFFFFFFFF : 0;
    }
  } else {
    P::spinReg = reg;
    P::spinCount = 0;
  }
  P::reads++;
  return P::gpu->readReg(reg);
}

void XenosEdramPort::w32(int reg, UInt32 value) {
  typedef XenosEdramPort P;
  if (P::failure != NULL) {
    return;
  }
  P::spinReg = 0xFFFFFFFF;
  P::writes++;
  if (reg == 0x3c5c) {
    P::last3c5c = value;
  } else if (reg == 0x3cb4) {
    P::last3cb4 = value;
  }
  P::gpu->writeReg(reg, value);
}

void XenosEdramPort::put(UInt32 word) {
  typedef XenosEdramPort P;
  if (P::failure != NULL) {
    return;
  }
  if (++P::batch > kXenosRingbufferLength - 64) {
    xeEdramFail("more ring words between two syncs than the ring holds");
    return;
  }
  P::words++;
  P::gpu->ring(word);
}

void XenosEdramPort::debugSync(void) {   // libxenon xe.c:1284 Xe_pDebugSync, xe.c:35 Xe_pWriteReg, xe.c:177 Xe_pBlockUntilIdle
  typedef XenosEdramPort P;
  if (P::failure != NULL) {
    return;
  }
  UInt32 token = kTokenBase + P::token++;
  xeEdramPut(0x00000578);   // CP_PACKET0(0x15e0, 0): scratch 0
  xeEdramPut(token);
  xeEdramPut(0x000005c8);   // CP_PACKET0(0x1720, 0): WAIT_UNTIL
  xeEdramPut(0x00020000);
  if (P::failure != NULL) {
    return;
  }
  P::gpu->submit();
  P::batch = 0;
  P::syncs++;
  for (UInt32 i = 0; i < kSyncPolls; i++) {
    if (P::gpu->ringDrained() && P::gpu->readReg(0x15e0) == token) {
      return;
    }
    IODelay(10);
  }
  P::failReg = 0x15e0;
  xeEdramFail("the GPU did not finish a training draw within 500 ms");
}

void *XenosEdramPort::alloc(unsigned int *base, UInt32 size, UInt32 align) {
  typedef XenosEdramPort P;
  OSNumber *heap = OSDynamicCast(OSNumber, P::gpu->getPlatform()->getProperty("XenosGPUHeapBase"));
  OSNumber *heapSize = OSDynamicCast(OSNumber, P::gpu->getPlatform()->getProperty("XenosGPUHeapSize"));
  if (heap == NULL || heapSize == NULL || heapSize->unsigned32BitValue() < kBufferOffset + size) {
    xeEdramFail("no GPU heap for the training buffer");
    return NULL;
  }
  UInt32 phys = heap->unsigned32BitValue() + kBufferOffset;
  if (phys % align) {
    xeEdramFail("the training buffer is not aligned as libxenon asks");
    return NULL;
  }
  IODeviceMemory *memory = IODeviceMemory::withRange(phys, size);
  if (memory != NULL) {
    P::map = memory->map(kIOMapInhibitCache);
    memory->release();
  }
  if (P::map == NULL) {
    xeEdramFail("the training buffer could not be mapped");
    return NULL;
  }
  *base = phys;
  return (void *)P::map->getVirtualAddress();
}

UInt32 xeEdramR32(int reg) { return XenosEdramPort::r32(reg); }
void xeEdramW32(int reg, UInt32 value) { XenosEdramPort::w32(reg, value); }
void xeEdramPut(UInt32 word) { XenosEdramPort::put(word); }
void xeEdramDebugSync(void) { XenosEdramPort::debugSync(); }
void *xeEdramAlloc(unsigned int *base, UInt32 size, UInt32 align) { return XenosEdramPort::alloc(base, size, align); }

void xeEdramDelay(UInt32 us) {
  if (XenosEdramPort::failure == NULL) {
    IODelay(us);
  }
}

// The training's own lines, kept for a second print (b18's try, 2026-12-06 23:46: the Xbox's kernel message buffer
// holds 4 KiB, and the lines logged during the training and the start were overwritten before syslogd read them).
// relogEdram prints them again once the log has drained: at frame 50, or 1 s after a failed training.
// b20 (decision 8, 2026-12-07): the gate's line (0x3c40, 0x3c44, 0x3c48 and which way it went) is kept as well.
enum { kEdramKeptLines = 8, kEdramKeptLength = 224 };
static char gEdramKept[kEdramKeptLines][kEdramKeptLength];
static UInt32 gEdramKeptCount;

static const char *keepEdramLine(void) {   // the next free kept line, or NULL when all are used
  if (gEdramKeptCount >= kEdramKeptLines) {
    return NULL;
  }
  return gEdramKept[gEdramKeptCount];
}

void xeEdramFail(const char *why) {
  if (XenosEdramPort::failure == NULL) {
    XenosEdramPort::failure = why;
    IOLog("XenosGPU: edram: FAILED: %s (register 0x%04lx)\n", why, (unsigned long)XenosEdramPort::failReg);
    if (keepEdramLine() != NULL) {
      snprintf(gEdramKept[gEdramKeptCount++], kEdramKeptLength, "edram: FAILED: %s (register 0x%04lx)", why,
               (unsigned long)XenosEdramPort::failReg);
    }
  }
}

void xeEdramBarrier(void) {
  asm volatile("sync" ::: "memory");
}

void xeEdramMemset(void *p, int value, UInt32 bytes) {   // byte stores: the buffer is uncached (no dcbz)
  volatile UInt8 *d = (volatile UInt8 *)p;
  for (UInt32 i = 0; i < bytes; i++) {
    d[i] = (UInt8)value;
  }
}

void xeEdramMemcpy(void *dst, const void *src, UInt32 bytes) {
  volatile UInt8 *d = (volatile UInt8 *)dst;
  const UInt8 *s = (const UInt8 *)src;
  for (UInt32 i = 0; i < bytes; i++) {
    d[i] = s[i];
  }
}

// Registers edram.c reads itself, dumped before and after the training (decision 7, term 2). Registers it
// only writes (0x3c5c, 0x3cb4; 0x3c90 and 0x0214's write are not on a Slim) are not read: their last
// written values are logged instead.
static const UInt16 kEdramRegisters[] = {
  0x0214, 0x3c00, 0x3c04, 0x3c40, 0x3c44, 0x3c48, 0x3c4c, 0x3c54, 0x3c58, 0x3c68, 0x3c94, 0x3ca4, 0x3ca8,
  0x15e0
};

void XenosGPU::dumpEdramRegisters(const char *when) {
  const UInt32 count = sizeof(kEdramRegisters) / sizeof(kEdramRegisters[0]);
  for (UInt32 i = 0; i < count; i += 7) {
    char line[200];
    UInt32 used = 0;
    for (UInt32 j = i; j < count && j < i + 7 && used < sizeof(line) - 24; j++) {
      used += snprintf(line + used, sizeof(line) - used, " %04x=%08lx", (unsigned)kEdramRegisters[j],
                       (unsigned long)readReg(kEdramRegisters[j]));
    }
    IOLog("XenosGPU: edram regs %s%s\n", when, line);
    if (keepEdramLine() != NULL) {
      snprintf(gEdramKept[gEdramKeptCount++], kEdramKeptLength, "edram regs %s%s", when, line);
    }
  }
}

void XenosGPU::relogEdram(const char *when) {
  for (UInt32 i = 0; i < gEdramKeptCount; i++) {
    IOLog("XenosGPU: [%s] %s\n", when, gEdramKept[i]);
  }
}

// Once per load: startGPU tries the start up to three times, and edram.c keeps its buffer pointer in a static
// (edram.c:1229-1231), which would point into the released map on a second run. A later attempt gets the first
// run's result.
static int gEdramRun;   // 0 not run on this load, 1 trained, 2 failed, 3 not trained by the gate

// The gate (decision 8, D-a, 2026-12-07): train only in the eject route's state, 0x3c40, 0x3c44 and 0x3c48 all 0.
// The Aurora route hands over 0x1A / 0x1041 / 0xA5A5A5A5 (the firmware record D1-against-DA1); training there is
// untried. Asked before the stream pass, so a closed gate also skips libxenon's Xe_pGInit stream: the start is then
// b11's (proven on Aurora starts) plus these three reads. Every start logs the values and the way it went, kept for
// frame 50.
bool XenosGPU::edramGateOpen(void) {
  if (gEdramRun == 3) {
    return false;
  }
  if (gEdramRun != 0) {
    return true;   // trained or failed on an earlier attempt of this load: libxenonEdramInit says which
  }
  gEdramKeptCount = 0;
  const UInt32 g40 = readReg(0x3c40), g44 = readReg(0x3c44), g48 = readReg(0x3c48);
  const bool train = g40 == 0 && g44 == 0 && g48 == 0;
  snprintf(gEdramKept[gEdramKeptCount++], kEdramKeptLength, "edram: gate 3c40=%08lx 3c44=%08lx 3c48=%08lx: %s",
           (unsigned long)g40, (unsigned long)g44, (unsigned long)g48,
           train ? "all 0 (the eject route's state), training" : "not all 0, not trained, no stream pass");
  IOLog("XenosGPU: %s\n", gEdramKept[0]);
  if (!train) {
    gEdramRun = 3;
  }
  return train;
}

bool XenosGPU::libxenonEdramInit(void) {
  typedef XenosEdramPort P;
  if (gEdramRun != 0) {
    IOLog("XenosGPU: edram: %s on this load already, not run again\n",
          gEdramRun == 1 ? "trained" : gEdramRun == 3 ? "not trained by the gate" : "failed");
    return gEdramRun != 2;
  }
  gEdramRun = 2;
  if (!_useHeap) {
    IOLog("XenosGPU: edram: the training needs the GPU heap (boot profile gpudev)\n");
    return false;
  }
  // The buffer (heap base + 1 MiB, 16 KiB) lies in the memory manager's pages, which are all free before the
  // first client; the training is over before a client can allocate.
  if (_allocations != NULL && _allocationCount != 0) {
    IOLog("XenosGPU: edram: the GPU heap is in use (%lu allocations), no training\n", (unsigned long)_allocationCount);
    return false;
  }
  P::gpu = this;
  P::failure = NULL;
  P::failReg = 0;
  P::spinReg = 0xFFFFFFFF;
  P::spinCount = P::reads = P::writes = P::words = P::syncs = P::batch = P::token = 0;
  P::last3c5c = P::last3cb4 = 0xFFFFFFFF;
  P::map = NULL;
  dumpEdramRegisters("before the training");
  edram_init(NULL);
  if (P::map != NULL) {
    P::map->release();
    P::map = NULL;
  }
  dumpEdramRegisters("after the training");
  IOLog("XenosGPU: edram: %s: %lu reads, %lu writes, %lu ring words, %lu syncs; last 0x3c5c=0x%08lx "
        "0x3cb4=0x%08lx (XenosGPUEdramInit)\n", P::failure ? "FAILED" : "trained", (unsigned long)P::reads,
        (unsigned long)P::writes, (unsigned long)P::words, (unsigned long)P::syncs, (unsigned long)P::last3c5c,
        (unsigned long)P::last3cb4);
  if (keepEdramLine() != NULL) {
    snprintf(gEdramKept[gEdramKeptCount++], kEdramKeptLength, "edram: %s: %lu reads, %lu writes, %lu ring words, "
             "%lu syncs; last 0x3c5c=0x%08lx 0x3cb4=0x%08lx", P::failure ? "FAILED" : "trained", (unsigned long)P::reads,
             (unsigned long)P::writes, (unsigned long)P::words, (unsigned long)P::syncs, (unsigned long)P::last3c5c,
             (unsigned long)P::last3cb4);
  }
  P::gpu = NULL;
  if (P::failure == NULL) {
    gEdramRun = 1;
  } else {
    IOSleep(1000);   // the start fails now; let syslogd drain, then print the kept lines once more
    relogEdram("again, 1 s after the failed training");
  }
  return gEdramRun == 1;
}
