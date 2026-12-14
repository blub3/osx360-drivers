//
//  XenonInterruptController.cpp
//  Xbox 360 interrupt controller
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include <ppc/proc_reg.h>
#include <IOKit/IODeviceTreeSupport.h>
#include <IOKit/IOPlatformExpert.h>

#include "XenonPE.hpp"
#include "XenonInterruptController.hpp"
#include "XenonSMP.hpp"

extern "C" {
#include "xenon_hw.h"
#include "xenon_devirq.h"
}

// d25: Tiger's cpu_signal(logical CPU, SIGPast), resolved by the hang watch (XenonPE_HangWatch.cpp).
extern "C" unsigned int xenonHangWatchProbe(unsigned int cpu);
extern "C" boolean_t ml_set_interrupts_enabled(boolean_t enable);

OSDefineMetaClassAndStructors(XenonInterruptController, super);

XenonInterruptController *gXenonInterruptController = NULL;

// IPI vector used for all XNU signals (libxenon uses the same one).
#define kXenonIPIVector   kXenonVectorIPI1

//
// Secondary threads only take IPIs. Priority 0 accepts every vector and 0x7C blocks all
// (libxenon), so 0x74 lets only the IPI vector 0x78 through. With priority 0, PIR 2 received the
// Xenos vector 0x58 and hit the panic below (stage 1a, 2026-11-24).
//
#define kXenonSecondaryPriority   0x74

// Unexpected vectors taken by secondary threads, acknowledged and dropped.
static volatile UInt32 sXenonSecondaryStrayVectors = 0;

// GPU vector 0x58 on thread 0 (XenonPE personality XenonGPUInterrupt). Without it, thread 0 panics on
// 0x58 as before. With it, 0x58 goes to the driver registered on the Xenos nub (OpenBIOS gives xenos@2
// "interrupts" = 0x58); if none is registered, the GPU interrupt sources are masked and acknowledged
// at the GPU, because this controller cannot mask 0x58 (it is not a PCI bridge interrupt).
static XenonPE         *sXenonPE = NULL;
static bool            sXenonGPURouting = false;
static volatile UInt32 sXenonGPUUnclaimed = 0;

//
// d25 (I1): the PCI bridge's device interrupts on another hardware thread (xenon_devirq.h). Without the
// personality key XenonDeviceInterruptMove, sDevPermitted stays 0 and every request is refused: the
// bridge words are d24's (target thread 0), no secondary opens, and the handler takes d24's paths.
//   sDevPIR       the thread the bridge words target (0 as before)
//   sDevOpenWant  the secondary that sets priority 0 instead of 0x74 at its EOIs, so it takes device
//                 vectors; it stays open after a move back until it parks (parkCPUBlock)
//   sDevOpen[n]   1 while secondary n is at priority 0 between interrupts; written only by n
//
static UInt32          sDevPermitted = 0;
static volatile UInt32 sDevPIR = 0;
static volatile UInt32 sDevOpenWant = 0;
static volatile UInt32 sDevOpen[kXenonSMPMaxThreads];
static volatile UInt32 sDevHandled[kXenonSMPMaxThreads];
static volatile UInt32 sDevGPU[kXenonSMPMaxThreads];
static volatile UInt32 sDevBridge[kXenonSMPMaxThreads];   // d26: of the handled, from a bridge source (the proof)
static volatile unsigned int sDevShadow[kXenonPCIBridgeVectorCount];   // d26: unsigned int for xenon_devirq.c
static UInt32          sDevMoves = 0, sDevRefusals = 0, sDevOpenWaitTB = 0, sDevMasked = 0;
static UInt32          sDevProveTB = 0, sDevProved = 0, sDevUnproved = 0;   // d26 (I2)
static const char     *sDevLast = NULL;

UInt32 XenonDeviceInterruptPIR(void) {
  return sDevPIR;
}

static inline UInt32 devTimeBase(void) {
  UInt32 t;
  __asm__ volatile ("mftb %0" : "=r" (t));
  return t;
}

