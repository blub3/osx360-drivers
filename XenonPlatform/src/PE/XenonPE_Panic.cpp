//
//  XenonPE_Panic.cpp
//  Xbox 360 platform expert
//
//  Panic text on screen, the GPU heap and GPU interrupt silencing (GPU plan steps 0.4 and 0.5,
//  docs/gpu-panic-and-interrupts.md and docs/gpu-memory-map.md). Each part is off unless the XenonPE
//  personality enables it: XenonPanicScreen, XenonGPUHeap, XenonGPUInterrupt.
//
//  On a panic, Tiger's Debugger() packs the panic text (packAsc) and hands it to savePanicInfo(). The
//  default ends in NVRAM code that does nothing on this console. With XenonPanicScreen, the text is
//  drawn with the kernel's own console font (iso_font, looked up at runtime, no new import) into the
//  linear framebuffer and into the tiled scanout buffer, and copied to a record at 0x08100000 in RAM
//  Tiger does not manage. Returning the length makes the kernel stop the other CPUs and hang in
//  haltRestart(kPEHangCPU) without rebooting, so the text stays on screen for a photo.
//
//  With XenonPanicSinks, drivers can register panic sinks (include/XenonPanicSink.h), for example a
//  sender over Ethernet; savePanicInfo() calls each one once, after the record and the screen (CP-6).
//
//  Code that runs at panic time takes no locks, allocates nothing and does not log.
//

#include "XenonPE.hpp"
#include "XenonSMP.hpp"
#include "XenosRegs.hpp"
#include <pexpert/ppc/boot.h>

extern "C" {
#include "xenon_hw.h"   // d17: the status row's rows, the copy's ranges, xhw.enabled
}

// Unused RAM between OpenBIOS's hash table and Tiger's second DRAM bank (docs/gpu-memory-map.md).
// The first MiB holds the panic record; the GPU heap is the rest.
static const UInt32 kXenonUnusedRAMBase   = 0x08100000;
static const UInt32 kXenonUnusedRAMEnd    = 0x10000000;
static const UInt32 kXenonPanicRecordBase = kXenonUnusedRAMBase;
static const UInt32 kXenonPanicRecordSize = 0x4000;
static const UInt32 kXenonGPUHeapBase     = 0x08200000;
static const UInt32 kXenonGPUHeapEnd      = kXenonUnusedRAMEnd;

static const UInt32 kXenonPanicMagic      = 0x58504E43;  // "XPNC"
static const UInt32 kXenonPanicTextMax    = 4096;

// Xenos interrupt registers (dword index * 4): adreno_common.xml.h and a2xx.xml.h.
static const UInt32 kXenosRegCpIntCntl    = 0x1F2 * 4;
static const UInt32 kXenosRegRbbmIntCntl  = 0x3B4 * 4;
static const UInt32 kXenosRegRbbmIntAck   = 0x3B6 * 4;

// Console font in the kernel: 256 glyphs of 16 rows, one byte per row, bit 0 is the leftmost pixel.
static const UInt32 kIsoFontHeight        = 16;
static const UInt32 kIsoFontWidth         = 8;

static const UInt32 kPanicBackground      = 0xFF102040;
static const UInt32 kPanicForeground      = 0xFFFFFFFF;
static const UInt32 kPanicTitle           = 0xFFFFD040;

static char sXenonPanicText[kXenonPanicTextMax + 1];

// d15: the hang watch prints the first line of a panic text, if savePanicInfo has unpacked one.
extern "C" const char *gXenonPanicTextBuffer;
const char *gXenonPanicTextBuffer = sXenonPanicText;

struct XenonPanicRecord {
  UInt32  magic;
  UInt32  version;
  UInt32  packedLength;
  UInt32  textLength;
  UInt32  timebaseHigh;
  UInt32  timebaseLow;
  char    text[kXenonPanicRecordSize - 24];
};

