//
//  XenonPE_HangWatch.cpp
//  Xbox 360 platform expert
//
//  The hang watch (platform, 2026-12-08; HangWatch/xenon_hw.h has the design). Off unless the
//  XenonPE personality has XenonHangWatch = true. It installs xenon_hw_hook on perfIntHook, found
//  at run time with interrupt() checked to load it (no new import), and gives it emit(), which on a
//  trigger writes the record to unused RAM at 0x08104000 (after the panic record), draws it with the
//  panic screen's code, and, only with XenonHangWatchSinks = true, hands it to the panic sinks as a
//  test call. Nothing here panics. The record is readable after a hang only on the screen (a photo)
//  and through the sinks; the RAM may not survive the power-off.
//
//  From user space: the property XenonHangWatchBeat (a number, set once a second by xhwbeat; 0
//  disarms) is the user heartbeat; XenonHangWatchTest (any value) formats a record now, writes it to
//  the RAM record and publishes it as XenonHangWatchLastTest, without the screen and the sinks.
//

#include "XenonPE.hpp"
#include "XenonSMP.hpp"
#include "XenonInterruptController.hpp"   // d25
#include "XenosRegs.hpp"
#include <pexpert/ppc/boot.h>

extern "C" {
#include "xenon_hw.h"
}

static const UInt32 kXenonHangRecordBase  = 0x08104000;   // the panic record ends at 0x08104000
static const UInt32 kXenonHangRecordSize  = 0x2000;
static const UInt32 kXenonUnusedRAMLow    = 0x08100000;
static const UInt32 kXenonUnusedRAMHigh   = 0x10000000;
static const UInt32 kXenonHangMagic       = 0x58484E47;   // "XHNG"

struct XenonHangRecord {
  UInt32  magic;
  UInt32  version;
  UInt32  sequence;
  UInt32  textLength;
  UInt32  timebaseHigh;
  UInt32  timebaseLow;
  char    text[kXenonHangRecordSize - 24];
};

static XenonPE  *sHangPE        = NULL;
static UInt32   sHangHookAddr   = 0;
static bool     sHangInstalled  = false;
static char     sHangTestText[4096];

// d15: the first record with stopped processors stays on the screen; later records add their
// first lines below it, and the last row shows the status of each check after that.
static char     sHangFirstText[4096];
static bool     sHangFirstKept  = false;
static char     sHangScreenText[4096 + 1024];
static UInt32   sHangAliveDrawn = 0;           // d16: the status row's cells drawn at the last check

extern "C" const char *gXenonPanicTextBuffer;

// d19: the observer (xenon_hw.h, xenon_hw_obs.c). The translation and the physical writes are calls
// XenonPlatform already imports (pmap_extract and kernel_pmap: XenonPE_Patcher.cpp; ml_phys_*,
// invalidate_icache: XenonSMP.cpp).
extern "C" void *kernel_pmap;
extern "C" vm_offset_t pmap_extract(void *pmap, vm_map_offset_t va);
extern "C" unsigned int ml_phys_read(vm_offset_t paddr);
extern "C" void ml_phys_write(vm_offset_t paddr, unsigned int data);
extern "C" void invalidate_icache(vm_offset_t addr, unsigned cnt, int phys);

static const UInt32 kXenonObsMailbox      = 0x07E00F80;   // XenonSMP.cpp's mailboxes, one word per PIR
static const UInt32 kXenonObsLoop         = 0x07E00060;   // the waiting loop's first word
static const UInt32 kXenonObsInterval     = 1U << 23;     // 0.168 s of time base a pass
static const UInt32 kXenonObsFrozenLimit  = 1000000;      // time base reads without a change
static const UInt32 kXenonObsStampInterval = 498750;      // d28: 10.0 ms of time base between the observer's stamps
static const UInt32 kXenonObsRefresh      = 64;           // a full redraw every 64 passes (about 11 s)
static const UInt32 kXenonObsCodeMax      = 0x2000 - XHW_OBS_STUB_WORDS * 4;
static const UInt32 kXenonObsPhysLimit    = 0x20000000;   // 512 MiB: every address the observer uses

// The named kernel words the observer shows after 0x5180 ("1" to "3"): symbols of Tiger 10.4.11's
// symbol table that are locks by their names (nm, 2026-12-10); the observer shows their first word.
// Fixed here: a list in the plist would need OSString's metaclass, which no kext of the booting mkext
// imports (imports-boot-union.txt).
static const char * const kXenonObsWordNames[] = {
  "_vm_page_queue_lock", "_vm_page_queue_free_lock", "_processor_list_lock"
};

static struct xhw_obs sObs;                 // built here, then written to XHW_OBS_BLOCK word by word
static UInt32         sObsPIR       = 0;    // the configured observer thread (0: off)
static bool           sObsArmed     = false;
static const char    *sObsWhy       = "not armed";
static UInt32         sObsWordVA[XHW_OBS_WORDS];
static UInt32         sObsCodeBytes = 0;
static UInt32         sObsRearms    = 0;    // arms after the first (each stops the observer first)
static bool           sStampsBad    = false; // d28: XenonHangWatchStamps was set, but not 0 to 3 (then off)
static struct xhw_lt  sLt;                  // d21: test (C)'s block, built here, then written to XHW_LT_BLOCK
static bool           sLtOn         = false; // d21: XenonHangWatchLockTestOn (plist)
static UInt32         sLtRuns       = 0;    // tests started since boot
static const char    *sLtWhy        = "none started";
typedef char          XenonObsBlockFits[(sizeof(struct xhw_obs) <= 0x2000) ? 1 : -1];   // d20: 8 KiB

// d20: XenonHangWatchLockOwner. The eight places in Tiger 10.4.11 that take the TLB-invalidate lock at
// 0x5180 with "lwarx rD,0,rB; or. rD,rD,rD; li rD,1; bne; stwcx. rD,0,rB" (rB = 0x5180), by function
// and offset of the "li rD,1" (otool -tv of mach_kernel, MD5 def99c6e...; docs/platform-log.md "d20").
// Each becomes "mfsprg rD,0": the lock word then holds the taker's per_proc address, nonzero as 1 was.
// Every reader of the word tests zero or nonzero, every release stores 0, and rD is not read after the
// store (the log's table). cacheInit's ninth place stores its count and is left alone. A place whose
// words differ from the pattern is left alone and named.
struct XenonLockSite {
  const char *function;
  UInt32      offset;
};
static const XenonLockSite kXenonLockSites[] = {
  { "_hw_rem_map", 0x1b4 },    // 0x9d4b4 li r5,1, 32-bit path
  { "_hw_rem_map", 0x52c },    // 0x9d82c li r2,1, 32-bit path, block removal
  { "_hw_rem_map", 0x674 },    // 0x9d974 li r5,1, 64-bit path
  { "_hw_rem_map", 0x918 },    // 0x9dc18 li r2,1, 64-bit path, block removal
  { "_handlePF", 0x590 },      // 0xa0170 li r0,1, 32-bit path
  { "_handlePF", 0x770 },      // 0xa0350 li r0,1, 64-bit path
  { "_hw_protect_gv", 0x5c8 }, // 0xa2ca8 li r0,1, 32-bit path
  { "_hw_protect_gv", 0x6cc }  // 0xa2dac li r0,1, 64-bit path
};
static const UInt32 kXenonLockSiteCount = sizeof(kXenonLockSites) / sizeof(kXenonLockSites[0]);
static char         sLockOwnerText[kXenonLockSiteCount * 24 + 64];

// d22: XenonHangWatchLockMarks (off by default; needs XenonHangWatchLockOwner). At the four 64-bit places
// (xhw_lm_places in xenon_hw.c) the lock word holds per_proc | place << 4 | stage: 1 from the take, 2 before
// tlbsync, 3 before ptesync. The stubs lie in the free bytes at the end of the kernel's __TEXT segment (after
// __destructor, the last section, up to __DATA; mach_kernel def99c6e), which run with translation off as all
// kernel text does (V=R) and which a relative branch from 0x9d000 to 0xa3000 reaches. docs/platform-log.md "d22".
static const UInt32 kXenonLockMarkFreeLo = 0x0036030C;   // the end of __destructor
static const UInt32 kXenonLockMarkFreeHi = 0x00361000;   // the end of __TEXT
static const UInt32 kXenonLockMarkStubs  = 0x00360380;   // 64 bytes per place, to 0x00360480
static unsigned int sLockMarkWords[XHW_LM_PLACES][XHW_LM_STUB_WORDS];   // xhw_lm_build's (UInt32 is unsigned long here)
static UInt32       sLockMarkCount[XHW_LM_PLACES];
static char         sLockMarksText[260];
// d23: XenonHangWatchLockMarksParts (0 to 15, default 15 = d22): which parts of the marks are in; set at boot from
// the plist and later through setProperties while only PIR 0 runs Tiger (xhwbeat parts VALUE).
static UInt32       sLockMarkLi[XHW_LM_PLACES];
static bool         sLockMarksIn    = false;            // the stubs are written (the boot's apply got that far)
static UInt32       sLockMarkParts  = XHW_LM_P_ALL;     // the value the words were last set to
static UInt32       sLockMarkBoot   = XHW_LM_P_ALL;     // the plist's value at boot
static UInt32       sLockMarkSets   = 0;                // successful sets after the boot
static const char  *sLockMarkSetWhy = "none";           // the last set's result
static char         sLockMarkPartsText[640];
// d24: parts bits 16 (A: the waiters at low priority) and 32 (B: ptesync after the take); their stubs follow d22's.
static const UInt32 kXenonLockMarkStubsA = 0x00360500;   // 32 bytes per place, then the group lock's at +0x80
static const UInt32 kXenonLockMarkStubsB = 0x003605C0;   // 16 bytes per place, to 0x00360600
static unsigned int sLockMarkA[XHW_LM_PLACES + 1][XHW_LM_A_WORDS];
static unsigned int sLockMarkB[XHW_LM_PLACES][XHW_LM_B_WORDS];
static UInt32       sLockMarkGroup = 0;                 // the group lock's wait loop (0xa2e20 on def99c6e)