//
// Ends an interrupt on a secondary thread. EOI with auto-update reopened the block (priority 0
// afterwards), so the Xenos vector, which is held toward PIR 2, fired continuously: about
// 294,000 external interrupts per second on CPU 1 and no decrementer ticks (2026-11-24). Use a
// plain EOI and put the IPI-only priority back explicitly.
// d25: the secondary named by sDevOpenWant puts priority 0 back instead, explicitly as well; with
// sDevOpenWant 0 (always, without XenonDeviceInterruptMove) this is d24's sequence, and sDevOpen
// is not written.
//
#define kXenonSecondaryEOI(pir)                                                         \
  do {                                                                                    \
    UInt32 openNow = ((pir) == sDevOpenWant) ? 1 : 0;                                     \
    writeICReg64((pir), kXenonICRegEndOfInterrupt, 0);                                    \
    writeICReg64((pir), kXenonICRegPriority, openNow ? 0 : kXenonSecondaryPriority);      \
    readICReg64((pir), kXenonICRegPriority);                                              \
    if (sDevOpen[(pir)] != openNow) {                                                     \
      sDevOpen[(pir)] = openNow;                                                          \
    }                                                                                     \
  } while (0)

//
// CPU IRQ to PCI bridge IRQ mapping (filled at startup).
// Used for masking/unmasking.
//
static UInt8 sXenonCPUInterruptMap[kXenonICVectorCount];