//
// Reverses Tiger's packAsc: eight 7-bit characters per seven bytes, most significant bits first.
//
static UInt32 unpackPanicText(const UInt8 *packed, UInt32 length, char *text, UInt32 max) {
  UInt32 out = 0;
  for (UInt32 in = 0; in + 7 <= length && out + 8 <= max; in += 7) {
    // Character k is bits 7k..7k+6 of the 56-bit group, counted from the most significant bit.
    for (UInt32 k = 0; k < 8; k++) {
      UInt32 c = 0;
      for (UInt32 b = 0; b < 7; b++) {
        UInt32 bit = 7 * k + b;
        c = (c << 1) | ((packed[in + (bit >> 3)] >> (7 - (bit & 7))) & 1);
      }
      text[out++] = (char)c;
    }
  }
  // The last group may be padding.
  while (out > 0 && text[out - 1] == 0) {
    out--;
  }
  text[out] = 0;
  return out;
}

//
// Sets up the panic screen, the GPU heap and the panic record (called from start()).
//
void XenonPE::setupPanicAndHeap(void) {
  _panicScreen = false;
  _isoFont = NULL;
  _panicRecordMap = NULL;
  _gpuInterruptRouting = (getProperty("XenonGPUInterrupt") == kOSBooleanTrue);

  //
  // Panic sinks (include/XenonPanicSink.h): off unless the personality has XenonPanicSinks = true.
  // They do not depend on the unused RAM below.
  //
  _panicSinks = false;
  _panicSinkLock = NULL;
  _panicSinksCalled = 0;
  _panicSinkCount = 0;
  for (UInt32 i = 0; i < kXenonPanicSinkMax; i++) {
    _panicSinkFunction[i] = NULL;
    _panicSinkRefcon[i] = NULL;
  }
  if (getProperty("XenonPanicSinks") == kOSBooleanTrue) {
    _panicSinkLock = IOSimpleLockAlloc();
    _panicSinks = (_panicSinkLock != NULL);
    setProperty("XenonPanicSinkCount", (unsigned long long) 0, 32);
    XESYSLOG("Panic sinks %s (%u slots)", _panicSinks ? "on" : "off, no lock", kXenonPanicSinkMax);
  }

  //
  // The unused RAM must lie outside every DRAM bank Tiger manages.
  //
  bool unusedRAMFree = true;
  const boot_args *args = (const boot_args *)PE_state.bootArgs;
  for (UInt32 i = 0; args != NULL && i < kMaxDRAMBanks; i++) {
    UInt32 base = args->PhysicalDRAM[i].base;
    UInt32 size = args->PhysicalDRAM[i].size;
    if (size != 0 && base < kXenonUnusedRAMEnd && base + size > kXenonUnusedRAMBase) {
      unusedRAMFree = false;
    }
  }
  if (args == NULL || !unusedRAMFree) {
    XESYSLOG("RAM at 0x%X-0x%X overlaps Tiger's memory, no GPU heap and no panic record",
             kXenonUnusedRAMBase, kXenonUnusedRAMEnd - 1);
    return;
  }

  if (getProperty("XenonGPUHeap") == kOSBooleanTrue) {
    setProperty("XenosGPUHeapBase", kXenonGPUHeapBase, 32);
    setProperty("XenosGPUHeapSize", kXenonGPUHeapEnd - kXenonGPUHeapBase, 32);
    XESYSLOG("GPU heap 0x%X-0x%X (%u MiB) published", kXenonGPUHeapBase, kXenonGPUHeapEnd - 1,
             (kXenonGPUHeapEnd - kXenonGPUHeapBase) >> 20);
  }

  if (getProperty("XenonPanicScreen") == kOSBooleanTrue) {
    _isoFont = (const UInt8 *)resolveKernelSymbolExact("_iso_font");
    IODeviceMemory *record = IODeviceMemory::withRange(kXenonPanicRecordBase, kXenonPanicRecordSize);
    if (record != NULL) {
      _panicRecordMap = record->map(kIOMapInhibitCache);
      record->release();
    }
    _panicScreen = true;
    XESYSLOG("Panic screen armed: font %p, record %s at 0x%X", _isoFont,
             _panicRecordMap != NULL ? "mapped" : "not mapped", kXenonPanicRecordBase);

    // Report a record left by an earlier panic in this RAM (it may not survive a restart).
    if (_panicRecordMap != NULL) {
      volatile XenonPanicRecord *last = (volatile XenonPanicRecord *)_panicRecordMap->getVirtualAddress();
      if (last->magic == kXenonPanicMagic && last->textLength < sizeof(last->text)) {
        XESYSLOG("Panic record from before this boot: %u characters, first line follows",
                 last->textLength);
        char line[128];
        UInt32 i;
        for (i = 0; i < sizeof(line) - 1 && i < last->textLength && last->text[i] != '\n'; i++) {
          line[i] = last->text[i];
        }
        line[i] = 0;
        XESYSLOG("%s", line);
      } else {
        XESYSLOG("No panic record from before this boot");
      }
    }
  }
}

