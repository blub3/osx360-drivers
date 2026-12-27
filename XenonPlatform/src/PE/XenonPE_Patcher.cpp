//
//  XenonPE_Patcher.cpp
//  Xbox 360 platform expert patching functions
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#include <mach-o/nlist.h>
#include <ppc/proc_reg.h>

#include "XenonPE.hpp"

extern "C" {
#include "xenon_av_hook.h"
}

//
// Kernel map and pmap exported on all versions.
//
extern "C" vm_map_t kernel_map;
extern "C" void *kernel_pmap;

//
// Additional exported functions.
//
extern "C" vm_offset_t pmap_extract(void *pmap, vm_map_offset_t va);
extern "C" kern_return_t vm_protect(vm_map_t map, vm_offset_t start, vm_size_t size, boolean_t set_maximum, vm_prot_t new_protection);
extern "C" unsigned int	ml_phys_read(vm_offset_t paddr);
extern "C" void	ml_phys_write(vm_offset_t paddr, unsigned int data);

// Flags for mapping_make
#define mmFlgBlock		0x80000000	/* This is a block map, use size for number of pages covered */
#define mmFlgUseAttr	0x40000000	/* Use specified attributes */
#define mmFlgPerm		0x20000000	/* Mapping is permanant */
#define mmFlgCInhib		0x00000002	/* Cahching inhibited - use if mapFlgUseAttr set or block */
#define mmFlgGuarded	0x00000001	/* Access guarded - use if mapFlgUseAttr set or block */

XenonPE* XenonPE::_callbackPE = NULL;

//
// Optional dcbz patcher statistics. Disabled unless the xe_pmapstats boot-arg or the
// XenonPmapStats personality property is present. Scan time is in 50 MHz timebase ticks.
//
typedef struct {
  UInt64 pagesScanned;
  UInt64 pagesChanged;
  UInt64 wordsPatched;
  UInt64 scanTicks;
  UInt64 fastNegative;
  UInt64 fastVerified;
  UInt64 fastMismatches;
} XenonPmapStats;

static IOSimpleLock   *sPmapStatsLock = NULL;
static XenonPmapStats sPmapStats;

//
// Optional fast pre-scan, enabled by the xe_pmapfast boot-arg or XenonPmapFastScan property.
// Returns nonzero if a physical page contains a word matching the dcbz patch mask.
// Like bcopy_phys, it runs with data translation off and instruction translation on. External
// interrupts stay off, and the routine must fit in one page so it cannot take an ISI.
//
extern "C" UInt32 xenonPageHasDcbz(UInt32 physAddr);
extern "C" void xenonPageHasDcbzEnd(void);

__asm__(
  ".text\n"
  ".align 6\n"
  ".globl _xenonPageHasDcbz\n"
  "_xenonPageHasDcbz:\n"
  "  mfmsr   r9\n"
  "  lis     r8,0x0200\n"           // MSR[VEC]
  "  ori     r8,r8,0xA010\n"        // MSR[EE|FP|DR]
  "  andc    r10,r9,r8\n"
  "  li      r11,1\n"
  "  rldimi  r10,r11,63,0\n"        // MSR[SF]
  "  rldicl  r3,r3,0,32\n"
  "  addi    r3,r3,-4\n"
  "  li      r4,1024\n"
  "  mtctr   r4\n"
  "  lis     r5,0xFF00\n"
  "  ori     r5,r5,0x07FF\n"
  "  lis     r6,0x7C00\n"
  "  ori     r6,r6,0x07EC\n"
  "  li      r7,0\n"
  "  mtmsrd  r10\n"
  "  isync\n"
  "1:\n"
  "  lwzu    r4,4(r3)\n"
  "  and     r4,r4,r5\n"
  "  cmplw   r4,r6\n"
  "  beq-    2f\n"
  "  bdnz+   1b\n"
  "  b       3f\n"
  "2:\n"
  "  li      r7,1\n"
  "3:\n"
  "  mtmsrd  r9\n"
  "  isync\n"
  "  mr      r3,r7\n"
  "  blr\n"
  ".globl _xenonPageHasDcbzEnd\n"
  "_xenonPageHasDcbzEnd:\n"
  "  blr\n"
);

// Physical pages from 2 GB up need the kernel's I/O access path.
#define kXenonPmapFastScanPageLimit 0x80000

static bool   sPmapFastScanEnabled = false;
static UInt32 sPmapFastScanSample = 0;

//
// Optional patching of code declared through the 32-bit commpage icache flush, used by
// sys_icache_invalidate and MakeDataExecutable. Enabled by the xe_pmapflush boot-arg or the
// XenonPmapFlushPatch property. Code flushed directly with icbi is not covered.
//
// The stub scans the flushed range in user mode and enters the kernel only on a match. It uses
// only registers the original routine clobbers, then resumes it after the replaced instruction.
//
extern "C" void xenonFlushStub(void);
extern "C" void xenonFlushStubEnd(void);

__asm__(
  ".text\n"
  ".align 2\n"
  ".globl _xenonFlushStub\n"
  "_xenonFlushStub:\n"
  "  or.     r4,r4,r4\n"
  "  beq-    3f\n"
  "  rlwinm  r5,r3,0,0,29\n"
  "  add     r6,r3,r4\n"
  "  addi    r6,r6,3\n"
  "  rlwinm  r6,r6,0,0,29\n"
  "1:\n"
  "  lwz     r7,0(r5)\n"
  "  rlwinm  r0,r7,0,21,31\n"
  "  cmplwi  r0,0x7EC\n"
  "  bne+    2f\n"
  "  rlwinm  r0,r7,8,24,31\n"
  "  cmplwi  r0,0x7C\n"
  "  beq-    4f\n"
  "2:\n"
  "  addi    r5,r5,4\n"
  "  cmplw   r5,r6\n"
  "  blt+    1b\n"
  "  b       3f\n"
  "4:\n"
  "  li      r0,0x600E\n"           // Machine call 14
  "  sc\n"
  "3:\n"
  "  or.     r4,r4,r4\n"
  "  .long   0x4BFF8526\n"          // ba 0xFFFF8524
  ".globl _xenonFlushStubEnd\n"
  "_xenonFlushStubEnd:\n"
  "  blr\n"
);

#define kXenonPPCCallIndex          14
#define kXenonCommpageFlushOffset   0x520
#define kXenonCommpageStubOffset    0xC00
#define kXenonCommpageStubMaxSize   0x100
#define kXenonCommpageFlushWord0    0x7C842379  // or. r4,r4,r4
#define kXenonCommpageFlushWord1    0xA0A08026  // lhz r5,0x8026(0)
#define kXenonCommpageFlushBranch   0x4BFF8C02  // ba 0xFFFF8C00
#define kXenonFlushPatchMaxLength   (64U * 1024U * 1024U)
#define kXenonSaveR3Low             0x9C
#define kXenonSaveR4Low             0xA4
#define kXenonSaveSRR1High          0x188