//
// Performs driver startup.
// Overrides IOInterruptController::start().
//
bool XenonInterruptController::start(IOService *provider) {
  XenonPE         *xenonPE;
  OSSymbol        *interruptControllerName;
  bool            vectorLockResult;
  IOReturn        status;

  XenonCheckDebugArgs();

  // Get the Xenon platform expert
  xenonPE = OSDynamicCast(XenonPE, getPlatform());
  if (xenonPE == NULL) {
    XESYSLOG("Current platform is not Xenon");
    return false;
  }
  sXenonPE = xenonPE;
  sXenonGPURouting = xenonPE->gpuInterruptRouting();
  if (sXenonGPURouting) {
    XESYSLOG("GPU vector 0x%X is dispatched to its driver on thread 0", kXenonVectorXenos);
  }
  OSNumber *devMove = OSDynamicCast(OSNumber, xenonPE->getProperty("XenonDeviceInterruptMove"));   // d25 (I1)
  if (devMove != NULL) {
    UInt32 value = devMove->unsigned32BitValue();
    sDevPermitted = ((value >= 1) && (value < kXenonSMPMaxThreads)) ? value : 0;
    XESYSLOG("Device interrupts may move to PIR %u (XenonDeviceInterruptMove %u; xhwbeat devirq)",
             (unsigned) sDevPermitted, (unsigned) value);
  }

  // Fill out interrupt map table.
  for (UInt32 i = 0; i < kXenonICVectorCount; i++) {
    sXenonCPUInterruptMap[i] = kXenonVectorInvalid;
  }
  sXenonCPUInterruptMap[kXenonVectorClock] = 0;
  sXenonCPUInterruptMap[kXenonVectorSATACD] = 1;
  sXenonCPUInterruptMap[kXenonVectorSATAHDD] = 2;
  sXenonCPUInterruptMap[kXenonVectorSMC] = 3;
  sXenonCPUInterruptMap[kXenonVectorOHCI0] = 4;
  sXenonCPUInterruptMap[kXenonVectorEHCI0] = 5;
  sXenonCPUInterruptMap[kXenonVectorOHCI1] = 6;
  sXenonCPUInterruptMap[kXenonVectorEHCI1] = 7;
  sXenonCPUInterruptMap[kXenonVectorEthernet] = 10;
  sXenonCPUInterruptMap[kXenonVectorXMA] = 11;
  sXenonCPUInterruptMap[kXenonVectorAudio] = 12;
  sXenonCPUInterruptMap[kXenonVectorFlash] = 13;

  if (!super::start(provider)) {
    XESYSLOG("super::start() returned false");
    return false;
  }

  interruptControllerName = (OSSymbol *)IODTInterruptControllerName(provider);
  if (interruptControllerName == NULL) {
    XESYSLOG("Failed to get interrupt controller name");
    return false;
  }

  //
  // Map interrupt controller memory.
  // XNU is unable to deal with 64-bit physical MMIO addresses on 32-bit kernels (all PowerPC).
  // Use platform expert hack functions instead.
  //
  status = xenonPE->mapMemory(kXenonICBase, kXenonICLength, (void**) &_mmioMem);
  if (status != kIOReturnSuccess) {
    XESYSLOG("Failed to map interrupt controller memory");
    return false;
  }

  XEDBGLOG("Mapped registers to %p", _mmioMem);

  // Map PCI bridge memory for interrupt routing.
  _bridgeMmioMap = getProvider()->mapDeviceMemoryWithIndex(0);
  if (_bridgeMmioMap == NULL) {
    XESYSLOG("Failed to map bridge memory");
    return false;
  }
  _bridgeMmioMem = (volatile void*) _bridgeMmioMap->getVirtualAddress();
  XEDBGLOG("Mapped bridge memory at 0x%X length 0x%X to %p", _bridgeMmioMap->getPhysicalAddress(),
    _bridgeMmioMap->getLength(), _bridgeMmioMem);

  // Map BIU memory.
  _biuMmioMap = getProvider()->mapDeviceMemoryWithIndex(1);
  if (_biuMmioMap == NULL) {
    XESYSLOG("Failed to map BIU memory");
    return false;
  }
  _biuMmioMem = (volatile void*) _biuMmioMap->getVirtualAddress();
  XEDBGLOG("Mapped BIU memory at 0x%X length 0x%X to %p", _biuMmioMap->getPhysicalAddress(),
    _biuMmioMap->getLength(), _biuMmioMem);

  writeBridgeReg32(0, 0);
  writeBridgeReg32(4, 0x40000000);

  OSWriteLittleInt32(_biuMmioMem, 0x40074, 0x40000000);
  OSWriteLittleInt32(_biuMmioMem, 0x40078, 0xea000050);

  writeBridgeReg32(0xC, 0);
  writeBridgeReg32(0, 0x3);

  // Mask all PCI bridge interrupts if not already.
  for (UInt32 i = 0; i < kXenonPCIBridgeVectorCount; i++) {
    writeBridgeReg32(kXenonPCIBridgeRegIntBase + (i * sizeof(UInt32)), 0);
  }
  eieio();

  // Configure interrupt controller.
  writeICReg64(0, kXenonICRegSpuriousVector, 0x7C);
  writeICReg64(0, kXenonICRegPriority, 0);
  writeICReg64(0, kXenonICRegLogicalID, 1);

  // Purge any pending interrupts.
  while (readICReg64(0, kXenonICRegInterruptAck) != 0x7C) {

  }
 // writeICReg64(0, kXenonICRegEndOfInterruptAutoUpd, 0);
  eieio();

  vectors = (IOInterruptVector *)IOMalloc(kXenonICVectorCount * sizeof (IOInterruptVector));
  if (vectors == NULL) {
    XESYSLOG("Failed to allocate vectors");
    return false;
  }
  bzero(vectors, kXenonICVectorCount * sizeof (IOInterruptVector));

  vectorLockResult = true;
  for (int i = 0; i < kXenonICVectorCount; i++) {
    vectors[i].interruptLock = IOLockAlloc();
    if (vectors[i].interruptLock == NULL) {
      vectorLockResult = false;
      break;
    }
  }
  if (!vectorLockResult) {
    XESYSLOG("Failed to allocate vector locks");
    return false;
  }

  // Secondary CPUs configure their own blocks through this pointer during their start.
  gXenonInterruptController = this;
  registerService();

  //
  // Register this as the platform interrupt controller, once per CPU. registerInterrupt
  // returns only after every CPU has enabled its external interrupt handler.
  //
  getPlatform()->setCPUInterruptProperties(provider);
  for (UInt32 cpu = 0; cpu < XenonSMPLogicalCount(); cpu++) {
    provider->registerInterrupt(cpu, this, getInterruptHandlerAddress(), 0);
    provider->enableInterrupt(cpu);
  }

  getPlatform()->registerInterruptController(interruptControllerName, this);

  XEDBGLOG("Initialized Xenon interrupt controller");
  return true;
}

//
// Gets the address of the primary interrupt handler for this controller.
// Overrides IOInterruptController::getInterruptHandlerAddress().
//
IOInterruptAction XenonInterruptController::getInterruptHandlerAddress(void) {
  return OSMemberFunctionCast(IOInterruptAction, this, &XenonInterruptController::handleInterrupt);
}

//
// d18 (hang watch on): sets this hardware thread's live cell back to '.' at every return of
// handleInterrupt; a no-op while the live row is off.
//
struct XenonLiveExit {
  UInt32 pir;
  explicit XenonLiveExit(UInt32 p) : pir(p) {}
  ~XenonLiveExit() { xhw_live_cell(pir, '.'); }
};

