/*
 * xenos_gld_log.c
 * XenosGLD: a GLD that forwards every call to Apple's software renderer unchanged and logs it (GPU plan
 * step 4.1). It reports the stock renderer ID and version. If the stock renderer cannot be loaded it
 * refuses (gldGetVersion returns 0), and GLEngine falls back to the stock renderer by itself.
 *
 * Log: one file per process, one write() per line, words in hex (parsed by tools/gpu/xenos-gld-log.py):
 *   XGLD 1 <pid> <line limit> <program>
 *   C <seq> <us> <thread> <name> <caller> <r3..r10>     call
 *   R <seq> <us> <thread> <name> <result>               result of a wrapped call
 *   V/I/A/F <seq> <us> <thread> <name> <words>          version, renderer record, attributes, pixel format
 *   L <seq> <us> <thread> <name> <count>                further calls are only counted, at each doubling
 *   N <seq> <us> <thread> <name> <count>                calls in total, at gldTerminateLibrary
 *   H <seq> <us> <thread> <name> <words>                a call the hybrid answered differently (XENOS_GLD_HYBRID)
 *   E <seq> <us> <thread> <text>                        stock renderer not usable
 *   D, S                                                dispatch slots taken and their calls (XENOS_GLD_SLOTS, G-01;
 *                                                       xenos_gld_slots.h)
 */

#include "xenos_gld.h"
#ifdef XENOS_GLD_HYBRID
#include "xenos_gld_hybrid.h"
#include <stdlib.h>
#include <sys/param.h>
#endif

#ifdef XENOS_GLD_DRAW
#include "xenos_gld_draw.h"
#endif
#ifdef XENOS_GLD_SLOTS
#if defined(XENOS_GLD_DRAW) || defined(XENOS_GLD_HYBRID)
#error "XENOS_GLD_SLOTS is a build of its own (G-01), for programs on the software renderer"
#endif
#include "xenos_gld_slots.h"
#include <mach-o/loader.h>
#endif
#ifdef XENOS_GLD_APP
#ifndef XENOS_GLD_SLOTS
#error "XENOS_GLD_APP is built with XENOS_GLD_SLOTS (its stubs and wrappers)"
#endif
/* G-07 (2026-12-12): the app variant, GLDriverXenosApp. For the programs /Library/OSX360/XenosGLDApp.conf names, the dispatch
   slots are taken by the app stubs and drawn by xenos_gld_app; for every other program the slots are not taken at all. */
#include "xenos_gld_app.h"
#include "xenos_gld_app_gpu.h"
#include <limits.h>
#include <stdlib.h>
static int appOn;
#endif
#ifdef XENOS_GLD_DISPLAY
#include "xenos_gld_display.h"
#endif
#ifdef XENOS_GLD_WINDOWSERVER
#define XENOS_GLD_WS_ARM 1
int xenos_gld_display_arm(void);         /* xenos_gld_display.c (or the test's) */
#else
#define XENOS_GLD_WS_ARM 0
static inline int xenos_gld_display_arm(void) { return 1; }
#endif
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSAtomic.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef XENOS_GLD_STOCK
#define XENOS_GLD_STOCK "/System/Library/Frameworks/OpenGL.framework/Resources/GLDriver.bundle/GLDriver"
#endif
#ifndef XENOS_GLD_LOG_DIR
#define XENOS_GLD_LOG_DIR "/var/tmp"
#endif
#ifndef XENOS_GLD_CALL_LINES
#define XENOS_GLD_CALL_LINES 512         /* per function */
#endif
#ifndef XENOS_GLD_LINES
#define XENOS_GLD_LINES 20000            /* per process, every line */
#endif
#ifndef XENOS_GLD_MORE_LINES
#define XENOS_GLD_MORE_LINES 180000      /* r50 (row 201: a play's log ended after 9 minutes): written after those, with the */
#endif                                   /* per-frame lines thinned to one in 32 */

#ifdef XENOS_GLD_TEST
void xenos_gld_trash(void);              /* test/trash.s */
#endif

static const char *const names[kGLDExports] = {
#define GLD_EXPORT(name) #name,
#include "gld_exports.def"
#undef GLD_EXPORT
};