// A kernel virtual address to the physical address the observer reads; 0 if it cannot use it.
static UInt32 obsPhys(UInt32 va) {
  if (va == 0 || (va & 3) != 0) {
    return 0;
  }
  UInt32 pa = (UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) va);
  return (pa != 0 && (pa & 3) == 0 && pa < kXenonObsPhysLimit) ? pa : 0;
}

// d15: Tiger's cpu_signal(target, signal, p1, p2), found at run time (no new import).
typedef unsigned int (*XenonCpuSignalFunc)(int target, unsigned int signal, unsigned int p1, unsigned int p2);
static XenonCpuSignalFunc sHangCpuSignal = NULL;
static char sDevirqText[1024];   // d25: XenonDeviceInterruptState (at most about 700, test/devirq_test.c)

extern "C" unsigned int xenonHangWatchProbe(unsigned int cpu) {
  return (sHangCpuSignal != NULL) ? sHangCpuSignal((int) cpu, 0 /* SIGPast */, 0, 0) : 0xffffffffU;
}

//
// The function must load its hook word from this address: lis rX,ha16(hook) and, within three
// words, lwz rY,lo16(hook)(rX), in its first 64 words (as the AltiVec hook checks trap()).
//
static bool codeLoadsWordFrom(UInt32 func, UInt32 word) {
  const volatile UInt32 *code = reinterpret_cast<const volatile UInt32*>(func);
  UInt32 ha = ((word + 0x8000) >> 16) & 0xFFFF;
  UInt32 lo = word & 0xFFFF;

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

extern "C" void xenonHangWatchEmit(const char *text, unsigned int length) {
  if (sHangPE != NULL) {
    sHangPE->hangWatchEmit(text, length, false);
  }
}

extern "C" void xenonHangWatchAlive(const char *text, unsigned int length) {
  if (sHangPE != NULL) {
    sHangPE->hangWatchAlive(text, length);
  }
}

static UInt32 appendText(char *buffer, UInt32 n, UInt32 max, const char *text, UInt32 lines) {
  for (const char *p = text; *p != 0 && n + 1 < max; p++) {
    buffer[n++] = *p;
    if (*p == '\n' && lines != 0 && --lines == 0) {
      break;
    }
  }
  buffer[n] = 0;
  return n;
}

//
// d20: XenonHangWatchLockOwner (off by default): the lock at 0x5180 holds its taker's per_proc address
// (kXenonLockSites). Called from setupHangWatch at boot, while only the first processor runs and before
// the linker's jettison. Each place is checked word by word first (the lwarx before it, the zero test,
// the stwcx. after it, the address 0x5180 loaded before the lwarx, and the release "stw rZ,0x5180(0)"
// after it), then written the way the other patches here write kernel text (ml_phys_write through
// pmap_extract, then the data cache line pushed and the instruction cache invalidated), and read back.
// The result is in XenonHangWatchLockOwnerPatch (published) and system.log.
//
static bool lockSiteMatches(volatile const UInt32 *li, UInt32 *rd) {
  UInt32 w = li[0];
  if ((w & 0xFC1FFFFF) != 0x38000001) {                   // li rD,1 (addi rD,0,1)
    return false;
  }
  UInt32 d = (w >> 21) & 31, b = 32;
  int lw = 0;                                            // 0: no lwarx found (a hit is -1 to -16)
  for (int k = -1; k >= -16; k--) {                       // lwarx rD,0,rB
    if ((li[k] & 0xFFFF07FF) == (0x7C000028 | (d << 21))) {
      lw = k;
      b = (li[k] >> 11) & 31;
      break;
    }
  }
  if (lw == 0 || b == 0) {
    return false;
  }
  bool test = false, base = false, cond = false, store = false, release = false;
  for (int k = lw + 1; k < 0; k++) {                      // or. rD,rD,rD between lwarx and li
    test = test || (li[k] == (0x7C000379 | (d << 21) | (d << 16) | (d << 11)));
  }
  for (int k = 1; k <= 8 && !store; k++) {                // stwcx. rD,0,rB, after a bne to the wait
    cond = cond || ((li[k] >> 26) == 16);
    store = (li[k] == (0x7C00012D | (d << 21) | (b << 11)));
  }
  for (int k = lw - 1; k >= lw - 24 && !base; k--) {      // li rB,0x5180
    base = (li[k] == (0x38000000 | (b << 21) | XHW_TLBIE_LOCK));
  }
  for (int k = 2; k <= 48 && !release; k++) {             // stw rZ,0x5180(0): the release
    release = ((li[k] & 0xFC1FFFFF) == (0x90000000 | XHW_TLBIE_LOCK));
  }
  *rd = d;
  return test && base && cond && store && release;
}

// d22: one word of kernel text, written as the lock owner's words are, and read back.
static bool lockMarkWrite(UInt32 va, UInt32 word) {
  UInt32 pa = (UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) va);
  if (pa != va) {
    return false;
  }
  ml_phys_write(pa, word);
  __asm__ volatile ("dcbst 0,%0; sync" : : "r" (va) : "memory");
  invalidate_icache((vm_offset_t) va, sizeof(UInt32), 0);
  return ml_phys_read(pa) == word && *(volatile const UInt32 *) va == word;
}

// d22: the marks' checks, before anything is written: each place's words from the take's li to the release
// exactly Tiger 10.4.11's, kernel text and stubs V=R, the free bytes all zero, every stub built. Returns
// NULL, or why not (then nothing of the marks is written).
static const char *lockMarksCheck(const UInt32 *site, UInt32 *li, char *why, UInt32 max) {
  for (UInt32 k = 0; k < XHW_LM_PLACES; k++) {
    const struct xhw_lm_place *p = &xhw_lm_places[k];
    UInt32 a = site[p->place - 1];
    li[k] = a;
    if (a == 0 || (UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) a) != a) {
      snprintf(why, max, "place %u (0x%x) not found or not V=R", (unsigned) p->place, (unsigned) a);
      return why;
    }
    for (UInt32 i = 0; i < p->n; i++) {
      UInt32 w = ((volatile const UInt32 *) a)[i];
      if (w != p->words[i]) {
        snprintf(why, max, "place %u (0x%x): word %u is 0x%08x, not 0x%08x", (unsigned) p->place, (unsigned) a,
                 (unsigned) i, (unsigned) w, (unsigned) p->words[i]);
        return why;
      }
    }
    sLockMarkCount[k] = xhw_lm_build(k, a, kXenonLockMarkStubs + 64 * k, sLockMarkWords[k], XHW_LM_STUB_WORDS);
    if (sLockMarkCount[k] == 0 || sLockMarkCount[k] > 16) {
      snprintf(why, max, "place %u: its stubs do not fit or a branch does not reach", (unsigned) p->place);
      return why;
    }
  }
  // d24: the wait loops (A) and the words after the takes (B): Tiger's words, V=R, and their stubs built.
  for (UInt32 k = 0; k <= XHW_LM_PLACES; k++) {
    const unsigned int *want = (k < XHW_LM_PLACES) ? xhw_lm_places[k].wait : xhw_lm_group_wait;
    UInt32 wa = (k < XHW_LM_PLACES) ? xhw_lm_wait_addr(k, li[k]) : li[XHW_LM_PLACES - 1] + XHW_LM_GROUP_OFF;
    if (wa == 0 || (UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) wa) != wa) {
      snprintf(why, max, "wait loop %u (0x%x) not found or not V=R", (unsigned) k, (unsigned) wa);
      return why;
    }
    for (UInt32 i = 0; i < 6; i++) {
      UInt32 w = ((volatile const UInt32 *) wa)[i];
      if (w != want[i]) {
        snprintf(why, max, "wait loop %u (0x%x): word %u is 0x%08x, not 0x%08x", (unsigned) k, (unsigned) wa,
                 (unsigned) i, (unsigned) w, (unsigned) want[i]);
        return why;
      }
    }
    if (xhw_lm_build_a(wa, want, kXenonLockMarkStubsA + 32 * k, sLockMarkA[k]) != XHW_LM_A_WORDS ||
        (k < XHW_LM_PLACES && xhw_lm_build_b(k, li[k], kXenonLockMarkStubsB + 16 * k, sLockMarkB[k]) != XHW_LM_B_WORDS)) {
      snprintf(why, max, "wait loop %u: the A or B stub cannot be built", (unsigned) k);
      return why;
    }
    if (k == XHW_LM_PLACES) {
      sLockMarkGroup = wa;
    }
  }
  for (UInt32 va = kXenonLockMarkFreeLo; va < kXenonLockMarkFreeHi; va += 4) {
    UInt32 w = *(volatile const UInt32 *) va;
    if (w != 0) {
      snprintf(why, max, "the free bytes are not zero: 0x%08x at 0x%x", (unsigned) w, (unsigned) va);
      return why;
    }
  }
  if ((UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) kXenonLockMarkStubs) != kXenonLockMarkStubs) {
    snprintf(why, max, "the stubs' page 0x%x is not V=R", (unsigned) kXenonLockMarkStubs);
    return why;
  }
  return NULL;
}