// Install status: 0 not attempted, 1 installed, 2 no commpage or oversized stub,
// 3 kernel code did not match, 4 stub area in use, 5 installed without the entry branch,
// 6 all checks passed in check-only mode, nothing written.
static bool             sFlushPatchInstalled = false;
static bool             sFlushPatchSkipEntry = false;
static bool             sFlushPatchCheckOnly = false;
static UInt32           sFlushPatchStatus = 0;
static UInt32           sFlushPatchPpcCalls = 0;
static UInt32           sFlushPatchCommPagePtr = 0;
static volatile SInt32  sFlushPatchCalls = 0;

//
// copyin and copyout are resolved at runtime. Importing them at link time stops XenonPlatform
// from loading at boot, even with a com.apple.kpi.bsd dependency (tested on Tiger 10.4.11).
//
typedef int (*xnu_copyin_func)(const user_addr_t uaddr, void *kaddr, size_t len);
typedef int (*xnu_copyout_func)(const void *kaddr, user_addr_t udaddr, size_t len);

static xnu_copyin_func  sCopyinFunc = NULL;
static xnu_copyout_func sCopyoutFunc = NULL;

// Counters and the one-time install use a simple lock, which also works with several CPUs.
// It avoids a link-time OSIncrementAtomic import. Allocated when the hook is enabled.
static IOSimpleLock *sFlushPatchLock = NULL;

static inline void flushPatchCount(volatile SInt32 *counter) {
  IOInterruptState state = IOSimpleLockLockDisableInterrupt(sFlushPatchLock);
  (*counter)++;
  IOSimpleLockUnlockEnableInterrupt(sFlushPatchLock, state);
}
static volatile SInt32  sFlushPatchWords = 0;
static volatile SInt32  sFlushPatchFailures = 0;

//
// Machine call handler. copyin and copyout honor the caller's permissions and copy-on-write.
// Machine calls enter with interrupts off. A positive return takes the path that restores them.
//
static int xenonFlushPatchCall(void *save) {
  UInt8   *saveBytes = static_cast<UInt8*>(save);
  UInt32  start  = *reinterpret_cast<UInt32*>(saveBytes + kXenonSaveR3Low);
  UInt32  length = *reinterpret_cast<UInt32*>(saveBytes + kXenonSaveR4Low);
  UInt32  words[256];
  UInt32  addr;
  UInt32  end;

  // The hook is only installed in the 32-bit commpage.
  if ((*reinterpret_cast<UInt32*>(saveBytes + kXenonSaveSRR1High) & 0x80000000) != 0) {
    return 1;
  }

  ml_set_interrupts_enabled(TRUE);
  flushPatchCount(&sFlushPatchCalls);

  if ((length == 0) || (length > kXenonFlushPatchMaxLength) || (start > (0xFFFFFFFFU - length - 3))) {
    flushPatchCount(&sFlushPatchFailures);
    return 1;
  }

  addr = start & ~3U;
  end  = (start + length + 3) & ~3U;
  while (addr < end) {
    UInt32 chunk = end - addr;
    if (chunk > sizeof (words)) {
      chunk = sizeof (words);
    }

    if (sCopyinFunc((user_addr_t) addr, words, chunk) != 0) {
      flushPatchCount(&sFlushPatchFailures);
      break;
    }

    for (UInt32 i = 0; i < (chunk / 4); i++) {
      if ((words[i] & 0xFF0007FF) == 0x7C0007EC) {
        UInt32 patched = words[i] & 0x03FFFFFF;
        if (sCopyoutFunc(&patched, (user_addr_t) (addr + (i * 4)), sizeof (patched)) == 0) {
          flushPatchCount(&sFlushPatchWords);
        } else {
          flushPatchCount(&sFlushPatchFailures);
        }
      }
    }
    addr += chunk;
  }

  return 1;
}

static void installFlushPatch(UInt32 ppcCallsAddr, UInt32 commPagePtrAddr) {
  UInt32    *ppcCalls = reinterpret_cast<UInt32*>(ppcCallsAddr);
  UInt8     *commPage = *reinterpret_cast<UInt8**>(commPagePtrAddr);
  UInt32    *source   = reinterpret_cast<UInt32*>(&xenonFlushStub);
  UInt32    stubSize  = reinterpret_cast<UInt32>(&xenonFlushStubEnd) - reinterpret_cast<UInt32>(&xenonFlushStub);
  UInt32    *entry;
  UInt32    *stub;
  boolean_t ints;

  if ((commPage == NULL) || (stubSize > kXenonCommpageStubMaxSize)) {
    sFlushPatchStatus = 2;
    return;
  }

  entry = reinterpret_cast<UInt32*>(commPage + kXenonCommpageFlushOffset);
  stub  = reinterpret_cast<UInt32*>(commPage + kXenonCommpageStubOffset);

  if ((ppcCalls[kXenonPPCCallIndex] != 0) || (entry[0] != kXenonCommpageFlushWord0) ||
      (entry[1] != kXenonCommpageFlushWord1)) {
    sFlushPatchStatus = 3;
    return;
  }
  for (UInt32 i = 0; i < (kXenonCommpageStubMaxSize / 4); i++) {
    if (stub[i] != 0) {
      sFlushPatchStatus = 4;
      return;
    }
  }

  if (sFlushPatchCheckOnly) {
    sFlushPatchStatus = 6;
    return;
  }

  ints = ml_set_interrupts_enabled(false);

  for (UInt32 i = 0; i < (stubSize / 4); i++) {
    ml_phys_write(pmap_extract(kernel_pmap, (vm_map_offset_t) &stub[i]), source[i]);
  }
  invalidate_icache((vm_offset_t) stub, stubSize, 0);

  ml_phys_write(pmap_extract(kernel_pmap, (vm_map_offset_t) &ppcCalls[kXenonPPCCallIndex]),
                reinterpret_cast<UInt32>(&xenonFlushPatchCall));
  __asm__ volatile ("sync");

  // The single-word entry branch goes in last, once everything it reaches is ready.
  if (!sFlushPatchSkipEntry) {
    ml_phys_write(pmap_extract(kernel_pmap, (vm_map_offset_t) entry), kXenonCommpageFlushBranch);
    invalidate_icache((vm_offset_t) entry, sizeof (UInt32), 0);
  }

  ml_set_interrupts_enabled(ints);
  sFlushPatchInstalled = true;
  sFlushPatchStatus = sFlushPatchSkipEntry ? 5 : 1;
}

//
// The kernel populates the commpage after IOKit starts, so install on the first
// executable user mapping. This runs before any user code can call the routine.
//
static inline void installPendingFlushPatch(void) {
  if (sFlushPatchCommPagePtr != 0) {
    IOInterruptState state = IOSimpleLockLockDisableInterrupt(sFlushPatchLock);
    UInt32 commPagePtr = sFlushPatchCommPagePtr;

    sFlushPatchCommPagePtr = 0;
    if (commPagePtr != 0) {
      installFlushPatch(sFlushPatchPpcCalls, commPagePtr);
    }
    IOSimpleLockUnlockEnableInterrupt(sFlushPatchLock, state);
  }
}