static XenosGLDFunction stock[kGLDExports];
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int usable;
static int logFile = -1;
static int logPid;
static int32_t sequence;
static int32_t counts[kGLDExports];
static struct timeval start;
#ifdef XENOS_GLD_HYBRID
#ifndef XENOS_GLD_HYBRID_PROGRAM
#define XENOS_GLD_HYBRID_PROGRAM "/System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer"
#endif
static int compositorProgram;            /* this is WindowServer */
static int armed;                        /* CoreGraphics' list was answered with a usable format */
static uint32_t displayMask;             /* from gldInitializeLibrary */
#endif

static uint32_t microseconds(void) {
  struct timeval now;
  gettimeofday(&now, NULL);
  return (uint32_t)(now.tv_sec - start.tv_sec) * 1000000U + (uint32_t)now.tv_usec - (uint32_t)start.tv_usec;
}

static void line(char kind, const char *name, const uint32_t *words, unsigned count) {
  char text[768];
  int32_t number;
  size_t length;
  unsigned i;
  if (logFile < 0 || getpid() != logPid)
    return;
  number = OSAtomicIncrement32(&sequence);
  if (number > XENOS_GLD_LINES && kind != 'N') {
    /* r50: past the first lines, the lines every frame writes one in 32 (the numbers keep counting all), the rest in full,
       up to XENOS_GLD_MORE_LINES more */
    static const char *const frequent[] = {"app frame", "app count", "taken", "app apple frame", "app more bands", "app bands",
                                           "app refused call", "app refused state", "app refused vertex", "app band"};
    static int32_t thinned, more;
    for (i = 0; i < sizeof frequent / sizeof frequent[0]; i++)
      if (strcmp(name, frequent[i]) == 0) break;
    if (i < sizeof frequent / sizeof frequent[0] && (OSAtomicIncrement32(&thinned) & 31) != 0)
      return;
    if (OSAtomicIncrement32(&more) > XENOS_GLD_MORE_LINES)
      return;
  }
  length = (size_t)snprintf(text, sizeof text, "%c %d %u %x %s", kind, (int)number, (unsigned)microseconds(),
                            (unsigned)(uintptr_t)pthread_self(), name);
  for (i = 0; i < count && length + 12 < sizeof text; i++)
    length += (size_t)snprintf(text + length, sizeof text - length, " %x", (unsigned)words[i]);
  text[length++] = '\n';
  (void)write(logFile, text, length);
}

static void openLog(void) {
  char path[128], program[512], text[640];
  uint32_t size = sizeof program;
  unsigned attempt;
  int length;
  gettimeofday(&start, NULL);
  logPid = getpid();
  for (attempt = 0; attempt < 16 && logFile < 0; attempt++) {
    snprintf(path, sizeof path, XENOS_GLD_LOG_DIR "/xenos-gld.%d.%u.log", logPid, attempt);
    logFile = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW, 0644);
  }
  if (logFile < 0)
    return;
  fcntl(logFile, F_SETFD, FD_CLOEXEC);
  if (_NSGetExecutablePath(program, &size))
    strcpy(program, "?");
  length = snprintf(text, sizeof text, "XGLD 1 %d %d %s\n", logPid, XENOS_GLD_LINES, program);
  (void)write(logFile, text, (size_t)length);
}

#ifdef XENOS_GLD_HYBRID
/* For the display build in WindowServer: 1 if this program is the compositor and its format request was answered. */
int xenos_gld_is_compositor(void) { return compositorProgram && armed; }
#endif

#ifdef XENOS_GLD_HYBRID
static int isCompositorProgram(void) {
  char path[PATH_MAX], actual[PATH_MAX], expected[PATH_MAX];
  uint32_t size = sizeof path;
  return _NSGetExecutablePath(path, &size) == 0 && realpath(path, actual) != NULL &&
         realpath(XENOS_GLD_HYBRID_PROGRAM, expected) != NULL && strcmp(actual, expected) == 0;
}
#endif