// d23: place k's four words for a parts value into the kernel text, each written only if it differs, and read
// back. Interrupts are off around it (the caller's). Returns how many of the four read back as wanted.
static UInt32 lockMarksSetPlace(UInt32 k, UInt32 parts) {
  unsigned int addr[XHW_LM_VARS], word[XHW_LM_VARS], aba[2], abw[2];
  UInt32 good = 0;
  if (xhw_lm_vars(k, sLockMarkLi[k], kXenonLockMarkStubs + 64 * k, sLockMarkWords[k], sLockMarkCount[k], parts,
                  addr, word) != XHW_LM_VARS ||
      xhw_lm_vars_ab(k, sLockMarkLi[k], kXenonLockMarkStubsA + 32 * k, kXenonLockMarkStubsB + 16 * k, parts,
                     aba, abw) != 2) {
    return 0;
  }
  for (UInt32 v = 0; v < 2; v++) {                       // d24: the wait loop's entry (A), the word after the take (B)
    UInt32 now = *(volatile const UInt32 *) aba[v];
    if (now == abw[v] || lockMarkWrite(aba[v], abw[v])) {
      good++;
    }
  }
  for (UInt32 v = 0; v < XHW_LM_VARS; v++) {           // the stub's stores first, then tlbsync, then the li
    UInt32 i = (v < 2) ? 2 + v : 1 - (v - 2);
    UInt32 now = *(volatile const UInt32 *) addr[i];
    if (now == word[i] || lockMarkWrite(addr[i], word[i])) {
      good++;
    }
  }
  return good;
}

// d24: the group lock's wait loop entry for a value (A); 1 if it reads back as wanted.
static UInt32 lockMarksSetGroup(UInt32 parts) {
  unsigned int w;
  if (sLockMarkGroup == 0 || xhw_lm_vars_group(sLockMarkGroup, kXenonLockMarkStubsA + 32 * XHW_LM_PLACES, parts, &w) != 1) {
    return 0;
  }
  return (*(volatile const UInt32 *) sLockMarkGroup == w || lockMarkWrite(sLockMarkGroup, w)) ? 1 : 0;
}

// d23: the words now in the kernel text, place by place ("place li=w sync=w st2=w st3=w"), and the value.
static void lockMarksPartsText(void) {
  UInt32 n = snprintf(sLockMarkPartsText, sizeof(sLockMarkPartsText), "value %u (boot %u, sets %u, last: %s):",
                      (unsigned) sLockMarkParts, (unsigned) sLockMarkBoot, (unsigned) sLockMarkSets, sLockMarkSetWhy);
  for (UInt32 k = 0; k < XHW_LM_PLACES && n < sizeof(sLockMarkPartsText); k++) {
    unsigned int addr[XHW_LM_VARS], word[XHW_LM_VARS];
    if (xhw_lm_vars(k, sLockMarkLi[k], kXenonLockMarkStubs + 64 * k, sLockMarkWords[k], sLockMarkCount[k],
                    sLockMarkParts, addr, word) != XHW_LM_VARS) {
      n += snprintf(sLockMarkPartsText + n, sizeof(sLockMarkPartsText) - n, " %u ?", (unsigned) xhw_lm_places[k].place);
      continue;
    }
    n += snprintf(sLockMarkPartsText + n, sizeof(sLockMarkPartsText) - n, "%s %u", k ? ";" : "",
                  (unsigned) xhw_lm_places[k].place);
    for (UInt32 v = 0; v < XHW_LM_VARS && n < sizeof(sLockMarkPartsText); v++) {
      n += snprintf(sLockMarkPartsText + n, sizeof(sLockMarkPartsText) - n, " %x=%08x", (unsigned) addr[v],
                    (unsigned) *(volatile const UInt32 *) addr[v]);
    }
    unsigned int aba[2], abw[2];                         // d24: A's and B's words at this place
    if (xhw_lm_vars_ab(k, sLockMarkLi[k], kXenonLockMarkStubsA + 32 * k, kXenonLockMarkStubsB + 16 * k,
                       sLockMarkParts, aba, abw) == 2) {
      for (UInt32 v = 0; v < 2 && n < sizeof(sLockMarkPartsText); v++) {
        n += snprintf(sLockMarkPartsText + n, sizeof(sLockMarkPartsText) - n, " %x=%08x", (unsigned) aba[v],
                      (unsigned) *(volatile const UInt32 *) aba[v]);
      }
    }
  }
  if (sLockMarkGroup != 0 && n < sizeof(sLockMarkPartsText)) {
    snprintf(sLockMarkPartsText + n, sizeof(sLockMarkPartsText) - n, "; G %x=%08x", (unsigned) sLockMarkGroup,
             (unsigned) *(volatile const UInt32 *) sLockMarkGroup);
  }
}

// d22: the stubs first (unreached until a branch is written), then per place its words for the boot's parts value
// (d23; 15: the branch at tlbsync, then the one at the take's li, as d22). Each stub alone keeps Tiger's
// semantics, so a place left half done stays correct.
static void lockMarksApply(const UInt32 *li, UInt32 parts) {
  UInt32 n = 0, done = 0;
  bool ok = true;
  boolean_t ints = ml_set_interrupts_enabled(false);
  for (UInt32 k = 0; k < XHW_LM_PLACES && ok; k++) {
    sLockMarkLi[k] = li[k];
    for (UInt32 i = 0; i < sLockMarkCount[k] && ok; i++) {
      ok = lockMarkWrite(kXenonLockMarkStubs + 64 * k + 4 * i, sLockMarkWords[k][i]);
    }
    for (UInt32 i = 0; i < XHW_LM_B_WORDS && ok; i++) {   // d24: B's stub, unreached until its branch
      ok = lockMarkWrite(kXenonLockMarkStubsB + 16 * k + 4 * i, sLockMarkB[k][i]);
    }
  }
  for (UInt32 k = 0; k <= XHW_LM_PLACES && ok; k++) {    // d24: A's stubs (four places, then the group lock)
    for (UInt32 i = 0; i < XHW_LM_A_WORDS && ok; i++) {
      ok = lockMarkWrite(kXenonLockMarkStubsA + 32 * k + 4 * i, sLockMarkA[k][i]);
    }
  }
  if (!ok) {
    ml_set_interrupts_enabled(ints);
    snprintf(sLockMarksText, sizeof(sLockMarksText), "not applied: a stub word did not read back (no branch written)");
    return;
  }
  sLockMarksIn = true;
  sLockMarkParts = parts;
  n = snprintf(sLockMarksText, sizeof(sLockMarksText), "places");
  for (UInt32 k = 0; k < XHW_LM_PLACES; k++) {
    UInt32 good = lockMarksSetPlace(k, parts);
    done += (good == XHW_LM_VARS + 2) ? 1 : 0;
    n += snprintf(sLockMarksText + n, sizeof(sLockMarksText) - n, " %u%s", (unsigned) xhw_lm_places[k].place,
                  (good == XHW_LM_VARS + 2) ? "" : " (not all)");
  }
  if (lockMarksSetGroup(parts) != 1 && n < sizeof(sLockMarksText)) {
    n += snprintf(sLockMarksText + n, sizeof(sLockMarksText) - n, " G (not set)");
  }
  ml_set_interrupts_enabled(ints);
  if (n < sizeof(sLockMarksText) && parts == XHW_LM_P_ALL) {
    snprintf(sLockMarksText + n, sizeof(sLockMarksText) - n,
             " (%u of %u marked; stubs 0x%08x to 0x%08x; stage 1 take, 2 tlbsync, 3 ptesync; 2 stores more per take)",
             (unsigned) done, (unsigned) XHW_LM_PLACES, (unsigned) kXenonLockMarkStubs,
             (unsigned) (kXenonLockMarkStubs + 64 * XHW_LM_PLACES));
  } else if (n < sizeof(sLockMarksText)) {
    snprintf(sLockMarksText + n, sizeof(sLockMarksText) - n,
             " (%u of %u set to parts %u; stubs 0x%08x to 0x%08x; 1 take, 2 sync stub, 4 store before tlbsync, 8 before ptesync, 16 waiters low, 32 ptesync after the take)",
             (unsigned) done, (unsigned) XHW_LM_PLACES, (unsigned) parts, (unsigned) kXenonLockMarkStubs,
             (unsigned) (kXenonLockMarkStubsB + 16 * XHW_LM_PLACES));
  }
}