//
// First patched words, with neighbours, for offline code/data classification.
// Entries are immutable once sPmapPatchLogCount includes them.
//
#define kXenonPmapPatchLogEntries 128

typedef struct {
  UInt64 va;
  UInt32 pmap;
  UInt32 word;
  UInt32 previous;
  UInt32 next;
} XenonPmapPatchEntry;

static XenonPmapPatchEntry  sPmapPatchLog[kXenonPmapPatchLogEntries];
static volatile UInt32      sPmapPatchLogCount = 0;

//
// Emulate64 counter. Firmware replaces the three-word diag check at this offset with nops.
// r30 is dead there and the sequence leaves cr0 alone. The counter covers every illegal
// instruction entering the emulator, so it is an upper bound on dcbz traps. With several CPUs
// the increment is not atomic, so the count becomes approximate (it can only undercount).
// 0x5210 is in the unused part of the low-memory diag work area.
//
#define kXenonEmulate64DiagOffset   0x5C
#define kXenonEmulationCounterPhys  0x5210
#define kPPCNop                     0x60000000
#define kPPCCmpwiR3Zero             0x2C030000

static bool sEmulationCounterInstalled = false;

static void installEmulationCounter(UInt32 emulate64) {
  static const UInt32 counterCode[3] = {
    0x83C00000 | kXenonEmulationCounterPhys,  // lwz  r30, counter(0)
    0x3BDE0001,                               // addi r30, r30, 1
    0x93C00000 | kXenonEmulationCounterPhys   // stw  r30, counter(0)
  };
  UInt32    *target = reinterpret_cast<UInt32*>(emulate64 + kXenonEmulate64DiagOffset);
  boolean_t ints;

  if ((target[0] != kPPCNop) || (target[1] != kPPCNop) || (target[2] != kPPCNop) ||
      (target[3] != kPPCCmpwiR3Zero) || (ml_phys_read(kXenonEmulationCounterPhys) != 0)) {
    IOLog("XenonPE: Emulate64 did not match, trap counter not installed\n");
    return;
  }

  ints = ml_set_interrupts_enabled(false);
  for (UInt32 i = 0; i < 3; i++) {
    ml_phys_write(pmap_extract(kernel_pmap, (vm_map_offset_t) &target[i]), counterCode[i]);
  }
  invalidate_icache((vm_offset_t) target, sizeof (counterCode), 0);
  ml_set_interrupts_enabled(ints);

  sEmulationCounterInstalled = true;
}

//
// AltiVec emulation (AV-5, step A): the hook on perfTrapHook, behind the personality key
// XenonAltiVecEmulate (off by default). The hook is in AltiVec/xenon_av_hook.c. perfTrapHook and
// trap() are found at run time, so nothing new is imported. With the key off nothing is written;
// the hook word is only read, for the registry.
//
static UInt32 sAltiVecHookAddr  = 0;
static bool   sAltiVecEnabled   = false;
static bool   sAltiVecInstalled = false;

//
// trap() must load its hook from this address: lis rX,ha16(hook) and, within three words,
// lwz rY,lo16(hook)(rX) (Tiger: lis r2,0x36; lwz r12,0x39cc(r2), the census's check).
//
static bool trapLoadsHookFrom(UInt32 trapFunc, UInt32 hook) {
  const volatile UInt32 *code = reinterpret_cast<const volatile UInt32*>(trapFunc);
  UInt32 ha = ((hook + 0x8000) >> 16) & 0xFFFF;
  UInt32 lo = hook & 0xFFFF;

  for (UInt32 i = 0; i < 64; i++) {
    if ((code[i] & 0xFC1FFFFF) != (0x3C000000 | ha)) {
      continue;
    }
    UInt32 rx = (code[i] >> 21) & 31;
    for (UInt32 j = i + 1; (j <= i + 3) && (j < 64); j++) {
      if ((code[j] & 0xFC1FFFFF) == (0x80000000 | (rx << 16) | lo)) {
        return true;
      }
    }
  }
  return false;
}

static void installAltiVecEmulation(XenonPE *pe) {
  UInt32 trapFunc;
  volatile UInt32 *word;

  sAltiVecHookAddr = pe->resolveKernelSymbolExact("_perfTrapHook");
  sAltiVecEnabled  = (pe->getProperty("XenonAltiVecEmulate") == kOSBooleanTrue);
  if (!sAltiVecEnabled) {
    return;
  }
  // The cold case (user mode, VEC off: emulate on the saved vector context); off keeps 0.0.5d9's path.
  // Any number of processors (altivec/mp-cold-fix): the saved area is changed under the context's
  // VMXsync, and the context claimed as vec_switch claims it; cleared below if the words are not found.
  xav_cold_enabled = (pe->getProperty("XenonAltiVecColdEmulate") == kOSBooleanTrue) ? 1 : 0;
  // The parts of the hook's time (0.0.5d32): one more timebase read per part; off by default.
  xav_stage_enabled = (pe->getProperty("XenonAltiVecStageTicks") == kOSBooleanTrue) ? 1 : 0;

  trapFunc = pe->resolveKernelSymbolExact("_trap");
  if ((sAltiVecHookAddr == 0) || (sAltiVecHookAddr & 3) || (trapFunc == 0)) {
    IOLog("XenonPE: AltiVec emulation not installed: perfTrapHook or trap not found\n");
    return;
  }
  if (!trapLoadsHookFrom(trapFunc, sAltiVecHookAddr)) {
    IOLog("XenonPE: AltiVec emulation not installed: trap() does not load perfTrapHook\n");
    return;
  }

  // The thread's per_proc and curctx offsets from vec_switch's own words (0.0.5d26): Tiger 0x200
  // and 0x1B0, Leopard 0x240 and 0x1F0. Any other word: not installed.
  {
    UInt32       vecSwitch = pe->resolveKernelSymbolExact("_vec_switch");
    unsigned int perProc = 0, curctx = 0;
    if ((vecSwitch == 0) || (vecSwitch & 3) ||
        !xav_find_thread_offsets(reinterpret_cast<const volatile unsigned int*>(vecSwitch), &perProc, &curctx)) {
      IOLog("XenonPE: AltiVec emulation not installed: vec_switch does not have the expected words\n");
      return;
    }
    xav_act_per_proc = perProc;
    xav_act_curctx   = curctx;

    // The cold path's lock and per_proc table from vec_switch's and toss_live_vec's own words, the
    // table checked against _PerProcTable (both resolved here at run time). Not found: cold path off.
    if (xav_cold_enabled) {
      UInt32       tossLiveVec  = pe->resolveKernelSymbolExact("_toss_live_vec");
      UInt32       perProcTable = pe->resolveKernelSymbolExact("_PerProcTable");
      unsigned int table = 0;
      if ((tossLiveVec == 0) || (tossLiveVec & 3) ||
          !xav_find_sync(reinterpret_cast<const volatile unsigned int*>(vecSwitch),
                         reinterpret_cast<const volatile unsigned int*>(tossLiveVec), perProcTable, &table)) {
        xav_cold_enabled = 0;
        IOLog("XenonPE: AltiVec cold path off: vec_switch or toss_live_vec does not have the expected words\n");
      } else {
        xav_per_proc_table = table;
      }
    }
  }

  word = reinterpret_cast<volatile UInt32*>(sAltiVecHookAddr);
  if (*word != 0) {
    IOLog("XenonPE: AltiVec emulation not installed: perfTrapHook in use (0x%08lx)\n", (unsigned long) *word);
    return;
  }

  __asm__ volatile ("sync" ::: "memory");
  *word = reinterpret_cast<UInt32>(&xenon_av_hook);
  __asm__ volatile ("sync; isync" ::: "memory");
  sAltiVecInstalled = true;
  IOLog("XenonPE: AltiVec emulation hook installed at 0x%08lx\n", (unsigned long) sAltiVecHookAddr);
}