#ifdef XENOS_GLD_SLOTS
/* G-01: a dispatch slot is taken only if it points into the stock renderer's code (its __TEXT segment). */
static uintptr_t stockLow, stockHigh;
static int isStockCode(uint32_t address) { return address >= stockLow && address < stockHigh; }
static void slotLine(char kind, const char *name, const uint32_t *words, unsigned count) { line(kind, name, words, count); }
static void slotsSetup(void) {
  Dl_info info;
  const struct mach_header *header;
  const struct load_command *command;
  uint32_t i;
  XgsHooks hooks;
  if (!dladdr((const void *)(uintptr_t)stock[0], &info) || info.dli_fbase == NULL) {
    line('E', "slots-no-image", NULL, 0);
    return;
  }
  header = (const struct mach_header *)info.dli_fbase;
  command = (const struct load_command *)(header + 1);
  for (i = 0; i < header->ncmds; i++) {
    if (command->cmd == LC_SEGMENT) {
      const struct segment_command *segment = (const struct segment_command *)command;
      if (strncmp(segment->segname, "__TEXT", 16) == 0) {
        stockLow = (uintptr_t)header;
        stockHigh = stockLow + segment->vmsize;
      }
    }
    command = (const struct load_command *)((const char *)command + command->cmdsize);
  }
  if (stockHigh == 0) {
    line('E', "slots-no-text", NULL, 0);
    return;
  }
  hooks.isStock = isStockCode;
  hooks.line = slotLine;
  hooks.microseconds = microseconds;
  xenos_gld_slots_setup(&hooks);
#ifdef XENOS_GLD_APP
  {
    char path[PATH_MAX], actual[PATH_MAX];
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size) == 0 && realpath(path, actual) != NULL) appOn = xenos_gld_app_gpu_setup(actual, slotLine);
  }
#endif
}
#endif

static void load(void) {
  void *library;
  unsigned i;
  openLog();
#ifdef XENOS_GLD_HYBRID
  compositorProgram = isCompositorProgram();
#endif
  library = dlopen(XENOS_GLD_STOCK, RTLD_NOW | RTLD_LOCAL);
  if (library == NULL) {
    line('E', "stock-not-loaded", NULL, 0);
    return;
  }
  for (i = 0; i < kGLDExports; i++) {
    stock[i] = (XenosGLDFunction)(uintptr_t)dlsym(library, names[i]);
    if (stock[i] == NULL) {
      line('E', names[i], NULL, 0);
      return;
    }
  }
  usable = 1;
#ifdef XENOS_GLD_SLOTS
  slotsSetup();
#endif
}

/* Wrappers: the stock functions behind them take at most seven integer arguments (disassembly). */

#define ARGS uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h
#define PASS a, b, c, d, e, f, g, h

static uint32_t finish(uint32_t index, uint32_t result) {
  int saved = errno;
  line('R', names[index], &result, 1);
  errno = saved;
  return result;
}

static uint32_t wrapVersion(ARGS) {
  uint32_t result = stock[kGLD_gldGetVersion](PASS);
  if (a && b && c && d) {
    uint32_t words[4];
    int saved = errno;
    words[0] = *(const uint32_t *)a;
    words[1] = *(const uint32_t *)b;
    words[2] = *(const uint32_t *)c;
    words[3] = *(const uint32_t *)d;
    line('V', names[kGLD_gldGetVersion], words, 4);
    errno = saved;
  }
  return finish(kGLD_gldGetVersion, result);
}

static uint32_t wrapRendererInfo(ARGS) {
  uint32_t result = stock[kGLD_gldGetRendererInfo](PASS);
  if (result == 0 && a) {
    int saved = errno;
#ifdef XENOS_GLD_HYBRID
    if (armed) {
      XenosGLDRendererInfo *info = (XenosGLDRendererInfo *)a;
      uint32_t words[2];
      words[0] = info->videoMemory;
      words[1] = info->videoMemory = kXenosHybridVideoMemory;
      line('H', names[kGLD_gldGetRendererInfo], words, 2);
    }
#endif
#ifdef XENOS_GLD_APP
    if (appOn && xenos_gld_app_gpu_accelerated()) {   /* r50e: the bit search (conf `accelerated`) */
      XenosGLDRendererInfo *info = (XenosGLDRendererInfo *)a;
      uint32_t words[2];
      words[0] = info->flags;
      words[1] = info->flags |= xenos_gld_app_gpu_accelerated();
      line('H', "accelerated-renderer", words, 2);
    }
#endif
    line('I', names[kGLD_gldGetRendererInfo], (const uint32_t *)a, sizeof(XenosGLDRendererInfo) / 4);
    errno = saved;
  }
  return finish(kGLD_gldGetRendererInfo, result);
}