// d23: a new parts value while Tiger runs on PIR 0 alone (no other PIR released and not parked); interrupts off
// around the writes; every word read back. Returns NULL, or why not (then the words are as before, or a place
// is left in a state that is one of the values' and the text says which).
static const char *lockMarksSet(UInt32 parts) {
  if (!sLockMarksIn) {
    return "refused: the marks are not in (see XenonHangWatchLockMarksPatch)";
  }
  if (parts > XHW_LM_P_MAX) {
    return "refused: the value is not 0 to 63";
  }
  for (UInt32 p = 1; p < XHW_MAX_CPUS; p++) {
    if (XenonSMPPIRInTiger(p)) {
      return "refused: a second processor runs Tiger";
    }
  }
  boolean_t ints = ml_set_interrupts_enabled(false);
  UInt32 good = 0;
  for (UInt32 k = 0; k < XHW_LM_PLACES; k++) {
    good += lockMarksSetPlace(k, parts);
  }
  good += lockMarksSetGroup(parts);
  ml_set_interrupts_enabled(ints);
  sLockMarkParts = parts;
  if (good != XHW_LM_PLACES * (XHW_LM_VARS + 2) + 1) {
    return "FAILED: a word did not read back (see the words)";
  }
  sLockMarkSets++;
  return "set";
}

void XenonPE::setupLockOwner(void) {
  sLockOwnerText[0] = 0;
  sLockMarksText[0] = 0;
  bool marks = (getProperty("XenonHangWatchLockMarks") == kOSBooleanTrue);   // d22
  OSNumber *partsKey = OSDynamicCast(OSNumber, getProperty("XenonHangWatchLockMarksParts"));   // d23
  UInt32 parts = (partsKey != NULL) ? partsKey->unsigned32BitValue() : XHW_LM_P_ALL;
  sLockMarkBoot = parts;
  if (getProperty("XenonHangWatchLockOwner") != kOSBooleanTrue) {
    if (marks) {
      snprintf(sLockMarksText, sizeof(sLockMarksText), "not applied: XenonHangWatchLockOwner is off");
      XESYSLOG("Hang watch lock marks: %s", sLockMarksText);
    }
    return;
  }
  for (UInt32 p = 1; p < XHW_MAX_CPUS; p++) {
    if (XenonSMPPIRInTiger(p)) {
      snprintf(sLockOwnerText, sizeof(sLockOwnerText), "not patched: PIR %u runs Tiger", (unsigned) p);
      XESYSLOG("Hang watch lock owner %s", sLockOwnerText);
      if (marks) {
        snprintf(sLockMarksText, sizeof(sLockMarksText), "not applied: PIR %u runs Tiger", (unsigned) p);
      }
      return;
    }
  }
  // d22: every place's address first, then the marks' checks before any word is written.
  UInt32 site[kXenonLockSiteCount], li[XHW_LM_PLACES];
  for (UInt32 i = 0; i < kXenonLockSiteCount; i++) {
    UInt32 f = resolveKernelSymbolExact(kXenonLockSites[i].function);
    site[i] = (f != 0) ? f + kXenonLockSites[i].offset : 0;
  }
  if (marks && parts > XHW_LM_P_MAX) {
    snprintf(sLockMarksText, sizeof(sLockMarksText), "not applied: XenonHangWatchLockMarksParts %u is not 0 to 63",
             (unsigned) parts);
    marks = false;
  }
  if (marks) {
    char why[160];
    const char *w = lockMarksCheck(site, li, why, sizeof(why));
    if (w != NULL) {
      snprintf(sLockMarksText, sizeof(sLockMarksText), "not applied: %s", w);
      marks = false;
    }
  }
  UInt32 done = 0, n = 0;
  char skipped[kXenonLockSiteCount * 12 + 1];
  UInt32 sn = 0;
  skipped[0] = 0;
  for (UInt32 i = 0; i < kXenonLockSiteCount; i++) {
    UInt32 a = site[i];
    UInt32 rd = 0, pa = (a != 0) ? (UInt32) pmap_extract(kernel_pmap, (vm_map_offset_t) a) : 0;
    if (a == 0 || pa == 0 || !lockSiteMatches((volatile const UInt32 *) a, &rd)) {
      sn += snprintf(skipped + sn, sizeof(skipped) - sn, " 0x%x", (unsigned) a);
      continue;
    }
    UInt32 word = 0x7C1042A6 | (rd << 21);               // mfsprg rD,0 (mfspr rD,272), as handlePF's own
    boolean_t ints = ml_set_interrupts_enabled(false);
    ml_phys_write(pa, word);
    __asm__ volatile ("dcbst 0,%0; sync" : : "r" (a) : "memory");
    invalidate_icache((vm_offset_t) a, sizeof(UInt32), 0);
    ml_set_interrupts_enabled(ints);
    if (ml_phys_read(pa) != word || *(volatile const UInt32 *) a != word) {
      sn += snprintf(skipped + sn, sizeof(skipped) - sn, " 0x%x!", (unsigned) a);
      continue;
    }
    done++;
    n += snprintf(sLockOwnerText + n, sizeof(sLockOwnerText) - n, "%s0x%x r%u", done > 1 ? " " : "",
                  (unsigned) a, (unsigned) rd);
  }
  if (n < sizeof(sLockOwnerText)) {
    snprintf(sLockOwnerText + n, sizeof(sLockOwnerText) - n, "%s(%u of %u patched;%s)",
             done != 0 ? " " : "", (unsigned) done, (unsigned) kXenonLockSiteCount,
             sn != 0 ? skipped : " none left");
  }
  XESYSLOG("Hang watch lock owner: %s", sLockOwnerText);
  if (marks) {
    lockMarksApply(li, parts);
  }
  if (sLockMarksText[0] != 0) {
    XESYSLOG("Hang watch lock marks: %s", sLockMarksText);
  }
}

//
// Called from start(), after setupPanicAndHeap().
//
void XenonPE::setupHangWatch(void) {
  _hangWatch = (getProperty("XenonHangWatch") == kOSBooleanTrue);
  _hangWatchSinks = (getProperty("XenonHangWatchSinks") == kOSBooleanTrue);
  _hangRecordMap = NULL;
  setProperty("XenonHangWatchEnabled", _hangWatch);
  if (!_hangWatch) {
    return;
  }

  UInt32 interruptFunc = resolveKernelSymbolExact("_interrupt");
  sHangHookAddr = resolveKernelSymbolExact("_perfIntHook");
  if (sHangHookAddr == 0 || (sHangHookAddr & 3) || interruptFunc == 0) {
    XESYSLOG("Hang watch not installed: perfIntHook or interrupt not found");
    return;
  }
  if (!codeLoadsWordFrom(interruptFunc, sHangHookAddr)) {
    XESYSLOG("Hang watch not installed: interrupt() does not load perfIntHook");
    return;
  }
  volatile UInt32 *hook = reinterpret_cast<volatile UInt32*>(sHangHookAddr);
  if (*hook != 0) {
    XESYSLOG("Hang watch not installed: perfIntHook in use (0x%08lx)", (unsigned long) *hook);
    return;
  }

  // The record goes to unused RAM only if no DRAM bank of Tiger's reaches into it.
  bool unusedRAMFree = true;
  const boot_args *args = (const boot_args *)PE_state.bootArgs;
  for (UInt32 i = 0; args != NULL && i < kMaxDRAMBanks; i++) {
    UInt32 base = args->PhysicalDRAM[i].base;
    UInt32 size = args->PhysicalDRAM[i].size;
    if (size != 0 && base < kXenonUnusedRAMHigh && base + size > kXenonUnusedRAMLow) {
      unusedRAMFree = false;
    }
  }
  if (args != NULL && unusedRAMFree) {
    IODeviceMemory *record = IODeviceMemory::withRange(kXenonHangRecordBase, kXenonHangRecordSize);
    if (record != NULL) {
      _hangRecordMap = record->map(kIOMapInhibitCache);
      record->release();
    }
  }
  if (_isoFont == NULL) {
    _isoFont = (const UInt8 *)resolveKernelSymbolExact("_iso_font");
  }

  xhw.shift      = 26;      // 2^26 ticks: 1.35 s at 49.875 MHz
  xhw.cpu_limit  = 2;       // a processor without a decrementer for 2 periods (2.7 s at most)
  xhw.beat_limit = 8;       // the user heartbeat unchanged for 8 periods (about 11 s)
  xhw.refire     = 8;       // records about 11 s apart
  xhw.max_fires  = 4;
  xhw.emit       = xenonHangWatchEmit;

  // d15: what each check reads, and where (docs/platform-log.md, "the watch d15").
  xhw.perproc_table   = (gXenonPerProcTable != 0) ? gXenonPerProcTable : resolveKernelSymbolExact("_PerProcTable");
  xhw.panicstr_p      = reinterpret_cast<volatile unsigned int *>(resolveKernelSymbolExact("_panicstr"));
  xhw.debugger_cpu_p  = reinterpret_cast<volatile unsigned int *>(resolveKernelSymbolExact("_debugger_cpu"));
  xhw.debugger_sync_p = reinterpret_cast<volatile unsigned int *>(resolveKernelSymbolExact("_debugger_sync"));
  xhw.self_addr       = reinterpret_cast<unsigned int>(&xenon_hw_hook);
  xhw.panic_text      = gXenonPanicTextBuffer;
  for (UInt32 i = 0; i < XHW_MAX_CPUS; i++) {
    xhw.pir_of[i] = XHW_MAX_CPUS;     // unknown until the processor's first decrementer (xenon_hw_hook)
  }
  sHangCpuSignal = reinterpret_cast<XenonCpuSignalFunc>(resolveKernelSymbolExact("_cpu_signal"));
  xhw.probe_on   = (getProperty("XenonHangWatchProbe") == kOSBooleanTrue && sHangCpuSignal != NULL) ? 1 : 0;
  xhw.probe      = xenonHangWatchProbe;
  xhw.alive      = xenonHangWatchAlive;
  xhw_marks_on   = 1;
  // d19: the observer's thread, if setupSMP installed its dispatch; its rows are kept from the copy.
  sObsPIR        = gXenonSMPObserverPIR;
  // d28: the stamp row (xenon_hw.h), XenonHangWatchStamps 1 Tiger's threads, 2 the observer, 3 both;
  // absent or 0: no row, as d27. It is the keep span's top row, so the copy leaves it alone too.
  OSNumber *stampsKey = OSDynamicCast(OSNumber, getProperty("XenonHangWatchStamps"));
  xhw.stamp_parts = 0;
  sStampsBad      = false;
  if (stampsKey != NULL) {
    if (stampsKey->unsigned32BitValue() <= XHW_STAMP_ALL) {
      xhw.stamp_parts = stampsKey->unsigned32BitValue();
    } else {
      sStampsBad = true;
    }
  }
  xhw_keep_extra = ((sObsPIR != 0) ? XHW_OBS_ROWS : 0) + ((xhw.stamp_parts != 0) ? 1 : 0);
  sObsWhy        = (sObsPIR != 0) ? "not armed" : "off";
  // d20: the named words now, at boot: the symbol table is freed after the linker's jettison, and an
  // arm after that read freed memory (T6's O1, 2026-12-10).
  sObsWordVA[0] = XHW_TLBIE_LOCK;
  for (UInt32 k = 0; k < sizeof(kXenonObsWordNames) / sizeof(kXenonObsWordNames[0]) && 1 + k < XHW_OBS_WORDS; k++) {
    sObsWordVA[1 + k] = (sObsPIR != 0) ? resolveKernelSymbolExact(kXenonObsWordNames[k]) : 0;
  }
  setupLockOwner();
  sLtOn = (getProperty("XenonHangWatchLockTestOn") == kOSBooleanTrue);   // d21: test (C)
  sLtWhy = sLtOn ? (sObsPIR != 0 ? "none started" : "no dispatch in the release loop (XenonHangWatchObserver)") : "off";
  setProperty("XenonHangWatchProbeEnabled", xhw.probe_on != 0);
  sHangPE        = this;
  __asm__ volatile ("sync" ::: "memory");
  xhw.enabled    = 1;
  __asm__ volatile ("sync" ::: "memory");
  *hook = reinterpret_cast<UInt32>(&xenon_hw_hook);
  __asm__ volatile ("sync; isync" ::: "memory");
  sHangInstalled = true;
  XESYSLOG("Hang watch installed on perfIntHook at 0x%08lx: record %s at 0x%X, font %p, sinks %s",
           (unsigned long) sHangHookAddr, _hangRecordMap != NULL ? "mapped" : "not mapped",
           kXenonHangRecordBase, _isoFont, _hangWatchSinks ? "on" : "off");
  XESYSLOG("Hang watch d24 (status row at every check, kept from the screen copy; live row: cells, PC every %u decrementers; observer PIR %u; lock test %s; d28 stamps %u%s): hook 0x%08lx, PerProcTable 0x%08lx, panicstr %p, debugger_cpu %p, "
           "debugger_sync %p, probe %s (cpu_signal %p)", (unsigned) XHW_LIVE_PC_EVERY, (unsigned) sObsPIR, sLtOn ? "on" : "off",
           (unsigned) xhw.stamp_parts, sStampsBad ? ", the key not 0 to 3" : "",
           (unsigned long) xhw.self_addr, (unsigned long) xhw.perproc_table, xhw.panicstr_p,
           xhw.debugger_cpu_p, xhw.debugger_sync_p, xhw.probe_on ? "on" : "off", sHangCpuSignal);
}