//
// hw.vectorunit answers 0 (0.0.5d32, key XenonAltiVecHideVectorUnit, off by default): "AltiVec usable
// but not advertised" (docs/platform-log.md, 2026-12-27, entry "A"). In xnu-792.24.17 everything a
// program asks about AltiVec comes from the processor table's ptCPUCap (the commpage, its bcopy and
// memset, hw.optional.altivec), except hw.vectorunit, which sysctl_hw_generic reads live from the
// per_proc's pfAltivec (kern_mib.c:268-269, machine_routines.c:549-550). With a firmware that sets
// pfAltivec and not kHasAltivec, this one store makes the last answer agree: the handler word of the
// OID _sysctl__hw_vectorunit (sysctl.h:160-170: +0x1C) is pointed at xenonVectorUnitZero.
// Found at run time, nothing imported. Before the store every word is checked against Tiger's
// (the G5's mach_kernel.tiger def99c6e: number 13, kind 0x84000002, arg1 0, arg2 13, the name
// "vectorunit", the handler equal to hw.ncpu's, which is also sysctl_hw_generic); any other word:
// nothing written. XenonPlatform is never unloaded, so the handler stays.
//
static UInt32 sVectorUnitOid           = 0;
static UInt32 sVectorUnitHandlerBefore = 0;
static bool   sVectorUnitHideEnabled   = false;
static bool   sVectorUnitHidden        = false;

//
// The request a handler answers through, up to oldfunc: xnu-792.24.17 bsd/sys/sysctl.h:141-147 (the
// SDK's sys/sysctl.h is not included: it needs sys/proc.h, which this tree does not build). oldfunc
// at +0x18 is what Tiger's own sysctl_handle_int calls (lwz r12,0x18(r30) at 0x00279db8, the G5's
// mach_kernel.tiger def99c6e), with the value's address and 4.
//
struct XenonSysctlReq {
  void    *p;
  int      lock;
  UInt64   oldptr;                  // user_addr_t
  UInt32   oldlen;                  // size_t
  UInt32   oldidx;
  int    (*oldfunc)(struct XenonSysctlReq *req, const void *value, UInt32 length);
};
typedef char XenonSysctlReqOldfuncAt0x18[(__builtin_offsetof(XenonSysctlReq, oldfunc) == 0x18) ? 1 : -1];

static int xenonVectorUnitZero(void *oidp, void *arg1, int arg2, XenonSysctlReq *req) {
  int zero = 0;

  (void) oidp;
  (void) arg1;
  (void) arg2;
  return req->oldfunc(req, &zero, sizeof (zero));   // SYSCTL_OUT; 4 bytes, as sysctl_hw_generic's answer
}

static bool vectorUnitNameIs(UInt32 addr) {
  static const char want[] = "vectorunit";
  const volatile char *name = reinterpret_cast<const volatile char*>(addr);
  UInt32 i;

  if (addr == 0) {
    return false;
  }
  for (i = 0; i < sizeof (want); i++) {      // the terminating 0 included
    if (name[i] != want[i]) {
      return false;
    }
  }
  return true;
}

static void installVectorUnitHide(XenonPE *pe) {
  UInt32 ncpuOid;
  volatile UInt32 *oid;
  volatile UInt32 *ncpu;

  sVectorUnitHideEnabled = (pe->getProperty("XenonAltiVecHideVectorUnit") == kOSBooleanTrue);
  if (!sVectorUnitHideEnabled) {
    return;
  }
  sVectorUnitOid = pe->resolveKernelSymbolExact("_sysctl__hw_vectorunit");
  ncpuOid        = pe->resolveKernelSymbolExact("_sysctl__hw_ncpu");
  if ((sVectorUnitOid == 0) || (sVectorUnitOid & 3) || (ncpuOid == 0) || (ncpuOid & 3)) {
    IOLog("XenonPE: hw.vectorunit not changed: its OID or hw.ncpu's not found\n");
    return;
  }
  oid  = reinterpret_cast<volatile UInt32*>(sVectorUnitOid);
  ncpu = reinterpret_cast<volatile UInt32*>(ncpuOid);
  sVectorUnitHandlerBefore = oid[7];
  if ((oid[2] != 13) || (oid[3] != 0x84000002) || (oid[4] != 0) || (oid[5] != 13) ||
      (oid[7] == 0) || (oid[7] != ncpu[7]) || !vectorUnitNameIs(oid[6])) {
    IOLog("XenonPE: hw.vectorunit not changed: its OID's words differ (%08lx %08lx %08lx %08lx %08lx/%08lx)\n",
          (unsigned long) oid[2], (unsigned long) oid[3], (unsigned long) oid[4], (unsigned long) oid[5],
          (unsigned long) oid[7], (unsigned long) ncpu[7]);
    return;
  }

  __asm__ volatile ("sync" ::: "memory");
  oid[7] = reinterpret_cast<UInt32>(&xenonVectorUnitZero);     // one aligned word: a reader sees the old or the new
  __asm__ volatile ("sync; isync" ::: "memory");
  sVectorUnitHidden = true;
  IOLog("XenonPE: hw.vectorunit answers 0 (OID 0x%08lx, handler was 0x%08lx)\n",
        (unsigned long) sVectorUnitOid, (unsigned long) sVectorUnitHandlerBefore);
}