//
// Handles all incoming interrupts for this controller and forwards to the appropriate vectors.
// Overrides IOInterruptController::handleInterrupt().
//
IOReturn XenonInterruptController::handleInterrupt(void *refCon, IOService *nub, int source) {
  IOInterruptVector *vector;
  UInt8             vectorIndex;
  UInt8             pciIrq;
  UInt32            pir = XenonSMPCurrentPIR();

  //
  // Get/ack pending IRQ and reset priority, in the block of the thread taking the interrupt.
  //
  vectorIndex = readICReg64(pir, kXenonICRegInterruptAck) & kXenonICRegInterruptAckMask;
  pciIrq = sXenonCPUInterruptMap[vectorIndex];

  // d15 (hang watch on): count on this hardware thread's own line; only this thread writes it.
  if (xhw_marks_on && (pir < XHW_MAX_CPUS)) {
    volatile struct xhw_mark *mark = &xhw_marks[pir];
    mark->ext_count = mark->ext_count + 1;
    mark->ext_last = vectorIndex;
    if (vectorIndex == kXenonIPIVector) {
      mark->ext_ipi = mark->ext_ipi + 1;
    }
    xhw_live_cell(pir, xhw_live_class(vectorIndex));   // d18: the live row's cell, from here to the return
  }
  XenonLiveExit liveExit(pir);
  writeICReg64(pir, kXenonICRegPriority, 0x7C);
  eieio();
  readICReg64(pir, kXenonICRegPriority);

  //
  // Inter-processor interrupt: hand it to XNU's IPI handler.
  //
  if (vectorIndex == kXenonIPIVector) {
    if (gXenonIPIHandler != NULL) {
      gXenonIPIHandler();
    }
    if (pir != 0) {
      kXenonSecondaryEOI(pir);
    } else {
      writeICReg64(pir, kXenonICRegEndOfInterrupt, 0);
      writeICReg64(pir, kXenonICRegEndOfInterruptAutoUpd, 0);
      readICReg64(pir, kXenonICRegPriority);
    }
    return kIOReturnSuccess;
  }

  //
  // Device interrupts are routed to thread 0 only. Drop anything else a secondary receives.
  // d25: unless that secondary is open (sDevOpen), after a move with XenonDeviceInterruptMove.
  //
  if ((pir != 0) && !sDevOpen[pir]) {
    sXenonSecondaryStrayVectors++;
    kXenonSecondaryEOI(pir);
    return kIOReturnSuccess;
  }
  if (sDevPermitted != 0) {   // d25: per thread, written only by that thread
    sDevHandled[pir] = sDevHandled[pir] + 1;
    if (vectorIndex == kXenonVectorXenos) {
      sDevGPU[pir] = sDevGPU[pir] + 1;
    } else if (pciIrq != kXenonVectorInvalid) {   // d26: a bridge source, one word (the proof reads it alone)
      sDevBridge[pir] = sDevBridge[pir] + 1;
    }
  }

  switch (vectorIndex) {
    case kXenonVectorXenos:
      if (!sXenonGPURouting) {
        panic("Got Xenons here!\n");
      }
      if (!vectors[vectorIndex].interruptRegistered) {
        sXenonGPUUnclaimed++;
        sXenonPE->silenceGPUInterrupts();
      }
      break;

    case kXenonVectorIOC:
      printf("Got IOC here\n");
      OSWriteLittleInt32(_biuMmioMem, 0x4002c, 0);
      break;

    case kXenonVectorClock:
      printf("Got the clock here\n");
      break;

    default:
      break;
  }

  if (pciIrq == kXenonVectorInvalid && vectorIndex != kXenonVectorXenos) {
    printf("Got another one here 0x%X\n", vectorIndex);
  }

  vector = &vectors[vectorIndex];
  vector->interruptActive = 1;
  sync();
  isync();

  if (!vector->interruptDisabledSoft) {
    isync();

    // Call the handler if it exists.
    if (vector->interruptRegistered) {
      vector->handler(vector->target, vector->refCon, vector->nub, vector->source);
    }

  } else {
    vector->interruptDisabledHard = 1;
    disableVectorHard(vectorIndex, vector);
  }

  //
  // Tiger's enableInterrupt, possibly on the other CPU, waits for interruptActive = 0 and then
  // reads interruptDisabledHard. The flag and the bridge mask write must be complete first, or
  // the source could stay masked.
  //
  sync();
  vector->interruptActive = 0;

  // EOI it. d25: an open secondary ends it as its IPIs (priority 0 put back explicitly).
  if (pir != 0) {
    kXenonSecondaryEOI(pir);
    return kIOReturnSuccess;
  }
  writeICReg64(pir, kXenonICRegEndOfInterrupt, 0);
  writeICReg64(pir, kXenonICRegEndOfInterruptAutoUpd, 0);
  readICReg64(pir, kXenonICRegPriority);
  return kIOReturnSuccess;
}