//
// The record: RAM, then the screen and the sinks unless test. Runs at interrupt time when not a test:
// no lock, no allocation, no log.
//
void XenonPE::hangWatchEmit(const char *text, UInt32 length, bool test) {
  if (_hangRecordMap != NULL) {
    volatile XenonHangRecord *record = (volatile XenonHangRecord *)_hangRecordMap->getVirtualAddress();
    UInt32 tbu, tbl, n = length < sizeof(record->text) - 1 ? length : sizeof(record->text) - 1;
    __asm__ volatile ("mftbu %0" : "=r" (tbu));
    __asm__ volatile ("mftb %0" : "=r" (tbl));
    record->magic = 0;
    __asm__ volatile ("sync");
    for (UInt32 i = 0; i < n; i++) {
      record->text[i] = text[i];
    }
    record->text[n] = 0;
    record->version = 1;
    record->sequence = xhw.fires;
    record->textLength = n;
    record->timebaseHigh = tbu;
    record->timebaseLow = tbl;
    __asm__ volatile ("sync");
    record->magic = kXenonHangMagic;
    __asm__ volatile ("sync");
  }
  if (test) {
    return;
  }
  const char *screen = text;
  if (xhw.last_mask != 0 && !sHangFirstKept) {
    appendText(sHangFirstText, 0, sizeof(sHangFirstText), text, 0);
    sHangFirstKept = true;
  } else if (sHangFirstKept) {
    UInt32 n = appendText(sHangScreenText, 0, sizeof(sHangScreenText), "Kept: the first record with stopped processors.\n", 0);
    n = appendText(sHangScreenText, n, sizeof(sHangScreenText), sHangFirstText, 0);
    n = appendText(sHangScreenText, n, sizeof(sHangScreenText), "Now: ", 0);
    // The record's first lines: its number, the stopped processors and the heartbeat, the kernel's
    // words, and the panic text's first line if there is one.
    UInt32 lines = 2 + (xhw.snap_ok ? 1 : 0) +
                   ((xhw.snap_ok && xhw.panic_text != NULL && xhw.panic_text[0] != 0) ? 1 : 0);
    appendText(sHangScreenText, n, sizeof(sHangScreenText), text, lines);
    screen = sHangScreenText;
  }
  drawPanicScreen("XenonPE hang watch: Mac OS X stopped (no panic). Please photograph this screen.", screen);
  if (_hangWatchSinks) {
    callPanicSinks(text, length, kXenonPanicSinkFlagTest);
  }
}

//
// d16: from the first check on, each check's status on the screen's last row, the text's cells only
// (drawPanicLastRowCells; d17: the screen copy then leaves the row alone). Interrupt time.
//
void XenonPE::hangWatchAlive(const char *text, UInt32 length) {
  (void) length;
  (void) drawPanicLastRowCells(text, &sHangAliveDrawn);
}