static void publishAltiVecEmulation(XenonPE *pe) {
  struct xav_counters sum;

  xav_sum_counters(&sum);
  pe->setProperty("XenonAltiVecEnabled", sAltiVecEnabled ? 1 : 0, 32);
  pe->setProperty("XenonAltiVecInstalled", sAltiVecInstalled ? 1 : 0, 32);
  pe->setProperty("XenonAltiVecHookAddress", sAltiVecHookAddr, 32);
  pe->setProperty("XenonAltiVecHookWord",
                  (sAltiVecHookAddr != 0) ? *reinterpret_cast<volatile UInt32*>(sAltiVecHookAddr) : 0, 32);
  pe->setProperty("XenonAltiVecHookFunction", reinterpret_cast<UInt32>(&xenon_av_hook), 32);
  pe->setProperty("XenonAltiVecProgramTraps", sum.program, 32);
  pe->setProperty("XenonAltiVecEmulatedKernel", sum.emulated_kernel, 32);
  pe->setProperty("XenonAltiVecEmulatedUser", sum.emulated_user, 32);
  pe->setProperty("XenonAltiVecEmulatedCold", sum.emulated_cold, 32);
  pe->setProperty("XenonAltiVecColdEnabled", xav_cold_enabled, 32);
  pe->setProperty("XenonAltiVecActPerProc", xav_act_per_proc, 32);
  pe->setProperty("XenonAltiVecActCurctx", xav_act_curctx, 32);
  pe->setProperty("XenonAltiVecColdRefusedNoFeature", sum.cold_refused[XAV_C_NO_FEATURE], 32);
  pe->setProperty("XenonAltiVecColdRefusedNoContext", sum.cold_refused[XAV_C_NO_CONTEXT], 32);
  pe->setProperty("XenonAltiVecColdRefusedLiveHere", sum.cold_refused[XAV_C_LIVE_HERE], 32);
  pe->setProperty("XenonAltiVecColdRefusedOtherCPU", sum.cold_refused[XAV_C_OTHER_CPU], 32);
  pe->setProperty("XenonAltiVecColdRefusedNoSave", sum.cold_refused[XAV_C_NO_SAVE], 32);
  pe->setProperty("XenonAltiVecColdRefusedLevel", sum.cold_refused[XAV_C_LEVEL], 32);
  pe->setProperty("XenonAltiVecColdRefusedLockBusy", sum.cold_refused[XAV_C_LOCK_BUSY], 32);
  pe->setProperty("XenonAltiVecColdRefusedBadCPU", sum.cold_refused[XAV_C_BAD_CPU], 32);
  pe->setProperty("XenonAltiVecColdClaimed", sum.cold_claimed, 32);
  pe->setProperty("XenonAltiVecColdOwnerCleared", sum.cold_owner_cleared, 32);
  pe->setProperty("XenonAltiVecColdLockWaits", sum.cold_lock_waits, 32);
  pe->setProperty("XenonAltiVecPerProcTable", xav_per_proc_table, 32);
  pe->setProperty("XenonAltiVecRefusedNotIllegal", sum.refused[XAV_R_NOT_ILLEGAL], 32);
  pe->setProperty("XenonAltiVecRefusedNotPassed", sum.refused[XAV_R_NOT_PASSED], 32);
  pe->setProperty("XenonAltiVecRefusedVM", sum.refused[XAV_R_VM], 32);
  pe->setProperty("XenonAltiVecRefusedNoVec", sum.refused[XAV_R_NO_VEC], 32);
  pe->setProperty("XenonAltiVecRefusedCaseB", sum.refused[XAV_R_CASE_B], 32);
  pe->setProperty("XenonAltiVecRefusedNotMine", sum.refused[XAV_R_NOT_MINE], 32);
  pe->setProperty("XenonAltiVecMismatch", sum.refused[XAV_R_MISMATCH], 32);
  pe->setProperty("XenonAltiVecRefusedIntsOn", sum.refused[XAV_R_INTS_ON], 32);
  pe->setProperty("XenonAltiVecHookTicks", sum.ticks, 64);

  // 0.0.5d32: the cold words' share of the ticks, the parts of the time, the forms, hw.vectorunit.
  pe->setProperty("XenonAltiVecHookTicksCold", sum.ticks_cold, 64);
  pe->setProperty("XenonAltiVecStageTicksEnabled", xav_stage_enabled, 32);
  pe->setProperty("XenonAltiVecStageDecide", sum.stage[XAV_S_DECIDE], 64);
  pe->setProperty("XenonAltiVecStageSave", sum.stage[XAV_S_SAVE], 64);
  pe->setProperty("XenonAltiVecStageEmu", sum.stage[XAV_S_EMU], 64);
  pe->setProperty("XenonAltiVecStageBack", sum.stage[XAV_S_BACK], 64);
  pe->setProperty("XenonAltiVecStageColdTake", sum.stage[XAV_S_COLD_TAKE], 64);
  pe->setProperty("XenonAltiVecStageColdEmu", sum.stage[XAV_S_COLD_EMU], 64);
  {
    const char   *names[XAV_FORM_SLOTS];
    unsigned int  counts[XAV_FORM_SLOTS];
    unsigned int  other = 0, n, i;
    OSDictionary *forms;

    n = xav_sum_forms(names, counts, XAV_FORM_SLOTS, &other);
    forms = OSDictionary::withCapacity((n != 0) ? n : 1);
    if (forms != NULL) {
      for (i = 0; i < n; i++) {
        OSNumber *count = OSNumber::withNumber(counts[i], 32);
        if (count != NULL) {
          forms->setObject(names[i], count);
          count->release();
        }
      }
      pe->setProperty("XenonAltiVecForms", forms);
      forms->release();
    }
    pe->setProperty("XenonAltiVecFormOther", other, 32);
  }
  pe->setProperty("XenonAltiVecHideVectorUnitEnabled", sVectorUnitHideEnabled ? 1 : 0, 32);
  pe->setProperty("XenonAltiVecVectorUnitHidden", sVectorUnitHidden ? 1 : 0, 32);
  pe->setProperty("XenonAltiVecVectorUnitOID", sVectorUnitOid, 32);
  pe->setProperty("XenonAltiVecVectorUnitHandlerBefore", sVectorUnitHandlerBefore, 32);
  {
    // The processor's feature word as Tiger keeps it in SPRG2 (start.s:252-256; every processor's is the
    // boot processor's, cpu.c:227): pfAltivec (0x40000000) on means Tiger gives a process the vector unit,
    // whatever hw.vectorunit answers. Lets a script tell l3q (on, hidden) from l3t (off).
    UInt32 features;

    __asm__ volatile ("mfsprg %0,2" : "=r" (features));
    pe->setProperty("XenonAltiVecFeatureWord", features, 32);
    pe->setProperty("XenonAltiVecUnitOn", (features & 0x40000000) ? 1 : 0, 32);
  }
}

static void recordPatchedWord(void *pmap, UInt64 va, UInt32 word, UInt32 previous, UInt32 next) {
  IOInterruptState state = IOSimpleLockLockDisableInterrupt(sPmapStatsLock);

  if (sPmapPatchLogCount < kXenonPmapPatchLogEntries) {
    XenonPmapPatchEntry *entry = &sPmapPatchLog[sPmapPatchLogCount];

    entry->va       = va;
    entry->pmap     = reinterpret_cast<UInt32>(pmap);
    entry->word     = word;
    entry->previous = previous;
    entry->next     = next;
    sPmapPatchLogCount++;
  }
  IOSimpleLockUnlockEnableInterrupt(sPmapStatsLock, state);
}