//
// Writes one pixel to both framebuffers. Tiled index formula from refreshFramebuffer (libxenon).
//
static inline UInt32 xenonTiledIndex(UInt32 x, UInt32 y, UInt32 width) {
  return (((y >> 5) * 32 * width + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) +
          (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
}

inline void XenonPE::panicPixel(UInt32 x, UInt32 y, UInt32 width, UInt32 rowWords, UInt32 argb) {
  ((volatile UInt32 *)_fbMem)[x + y * rowWords] = argb;
  ((volatile UInt32 *)_gpuMem)[xenonTiledIndex(x, y, width)] = OSSwapHostToLittleInt32(argb);
}

//
// Draws a title and the text over the whole screen. Safe at panic time.
//
void XenonPE::drawPanicScreen(const char *title, const char *text) {
  PE_Video video;
  getConsoleInfo(&video);
  UInt32 width = video.v_width, height = video.v_height;
  UInt32 rowWords = video.v_rowBytes / sizeof(UInt32);
  if (width == 0 || height == 0 || width > 4096 || height > 4096 || _fbMem == NULL || _gpuMem == NULL) {
    return;
  }

  // Let a queued GPU resolve finish first, so it cannot overwrite the text. Bounded to about
  // 100 ms of time base (50 MHz); no IODelay, to keep XenonPlatform's kernel imports unchanged.
  UInt32 start, now;
  __asm__ volatile ("mftb %0" : "=r" (start));
  do {
    if (OSReadBigInt32(_gpuMmioMem, kXenosRegCpRbReadPtr) == OSReadBigInt32(_gpuMmioMem, kXenosRegCpRbWritePtr)) {
      break;
    }
    __asm__ volatile ("mftb %0" : "=r" (now));
  } while ((now - start) < 5000000);

  for (UInt32 y = 0; y < height; y++) {
    for (UInt32 x = 0; x < width; x++) {
      panicPixel(x, y, width, rowWords, kPanicBackground);
    }
  }
  if (_isoFont == NULL) {
    return;
  }

  // Scale 2 (120 x 33 characters at 1080p) when the text fits, else scale 1.
  UInt32 scale = 2;
  for (int pass = 0; pass < 2; pass++) {
    UInt32 columns = (width - 32) / (kIsoFontWidth * scale);
    UInt32 rows = (height - 32) / (kIsoFontHeight * scale);
    UInt32 needed = 2, column = 0;
    for (const char *p = text; *p != 0; p++) {
      if (*p == '\n' || column == columns) {
        needed++;
        column = 0;
      }
      if (*p != '\n') {
        column++;
      }
    }
    if (needed <= rows || scale == 1) {
      break;
    }
    scale = 1;
  }
  UInt32 columns = (width - 32) / (kIsoFontWidth * scale);
  UInt32 rows = (height - 32) / (kIsoFontHeight * scale);

  UInt32 column = 0, row = 0;
  for (int part = 0; part < 2; part++) {
    const char *p = (part == 0) ? title : text;
    UInt32 color = (part == 0) ? kPanicTitle : kPanicForeground;
    for (; p != NULL && *p != 0 && row < rows; p++) {
      if (*p == '\n' || column == columns) {
        row++;
        column = 0;
        if (*p == '\n') {
          continue;
        }
        if (row >= rows) {
          break;
        }
      }
      UInt8 c = (UInt8)*p;
      if (c == '\t') {
        c = ' ';
      }
      const UInt8 *glyph = _isoFont + c * kIsoFontHeight;
      UInt32 x0 = 16 + column * kIsoFontWidth * scale;
      UInt32 y0 = 16 + row * kIsoFontHeight * scale;
      for (UInt32 gy = 0; gy < kIsoFontHeight; gy++) {
        UInt8 bits = glyph[gy];
        for (UInt32 gx = 0; gx < kIsoFontWidth; gx++) {
          if ((bits & (1 << gx)) == 0) {
            continue;
          }
          for (UInt32 sy = 0; sy < scale; sy++) {
            for (UInt32 sx = 0; sx < scale; sx++) {
              panicPixel(x0 + gx * scale + sx, y0 + gy * scale + sy, width, rowWords, color);
            }
          }
        }
      }
      column++;
    }
    row += (part == 0) ? 2 : 0;
    column = 0;
  }
}

//
// d16: the status row at every check. Every character cell of the text is drawn, each in one pass
// (background and glyph together), and the cells a longer earlier text used are blanked; the rest of
// the row is left as it is. *drawn keeps how many cells the last call drew. d17: the first draw blanks
// the row's whole width, and from then on the screen copy leaves the row's rows alone
// (hangWatchCopyRanges), so what is drawn into GPU memory stays until the next check, whatever
// WindowServer or the screen saver paint into the frame buffer. Interrupt time: no lock, no allocation,
// no log. Returns whether it drew.
//
static volatile bool sStatusRowShown = false;   // d17: the row was drawn; the screen copy skips it

//
// d18: the live row (xenon_hw.h), one text row above the status row, drawn into GPU memory only: the
// screen copy leaves it alone like the status row (xhw_keep_span), so the frame buffer is not needed.
// Called with interrupts off by the processor that owns the cell, or by the band copy for its cell.
//
static volatile UInt32 *sLiveGpu = NULL;
static const UInt8     *sLiveFont = NULL;
static UInt32           sLiveWidth = 0, sLiveY = 0, sLiveColumns = 0;
static UInt32           sStampY = 0;   // d28: the stamp row's top pixel row (xhw_stamp_top)

extern "C" void xenonLiveGlyph(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg) {
  if (sLiveGpu == NULL || col >= sLiveColumns) {
    return;
  }
  const UInt8 *glyph = sLiveFont + (ch & 0xFF) * kIsoFontHeight;
  UInt32 x0 = 16 + col * kIsoFontWidth;
  UInt32 fgLE = OSSwapHostToLittleInt32(fg), bgLE = OSSwapHostToLittleInt32(bg);
  for (UInt32 gy = 0; gy < kIsoFontHeight; gy++) {
    for (UInt32 gx = 0; gx < kIsoFontWidth; gx++) {
      sLiveGpu[xenonTiledIndex(x0 + gx, sLiveY + gy, sLiveWidth)] = ((glyph[gy] & (1 << gx)) != 0) ? fgLE : bgLE;
    }
  }
  __asm__ volatile ("eieio" ::: "memory");
}

// d28: one character of the stamp row (XenonHangWatchStamps); as xenonLiveGlyph, at sStampY.
extern "C" void xenonStampGlyph(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg) {
  if (sLiveGpu == NULL || col >= sLiveColumns) {
    return;
  }
  const UInt8 *glyph = sLiveFont + (ch & 0xFF) * kIsoFontHeight;
  UInt32 x0 = 16 + col * kIsoFontWidth;
  UInt32 fgLE = OSSwapHostToLittleInt32(fg), bgLE = OSSwapHostToLittleInt32(bg);
  for (UInt32 gy = 0; gy < kIsoFontHeight; gy++) {
    for (UInt32 gx = 0; gx < kIsoFontWidth; gx++) {
      sLiveGpu[xenonTiledIndex(x0 + gx, sStampY + gy, sLiveWidth)] = ((glyph[gy] & (1 << gx)) != 0) ? fgLE : bgLE;
    }
  }
  __asm__ volatile ("eieio" ::: "memory");
}

bool XenonPE::drawPanicLastRowCells(const char *text, UInt32 *drawn) {
  PE_Video video;
  getConsoleInfo(&video);
  UInt32 width = video.v_width, height = video.v_height;
  UInt32 rowWords = video.v_rowBytes / sizeof(UInt32);
  unsigned int y0, y1;
  if (width < 64 || height < 64 || width > 4096 || height > 4096 || _fbMem == NULL || _gpuMem == NULL ||
      _isoFont == NULL || drawn == NULL || !xhw_row_span(height, kIsoFontHeight, &y0, &y1)) {
    return false;
  }
  UInt32 columns = (width - 32) / kIsoFontWidth;
  unsigned int k0 = y0, k1 = y1;
  bool live = xhw_keep_span(height, kIsoFontHeight, &k0, &k1) != 0;   // d18: the live row above it too
  if (!sStatusRowShown) {
    for (UInt32 y = k0; y < k1; y++) {
      for (UInt32 x = 0; x < width; x++) {
        panicPixel(x, y, width, rowWords, kPanicBackground);
      }
    }
    *drawn = 0;
  }
  UInt32 length = 0;
  while (text != NULL && length < columns && text[length] != 0 && text[length] != '\n') {
    length++;
  }
  UInt32 cells = (*drawn > length) ? *drawn : length;
  if (cells > columns) {
    cells = columns;
  }
  for (UInt32 column = 0; column < cells; column++) {
    UInt8 c = (column < length) ? (UInt8) text[column] : (UInt8) ' ';
    const UInt8 *glyph = _isoFont + c * kIsoFontHeight;
    UInt32 x0 = 16 + column * kIsoFontWidth;
    for (UInt32 gy = 0; gy < kIsoFontHeight; gy++) {
      for (UInt32 gx = 0; gx < kIsoFontWidth; gx++) {
        panicPixel(x0 + gx, y0 + gy, width, rowWords, ((glyph[gy] & (1 << gx)) != 0) ? kPanicTitle : kPanicBackground);
      }
    }
  }
  *drawn = length;
  __asm__ volatile ("sync" ::: "memory");
  sStatusRowShown = true;
  if (live && xhw.live_glyph == 0) {
    // d18: the live row's fixed parts, then the processors may draw their own cells and fields.
    sLiveGpu = (volatile UInt32 *)_gpuMem;
    sLiveFont = _isoFont;
    sLiveWidth = width;
    sLiveY = xhw_live_top(y0, kIsoFontHeight);   // d20: above the status row (d19: k0, under the observer)
    sLiveColumns = columns;
    for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
      xenonLiveGlyph(p * XHW_LIVE_COLS, '0' + p, XHW_LIVE_TEXT, XHW_LIVE_BACK);
      xenonLiveGlyph(p * XHW_LIVE_COLS + XHW_LIVE_CELL_COL, '.', XHW_LIVE_FG, XHW_LIVE_GREY);
      xhw_marks[p].live_cell = '.';
    }
    xenonLiveGlyph(XHW_LIVE_COPY_COL - 1, 'c', XHW_LIVE_TEXT, XHW_LIVE_BACK);
    xenonLiveGlyph(XHW_LIVE_COPY_COL, '.', XHW_LIVE_FG, XHW_LIVE_GREY);
    xhw.copy_cell = '.';
    if (xhw.stamp_parts != 0) {
      // d28: the stamp row's fixed parts, every PIR's group "<p> s --------" (the observer's too); then
      // Tiger's threads may draw their stamps (XHW_STAMP_TIGER). The keep span above blanked the row.
      sStampY = xhw_stamp_top(y0, kIsoFontHeight);
      for (UInt32 p = 0; p < XHW_MAX_CPUS; p++) {
        xenonStampGlyph(p * XHW_LIVE_COLS, '0' + p, XHW_LIVE_TEXT, XHW_LIVE_BACK);
        xenonStampGlyph(p * XHW_LIVE_COLS + XHW_STAMP_COL - 2, 's', XHW_LIVE_TEXT, XHW_LIVE_BACK);
        for (UInt32 i = 0; i < XHW_STAMP_LEN; i++) {
          xenonStampGlyph(p * XHW_LIVE_COLS + XHW_STAMP_COL + i, '-', XHW_LIVE_FG, XHW_LIVE_BACK);
          xhw_marks[p].live_ts[i] = '-';
        }
      }
      __asm__ volatile ("sync" ::: "memory");
      if ((xhw.stamp_parts & XHW_STAMP_TIGER) != 0) {
        xhw.stamp_glyph = xenonStampGlyph;
      }
    }
    __asm__ volatile ("sync" ::: "memory");
    xhw.live_glyph = xenonLiveGlyph;
    __asm__ volatile ("sync" ::: "memory");
  }
  return true;
}

//
// d17: for the screen copy's band copy (XenonPE_GPU.cpp): false while the status row was never drawn or
// the watch is off (the copy then copies [first, end) as before); else true, with the copy's rows
// without the row's in ranges[0..2 * count).
//
bool XenonPE::hangWatchCopyRanges(UInt32 height, UInt32 first, UInt32 end, unsigned int *ranges, unsigned int *count) {
  unsigned int lo, hi;
  if (!sStatusRowShown || !xhw.enabled || ranges == NULL || count == NULL ||
      !xhw_keep_span(height, kIsoFontHeight, &lo, &hi)) {   // d18: the live row too
    return false;
  }
  *count = xhw_copy_ranges(first, end, lo, hi, ranges);
  return true;
}

//
// d18: for the band copy (XenonPE_GPU.cpp): true before a band, false after it. The live row's copy
// cell shows the PIR of the processor that began the band; a no-op while the live row is off.
//
void XenonPE::hangWatchCopyMark(bool inBand) {
  xhw_live_copy(inBand ? XenonSMPCurrentPIR() : XHW_LIVE_NONE);
}

//
// d15: clears the last text row of the panic screen's layout (scale 1) and writes one line there.
// For the hang watch's status after its first record; at interrupt time, no lock, no wait.
//
void XenonPE::drawPanicLastRow(const char *text) {
  PE_Video video;
  getConsoleInfo(&video);
  UInt32 width = video.v_width, height = video.v_height;
  UInt32 rowWords = video.v_rowBytes / sizeof(UInt32);
  if (width < 64 || height < 64 || width > 4096 || height > 4096 || _fbMem == NULL || _gpuMem == NULL ||
      _isoFont == NULL) {
    return;
  }
  UInt32 columns = (width - 32) / kIsoFontWidth;
  UInt32 rows = (height - 32) / kIsoFontHeight;
  UInt32 y0 = 16 + (rows - 1) * kIsoFontHeight;
  for (UInt32 y = y0; y < y0 + kIsoFontHeight; y++) {
    for (UInt32 x = 0; x < width; x++) {
      panicPixel(x, y, width, rowWords, kPanicBackground);
    }
  }
  for (UInt32 column = 0; text != NULL && text[column] != 0 && text[column] != '\n' && column < columns; column++) {
    const UInt8 *glyph = _isoFont + ((UInt8) text[column]) * kIsoFontHeight;
    UInt32 x0 = 16 + column * kIsoFontWidth;
    for (UInt32 gy = 0; gy < kIsoFontHeight; gy++) {
      for (UInt32 gx = 0; gx < kIsoFontWidth; gx++) {
        if ((glyph[gy] & (1 << gx)) != 0) {
          panicPixel(x0 + gx, y0 + gy, width, rowWords, kPanicTitle);
        }
      }
    }
  }
}

//
// Overrides IODTPlatformExpert::savePanicInfo(). Runs at panic time.
//
IOByteCount XenonPE::savePanicInfo(UInt8 *buffer, IOByteCount length) {
  if ((!_panicScreen && !_panicSinks) || buffer == NULL || length == 0) {
    return super::savePanicInfo(buffer, length);
  }

  UInt32 textLength = unpackPanicText(buffer, length, sXenonPanicText, kXenonPanicTextMax);

  if (_panicScreen) {
    savePanicRecordAndScreen(length, textLength);
  }

  // The sinks come last: the record and the screen are proven, a sink is not.
  callPanicSinks(sXenonPanicText, textLength, 0);

  // Non-zero: the kernel stops the other CPUs and hangs without rebooting.
  return length;
}

//
// The panic record in RAM and the panic screen, as before the panic sinks. Runs at panic time.
//
void XenonPE::savePanicRecordAndScreen(IOByteCount length, UInt32 textLength) {
  if (_panicRecordMap != NULL) {
    volatile XenonPanicRecord *record = (volatile XenonPanicRecord *)_panicRecordMap->getVirtualAddress();
    UInt32 tbu, tbl;
    __asm__ volatile ("mftbu %0" : "=r" (tbu));
    __asm__ volatile ("mftb %0" : "=r" (tbl));
    UInt32 n = textLength < sizeof(record->text) - 1 ? textLength : sizeof(record->text) - 1;
    for (UInt32 i = 0; i < n; i++) {
      record->text[i] = sXenonPanicText[i];
    }
    record->text[n] = 0;
    record->version = 1;
    record->packedLength = length;
    record->textLength = n;
    record->timebaseHigh = tbu;
    record->timebaseLow = tbl;
    __asm__ volatile ("sync");
    record->magic = kXenonPanicMagic;
    __asm__ volatile ("sync");
  }

  drawPanicScreen("Mac OS X panic on Xbox 360 (XenonPE panic screen). Please photograph this screen.",
                  sXenonPanicText);
}

//
// Calls every registered panic sink once. At panic time (flags 0) this happens at most once per
// boot, also when a sink itself panics. Takes no lock: a slot's function is set last on
// registration and cleared first on removal. Returns the number of sinks called.
//
UInt32 XenonPE::callPanicSinks(const char *text, UInt32 length, UInt32 flags) {
  if (!_panicSinks || text == NULL || length == 0) {
    return 0;
  }
  if ((flags & kXenonPanicSinkFlagTest) == 0) {
    if (_panicSinksCalled != 0) {
      return 0;
    }
    _panicSinksCalled = 1;
    __asm__ volatile ("sync" ::: "memory");
  }

  UInt32 called = 0;
  for (UInt32 i = 0; i < kXenonPanicSinkMax; i++) {
    XenonPanicSinkFunction function = _panicSinkFunction[i];
    if (function == NULL) {
      continue;
    }
    __asm__ volatile ("sync" ::: "memory");
    function(_panicSinkRefcon[i], text, length, kXenonPanicSinkTicksPerMs, flags);
    called++;
  }
  return called;
}

//
// Adds a panic sink (callPlatformFunction kXenonFuncPanicSinkRegister). Not at panic time.
//
IOReturn XenonPE::registerPanicSink(void *function, void *refcon) {
  if (!_panicSinks) {
    return kIOReturnNotReady;
  }
  if (function == NULL) {
    return kIOReturnBadArgument;
  }

  UInt32 slot = kXenonPanicSinkMax;
  bool known = false;
  IOInterruptState state = IOSimpleLockLockDisableInterrupt(_panicSinkLock);
  for (UInt32 i = 0; i < kXenonPanicSinkMax; i++) {
    if (_panicSinkFunction[i] == (XenonPanicSinkFunction) function && _panicSinkRefcon[i] == refcon) {
      slot = i;
      known = true;
      break;
    }
  }
  for (UInt32 i = 0; !known && i < kXenonPanicSinkMax; i++) {
    if (_panicSinkFunction[i] == NULL) {
      _panicSinkRefcon[i] = refcon;
      __asm__ volatile ("sync" ::: "memory");
      _panicSinkFunction[i] = (XenonPanicSinkFunction) function;
      _panicSinkCount++;
      slot = i;
      break;
    }
  }
  UInt32 count = _panicSinkCount;
  IOSimpleLockUnlockEnableInterrupt(_panicSinkLock, state);

  if (slot == kXenonPanicSinkMax) {
    XESYSLOG("No free panic sink slot for %p", function);
    return kIOReturnNoResources;
  }
  setProperty("XenonPanicSinkCount", count, 32);
  XESYSLOG("Panic sink %u %s: function %p, refcon %p", slot, known ? "was already registered" : "registered",
           function, refcon);
  return kIOReturnSuccess;
}

//
// Removes a panic sink (callPlatformFunction kXenonFuncPanicSinkUnregister). Not at panic time.
//
IOReturn XenonPE::unregisterPanicSink(void *function, void *refcon) {
  if (!_panicSinks) {
    return kIOReturnNotReady;
  }

  UInt32 slot = kXenonPanicSinkMax;
  IOInterruptState state = IOSimpleLockLockDisableInterrupt(_panicSinkLock);
  for (UInt32 i = 0; i < kXenonPanicSinkMax; i++) {
    if (_panicSinkFunction[i] != NULL && _panicSinkFunction[i] == (XenonPanicSinkFunction) function &&
        _panicSinkRefcon[i] == refcon) {
      _panicSinkFunction[i] = NULL;
      __asm__ volatile ("sync" ::: "memory");
      _panicSinkRefcon[i] = NULL;
      _panicSinkCount--;
      slot = i;
      break;
    }
  }
  UInt32 count = _panicSinkCount;
  IOSimpleLockUnlockEnableInterrupt(_panicSinkLock, state);

  if (slot == kXenonPanicSinkMax) {
    return kIOReturnNotFound;
  }
  setProperty("XenonPanicSinkCount", count, 32);
  XESYSLOG("Panic sink %u removed: function %p, refcon %p", slot, function, refcon);
  return kIOReturnSuccess;
}

//
// Calls the sinks with a sample text and kXenonPanicSinkFlagTest, without a panic
// (callPlatformFunction kXenonFuncPanicSinkTest, param1: extra flags for the sinks).
//
IOReturn XenonPE::testPanicSinks(UInt32 flags) {
  if (!_panicSinks) {
    return kIOReturnNotReady;
  }
  static const char sample[] =
    "panic(cpu 0 caller 0x00000000): XenonPE panic sink test, no panic happened.\n"
    "Latest stack backtrace for cpu 0:\n"
    "      Backtrace:\n"
    "         0x00095B9C 0x0009607C 0x00028C40 0x000AB8F4 0x000ADB98 0x00000000\n"
    "Kernel version:\n"
    "Darwin Kernel Version 8.11.0: Wed Oct 10 18:26:00 PDT 2007; root:xnu-792.24.17~1/RELEASE_PPC\n";
  UInt32 called = callPanicSinks(sample, sizeof(sample) - 1, flags | kXenonPanicSinkFlagTest);
  XESYSLOG("Panic sink test: %u sinks called with %u characters", called, (UInt32)(sizeof(sample) - 1));
  return called != 0 ? kIOReturnSuccess : kIOReturnNotFound;
}

//
// Test of the panic screen without a panic, through callPlatformFunction: "XenonPanicScreenTest" stops
// the CPU framebuffer refresh and draws a sample, "XenonPanicScreenTestEnd" starts the refresh again.
// The caller waits in between (no IOSleep here, to keep XenonPlatform's kernel imports unchanged).
//
IOReturn XenonPE::testPanicScreen(bool begin) {
  if (!_panicScreen) {
    return kIOReturnNotReady;
  }
  if (!begin) {
    startFramebuffer();
    return kIOReturnSuccess;
  }
  static const char sample[] =
    "panic(cpu 0 caller 0x00000000): XenonPE panic screen test, no panic happened.\n"
    "Latest stack backtrace for cpu 0:\n"
    "      Backtrace:\n"
    "         0x00095B9C 0x0009607C 0x00028C40 0x000AB8F4 0x000ADB98 0x00000000\n"
    "Kernel version:\n"
    "Darwin Kernel Version 8.11.0: Wed Oct 10 18:26:00 PDT 2007; root:xnu-792.24.17~1/RELEASE_PPC\n"
    "\n"
    "Font check: ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz 0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~\n";
  stopFramebuffer();
  drawPanicScreen("XenonPE panic screen TEST (the desktop comes back in a few seconds)", sample);
  return kIOReturnSuccess;
}

//
// Masks and acknowledges the Xenos interrupt sources. Called by XenonInterruptController when
// vector 0x58 arrives and no driver handles it; XenonInterruptController cannot mask 0x58 itself.
//
void XenonPE::silenceGPUInterrupts(void) {
  if (_gpuMmioMem == NULL) {
    return;
  }
  OSWriteBigInt32(_gpuMmioMem, kXenosRegCpIntCntl, 0);
  OSWriteBigInt32(_gpuMmioMem, kXenosRegRbbmIntCntl, 0);
  OSWriteBigInt32(_gpuMmioMem, kXenosRegCpIntAck, 0xFFFFFFFF);
  OSWriteBigInt32(_gpuMmioMem, kXenosRegRbbmIntAck, 0xFFFFFFFF);
  __asm__ volatile ("sync");
}