//
// Gets the type of vector.
// Overrides IOInterruptController::getVectorType().
//
int XenonInterruptController::getVectorType(IOInterruptVectorNumber vectorNumber, IOInterruptVector *vector) {
  return kIOInterruptTypeLevel;
}

//
// Masks and disables the specified vector.
// Overrides IOInterruptController::disableVectorHard().
//
void XenonInterruptController::disableVectorHard(IOInterruptVectorNumber vectorNumber, IOInterruptVector *vector) {
  UInt8 pciIrq;

  if (vectorNumber >= kXenonICVectorCount) {
    return;
  }

  // Only PCI bridge interrupts can actually be masked.
  pciIrq = sXenonCPUInterruptMap[vectorNumber];
  if (pciIrq == kXenonVectorInvalid) {
    return;
  }

  writeBridgeReg32(kXenonPCIBridgeRegIntBase + (pciIrq * sizeof(UInt32)), 0);
  sDevShadow[pciIrq] = 0;   // d25
}

//
// Unmasks and enables the specified vector.
// Overrides IOInterruptController::enableVector().
//
void XenonInterruptController::enableVector(IOInterruptVectorNumber vectorNumber, IOInterruptVector *vector) {
  UInt8 pciIrq;
  UInt32 irqState;

  if (vectorNumber >= kXenonICVectorCount) {
    return;
  }

  // Only PCI bridge interrupts can actually be unmasked.
  pciIrq = sXenonCPUInterruptMap[vectorNumber];
  if (pciIrq == kXenonVectorInvalid) {
    return;
  }

  // Configure interrupt to route to CPU0 only. d25: to sDevPIR, 0 unless moved; for 0 the word is d24's
  // (kXenonPCIBridgeRegIntEnabled | (1 << kXenonPCIBridgeRegIntTargetCPUShift) | 0x80 | (vector >> 2);
  // test/devirq_test.c compares the two for every vector).
  irqState = xdi_bridge_word(vectorNumber, sDevPIR);
  writeBridgeReg32(kXenonPCIBridgeRegIntBase + (pciIrq * sizeof(UInt32)), irqState);
  sDevShadow[pciIrq] = irqState;
}

//
// Configures a secondary thread's register block like libxenon's wakeup_cpus: spurious vector,
// logical ID (one bit per thread) and a priority that admits only IPIs. Thread 0's block is set
// up in start().
//
void XenonInterruptController::initCPUBlock(UInt32 pir) {
  writeICReg64(pir, kXenonICRegSpuriousVector, 0x7C);
  writeICReg64(pir, kXenonICRegPriority, kXenonSecondaryPriority);
  writeICReg64(pir, kXenonICRegLogicalID, 1ULL << pir);
  eieio();

  // Purge anything pending, with a bound so a bad block cannot hang the CPU here.
  for (UInt32 i = 0; i < 128; i++) {
    if (readICReg64(pir, kXenonICRegInterruptAck) == 0x7C) {
      break;
    }
    writeICReg64(pir, kXenonICRegEndOfInterrupt, 0);
  }
  eieio();
}

//
// Blocks every vector on a thread that is about to park (priority 0x7C, as libxenon).
// initCPUBlock opens it again when the thread is started.
//
void XenonInterruptController::parkCPUBlock(UInt32 pir) {
  writeICReg64(pir, kXenonICRegPriority, 0x7C);
  readICReg64(pir, kXenonICRegPriority);
  eieio();
  if (pir < kXenonSMPMaxThreads) {   // d25: a parked thread is closed; it opens again only by a new move
    if (sDevOpenWant == pir) {
      sDevOpenWant = 0;
    }
    if (sDevOpen[pir] != 0) {
      sDevOpen[pir] = 0;
    }
  }
}