static inline UInt64 readTimebase(void) {
  UInt32 upper;
  UInt32 lower;
  UInt32 check;

  do {
    __asm__ volatile ("mftbu %0" : "=r" (upper));
    __asm__ volatile ("mftb %0" : "=r" (lower));
    __asm__ volatile ("mftbu %0" : "=r" (check));
  } while (upper != check);

  return (((UInt64) upper) << 32) | lower;
}

//
// Publishes a current snapshot of the statistics whenever the registry entry is read.
// Overrides IORegistryEntry::serializeProperties().
//
bool XenonPE::serializeProperties(OSSerialize *serialize) const {
  if (sPmapStatsLock != NULL) {
    XenonPE           *self = const_cast<XenonPE*>(this);
    XenonPmapStats    snapshot;
    IOInterruptState  state;

    state = IOSimpleLockLockDisableInterrupt(sPmapStatsLock);
    snapshot = sPmapStats;
    IOSimpleLockUnlockEnableInterrupt(sPmapStatsLock, state);

    self->setProperty("XenonPmapPagesScanned", snapshot.pagesScanned, 64);
    self->setProperty("XenonPmapPagesChanged", snapshot.pagesChanged, 64);
    self->setProperty("XenonPmapWordsPatched", snapshot.wordsPatched, 64);
    self->setProperty("XenonPmapScanTicks", snapshot.scanTicks, 64);
    self->setProperty("XenonPmapFastNegative", snapshot.fastNegative, 64);
    self->setProperty("XenonPmapFastVerified", snapshot.fastVerified, 64);
    self->setProperty("XenonPmapFastMismatches", snapshot.fastMismatches, 64);

    self->setProperty("XenonPmapFlushStatus", sFlushPatchStatus, 32);
    if (sFlushPatchInstalled) {
      self->setProperty("XenonPmapFlushCalls", (UInt32) sFlushPatchCalls, 32);
      self->setProperty("XenonPmapFlushWords", (UInt32) sFlushPatchWords, 32);
      self->setProperty("XenonPmapFlushFailures", (UInt32) sFlushPatchFailures, 32);
    }

    if (sEmulationCounterInstalled) {
      self->setProperty("XenonPmapEmulationTraps", ml_phys_read(kXenonEmulationCounterPhys), 32);
    }

    OSData *patchLog = OSData::withBytes(sPmapPatchLog, sPmapPatchLogCount * sizeof (XenonPmapPatchEntry));
    if (patchLog != NULL) {
      self->setProperty("XenonPmapPatchLog", patchLog);
      patchLog->release();
    }
  }

  publishAltiVecEmulation(const_cast<XenonPE*>(this));

  return super::serializeProperties(serialize);
}

//
// Search for and get the pointer to the kernel's Mach-O header.
//
bool XenonPE::findKernelMachHeader(void) {
  struct mach_header      *machHeader;
  UInt8                   *machCommands;
  struct load_command     *loadCommand;
  struct segment_command  *segCommand;
  struct segment_command  *linkedItSegCommand;
  struct symtab_command   *symCommand;
  bool                    foundHeader;

  //
  // Search for a valid Mach-O header.
  // On all PowerPC versions, the kernel is mapped 1:1 with no KASLR. The address of the header will vary between versions.
  //
  foundHeader = false;
  for (UInt32 addr = reinterpret_cast<UInt32>(IOLog) & 0xFFFFF000; addr > 0; addr -= PAGE_SIZE) {
    machHeader = reinterpret_cast<struct mach_header*>(addr);
    if ((machHeader->magic == MH_MAGIC) && (machHeader->cputype == CPU_TYPE_POWERPC) && (machHeader->filetype == MH_EXECUTE)) {
      //
      // Found a valid header, check to see if __TEXT segment is first.
      //
      machCommands = reinterpret_cast<UInt8*>(addr) + sizeof (*machHeader);
      for (UInt32 i = 0; i < machHeader->ncmds; i++) {
        loadCommand = reinterpret_cast<struct load_command*>(machCommands);

        if (loadCommand->cmd == LC_SEGMENT) {
          segCommand = reinterpret_cast<struct segment_command*>(loadCommand);
          if (strncmp(segCommand->segname, "__TEXT", sizeof (segCommand->segname)) == 0) {
            foundHeader = true;
            break;
          }
        }

        machCommands += loadCommand->cmdsize;
      }

      if (foundHeader) {
        XEDBGLOG("Found kernel Mach-O header at 0x%X", addr);
        break;
      }
    }
  }

  if (!foundHeader) {
    return false;
  }

  //
  // Get the symbols.
  //
  linkedItSegCommand  = NULL;
  symCommand          = NULL;
  machCommands = reinterpret_cast<UInt8*>(machHeader) + sizeof (*machHeader);
  for (UInt32 i = 0; i < machHeader->ncmds; i++) {
    loadCommand = reinterpret_cast<struct load_command*>(machCommands);

    if (loadCommand->cmd == LC_SEGMENT) {
      segCommand = reinterpret_cast<struct segment_command*>(loadCommand);
      if (strncmp(segCommand->segname, "__LINKEDIT", sizeof (segCommand->segname)) == 0) {
        linkedItSegCommand = segCommand;
      }
    } else if (loadCommand->cmd == LC_SYMTAB) {
      symCommand = reinterpret_cast<struct symtab_command*>(loadCommand);
    }

    machCommands += loadCommand->cmdsize;
  }

  if ((symCommand == NULL) || (linkedItSegCommand == NULL)) {
    return false;
  }

  _symTab           = reinterpret_cast<UInt8*>(linkedItSegCommand->vmaddr + symCommand->symoff - linkedItSegCommand->fileoff);
  _symTabNumSymbols = symCommand->nsyms;
  _strTab           = reinterpret_cast<UInt8*>(linkedItSegCommand->vmaddr + symCommand->stroff - linkedItSegCommand->fileoff);
  _strTabSize       = symCommand->strsize;

  XEDBGLOG("Symtab: %p, strtab: %p", _symTab, _strTab);
  return true;
}

//
// Resolve a kernel symbol by exact name. This function can only be called prior to kernel linker jettison.
//
UInt32 XenonPE::resolveKernelSymbolExact(const char *symbolName) {
  struct nlist  *nlistSym = reinterpret_cast<struct nlist*>(_symTab);

  for (UInt32 i = 0; i < _symTabNumSymbols; i++, nlistSym++) {
    if (strcmp(symbolName, reinterpret_cast<char*>(_strTab + nlistSym->n_un.n_strx)) == 0) {
      return nlistSym->n_value;
    }
  }

  XESYSLOG("Failed to locate symbol '%s'", symbolName);
  return 0;
}

//
// Resolve a kernel symbol. This function can only be called prior to kernel linker jettison.
//
UInt32 XenonPE::resolveKernelSymbol(const char *symbolName) {
  struct nlist  *nlistSym;
  char          *symStr;

  nlistSym = reinterpret_cast<struct nlist*>(_symTab);
  for (UInt32 i = 0; i < _symTabNumSymbols; i++, nlistSym++) {
    //
    // Get the symbol string for the symbol.
    //
    symStr = reinterpret_cast<char*>(_strTab + nlistSym->n_un.n_strx);
    if (strncmp(symbolName, symStr, strlen(symbolName)) == 0) {
      XEDBGLOG("Found symbol '%s' at 0x%X", symbolName, nlistSym->n_value);
      return nlistSym->n_value;
    }
  }

  XESYSLOG("Failed to locate symbol '%s'", symbolName);
  return 0;
}