//
// The counters, published when the registry entry is read (serializeProperties).
//
void XenonPE::publishHangWatch(void) {
  if (!_hangWatch) {
    return;
  }
  setProperty("XenonHangWatchInstalled", sHangInstalled);
  if (sLockOwnerText[0] != 0) {
    setProperty("XenonHangWatchLockOwnerPatch", sLockOwnerText);   // d20
  }
  if (sLockMarksText[0] != 0) {
    setProperty("XenonHangWatchLockMarksPatch", sLockMarksText);   // d22
  }
  if (sLockMarksIn) {
    lockMarksPartsText();
    setProperty("XenonHangWatchLockMarksState", sLockMarkPartsText);   // d23: the words as read now
  }
  if (!sHangInstalled) {
    return;
  }
  setProperty("XenonHangWatchChecks", xhw.checks, 32);
  setProperty("XenonHangWatchFires", xhw.fires, 32);
  setProperty("XenonHangWatchLastMask", xhw.last_mask, 32);
  setProperty("XenonHangWatchBeats", xhw.beats, 32);
  setProperty("XenonHangWatchAliveTicks", xhw.alive_ticks, 32);   // d16: the last status row's draw, time base ticks
  setProperty("XenonHangWatchAliveMax", xhw.alive_max, 32);       // d16: the longest so far
  char ticks[6 * 12 + 1];
  UInt32 n = 0;
  for (UInt32 i = 0; i < XHW_MAX_CPUS; i++) {
    n += snprintf(ticks + n, sizeof(ticks) - n, "%s%u", i ? " " : "", xhw_cpus[i].ticks);
    if (n >= sizeof(ticks)) {
      break;
    }
  }
  setProperty("XenonHangWatchTicks", ticks);
  // d18: the live row's drawing, time base ticks per PIR "in all/longest", and the copy cell's.
  char live[6 * 24 + 1];
  n = 0;
  for (UInt32 i = 0; i < XHW_MAX_CPUS; i++) {
    n += snprintf(live + n, sizeof(live) - n, "%s%u/%u", i ? " " : "", xhw_marks[i].live_ticks, xhw_marks[i].live_max);
    if (n >= sizeof(live)) {
      break;
    }
  }
  setProperty("XenonHangWatchLive", live);
  // d28: the stamp row: the key's value, and the observer's stamps drawn and its latest.
  if (xhw.stamp_parts != 0 || sStampsBad) {
    char stamps[128];
    UInt32 sn = 0, sl = 0;
    if (sObsArmed && (xhw.stamp_parts & XHW_STAMP_OBS) != 0) {
      sn = ml_phys_read(XHW_OBS_BLOCK + __builtin_offsetof(struct xhw_obs, stamps));
      sl = ml_phys_read(XHW_OBS_BLOCK + __builtin_offsetof(struct xhw_obs, stamp));
    }
    if (sStampsBad) {
      snprintf(stamps, sizeof(stamps), "off: the key is not 0 to 3");
    } else {
      snprintf(stamps, sizeof(stamps), "%u: Tiger's threads %s, the observer %s; observer stamps %u, last %08x",
               (unsigned) xhw.stamp_parts, xhw.stamp_glyph != 0 ? "drawing" : ((xhw.stamp_parts & XHW_STAMP_TIGER) ? "not yet" : "off"),
               (xhw.stamp_parts & XHW_STAMP_OBS) ? (sObsArmed ? "armed" : "not armed") : "off", (unsigned) sn, (unsigned) sl);
    }
    setProperty("XenonHangWatchStamps", stamps);
  }
  char copy[24];
  snprintf(copy, sizeof(copy), "%u/%u", xhw.copy_ticks, xhw.copy_max);
  setProperty("XenonHangWatchLiveCopy", copy);

  // d19: the RAM record's text (the latest fire, or a test), with its sequence (the fire count then).
  if (_hangRecordMap != NULL) {
    volatile XenonHangRecord *record = (volatile XenonHangRecord *)_hangRecordMap->getVirtualAddress();
    if (record->magic == kXenonHangMagic && record->textLength < sizeof(record->text)) {
      static char recordText[sizeof(record->text)];
      UInt32 n = record->textLength;
      for (UInt32 i = 0; i < n; i++) {
        recordText[i] = record->text[i];
      }
      recordText[n] = 0;
      setProperty("XenonHangWatchRecord", recordText);
      setProperty("XenonHangWatchRecordSeq", record->sequence, 32);
    }
  }

  // d19: the observer, read back from its block with the same real-mode reads it uses.
  if (sObsPIR != 0) {
    char obs[160];
    if (sObsArmed) {
      UInt32 b = XHW_OBS_BLOCK;
      snprintf(obs, sizeof(obs), "pir %u armed (%u again): passes %u tb 0x%08x rate %u rate0 %u frozen %u full %u code %u bytes",
               (unsigned) sObsPIR, (unsigned) sObsRearms,
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, passes)),
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, tb)),
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, rate)),
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, rate0)),
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, frozen)),
               ml_phys_read(b + __builtin_offsetof(struct xhw_obs, full)), (unsigned) sObsCodeBytes);
    } else {
      snprintf(obs, sizeof(obs), "pir %u: %s", (unsigned) sObsPIR, sObsWhy);
    }
    setProperty("XenonHangWatchObserver", obs);
    if (sObsArmed) {
      char words[XHW_OBS_WORDS * 24 + XHW_OBS_CPUS * 64];
      UInt32 n = 0;
      for (UInt32 k = 0; k < sObs.nwords && n < sizeof(words); k++) {
        n += snprintf(words + n, sizeof(words) - n, "%s%c 0x%08lx>0x%08lx", k ? " " : "", k ? (char) ('0' + k) : 'L',
                      (unsigned long) sObsWordVA[k], (unsigned long) sObs.word[k]);
      }
      for (UInt32 i = 0; i < sObs.ncpu && n < sizeof(words); i++) {
        n += snprintf(words + n, sizeof(words) - n, " | cpu %u pir@0x%08lx d@0x%08lx ppe@0x%08lx", (unsigned) i,
                      (unsigned long) sObs.pirw[i], (unsigned long) sObs.dec[i], (unsigned long) sObs.ppe[i]);
      }
      setProperty("XenonHangWatchObserverWords", words);
      // d20: what the observer itself last saw (its block): the phase, the lock word and its holder, and
      // per slot the PIR and the decrementer count. O1 and O3 read this through ioreg.
      UInt32 b = XHW_OBS_BLOCK, vo = __builtin_offsetof(struct xhw_obs, v);
      char seen[200];
      UInt32 m = snprintf(seen, sizeof(seen), "passes %u phase %c L 0x%08x h %c%c %c %c",
                          ml_phys_read(b + __builtin_offsetof(struct xhw_obs, passes)),
                          (char) ml_phys_read(b + __builtin_offsetof(struct xhw_obs, phase)),
                          ml_phys_read(b + vo + 4 * (XHW_OBS_V_VAL + 0)),
                          (char) ml_phys_read(b + vo + 4 * XHW_OBS_V_HOLD),
                          (char) ml_phys_read(b + vo + 4 * XHW_OBS_V_HOLDK),
                          (char) ml_phys_read(b + vo + 4 * XHW_OBS_V_HOLDP),     // d22
                          (char) ml_phys_read(b + vo + 4 * XHW_OBS_V_HOLDS));
      for (UInt32 i = 0; i < XHW_OBS_CPUS && m < sizeof(seen); i++) {
        UInt32 f = XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * i;
        m += snprintf(seen + m, sizeof(seen) - m, " | %u: pir %c d %u s 0x%08x k %u", (unsigned) i,
                      (char) ml_phys_read(b + vo + 4 * (XHW_OBS_V_PIRC + i)),
                      ml_phys_read(b + vo + 4 * (XHW_OBS_V_VAL + f)),
                      ml_phys_read(b + vo + 4 * (XHW_OBS_V_VAL + f + 2)),
                      ml_phys_read(b + vo + 4 * (XHW_OBS_V_VAL + f + 3)));
      }
      setProperty("XenonHangWatchObserverSeen", seen);
    }
  }

  // d21: test (C), read back from its block with real-mode reads. When every thread is done (each has set
  // its mailbox to 0 and gone back to the waiting loop), Tiger may start those PIRs again.
  if (sLtOn) {
    static char lt[640];
    if (sLtRuns != 0) {
      static struct xhw_lt copy;
      unsigned int mailbox[XHW_MAX_CPUS];
      for (UInt32 w = 0; w < sizeof(copy) / 4; w++) {
        ((UInt32 *) &copy)[w] = ml_phys_read(XHW_LT_BLOCK + w * 4);
      }
      for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
        mailbox[p] = ml_phys_read(kXenonObsMailbox + p * 4);
      }
      UInt32 n = xhw_lt_format(lt, sizeof(lt), &copy, mailbox);
      bool back = true;
      UInt32 threads = 0;
      for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
        if (((copy.mask >> p) & 1) != 0) {
          threads++;
          back = back && (mailbox[p] == 0);
        }
      }
      if (gXenonSMPTestMask != 0 && xhw_lt_done(&copy) == threads && back) {
        gXenonSMPTestMask = 0;
      }
      snprintf(lt + n, sizeof(lt) - n, " | %s", sLtWhy);
    } else {
      snprintf(lt, sizeof(lt), "%s", sLtWhy);
    }
    setProperty("XenonHangWatchLockTestState", lt);
  }
}

