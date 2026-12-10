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
  XESYSLOG("Hang watch d18 (status row at every check, kept from the screen copy; live row: cells, PC every %u decrementers): hook 0x%08lx, PerProcTable 0x%08lx, panicstr %p, debugger_cpu %p, "
           "debugger_sync %p, probe %s (cpu_signal %p)", (unsigned) XHW_LIVE_PC_EVERY,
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