void XenonPE::wrapPmapEnter(void* pmap, vm_map_offset_t va, ppnum_t pa, vm_prot_t prot, unsigned int flags, boolean_t wired) {
  //
  // Patch userspace pages before the mapping is entered, so another CPU cannot run
  // unpatched dcbz through the new mapping. The page contents are final at this point.
  //
  //
  // Perform instruction patching in userspace physical pages.
  //
  if ((pmap != NULL) && (pmap != kernel_pmap) && (prot & VM_PROT_EXECUTE)) {
    installPendingFlushPatch();

    vm_offset_t currPhys = pa << PAGE_SHIFT;
    UInt64 startTicks = (sPmapStatsLock != NULL) ? readTimebase() : 0;
    UInt32 wordsPatched = 0;
    UInt64 stopTicks = 0;
    bool scanPage = true;
    bool fastNegative = false;
    bool fastVerified = false;
    bool fastMismatch = false;

    if (sPmapFastScanEnabled && (pa < kXenonPmapFastScanPageLimit)) {
      scanPage = xenonPageHasDcbz(currPhys) != 0;
      fastNegative = !scanPage;

      //
      // In statistics builds, recheck a sample of clean pages with the original read path.
      //
      if (fastNegative && (sPmapStatsLock != NULL)) {
        stopTicks = readTimebase();
        if ((sPmapFastScanSample++ & 15) == 0) {
          fastVerified = true;
          for (UInt32 i = 0; i < 1024; i++) {
            if ((ml_phys_read(currPhys + (i * 4)) & 0xFF0007FF) == 0x7C0007EC) {
              fastMismatch = true;
              scanPage = true;
              break;
            }
          }
        }
      }
    }

    bool changed = false;
    for (UInt32 i = 0; scanPage && (i < 1024); i++) {
      UInt32 data = ml_phys_read(currPhys);
      if ((data & 0xFF0007FF) == 0x7C0007EC) {
        if (sPmapStatsLock != NULL) {
          recordPatchedWord(pmap, ((UInt64) va) + (i * 4), data,
                            (i > 0) ? ml_phys_read(currPhys - 4) : 0,
                            (i < 1023) ? ml_phys_read(currPhys + 4) : 0);
        }

        data &= 0x03FFFFFF;
        ml_phys_write(currPhys, data);
        changed = true;
        wordsPatched++;
      }

      currPhys += 4;
    }

    if (changed) {
      _callbackPE->_pmapSyncPhysFunc(pa);
    }

    if (sPmapStatsLock != NULL) {
      UInt64 elapsedTicks = ((fastNegative && !fastMismatch) ? stopTicks : readTimebase()) - startTicks;
      IOInterruptState state = IOSimpleLockLockDisableInterrupt(sPmapStatsLock);

      sPmapStats.fastNegative   += fastNegative ? 1 : 0;
      sPmapStats.fastVerified   += fastVerified ? 1 : 0;
      sPmapStats.fastMismatches += fastMismatch ? 1 : 0;
      sPmapStats.pagesScanned++;
      sPmapStats.pagesChanged += changed ? 1 : 0;
      sPmapStats.wordsPatched += wordsPatched;
      sPmapStats.scanTicks    += elapsedTicks;
      IOSimpleLockUnlockEnableInterrupt(sPmapStatsLock, state);
    }
  }

  //
  // Invoke original function.
  //
  reinterpret_cast<void(*)(void*, vm_map_offset_t, ppnum_t, vm_prot_t, unsigned int, boolean_t)>(_callbackPE->_orgPmapEnter)(pmap, va, pa, prot, flags, wired);
}

void XenonPE::wrapDebugger(const char *str) {
  reinterpret_cast<void(*)(const char*)>(_callbackPE->_orgDebugger)(str);
  _callbackPE->refreshFramebuffer();
}

int XenonPE::wrapGradeBinary(cpu_type_t exectype, cpu_subtype_t execsubtype) {
  switch (execsubtype) {
    case CPU_SUBTYPE_POWERPC_970:
    case CPU_SUBTYPE_POWERPC_7450:
    case CPU_SUBTYPE_POWERPC_7400:
      return 0;
  }

  return reinterpret_cast<int(*)(cpu_type_t, cpu_subtype_t)>(_callbackPE->_orgGradeBinary)(exectype, execsubtype);
}

int XenonPE::wrapGradeCpuSubtype(cpu_subtype_t cpu_subtype) {
  switch (cpu_subtype) {
    case CPU_SUBTYPE_POWERPC_970:
    case CPU_SUBTYPE_POWERPC_7450:
    case CPU_SUBTYPE_POWERPC_7400:
      return 0;
  }

  return reinterpret_cast<int(*)(cpu_subtype_t)>(_callbackPE->_orgGradeCpuSubtype)(cpu_subtype);
}

UInt32 XenonPE::createTrampoline(UInt32 from) {
  UInt32 *fromPtr;
  UInt32 *trampolinePtr;
  UInt32 trampolineBytes[8];

  fromPtr = (UInt32*) from;
  trampolinePtr = &_tmpExecMemory[_tmpExecMemoryOffset];
  _tmpExecMemoryOffset += ARRSIZE(trampolineBytes);

  trampolineBytes[0] = 0x3C000000 | ((from + 16) >> 16);      // lis r0, (from high bytes)
  trampolineBytes[1] = 0x60000000 | ((from + 16) & 0xFFFF);   // ori r0, r0, (from low bytes)
  trampolineBytes[2] = 0x7C0903A6;                            // mtctr r0
  trampolineBytes[3] = fromPtr[0];
  trampolineBytes[4] = fromPtr[1];
  trampolineBytes[5] = fromPtr[2];
  trampolineBytes[6] = fromPtr[3];
  trampolineBytes[7] = 0x4E800420;                            // bctr

  bcopy(trampolineBytes, trampolinePtr, sizeof (trampolineBytes));
  invalidate_icache((vm_offset_t) trampolinePtr, sizeof (trampolineBytes), 0);

  return (UInt32) trampolinePtr;
}