//
// Raises the IPI vector on the target thread. The write goes to the sender's block.
//
void XenonInterruptController::sendIPI(UInt32 fromPIR, UInt32 toPIR) {
  writeICReg64(fromPIR, kXenonICRegIPIGeneration,
               ((UInt64) (1U << toPIR) << kXenonICIPITargetShift) | kXenonIPIVector);
  eieio();
}

//
// d25 (I1): moves the device interrupts to hardware thread want (0: back to thread 0). Called from
// XenonPE::setProperties (xhwbeat devirq N), in the caller's thread, interrupts on. Returns NULL when
// moved, else why not (nothing changed then). One caller at a time (the run script).
//   1. The new thread opens its own block: it sets priority 0 at its next EOI (kXenonSecondaryEOI),
//      and an AST signal through Tiger's cpu_signal gives it an IPI now. Up to 1 s (50 MHz time base).
//   2. sDevPIR changes first, so a source Tiger enables from now on goes to the new thread.
//   3. Every enabled source is masked; the old thread takes what was already delivered to it, for
//      10 ms (it stays at its priority and handles device vectors: PIR 0 always, an open secondary
//      too). Then each source still enabled in the shadow is connected to the new thread.
// d26 (I2): steps 3 and 4 are xenon_devirq.c's xdi_retarget_all (host-tested), and a move to another
// thread proves itself here:
//   4. Up to 5 s (XDI_PROVE_LIMIT_TB) for a vector from a bridge source handled on want (sDevBridge,
//      one word per thread, counted in handleInterrupt). The run's ping every 0.2 s makes one come.
//   5. None: the same sequence back to thread 0 in this call, and "moved back: ..." is returned and
//      shown. The way back needs no request over the network and no disk read.
// The words are not read here (xhwbeat devirq read does that); the shadow is what was written.
//
const char *XenonInterruptController::moveDeviceInterrupts(UInt32 want) {
  UInt32 inTiger = 0;
  for (UInt32 p = 0; p < kXenonSMPMaxThreads; p++) {
    if (XenonSMPPIRInTiger(p)) {
      inTiger |= 1U << p;
    }
  }
  const char *why = xdi_move_check(want, sDevPermitted, sDevPIR, inTiger, gXenonSMPObserverPIR,
                                   sXenonGPURouting ? 1 : 0,
                                   vectors[kXenonVectorXenos].interruptRegistered ? 1 : 0);
  if (why == NULL && want != 0 && !sDevOpen[want]) {
    sDevOpenWant = want;
    sync();
    UInt32 start = devTimeBase(), now = start;
    // As the hang watch's probe, with interrupts off (it has only ever been called from its hook).
    boolean_t sigInts = ml_set_interrupts_enabled(FALSE);
    UInt32 sent = (XenonSMPCurrentPIR() == want) ? 0 : xenonHangWatchProbe(XenonSMPLogicalForPIR(want));
    ml_set_interrupts_enabled(sigInts);
    if (sent == 0xFFFFFFFFU) {
      why = "refused: Tiger's cpu_signal was not found (the hang watch resolves it)";
    } else {
      do {
        // If this thread runs on want itself, it opens its own block (interrupts off for the check).
        boolean_t ints = ml_set_interrupts_enabled(FALSE);
        if (XenonSMPCurrentPIR() == want) {
          writeICReg64(want, kXenonICRegPriority, 0);
          readICReg64(want, kXenonICRegPriority);
          sDevOpen[want] = 1;
        }
        ml_set_interrupts_enabled(ints);
        now = devTimeBase();
      } while (!sDevOpen[want] && (now - start) < 50000000U);
      sDevOpenWaitTB = now - start;
      if (!sDevOpen[want]) {
        why = "refused: that PIR did not open within 1 s";
      }
    }
    if (why != NULL) {
      sDevOpenWant = 0;   // it closes again at its next EOI if it opened late
      sync();
    }
  }
  if (why != NULL) {
    sDevRefusals++;
    sDevLast = why;
    XESYSLOG("Device interrupts to PIR %u: %s", (unsigned) want, why);
    return why;
  }

  UInt32 from = sDevPIR;
  UInt32 base = (want != 0) ? sDevBridge[want] : 0;   // d26: before any word changes
  sDevPIR = want;
  sync();
  UInt32 masked = xdi_retarget_all(sDevShadow, want, devWriteWord, devDrain, this);
  eieio();
  sDevMasked = masked;
  sDevMoves++;
  sDevLast = (want != 0) ? "moved" : "moved back";
  XESYSLOG("Device interrupts moved from PIR %u to PIR %u (bridge IRQs 0x%04x)", (unsigned) from,
           (unsigned) want, (unsigned) masked);
  if (want == 0) {
    return NULL;
  }

  // d26 (I2): the proof, in this call. A vector from a bridge source handled on want within 5 s
  // (the run's ping every 0.2 s makes one come); else the way back right here, the same sequence
  // to thread 0, so no request over the network or a disk read is needed for it.
  UInt32 took = xdi_prove_wait(devTimeBaseRead, devProveCount, (void *) (unsigned long) want, base,
                               XDI_PROVE_LIMIT_TB);
  sDevProveTB = took;
  if (took != XDI_PROVE_NONE) {
    sDevProved++;
    XESYSLOG("Device interrupts on PIR %u: a bridge vector after %u tb", (unsigned) want, (unsigned) took);
    return NULL;
  }
  sDevUnproved++;
  sDevPIR = 0;
  sync();
  masked = xdi_retarget_all(sDevShadow, 0, devWriteWord, devDrain, this);
  eieio();
  sDevMasked = masked;
  sDevMoves++;
  sDevLast = "moved back: no device vector from the bridge on the new PIR within 5 s (d26)";
  XESYSLOG("Device interrupts to PIR %u: no bridge vector within 5 s, moved back to PIR 0 (bridge IRQs 0x%04x)",
           (unsigned) want, (unsigned) masked);
  return sDevLast;
}