/* Attributes that are followed by a value (the stock chooser's switch, and 70 and 128 from CGL). */
static int hasValue(uint32_t attribute) {
  switch (attribute) {
    case 2: case 3: case 7: case 8: case 11: case 12: case 13: case 14: case 55: case 56: case 70:
    case 84: case 128:
      return 1;
    default:
      return attribute >= 20 && attribute <= 26;
  }
}

#ifdef XENOS_GLD_APP
enum { kFsDoubleMode = 8 };          /* r50m: the double-buffer mode in a format's buffer-mode word (every format before r50l) */
static int fsDoubleMarked;           /* r50m: set when the chooser marked formats with it */
#endif

static uint32_t wrapChoose(ARGS) {
  uint32_t result;
  int saved = errno;
  if (b) {
    const uint32_t *attributes = (const uint32_t *)b;
    uint32_t words[kGLDAttributeWords];
    unsigned count = 0;
    while (count < kGLDAttributeWords && attributes[count]) {
      words[count] = attributes[count];
      count++;
      if (count < kGLDAttributeWords && hasValue(words[count - 1])) {
        words[count] = attributes[count];
        count++;
      }
    }
    line('A', names[kGLD_gldChoosePixelFormat], words, count);
  }
  errno = saved;
#ifdef XENOS_GLD_HYBRID
#ifdef XENOS_GLD_PRETEND
  /* the test program that pretends to be the compositor (step 4.3, g3-0): every request is taken as CoreGraphics' */
  if (a && b && compositorProgram && getenv("XENOS_PRETEND") && (!(XENOS_GLD_WS_ARM) || xenos_gld_display_arm())) {
#else
  if (a && b && compositorProgram && xenos_hybrid_is_compositor_list((const uint32_t *)b) && (!(XENOS_GLD_WS_ARM) || xenos_gld_display_arm())) {
#endif
    XenosGLDPixelFormat **list = (XenosGLDPixelFormat **)a;
    uint32_t words[3] = {0, 0, 0};
#if defined(XENOS_GLD_WINDOWSERVER) && !defined(XENOS_GLD_RECT)
    result = stock[kGLD_gldChoosePixelFormat](a, (uint32_t)(uintptr_t)xenos_hybrid_float_list, c, d, e, f, g, h);
#else                                    /* GLDriver: as s4a and s4b, also for GPU alone in WindowServer (step 4.3, G3) */
    result = stock[kGLD_gldChoosePixelFormat](a, (uint32_t)(uintptr_t)xenos_hybrid_stock_list, c, d, e, f, g, h);
#endif
    saved = errno;
    if (result == 0)
      words[1] = xenos_hybrid_prepare(*list, displayMask, &words[0]);
    words[2] = result;
    line('H', names[kGLD_gldChoosePixelFormat], words, 3);
    if (words[1]) {
      armed = 1;
    } else {                             /* nothing usable: the answer to the original request */
      if (result == 0 && *list)
        stock[kGLD_gldDestroyPixelFormat]((uint32_t)(uintptr_t)*list, 0, 0, 0, 0, 0, 0, 0);
      *list = NULL;
      errno = saved;
      result = stock[kGLD_gldChoosePixelFormat](PASS);
      saved = errno;
    }
    errno = saved;
  } else
#endif
#ifdef XENOS_GLD_APP
  if (appOn && xenos_gld_app_gpu_accelerated() && a && b) {
    /* r50e: the bit search: the list without AGL_ACCELERATED (73, kCGLPFAAccelerated the same number) to the stock chooser,
       the bit ORed into each format it returns; r50i: with `fsformat`, AGL_FULLSCREEN (54) dropped too (words[2] counts it);
       r50l: AGL_OFFSCREEN (53) put in its place */
    const uint32_t *attributes = (const uint32_t *)b;
    const uint32_t dropFs = xenos_gld_app_gpu_fsformat() ? 54 : 0xFFFFFFFFu;
    uint32_t list[kGLDAttributeWords + 1], words[3] = {0, 0, 0};
    unsigned i = 0, n = 0;
    while (i < kGLDAttributeWords && attributes[i]) {
      const uint32_t at = attributes[i++];
      const int value = hasValue(at) && i < kGLDAttributeWords;
      if (at == 73) { words[0]++; if (value) i++; continue; }
      if (at == dropFs) {            /* r50l (row 227 X1c b): AGL_OFFSCREEN (53) in its place: Apple's renderer takes the
                                        off-screen drawable that stands in for the full screen (r50k) only for an off-screen format */
        words[2]++;
        if (value) i++;
        list[n++] = 53;
        continue;
      }
      if (at == 5 && dropFs == 54) { words[2] += 0x10000; continue; }   /* r50l: AGL_DOUBLEBUFFER (5) dropped too: Apple's
                                        renderer attaches no off-screen drawable to a double-buffered format (G5, the control:
                                        the game's list with AGL_OFFSCREEN attaches only without it); counted in the high half */
      list[n++] = at;
      if (value) list[n++] = attributes[i++];
    }
    list[n] = 0;
    result = stock[kGLD_gldChoosePixelFormat](a, (uint32_t)(uintptr_t)list, c, d, e, f, g, h);
    saved = errno;
    if (result == 0) {
      XenosGLDPixelFormat *format = *(XenosGLDPixelFormat **)a;
      for (; format && words[1] < 64; words[1]++, format = (XenosGLDPixelFormat *)(uintptr_t)format->next) {
        format->flags |= xenos_gld_app_gpu_accelerated();
        /* r50m (row 227, after X1c (b) with r50l): the list asked for double buffer, which r50l took out (Apple's renderer
           attaches no off-screen drawable to a double-buffered format), and CGL then drops every format for the list's
           double buffer: the buffer-mode word gets the double-buffer mode (8, as every format had before r50l) for CGL's
           test, and wrapContext takes it off again during gldCreateContext */
        if (words[2] & 0x10000) { format->bufferModes |= kFsDoubleMode; fsDoubleMarked = 1; }
      }
    }
    line('H', "accelerated-choose", words, 3);   /* attributes 73 dropped, formats marked, attributes 54 dropped (r50i) */
    errno = saved;
  } else
#endif
  result = stock[kGLD_gldChoosePixelFormat](PASS);
  if (result == 0 && a) {
    const XenosGLDPixelFormat *format = *(const XenosGLDPixelFormat *const *)a;
    unsigned count;
    saved = errno;
    for (count = 0; format && count < 8; count++) {
      line('F', names[kGLD_gldChoosePixelFormat], (const uint32_t *)format, sizeof *format / 4);
      format = (const XenosGLDPixelFormat *)(uintptr_t)format->next;
    }
    errno = saved;
  }
  return finish(kGLD_gldChoosePixelFormat, result);
}

#ifdef XENOS_GLD_RECT
#include <mach/mach.h>
/* Step 4.3, r1: GLEngine gives the renderer's gldCreateContext the limits of the renderer to fill (its fifth argument; a
   16-bit field at +0xbc is the 2D limit, +0xc0 the rectangle limit, +0xc2 the cube limit). GLDriver leaves the rectangle
   limit 0, so GLEngine refuses rectangle textures (0x501). This build sets it to the 2D limit, logs both, and takes nothing else. */
static int readable(uint32_t address, void *to, uint32_t bytes) {
  vm_size_t got = 0;
  return address && vm_read_overwrite(mach_task_self(), address, bytes, (vm_address_t)to, &got) == KERN_SUCCESS && got == bytes;
}
static void raiseRectangleLimit(uint32_t limits) {
  uint16_t sizes[4];
  uint32_t words[6], flags = 0;
  if (!readable(limits + 0xbc, sizes, sizeof sizes) || !readable(limits + 0x124, &flags, 4)) {
    line('E', "rectangle-limits-unreadable", &limits, 1);
    return;
  }
  words[0] = limits; words[1] = sizes[0]; words[2] = sizes[1]; words[3] = sizes[2]; words[4] = sizes[3]; words[5] = flags;
  line('L', "limits-before", words, 6);
  if (sizes[2] == 0 && sizes[0] >= 64 && sizes[0] <= 8192) {
    *(volatile uint16_t *)(uintptr_t)(limits + 0xc0) = sizes[0];
    words[3] = *(volatile uint16_t *)(uintptr_t)(limits + 0xc0);
    line('L', "limits-after", words, 6);
  }
}
#endif

static uint32_t wrapContext(ARGS) {
  if (b) {
    int saved = errno;
    line('F', names[kGLD_gldCreateContext], (const uint32_t *)b, sizeof(XenosGLDPixelFormat) / 4);
    errno = saved;
  }
#ifdef XENOS_GLD_RECT
  {
    uint32_t result = stock[kGLD_gldCreateContext](PASS);
    int saved = errno;
#if XENOS_GLD_WS_ARM
    /* in WindowServer only for the compositor, and only once its format request was answered with a start */
    if (result == 0 && xenos_gld_is_compositor()) raiseRectangleLimit(e);
#else
    if (result == 0) raiseRectangleLimit(e);
#endif
    errno = saved;
    return finish(kGLD_gldCreateContext, result);
  }
#elif defined(XENOS_GLD_APP)
  {
    /* r50j (row 227 X1): CGL accepts a full-screen list once the formats carry bit 0x2 (`fsformat 0x2`), but Apple's
       renderer refuses a format with that bit (0x2712). The bit is taken off the record for this call only and put back
       after it, so CGL's record still says full screen. */
    XenosGLDPixelFormat *format = (XenosGLDPixelFormat *)(uintptr_t)b;
    const uint32_t fsBit = appOn && format ? (xenos_gld_app_gpu_fsformat() & format->flags) : 0;
    const uint32_t dbMode = fsBit && fsDoubleMarked ? (format->bufferModes & kFsDoubleMode) : 0;   /* r50m */
    uint32_t result;
    int saved;
    if (fsBit) format->flags &= ~fsBit;
    if (dbMode) format->bufferModes &= ~dbMode;
    result = stock[kGLD_gldCreateContext](PASS);
    saved = errno;
    if (fsBit) {
      const uint32_t words[3] = {fsBit, result, dbMode};
      format->flags |= fsBit;
      format->bufferModes |= dbMode;
      line('H', "fs-context", words, 3);
    }
    if (result == 0) xenos_gld_app_gpu_created(a);   /* r34: where GLEngine keeps the renderer context (xenos_app_engine.h) */
    errno = saved;
    return finish(kGLD_gldCreateContext, result);
  }
#else
  return finish(kGLD_gldCreateContext, stock[kGLD_gldCreateContext](PASS));
#endif
}

static uint32_t wrapDrawable(ARGS) {
#ifdef XENOS_GLD_DISPLAY
  /* Test programs only: an off-screen drawable with this mark stands in for the compositor's surface drawable
     (its own call, cglsAttachDrawable, needs a context of CoreGraphics; step 4.3, g2a). */
  if (b == 0x35 && getenv("XENOS_STANDIN")) {
    static const uint32_t surface[3] = {0, 0, 1};
    return finish(kGLD_gldAttachDrawable, xenos_gld_display_attach(stock[kGLD_gldAttachDrawable], a, surface, d));
  }
  if (b == 0x50)                         /* a surface: never given to the stock renderer (docs/gpu-tiger-gl-stack.md) */
    return finish(kGLD_gldAttachDrawable, xenos_gld_display_attach(stock[kGLD_gldAttachDrawable], a, (const uint32_t *)(uintptr_t)c, d));
#endif
#ifdef XENOS_GLD_HYBRID
  if (compositorProgram && b == kXenosDrawableSurface) {
    /* as for the display: it lets go of the old drawable and refuses */
    uint32_t words[3] = {kXenosDrawableSurface, kXenosDrawableDisplay, 0};
    uint32_t result = stock[kGLD_gldAttachDrawable](a, kXenosDrawableDisplay, 0, d, e, f, g, h);
    int saved = errno;
    words[2] = result;
    line('H', names[kGLD_gldAttachDrawable], words, 3);
    errno = saved;
    /* always refused, whatever the stock renderer says (GLEngine takes 0 to 4 as attached, 0x2720 as "try another") */
    return finish(kGLD_gldAttachDrawable, kXenosDrawableRefused);
  }
#endif
#ifdef XENOS_GLD_APP
  if (appOn && b == 0x36 && xenos_gld_app_gpu_fsformat()) {
    /* r50k (row 227): the full-screen drawable, which Apple's renderer refuses (X1b: 0x2715), answered with an off-screen
       drawable on the main display's own framebuffer (CPU memory that the platform's screen copy puts on the screen), as the
       display reports it now (AGL has captured it and switched its mode). The display functions are looked up with dlsym:
       no new import. The descriptor stays valid while the drawable is attached (one full-screen drawable at a time). */
    typedef uint32_t (*Display0)(void);
    typedef uint32_t (*Display1)(uint32_t);
    typedef void *(*DisplayAddress)(uint32_t);
    static uint32_t fsDrawable[4];
    const Display0 mainDisplay = (Display0)(uintptr_t)dlsym(RTLD_DEFAULT, "CGMainDisplayID");
    const Display1 wide = (Display1)(uintptr_t)dlsym(RTLD_DEFAULT, "CGDisplayPixelsWide");
    const Display1 high = (Display1)(uintptr_t)dlsym(RTLD_DEFAULT, "CGDisplayPixelsHigh");
    const Display1 rowBytes = (Display1)(uintptr_t)dlsym(RTLD_DEFAULT, "CGDisplayBytesPerRow");
    const Display1 bits = (Display1)(uintptr_t)dlsym(RTLD_DEFAULT, "CGDisplayBitsPerPixel");
    const DisplayAddress base = (DisplayAddress)(uintptr_t)dlsym(RTLD_DEFAULT, "CGDisplayBaseAddress");
    uint32_t words[8] = {0, 0, 0, 0, 0, 0, 0, 0}, result = 0x2715, display, w[4] = {0, 0, 0, 0};   /* 0x2715: refused */
    int saved;
    if (c) memcpy(words, (const void *)(uintptr_t)c, 16);   /* the full-screen drawable's first four words, as given */
    line('H', "fs-drawable given", words, 4);
    if (mainDisplay && wide && high && rowBytes && bits && base) {
      display = mainDisplay();
      if (xenos_app_fs_drawable(wide(display), high(display), rowBytes(display), bits(display),
                                (uint32_t)(uintptr_t)base(display), w)) {
        memcpy(fsDrawable, w, sizeof fsDrawable);
        result = stock[kGLD_gldAttachDrawable](a, 0x35, (uint32_t)(uintptr_t)fsDrawable, d, e, f, g, h);
      }
    }
    saved = errno;
    words[0] = a; words[1] = w[0]; words[2] = w[1]; words[3] = w[2]; words[4] = w[3]; words[5] = result;
    line('H', "fs-drawable", words, 6);
    if (result <= 4) xenos_gld_app_gpu_attach(a, 0x35, (uint32_t)(uintptr_t)fsDrawable);
    else xenos_gld_app_gpu_attach(a, 0, 0);
    errno = saved;
    return finish(kGLD_gldAttachDrawable, result);
  }
  if (appOn) {
    uint32_t result = stock[kGLD_gldAttachDrawable](PASS);
    int saved = errno;
    /* A1 (2026-12-13): GLEngine takes 0 to 4 as attached, and the stock renderer answers 2 for an attached drawable
       (docs/gpu-tiger-gl-stack.md, G1); until r13 only 0 counted here, so run 4's two drawables were dropped and no frame began */
    const uint32_t words[3] = {a, b, result};
    line('D', "app attach", words, 3);
    if (result <= 4) xenos_gld_app_gpu_attach(a, b, c);   /* the drawable the stock renderer took */
    else xenos_gld_app_gpu_attach(a, 0, 0);
#ifdef XENOS_GLD_SLOTS
    if (b == 0) xenos_gld_slots_report();   /* r26: a detach writes the slot counts (Chess quits without gldDestroyContext) */
#endif
    errno = saved;
    return finish(kGLD_gldAttachDrawable, result);
  }
#endif
  return finish(kGLD_gldAttachDrawable, stock[kGLD_gldAttachDrawable](PASS));
}

#ifdef XENOS_GLD_DRAW
static uint32_t wrapInitDispatch(ARGS) {
  uint32_t result = stock[kGLD_gldInitDispatch](PASS);
  int saved = errno;
  xenos_gld_draw_take(a, (uint32_t *)b);
  errno = saved;
  return result;
}

static uint32_t wrapUpdateDispatch(ARGS) {
  uint32_t result = stock[kGLD_gldUpdateDispatch](PASS);
  int saved = errno;
  xenos_gld_draw_take(a, (uint32_t *)b);
  errno = saved;
  return result;
}

static uint32_t wrapDestroyContext(ARGS) {
  int saved = errno;
  xenos_gld_draw_forget(a);
  errno = saved;
  return stock[kGLD_gldDestroyContext](PASS);
}
#endif

#ifdef XENOS_GLD_SLOTS
static uint32_t wrapInitDispatch(ARGS) {
  uint32_t result = stock[kGLD_gldInitDispatch](PASS);
  int saved = errno;
#ifdef XENOS_GLD_APP
  if (appOn)
#endif
  xenos_gld_slots_take(a, (uint32_t *)(uintptr_t)b);
  errno = saved;
  return result;
}

static uint32_t wrapUpdateDispatch(ARGS) {
  uint32_t result = stock[kGLD_gldUpdateDispatch](PASS);
  int saved = errno;
#ifdef XENOS_GLD_APP
  if (appOn)
#endif
  xenos_gld_slots_take(a, (uint32_t *)(uintptr_t)b);
  errno = saved;
  return result;
}

static uint32_t wrapDestroyContext(ARGS) {
  int saved = errno;
#ifdef XENOS_GLD_APP
  xenos_gld_app_forget(a);
  xenos_gld_app_gpu_forget(a);
#endif
  xenos_gld_slots_forget(a);
  errno = saved;
  return stock[kGLD_gldDestroyContext](PASS);
}
#endif

static uint32_t wrapTerminate(ARGS) {
  uint32_t i, result = stock[kGLD_gldTerminateLibrary](PASS);
  int saved = errno;
#ifdef XENOS_GLD_SLOTS
  xenos_gld_slots_report();
#endif
  for (i = 0; i < kGLDExports; i++) {
    uint32_t count = (uint32_t)counts[i];
    if (count)
      line('N', names[i], &count, 1);
  }
  logFile = -1;                          /* left open: another thread may be writing to it */
  errno = saved;
  return result;
}

static uint32_t refuseVersion(ARGS) {
  (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
  return 0;
}

static uint32_t refuse(ARGS) {
  (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
  return kGLDBadDisplay;
}

XenosGLDFunction xenos_gld_enter(uint32_t index, const uint32_t *args, uint32_t caller) {
  int saved = errno;
  XenosGLDFunction target;
  uint32_t count;
  int recordCall;
  pthread_once(&once, load);
#ifdef XENOS_GLD_HYBRID
  if (index == kGLD_gldInitializeLibrary)
    displayMask = args[2];
#endif
  count = (uint32_t)OSAtomicIncrement32(&counts[index]);
  recordCall = count <= XENOS_GLD_CALL_LINES;
#ifdef XENOS_GLD_FULL_SURFACE_LOG
  /* The WindowServer run pairs every surface attach with its return, under the process log limit. */
  if (index == kGLD_gldAttachDrawable && args[1] == kXenosDrawableSurface && xenos_gld_is_compositor())
    recordCall = 1;
#endif
  if (recordCall) {
    uint32_t words[9];
    words[0] = caller;
    memcpy(words + 1, args, 32);
    line('C', names[index], words, 9);
  } else if ((count & (count - 1)) == 0) {
    line('L', names[index], &count, 1);
  }
#ifdef XENOS_GLD_APP
  if (index != kGLD_gldUpdateDispatch)                 /* r48e: about 50 a frame (row 193); only the call table, never read by the build */
    xenos_gld_app_quiet();                             /* r48d: no GLD entry overlaps the queue's build */
#endif
#ifdef XENOS_GLD_DRAW
  if (strstr(names[index], "Texture") || index == kGLD_gldCreateContext || index == kGLD_gldAttachDrawable)
    xenos_gld_draw_call(index, args);
#endif
  if (!usable) {
    target = index == kGLD_gldGetVersion ? refuseVersion : refuse;
  } else {
    switch (index) {
      case kGLD_gldGetVersion: target = wrapVersion; break;
      case kGLD_gldGetRendererInfo: target = wrapRendererInfo; break;
      case kGLD_gldChoosePixelFormat: target = wrapChoose; break;
      case kGLD_gldCreateContext: target = wrapContext; break;
      case kGLD_gldAttachDrawable: target = wrapDrawable; break;
#if defined(XENOS_GLD_DRAW) || defined(XENOS_GLD_SLOTS)
      case kGLD_gldInitDispatch: target = wrapInitDispatch; break;
      case kGLD_gldUpdateDispatch: target = wrapUpdateDispatch; break;
      case kGLD_gldDestroyContext: target = wrapDestroyContext; break;
#endif
      case kGLD_gldTerminateLibrary: target = wrapTerminate; break;
      default: target = stock[index]; break;
    }
  }
#ifdef XENOS_GLD_TEST
  xenos_gld_trash();
#endif
  errno = saved;
  return target;
}