IOReturn XenonPE::routeFunction(UInt32 from, UInt32 to, UInt32 *trampoline) {
  UInt32 *fromPtr;
  UInt32 targetBytes[4];
  boolean_t ints;

  XEDBGLOG("Routing function 0x%X to 0x%X", from, to);

  *trampoline = createTrampoline(from);
  if (*trampoline == 0) {
    XESYSLOG("Failed to creat trampoline for function 0x%X", from);
    return kIOReturnInternalError;
  }
  XEDBGLOG("Trampoline at 0x%X", *trampoline);

  //
  // Build the jump code replacing the prologue of the target function.
  //
  targetBytes[0] = 0x3C000000 | (to >> 16);     // lis r0, (to high bytes)
  targetBytes[1] = 0x60000000 | (to & 0xFFFF);  // ori r0, r0, (from low bytes)
  targetBytes[2] = 0x7C0903A6;                  // mtctr r0
  targetBytes[3] = 0x4E800420;                  // bctr

  //
  // Disable interrupts, write the function bytes, and re-enable.
  //
  ints = ml_set_interrupts_enabled(false);

  fromPtr = (UInt32*) from;
  for (size_t i = 0; i < ARRSIZE(targetBytes); i++) {
    ml_phys_write(pmap_extract(kernel_pmap, (vm_map_offset_t) &fromPtr[i]), targetBytes[i]);
  }
  invalidate_icache((vm_offset_t) fromPtr, sizeof (targetBytes), 0);

  ml_set_interrupts_enabled(ints);

  XEDBGLOG("Routed function 0x%X", from);
  return kIOReturnSuccess;
}

bool XenonPE::initPatcher(void) {
  kern_return_t result;

  _callbackPE = this;

  //
  // Get the kernel header and resolve required non-exported functions.
  //
  if (!findKernelMachHeader()) {
    return false;
  }

  _kmemAllocPageableFunc = (xnu_kmem_alloc_pageable_func) resolveKernelSymbol("_kmem_alloc_pageable");
  _mappingMakeFunc = (xnu_mapping_make_func) resolveKernelSymbol("_mapping_make");
  if (getKernelVersion() >= kKernelVersionTiger) {
    _pmapSyncPhysFunc = (xnu_pmap_sync_phys) resolveKernelSymbol("_pmap_sync_page_data_phys");
  } else {
    _pmapSyncPhysFunc = (xnu_pmap_sync_phys) resolveKernelSymbol("_pmap_sync_caches_phys");
  }

  if ((_kmemAllocPageableFunc == NULL) || (_mappingMakeFunc == NULL) || (_pmapSyncPhysFunc == NULL)) {
    XESYSLOG("Failed to resolve one or more non-exported functions");
    return false;
  }

  result = vm_protect(kernel_map, (vm_address_t) _tmpExecMemory, sizeof(_tmpExecMemory), TRUE, VM_PROT_ALL);
  XEDBGLOG("Adjusted max perms 0x%X", result);
  result = vm_protect(kernel_map, (vm_address_t) _tmpExecMemory, sizeof(_tmpExecMemory), FALSE, VM_PROT_ALL);
  XEDBGLOG("Adjusted new perms 0x%X", result);

  //
  // Statistics must be ready before the pmap_enter hook is installed.
  //
  if (checkKernelArgument("xe_pmapstats") || (getProperty("XenonPmapStats") == kOSBooleanTrue)) {
    sPmapStatsLock = IOSimpleLockAlloc();
    if (sPmapStatsLock == NULL) {
      XESYSLOG("Failed to allocate pmap statistics lock");
    } else {
      UInt32 emulate64 = resolveKernelSymbol("_Emulate64");
      if (emulate64 != 0) {
        installEmulationCounter(emulate64);
      }
    }
  }

  if (checkKernelArgument("xe_pmapfast") || (getProperty("XenonPmapFastScan") == kOSBooleanTrue)) {
    UInt32 scanStart = reinterpret_cast<UInt32>(&xenonPageHasDcbz);
    UInt32 scanEnd   = reinterpret_cast<UInt32>(&xenonPageHasDcbzEnd);

    if ((scanStart & ~0xFFFUL) == (scanEnd & ~0xFFFUL)) {
      sPmapFastScanEnabled = true;
    } else {
      XESYSLOG("Fast pmap scan crosses a page, leaving it disabled");
    }
  }

  if ((getKernelVersion() == kKernelVersionTiger) &&
      (checkKernelArgument("xe_pmapflush") || (getProperty("XenonPmapFlushPatch") == kOSBooleanTrue))) {
    UInt32 ppcCallsAddr    = resolveKernelSymbolExact("_PPCcalls");
    UInt32 commPagePtrAddr = resolveKernelSymbolExact("_commPagePtr32");

    sCopyinFunc  = (xnu_copyin_func) resolveKernelSymbolExact("_copyin");
    sCopyoutFunc = (xnu_copyout_func) resolveKernelSymbolExact("_copyout");

    sFlushPatchLock = IOSimpleLockAlloc();

    if ((ppcCallsAddr != 0) && (commPagePtrAddr != 0) && (sCopyinFunc != NULL) && (sCopyoutFunc != NULL) &&
        (sFlushPatchLock != NULL)) {
      sFlushPatchSkipEntry   = getProperty("XenonPmapFlushNoEntry") == kOSBooleanTrue;
      sFlushPatchCheckOnly   = getProperty("XenonPmapFlushCheckOnly") == kOSBooleanTrue;
      sFlushPatchPpcCalls    = ppcCallsAddr;
      sFlushPatchCommPagePtr = commPagePtrAddr;
    }
  }

  installAltiVecEmulation(this);
  installVectorUnitHide(this);
  publishAltiVecEmulation(this);   // at once, so XenonAltiVecHookFunction is there before any registry read

  routeFunction(resolveKernelSymbol("_Debugger"), (UInt32)&XenonPE::wrapDebugger, &_orgDebugger);
  routeFunction(resolveKernelSymbol("_pmap_enter"), (UInt32)&XenonPE::wrapPmapEnter, &_orgPmapEnter);

  if (getKernelVersion() >= kKernelVersionTiger) {
    routeFunction(resolveKernelSymbol("_grade_binary"), (UInt32)&XenonPE::wrapGradeBinary, &_orgGradeBinary);
  } else {
    routeFunction(resolveKernelSymbol("_grade_cpu_subtype"), (UInt32)&XenonPE::wrapGradeCpuSubtype, &_orgGradeCpuSubtype);
  }

  return true;
}

//
// Maps the requested physical address.
// XNU is unable to deal with 64-bit physical addresses normally, hack function to directly map.
//
IOReturn XenonPE::mapMemory(UInt64 physAddr, UInt32 length, void **virtBase) {
  vm_offset_t	  start;
  kern_return_t result;

  //
  // Similar function to io_map in XNU.
  //
  result = _kmemAllocPageableFunc(kernel_map, &start, length);
  if (result != KERN_SUCCESS) {
    return kIOReturnIOError;
  }

  result = _mappingMakeFunc(kernel_pmap, (addr64_t)start, (ppnum_t)(physAddr >> 12),
    (mmFlgBlock | mmFlgUseAttr | mmFlgCInhib | mmFlgGuarded), length >> 12, VM_PROT_READ | VM_PROT_WRITE);
  if (result != KERN_SUCCESS) {
    return kIOReturnIOError;
  }

  *virtBase = (void*)start;
  XEDBGLOG("Mapped 0x%llX to virt 0x%X", physAddr, start);
  return kIOReturnSuccess;
}