//
// d19: arms the observer (XenonHangWatchObserve, from user space: xhwbeat observe). Thread context. Armed
// again, it first sends the running observer back to the waiting loop and waits for its mailbox to be 0.
// Builds the block, translating every word's address once with pmap_extract, writes it and the code to
// the unused RAM in real mode (ml_phys_write, the observer's own kind of access), and last sets the
// observer PIR's mailbox to 2: the waiting thread leaves the release loop for xhw_obs_main's copy.
// Returns NULL when armed, else why not; nothing is released then.
//
const char *XenonPE::hangWatchObserverArm(void) {
  PE_Video video;
  unsigned int y0, y1;

  if (sObsPIR == 0 || gXenonSMPObserverPIR != sObsPIR) {
    return "no observer thread (XenonHangWatchObserver, and the release loop with its dispatch)";
  }
  if (sObsArmed) {
    // Armed again (for example once more processors run): the observer goes back to the waiting loop
    // first (it clears its mailbox at its next pass, within about 0.2 s), then it is armed anew.
    UInt32 t0, now;
    ml_phys_write(XHW_OBS_BLOCK + __builtin_offsetof(struct xhw_obs, stop), 1);
    __asm__ volatile ("sync" ::: "memory");
    __asm__ volatile ("mftb %0" : "=r" (t0));
    do {
      __asm__ volatile ("mftb %0" : "=r" (now));
    } while (ml_phys_read(kXenonObsMailbox + sObsPIR * 4) != 0 && (now - t0) < 100000000U);   // 2 s
    if (ml_phys_read(kXenonObsMailbox + sObsPIR * 4) != 0) {
      return "armed, and the observer did not go back to the waiting loop within 2 s";
    }
    sObsArmed = false;
    sObsRearms++;
  }
  if (gXenonSMPTestMask != 0) {
    return "the lock test runs (it uses the code area)";   // d21
  }
  if (xhw.live_glyph == 0) {
    return "the live row is not drawn yet";
  }
  if (XenonSMPPIRInTiger(sObsPIR) || ml_phys_read(kXenonObsMailbox + sObsPIR * 4) != 0) {
    return "the observer's PIR runs Tiger or its mailbox is not 0";
  }
  if (_isoFont == NULL || _gpuPhysAddr == 0 || _gpuPhysAddr >= kXenonObsPhysLimit ||
      _gpuPhysAddr + kXenosFramebufferLength > kXenonObsPhysLimit) {
    return "no font or no scanout below 512 MiB";
  }
  getConsoleInfo(&video);
  UInt32 width = video.v_width, height = video.v_height;
  if (width < 64 || height < 64 || width > 4096 || height > 4096 || !xhw_row_span(height, 16, &y0, &y1) ||
      y0 < 16 + 16 * (1 + XHW_OBS_ROWS)) {
    return "no screen geometry";
  }
  if (sizeof(struct xhw_obs) > 0x2000) {
    return "the block is larger than 8 KiB";
  }
  UInt32 codeStart = (UInt32) &xhw_obs_main, codeEnd = (UInt32) &xhw_obs_end;
  if (codeEnd <= codeStart || codeEnd - codeStart > kXenonObsCodeMax || (codeStart & 3) != 0) {
    return "xhw_obs_main's code is not where expected";
  }

  for (UInt32 w = 0; w < sizeof(sObs) / 4; w++) {   // no bzero: no new import
    ((UInt32 *) &sObs)[w] = 0;
  }
  sObs.magic        = XHW_OBS_MAGIC;
  sObs.version      = 20;
  sObs.pir          = sObsPIR;
  sObs.fb           = (unsigned long) _gpuPhysAddr;
  sObs.width        = width;
  sObs.columns      = (width - 32) / 8;
  if (sObs.columns > XHW_OBS_COLS) {
    sObs.columns = XHW_OBS_COLS;
  }
  xhw_obs_rows(y0, 16, sObs.y);   // d20: the rows above the live row (xhw_live_top, as XenonPE_Panic.cpp)
  // Every pixel the observer may write lies inside the scanout.
  for (UInt32 r = 0; r < XHW_OBS_ROWS; r++) {
    for (UInt32 y = sObs.y[r]; y < sObs.y[r] + 16; y++) {
      for (UInt32 x = 16; x < 16 + sObs.columns * 8; x++) {
        if (xhw_obs_tiled(x, y, width) >= kXenosFramebufferLength / 4) {
          return "a row's pixel lies outside the scanout";
        }
      }
    }
  }
  sObs.c_fg[XHW_OBS_C_LABEL] = OSSwapHostToLittleInt32(XHW_LIVE_TEXT);
  sObs.c_fg[XHW_OBS_C_TEXT]  = OSSwapHostToLittleInt32(XHW_LIVE_FG);
  sObs.c_fg[XHW_OBS_C_NEW]   = OSSwapHostToLittleInt32(0xFF40E040U);
  sObs.c_fg[XHW_OBS_C_ALARM] = OSSwapHostToLittleInt32(0xFFFF4040U);
  sObs.c_back       = OSSwapHostToLittleInt32(XHW_LIVE_BACK);
  sObs.interval     = kXenonObsInterval;
  sObs.frozen_limit = kXenonObsFrozenLimit;
  sObs.refresh      = kXenonObsRefresh;
  sObs.font         = XHW_OBS_BLOCK + __builtin_offsetof(struct xhw_obs, fontcopy);
  sObs.mailbox      = kXenonObsMailbox + sObsPIR * 4;
  sObs.loop         = kXenonObsLoop;
  sObs.phys_limit   = kXenonObsPhysLimit;
  // d28: the observer's stamp in its own PIR's group of the stamp row (XHW_STAMP_OBS); 0: no stamp, as d27.
  if ((xhw.stamp_parts & XHW_STAMP_OBS) != 0) {
    sObs.stamp_iv  = kXenonObsStampInterval;
    sObs.stamp_y   = xhw_stamp_top(y0, 16);
    sObs.stamp_col = sObsPIR * XHW_LIVE_COLS + XHW_STAMP_COL;
    if (sObs.stamp_col + XHW_STAMP_LEN > sObs.columns) {
      return "the observer's stamp lies outside the row";
    }
    for (UInt32 y = sObs.stamp_y; y < sObs.stamp_y + 16; y++) {
      for (UInt32 x = 16 + sObs.stamp_col * 8; x < 16 + (sObs.stamp_col + XHW_STAMP_LEN) * 8; x++) {
        if (xhw_obs_tiled(x, y, width) >= kXenosFramebufferLength / 4) {
          return "the stamp row's pixel lies outside the scanout";
        }
      }
    }
  }
  for (UInt32 i = 0; i < sizeof(sObs.fontcopy); i++) {   // the first 128 glyphs
    sObs.fontcopy[i] = _isoFont[i];
  }
  for (UInt32 r = 0; r < XHW_OBS_ROWS; r++) {
    for (UInt32 c = 0; c < XHW_OBS_COLS; c++) {
      sObs.shadow[r][c] = ' ';   // the first status row blanked these rows (keep span)
    }
  }

  // The words: the lock word at 0x5180 (physical), then the named kernel words, resolved at boot (d20:
  // no symbol walk here).
  sObs.word[0] = XHW_TLBIE_LOCK;
  sObs.nwords = XHW_OBS_WORDS;
  for (UInt32 k = 1; k < XHW_OBS_WORDS; k++) {
    sObs.word[k] = obsPhys(sObsWordVA[k]);   // 0: shown as 0, never read
  }

  // d20: logical processors 0 to 2, whether they run yet or not: the observer reads each one's PIR
  // (xhw.pir_of, set at its first decrementer) and its per_proc (PerProcTable, set when Tiger registers
  // it) at every pass, so processors started after the arm are shown too. Every address here is fixed.
  for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
    sObs.idlep[p] = obsPhys((UInt32) &xhw_marks[p].idle_count);
  }
  for (UInt32 i = 0; i < XHW_OBS_CPUS; i++) {
    sObs.pirw[i] = obsPhys((UInt32) &xhw.pir_of[i]);
    sObs.dec[i]  = obsPhys((UInt32) &xhw_cpus[i].ticks);
    sObs.ppe[i]  = (xhw.perproc_table != 0) ? obsPhys(xhw.perproc_table + i * 16) : 0;
    for (UInt32 j = 0; j < XHW_SAMPLES; j++) {
      sObs.samp[i][j] = obsPhys((UInt32) &xhw_cpus[i].s[j].srr0);
    }
    if (sObs.pirw[i] == 0 || sObs.dec[i] == 0) {
      return "a processor's words have no physical address";
    }
  }
  sObs.ncpu = XHW_OBS_CPUS;

  xhw_obs_layout(&sObs);

  // The block, then the code, then the mailbox: real-mode writes, as the observer reads them.
  const UInt32 *words = (const UInt32 *) &sObs;
  for (UInt32 w = 0; w < sizeof(sObs) / 4; w++) {
    ml_phys_write(XHW_OBS_BLOCK + w * 4, words[w]);
  }
  unsigned int stub[XHW_OBS_STUB_WORDS];
  xhw_obs_stub(stub, XHW_OBS_BLOCK, XHW_OBS_STACK_TOP);
  for (UInt32 w = 0; w < XHW_OBS_STUB_WORDS; w++) {
    ml_phys_write(XHW_OBS_CODE + w * 4, stub[w]);
  }
  sObsCodeBytes = codeEnd - codeStart;
  for (UInt32 w = 0; w < sObsCodeBytes / 4; w++) {
    ml_phys_write(XHW_OBS_CODE + (XHW_OBS_STUB_WORDS + w) * 4, ((const volatile UInt32 *) codeStart)[w]);
  }
  invalidate_icache(XHW_OBS_CODE, XHW_OBS_STUB_WORDS * 4 + sObsCodeBytes, 1);
  __asm__ volatile ("sync" ::: "memory");
  if (ml_phys_read(XHW_OBS_BLOCK) != XHW_OBS_MAGIC || ml_phys_read(XHW_OBS_CODE) != stub[0]) {
    return "the block or the code did not read back";
  }
  ml_phys_write(kXenonObsMailbox + sObsPIR * 4, XHW_OBS_MAILBOX_GO);
  __asm__ volatile ("sync" ::: "memory");
  sObsArmed = true;
  sObsWhy = "armed";
  return NULL;
}