//
// d26: xenon_devirq.c's callbacks. devWriteWord writes bridge IRQ irq's word; devDrain lets the old
// thread take what was delivered to it (10 ms, as d25); devTimeBaseRead and devProveCount (ctx: the
// PIR) feed the proof's wait.
//
void XenonInterruptController::devWriteWord(void *ctx, unsigned int irq, unsigned int word) {
  static_cast<XenonInterruptController *>(ctx)->writeBridgeReg32(kXenonPCIBridgeRegIntBase + (irq * sizeof(UInt32)),
                                                                  word);
}

void XenonInterruptController::devDrain(void *ctx) {
  (void) ctx;
  eieio();
  sync();
  UInt32 start = devTimeBase();
  while ((devTimeBase() - start) < 500000U) {   // 10 ms
  }
}

unsigned int XenonInterruptController::devTimeBaseRead(void *ctx) {
  (void) ctx;
  return devTimeBase();
}

unsigned int XenonInterruptController::devProveCount(void *ctx) {
  return sDevBridge[(unsigned long) ctx];
}

//
// d25: the state as one text (xenon_devirq.c); with readBridge, the 16 bridge words read back too.
// No source read reads these registers (Linux and the firmware only write them), so the read is
// a separate request (xhwbeat devirq read), never part of a move.
//
UInt32 XenonInterruptController::deviceInterruptText(char *buffer, UInt32 max, bool readBridge) {
  struct xdi_state s;
  unsigned int hw[kXenonPCIBridgeVectorCount];   // UInt32 is unsigned long in this SDK

  bzero(&s, sizeof(s));
  s.device_pir   = sDevPIR;
  s.permitted    = sDevPermitted;
  s.open_want    = sDevOpenWant;
  s.moves        = sDevMoves;
  s.refusals     = sDevRefusals;
  s.open_wait_tb = sDevOpenWaitTB;
  s.masked       = sDevMasked;
  s.last         = sDevLast;
  s.prove_limit_tb = XDI_PROVE_LIMIT_TB;   // d26
  s.prove_tb     = sDevProveTB;
  s.proved       = sDevProved;
  s.unproved     = sDevUnproved;
  for (UInt32 p = 0; p < kXenonSMPMaxThreads; p++) {
    s.open[p]    = (p == 0) ? 1 : sDevOpen[p];
    s.handled[p] = sDevHandled[p];
    s.gpu[p]     = sDevGPU[p];
    s.bridge[p]  = sDevBridge[p];   // d26
  }
  for (UInt32 i = 0; i < kXenonPCIBridgeVectorCount; i++) {
    s.shadow[i] = sDevShadow[i];
    hw[i] = readBridge ? readBridgeReg32(kXenonPCIBridgeRegIntBase + (i * sizeof(UInt32))) : 0;
  }
  return xdi_format(buffer, max, &s, readBridge ? hw : NULL);
}
