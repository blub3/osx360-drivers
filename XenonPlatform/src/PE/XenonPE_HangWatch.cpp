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
  xhw_keep_extra = (sObsPIR != 0) ? XHW_OBS_ROWS : 0;
  sObsWhy        = (sObsPIR != 0) ? "not armed" : "off";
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
  XESYSLOG("Hang watch d19 (status row at every check, kept from the screen copy; live row: cells, PC every %u decrementers; observer PIR %u): hook 0x%08lx, PerProcTable 0x%08lx, panicstr %p, debugger_cpu %p, "
           "debugger_sync %p, probe %s (cpu_signal %p)", (unsigned) XHW_LIVE_PC_EVERY, (unsigned) sObsPIR,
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
        n += snprintf(words + n, sizeof(words) - n, " | cpu %u pir %u d 0x%08lx i 0x%08lx s 0x%08lx", (unsigned) i,
                      (unsigned) sObs.cpu_pir[i], (unsigned long) sObs.dec[i], (unsigned long) sObs.idle[i],
                      (unsigned long) sObs.sigp[i]);
      }
      setProperty("XenonHangWatchObserverWords", words);
    }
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
  sObs.version      = 19;
  sObs.pir          = sObsPIR;
  sObs.fb           = (unsigned long) _gpuPhysAddr;
  sObs.width        = width;
  sObs.columns      = (width - 32) / 8;
  if (sObs.columns > XHW_OBS_COLS) {
    sObs.columns = XHW_OBS_COLS;
  }
  for (UInt32 r = 0; r < XHW_OBS_ROWS; r++) {
    sObs.y[r] = y0 - 16 * (1 + XHW_OBS_ROWS - r);   // the rows above the live row (y0 - 16)
  }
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
  for (UInt32 i = 0; i < sizeof(sObs.fontcopy); i++) {   // the first 128 glyphs
    sObs.fontcopy[i] = _isoFont[i];
  }
  for (UInt32 r = 0; r < XHW_OBS_ROWS; r++) {
    for (UInt32 c = 0; c < XHW_OBS_COLS; c++) {
      sObs.shadow[r][c] = ' ';   // the first status row blanked these rows (keep span)
    }
  }

  // The words: the lock word at 0x5180 (physical), then the named kernel words (kXenonObsWordNames).
  sObs.word[0] = XHW_TLBIE_LOCK;
  sObsWordVA[0] = XHW_TLBIE_LOCK;
  sObs.nwords = 1;
  for (UInt32 k = 0; k < sizeof(kXenonObsWordNames) / sizeof(kXenonObsWordNames[0]) && sObs.nwords < XHW_OBS_WORDS; k++) {
    UInt32 va = resolveKernelSymbolExact(kXenonObsWordNames[k]);
    UInt32 pa = obsPhys(va);
    sObsWordVA[sObs.nwords] = va;
    sObs.word[sObs.nwords] = pa;   // 0: shown as 0, never read
    sObs.nwords++;
  }

  // The processors that have ticked, by logical number, up to three.
  for (UInt32 i = 0; i < XHW_MAX_CPUS && sObs.ncpu < XHW_OBS_CPUS; i++) {
    UInt32 pir = xhw.pir_of[i];
    if (pir >= XHW_MAX_CPUS || xhw_cpus[i].ticks == 0) {
      continue;
    }
    UInt32 n = sObs.ncpu;
    sObs.cpu_pir[n] = pir;
    sObs.dec[n]  = obsPhys((UInt32) &xhw_cpus[i].ticks);
    sObs.idle[n] = obsPhys((UInt32) &xhw_marks[pir].idle_count);
    UInt32 pp = (xhw.perproc_table != 0) ? *(volatile UInt32 *) (xhw.perproc_table + i * 16 + 0xC) : 0;
    sObs.sigp[n] = (pp != 0) ? obsPhys(pp + XHW_PP_SIGP_WORD) : 0;
    for (UInt32 j = 0; j < XHW_SAMPLES; j++) {
      sObs.samp[n][j] = obsPhys((UInt32) &xhw_cpus[i].s[j].srr0);
    }
    if (sObs.dec[n] == 0) {
      continue;   // without its decrementer count the row means nothing
    }
    sObs.ncpu++;
  }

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