//
// d21: test (C), the lock test (XenonHangWatchLockTest, from user space: xhwbeat locktest VALUE; xenon_hw.h,
// xenon_hw_lt.h). Thread context. Runs Tiger's take of the TLB lock, word for word, on two or three of PIR
// 3, 4, 5 in real mode, on a lock word and a counter in unused RAM (XHW_LT_BLOCK, never 0x5180), while Tiger
// runs on one processor. The block, then the stub and the code at XHW_OBS_CODE (the observer's area: the
// observer must not be armed), then each test PIR's mailbox to 2: the waiting threads leave the release
// loop for the copy and come back when done. VALUE 0 asks a running test to stop. Returns NULL or why not.
//
const char *XenonPE::hangWatchLockTestArm(UInt32 value) {
  if (!sLtOn) {
    return "off (XenonHangWatchLockTestOn)";
  }
  if (value == 0) {
    if (gXenonSMPTestMask == 0) {
      return "no test runs";
    }
    ml_phys_write(XHW_LT_BLOCK + XHW_LT_O_STOP, 1);
    __asm__ volatile ("sync" ::: "memory");
    return NULL;
  }
  unsigned int mask = 0, flags = 0, log2n = 0;
  const char *why = xhw_lt_config(value, &mask, &flags, &log2n);
  if (why != NULL) {
    return why;
  }
  if (sObsPIR == 0 || gXenonSMPObserverPIR == 0) {
    return "no dispatch in the release loop (XenonHangWatchObserver)";
  }
  if (sObsArmed) {
    return "the observer is armed (it uses the code area)";
  }
  if (gXenonSMPTestMask != 0) {
    return "a test runs (read XenonHangWatchLockTestState until every thread is done and back)";
  }
  for (UInt32 p = 1; p < XHW_MAX_CPUS; p++) {
    if (XenonSMPPIRInTiger(p)) {
      return "Tiger runs on more than one processor";
    }
  }
  for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
    if (((mask >> p) & 1) != 0 && ml_phys_read(kXenonObsMailbox + p * 4) != 0) {
      return "a test thread's mailbox is not 0";
    }
  }
  UInt32 codeStart = (UInt32) &xhw_lt_main, codeEnd = (UInt32) &xhw_lt_end, kill = (UInt32) &xhw_lt_kill;
  UInt32 take = (UInt32) &xhw_lt_take;
  if (codeEnd <= codeStart || codeEnd - codeStart > kXenonObsCodeMax || (codeStart & 3) != 0 ||
      kill <= codeStart || kill >= codeEnd || *(const volatile UInt32 *) kill != XHW_LT_KILL_WORD ||
      take <= codeStart || take >= codeEnd || *(const volatile UInt32 *) take != XHW_LT_TAKE_WORD) {
    return "xhw_lt_main's code is not where expected";
  }

  for (UInt32 w = 0; w < sizeof(sLt) / 4; w++) {   // no bzero: no new import
    ((UInt32 *) &sLt)[w] = 0;
  }
  sLt.magic   = XHW_LT_MAGIC;
  sLt.version = 21;
  sLt.lock    = XHW_LT_BLOCK + XHW_LT_LOCK_LINE;
  sLt.counter = ((flags & XHW_LT_F_OWNLINE) != 0) ? XHW_LT_BLOCK + XHW_LT_COUNT_LINE : sLt.lock + 4;
  sLt.kill    = XHW_LT_BLOCK + XHW_LT_KILL_LINE;
  sLt.blocks  = 1U << (log2n - 16);
  sLt.loop    = kXenonObsLoop;
  sLt.mailbox = kXenonObsMailbox;
  sLt.mask    = mask;
  sLt.flags   = flags;
  sLt.log2n   = log2n;
  sLt.run     = ++sLtRuns;

  const UInt32 *words = (const UInt32 *) &sLt;
  for (UInt32 w = 0; w < sizeof(sLt) / 4; w++) {
    ml_phys_write(XHW_LT_BLOCK + w * 4, words[w]);
  }
  unsigned int stub[XHW_OBS_STUB_WORDS];
  xhw_obs_stub(stub, XHW_LT_BLOCK, XHW_OBS_STACK_TOP);   // r1 is set but not used
  for (UInt32 w = 0; w < XHW_OBS_STUB_WORDS; w++) {
    ml_phys_write(XHW_OBS_CODE + w * 4, stub[w]);
  }
  UInt32 bytes = codeEnd - codeStart, killWord = (kill - codeStart) / 4, takeWord = (take - codeStart) / 4;
  for (UInt32 w = 0; w < bytes / 4; w++) {
    UInt32 word = ((const volatile UInt32 *) codeStart)[w];
    if (w == killWord && (flags & XHW_LT_F_NOKILL) != 0) {
      word = XHW_LT_NOP;
    }
    if (w == takeWord && (flags & XHW_LT_F_BROKEN) != 0) {   // the control: a lock that does not hold
      word = XHW_LT_BROKEN_WORD;
    }
    ml_phys_write(XHW_OBS_CODE + (XHW_OBS_STUB_WORDS + w) * 4, word);
  }
  invalidate_icache(XHW_OBS_CODE, XHW_OBS_STUB_WORDS * 4 + bytes, 1);
  __asm__ volatile ("sync" ::: "memory");
  UInt32 killBack = ml_phys_read(XHW_OBS_CODE + (XHW_OBS_STUB_WORDS + killWord) * 4);
  UInt32 takeBack = ml_phys_read(XHW_OBS_CODE + (XHW_OBS_STUB_WORDS + takeWord) * 4);
  if (ml_phys_read(XHW_LT_BLOCK) != XHW_LT_MAGIC || ml_phys_read(XHW_OBS_CODE) != stub[0] ||
      killBack != (((flags & XHW_LT_F_NOKILL) != 0) ? XHW_LT_NOP : XHW_LT_KILL_WORD) ||
      takeBack != (((flags & XHW_LT_F_BROKEN) != 0) ? XHW_LT_BROKEN_WORD : XHW_LT_TAKE_WORD)) {
    return "the block or the code did not read back";
  }
  gXenonSMPTestMask = mask;   // XenonSMPReleaseThread refuses these PIRs until the test is done and back
  __asm__ volatile ("sync" ::: "memory");
  for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
    if (((mask >> p) & 1) != 0) {
      ml_phys_write(kXenonObsMailbox + p * 4, XHW_OBS_MAILBOX_GO);
    }
  }
  __asm__ volatile ("sync" ::: "memory");
  return NULL;
}

//
// Overrides IORegistryEntry::setProperties(): the user heartbeat and the test.
//
//
// Overrides IODTPlatformExpert::haltRestart (d14). Shutdown and restart reach it through
// PEHaltRestart with the other processors still running (halt_all_cpus does not stop them), so the
// hang watch is switched off first. Then the inherited code runs, unchanged; with the watch off
// (the default) this is the same call as before. No new import: the vtable already names it.
//
int XenonPE::haltRestart(unsigned int type) {
  xenon_hw_off();
  if (sObsArmed) {   // d19: the observer goes back to the waiting loop
    ml_phys_write(XHW_OBS_BLOCK + __builtin_offsetof(struct xhw_obs, stop), 1);
    __asm__ volatile ("sync" ::: "memory");
  }
  if (gXenonSMPTestMask != 0) {   // d21: the lock test's threads stop after their current 65536 takes
    ml_phys_write(XHW_LT_BLOCK + XHW_LT_O_STOP, 1);
    __asm__ volatile ("sync" ::: "memory");
  }
  return super::haltRestart(type);
}

IOReturn XenonPE::setProperties(OSObject *properties) {
  OSDictionary *dict = OSDynamicCast(OSDictionary, properties);
  if (dict == NULL || !_hangWatch) {
    return super::setProperties(properties);
  }
  bool handled = false;
  OSNumber *beat = OSDynamicCast(OSNumber, dict->getObject("XenonHangWatchBeat"));
  if (beat != NULL) {
    xhw.beats = beat->unsigned32BitValue();
    handled = true;
  }
  if (dict->getObject("XenonHangWatchObserve") != NULL) {   // d19
    const char *why = hangWatchObserverArm();
    if (why != NULL) {
      sObsWhy = why;
    }
    XESYSLOG("Hang watch observer PIR %u: %s", (unsigned) sObsPIR, why != NULL ? why : "armed");
    handled = true;
  }
  OSNumber *lt = OSDynamicCast(OSNumber, dict->getObject("XenonHangWatchLockTest"));   // d21: test (C)
  if (lt != NULL) {
    UInt32 value = lt->unsigned32BitValue();
    const char *why = hangWatchLockTestArm(value);
    sLtWhy = (why != NULL) ? why : (value == 0 ? "stop sent" : "started");
    XESYSLOG("Hang watch lock test 0x%x: %s", (unsigned) value, sLtWhy);
    handled = true;
  }
  OSNumber *lmp = OSDynamicCast(OSNumber, dict->getObject("XenonHangWatchLockMarksParts"));   // d23
  if (lmp != NULL) {
    UInt32 value = lmp->unsigned32BitValue();
    sLockMarkSetWhy = lockMarksSet(value);
    XESYSLOG("Hang watch lock marks parts %u: %s", (unsigned) value, sLockMarkSetWhy);
    handled = true;
  }
  // d25 (I1): XenonDeviceInterruptPIR N moves the device interrupts (XenonInterruptController,
  // refused without the personality key XenonDeviceInterruptMove); ...Show only reports; ...Read
  // reports with the 16 bridge words read back. The text: XenonDeviceInterruptState.
  OSNumber *dip = OSDynamicCast(OSNumber, dict->getObject("XenonDeviceInterruptPIR"));
  bool dshow = (dict->getObject("XenonDeviceInterruptShow") != NULL);
  bool dread = (dict->getObject("XenonDeviceInterruptRead") != NULL);
  if ((dip != NULL || dshow || dread) && gXenonInterruptController != NULL) {
    if (dip != NULL) {
      gXenonInterruptController->moveDeviceInterrupts(dip->unsigned32BitValue());
    }
    gXenonInterruptController->deviceInterruptText(sDevirqText, sizeof(sDevirqText), dread);
    setProperty("XenonDeviceInterruptState", sDevirqText);
    handled = true;
  }
  if (dict->getObject("XenonHangWatchTest") != NULL) {
    unsigned int mask = xhw.last_mask;
    UInt32 length = xhw_format(sHangTestText, sizeof(sHangTestText), &xhw, xhw_cpus, XHW_MAX_CPUS, mask,
                               (int) xhw.last_beat_stalled, "XenonPE hang watch TEST (no hang)");
    hangWatchEmit(sHangTestText, length, true);
    setProperty("XenonHangWatchLastTest", sHangTestText);
    handled = true;
  }
  return handled ? kIOReturnSuccess : super::setProperties(properties);
}
