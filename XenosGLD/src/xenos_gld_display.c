/*
 * xenos_gld_display.c
 * XenosGLD, the display build (GPU plan step 4.3, g2c): on GLRendererFloat, one update of the screen at a time through a
 * surface drawable (xenos_display.h). Compiled with XENOS_GLD_DRAW and XENOS_GLD_DISPLAY in xenos_gld_log.c. The test program
 * says in the environment what it may do:
 *   XENOS_DISPLAY  "refuse|check|show,UPDATES,PIXELS"    nothing without it
 *   XENOS_SCREEN   "ADDRESS,ROW BYTES,WIDTH,HEIGHT"      the mapped screen (a stand-in for XenonFramebufferTest's client)
 *   XENOS_SHAPE    "SEQUENCE,OPTIONS,X,Y,W,H;RX,RY,RW,RH;..."   instead of the query client, for runs without XenosAccel
 *   XENOS_FAULT    "late" or "refused"                    the GPU answers so, without being asked
 * and the GLD says in XENOS_SHOWN ("ADDRESS,WIDTH,HEIGHT,SOFTWARE ADDRESS,WHAT,WHY", numbers of xenos_display.h) which picture it put on the screen. Output on
 * standard error.
 *
 * Built with XENOS_GLD_WINDOWSERVER (step 4.3, G3) it is for WindowServer only: the limits come from the limits file
 * (xenos_gld_limits.h, XENOS_GLD_LIMIT_FILE), the screen from XenonFramebufferTest's window client, the picture begins as the
 * screen's pixels, and the log goes to /var/tmp/xenos-display.PID.log (at most 2 MB). Other programs get nothing of it.
 */
#include "xenos_gld_display.h"
#include "xenos_gld_draw.h"
#include "xenos_gpu_exec.h"
#ifdef XENOS_GLD_GPU_ALONE
#include "xenos_cpu_paint.h"
#include "xenos_gld_cpu.h"
#include "xenos_2d.h"
#endif
#ifdef XENOS_GLD_WINDOWSERVER
#include "xenos_gld_limits.h"
#include "../../include/XenosWindowAperture.h"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/time.h>
#include <unistd.h>
#include <sys/sysctl.h>
#ifndef XENOS_GLD_LIMIT_FILE
#define XENOS_GLD_LIMIT_FILE "/var/tmp/xenos-gld-limit"
#endif
/* C-05 (docs/gpu-c05-boot-plan.md, section 2.3): the permanent configuration, its off switch and the per-boot start count.
   Without the configuration file the one-start file above is taken as before. */
#ifndef XENOS_GLD_CONF_FILE
#define XENOS_GLD_CONF_FILE "/Library/OSX360/XenosGLD.conf"
#define XENOS_GLD_OFF_FILE "/Library/OSX360/GPU-OFF"
#define XENOS_GLD_STARTS_FILE "/var/tmp/xenos-gld-starts"
#endif
int xenos_gld_is_compositor(void);       /* xenos_gld_log.c */
#endif
#include "../../include/XenosSurfaceQuery.h"
#include <IOKit/IOKitLib.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

/* Where the renderer's context keeps GLEngine's state: GLRendererFloat +0xd8, GLDriver +0x0c (g1a). */
#ifdef XENOS_GLD_GPU_ALONE
enum { kSlots = 33, kContexts = 4, kFloatState = 0x0c };
#else
enum { kSlots = 33, kContexts = 4, kFloatState = 0xd8 };
#endif
#ifdef XENOS_GLD_GPU_ALONE
/* also read, draw and copy pixels: with GPU alone a drawing nobody here draws must be seen (step 4.3, r3d) */
static const uint8_t taken[kSlots] = {
  0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0};
#else
static const uint8_t taken[kSlots] = {
  0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0};
#endif
typedef struct { uint32_t plugin; XenosGLDFunction original[kSlots]; } Context;
static Context contexts[kContexts];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static XenosDisplay display;
static int ready;                       /* 0 not set up, 1 set up, 2 nothing may be done */
static uint32_t owner;                  /* the context whose drawable is ours now */
static io_connect_t queryPort;
static int queryTried;

#ifdef XENOS_GLD_WINDOWSERVER
/* The display's log: a file of its own, bounded. */
static int displayLog = -1;
static uint32_t logged;
static void say(const char *format, ...) {
  char text[600];
  va_list list;
  int length;
  if (displayLog < 0) return;
  va_start(list, format);
  length = vsnprintf(text, sizeof text, format, list);
  va_end(list);
  /* 16 MiB for the long modes (an unlimited show, direct composition: b06-4's direct log was cut at 2 MiB inside update 957,
     and the analysis then counted the cut as missing updates); 2 MiB otherwise. 128 bytes stay for one line that says where
     the log was cut, so the analysis knows the counts after it are not there (g3-log.py: "display log cut"). */
  const uint32_t limit = display.mode == XD_DIRECT || (display.mode == XD_SHOW && display.limitUpdates == XD_UNLIMITED_UPDATES)
                             ? 16u << 20 : 2u << 20;
  if (length <= 0 || length >= (int)sizeof text || logged > limit - 128u) return;     /* over: cut already */
  if (logged + (uint32_t)length > limit - 128u) {
    length = snprintf(text, sizeof text, "display: log cut at %u bytes\n", (unsigned)logged);
    if (length > 0) (void)write(displayLog, text, (size_t)length);
    logged = limit;                                    /* nothing more, and no second mark */
    return;
  }
  if (write(displayLog, text, (size_t)length) == length) logged += (uint32_t)length;
}
#define SAY(...) say(__VA_ARGS__)
static XenosLimits takenLimits;
static int limitsTaken;

/* Called by the hybrid before it answers CoreGraphics' format request: uses up one start of the limits file. 0: no start
   (no file, a wrong line, none left, not writable), and the hybrid must not answer, so that WindowServer has no GL at all. */
int xenos_gld_display_arm(void) {
  XenosLimitsReason reason;
  char path[64];
  pthread_mutex_lock(&lock);
  if (displayLog < 0) {
    int retry;
    snprintf(path, sizeof path, "/var/tmp/xenos-display.%d.log", (int)getpid());
    displayLog = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW, 0644);
    /* r11 (2026-12-12, starts 2 and 4: WindowServer got the PID of an earlier boot's log, and that boot had none): .PID.N.log */
    for (retry = 1; displayLog < 0 && errno == EEXIST && retry <= 9; retry++) {
      snprintf(path, sizeof path, "/var/tmp/xenos-display.%d.%d.log", (int)getpid(), retry);
      displayLog = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW, 0644);
    }
    if (displayLog >= 0) fcntl(displayLog, F_SETFD, FD_CLOEXEC);
  }
  if (!limitsTaken) {
    int mib[2] = {CTL_KERN, KERN_BOOTTIME};
    struct timeval booted;
    size_t size = sizeof booted;
    if (sysctl(mib, 2, &booted, &size, NULL, 0) != 0) booted.tv_sec = 0;
    reason = xenos_limits_take_conf(XENOS_GLD_CONF_FILE, XENOS_GLD_OFF_FILE, XENOS_GLD_STARTS_FILE, 0,
                                    (unsigned long)booted.tv_sec, &takenLimits);
    if (reason == XL_NO_FILE) {
      reason = xenos_limits_take(XENOS_GLD_LIMIT_FILE, &takenLimits);
    } else {
      SAY("display: configuration %s, boot %lu\n", XENOS_GLD_CONF_FILE, (unsigned long)booted.tv_sec);
    }
    SAY("display: limits: %s", xenos_limits_name(reason));
    if (reason == XL_OK) SAY(", mode %d, %u updates, %u pixels, %u starts were left", takenLimits.mode, (unsigned)takenLimits.updates, (unsigned)takenLimits.pixels, (unsigned)takenLimits.starts);
    SAY("\n");
    limitsTaken = reason == XL_OK;
  }
  pthread_mutex_unlock(&lock);
  return limitsTaken;
}
#else
#define SAY(...) fprintf(stderr, __VA_ARGS__)
#endif

extern kern_return_t IOAccelFindAccelerator(io_service_t framebuffer, io_service_t *accelerator, UInt32 *index);

static Context *find(uint32_t plugin, int make) {
  unsigned i;
  for (i = 0; i < kContexts; i++) if (contexts[i].plugin == plugin) return &contexts[i];
  for (i = 0; make && i < kContexts; i++) if (!contexts[i].plugin) { contexts[i].plugin = plugin; return &contexts[i]; }
  return NULL;
}

static int queryHook(void *c, uint32_t id, XenosShape *shape) {
  static uint8_t answer[4096];
  IOByteCount size = sizeof answer;
  const char *text = getenv("XENOS_SHAPE");
  (void)c;
  if (text) {                            /* a shape from the environment */
    XenosShape s;
    int at = 0;
    memset(&s, 0, sizeof s);
    if (id != 1 || sscanf(text, "%u,%u,%d,%d,%d,%d%n", &s.sequence, &s.options, &s.bounds.x, &s.bounds.y, &s.bounds.w, &s.bounds.h, &at) != 6) return 0;
    while (text[at] == ';' && s.count < XP_MAX_RECTS) {
      int n = 0;
      XenosRect *r = &s.rect[s.count];
      if (sscanf(text + at + 1, "%d,%d,%d,%d%n", &r->x, &r->y, &r->w, &r->h, &n) != 4) break;
      at += 1 + n;
      s.count++;
    }
    if (s.count == 0) return 0;
    *shape = s;
    return 1;
  }
  if (!queryTried) {
    /* the accelerator the display names (IOAccelTypes), as CoreGraphics finds it: XenosAccel is not in the matching list */
    io_service_t framebuffer = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("IOFramebuffer")), service = 0;
    UInt32 index = 0;
    kern_return_t kr;
    queryTried = 1;
    if (!framebuffer || IOAccelFindAccelerator(framebuffer, &service, &index) != KERN_SUCCESS || !service) {
      SAY("display: no accelerator\n");
    } else {
      kr = IOServiceOpen(service, mach_task_self(), kXenosSurfaceQueryClient, &queryPort);
      if (kr != KERN_SUCCESS) {
        SAY("display: no query client: 0x%08x\n", kr);
        queryPort = MACH_PORT_NULL;
      }
      IOObjectRelease(service);
    }
    if (framebuffer) IOObjectRelease(framebuffer);
  }
  if (queryPort == MACH_PORT_NULL) return 0;
  return IOConnectMethodScalarIStructureO(queryPort, kXenosSurfaceQueryMethod, 1, &size, (int)id, answer) == KERN_SUCCESS &&
         xenos_shape_read(answer, (uint32_t)size, shape);
}

static int gpuHook(void *c, const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out) {
#ifdef XENOS_GLD_LIVE_SCANOUT
  (void)c; (void)layers; (void)count; (void)before; (void)width; (void)height; (void)out;
  return XD_GPU_REFUSED;  /* the one scanout attempt is the only GPU work in this test build */
#else
  const char *fault = getenv("XENOS_FAULT");
  (void)c;
  if (fault && !strcmp(fault, "late")) return XD_GPU_LOST;
  if (fault && !strcmp(fault, "refused")) return XD_GPU_REFUSED;
#ifdef XENOS_GLD_GPU_ALONE
  if (getenv("XENOS_CPU")) return xenos_cpu_paint(layers, count, before, width, height, out);
#endif
  return xenos_gpu_exec(layers, count, before, width, height, out);
#endif
}

#ifdef XENOS_GLD_LIVE_SCANOUT
static int liveScanoutHook(void *context, uint32_t id, const XenosShape *shape, const XenosDisplayLayer *layer) {
  XenosShape current;
  uint32_t fence;
  const int x = shape->bounds.x;
  SAY("display: live scanout attempt surface %u, shape %u, (%d,%d) %d x %d\n", id, shape->sequence,
      shape->bounds.x, shape->bounds.y, shape->bounds.w, shape->bounds.h);
  if ((!display.liveDeferred && xenos_gpu_exec_live_seed() != XD_GPU_OK) ||
      xenos_gpu_exec_live_draw(layer, (uint32_t)x, &fence) != XD_GPU_OK) {
    SAY("display: live scanout failed before show\n");
    xenos_gpu_exec_scanout_release();
    return XD_LIVE_DONE;
  }
  if (!queryHook(context, id, &current) || current.sequence != shape->sequence ||
      !xenos_display_live_candidate(&current, layer, 1, x)) {
    SAY("display: live scanout failed because the shape changed\n");
    xenos_gpu_exec_scanout_release();
    return XD_LIVE_STALE;
  }
  if (display.livePair && !display.liveDeferred) {
    SAY("display: live scanout deferred fence %u for surface %u, shape %u\n", fence, id, shape->sequence);
    return XD_LIVE_MORE;
  }
  if (!xenos_gpu_exec_live_show(fence)) {
    SAY("display: live scanout failed to arm the flip for fence %u\n", fence);
    xenos_gpu_exec_scanout_release();
    return XD_LIVE_DONE;
  }
  SAY("display: live scanout armed fence %u for surface %u, shape %u\n", fence, id, shape->sequence);
  return XD_LIVE_DONE;
}
#endif

/* B-03 (roadmap): direct mode. The update's layers go into XenosGPU's screen surface, only inside the shape's rectangles; the
   first draw attaches it (the kernel seeds it with the desktop), a detach gives it up until the next draw. */
static const XenosScreen *screenHook(void *c);
static int directAttached, directAttachFailures;

/* B-09, simplest form (b05): what the waits did, the first five one by one, then one line per 100. "late": the update was not
   drawn before the scanout could reach its top row again (a frame of 1,125 lines of 14.8 us, as 1080p at 60 Hz, less the
   update's rows and the 16-line window; the time includes the fence wait's own delay, so it errs towards late). */
static struct { uint32_t n, done, timeouts, refused, late, split, waitUS, maxWaitUS, maxDrawnUS, notShown, still, overRefresh; } paced;

/* B-06, first form: the cache's counts every 200 direct updates (when = 0), at a give-up of the screen surface when they
   changed since the last line (when = 2; b03-6 ended with 191 updates and no line, since report() is not reached when
   WindowServer is stopped) and at the end (when = 1). */
static void cacheReport(int when) {
  static uint32_t composes, lastSeen = 0xffffffff;
  const XtcCounts *k = xenos_gpu_exec_cache_counts();
  if (!k) return;
  if (when == 0 && ++composes % 200 != 0) return;
  if (when == 2 && k->hits + k->misses + k->refused == lastSeen) return;
  lastSeen = k->hits + k->misses + k->refused;
  SAY("display: texture cache%s: %u hits, %u misses, %u refused, %u evictions; bands %u written, %u kept; %.1f MiB written, %.1f MiB kept\n",
      when == 1 ? " at the end" : when == 2 ? " at a give-up" : "", (unsigned)k->hits, (unsigned)k->misses, (unsigned)k->refused, (unsigned)k->evictions,
      (unsigned)k->bandsWritten, (unsigned)k->bandsKept, k->bytesWritten / 1048576.0, k->bytesKept / 1048576.0);
  SAY("display: texture cache storage: %u allocated, %u reused, pool %u in, %u released, no fit %u, not done %u; releases refused %u; "
      "misses same key %u, new key %u; misses by size (4K<<k) %u %u %u %u %u %u %u %u %u %u %u %u; evictions %u %u %u %u %u %u %u %u %u %u %u %u; "
      "alloc call %.2f s, map %.2f s\n",
      (unsigned)k->allocated, (unsigned)k->reused, (unsigned)k->pooled, (unsigned)k->poolReleased, (unsigned)k->poolNoFit,
      (unsigned)k->poolNotDone, (unsigned)k->releasesRefused, (unsigned)k->missSameKey, (unsigned)k->missNewKey,
      (unsigned)k->missBytes[0], (unsigned)k->missBytes[1], (unsigned)k->missBytes[2], (unsigned)k->missBytes[3], (unsigned)k->missBytes[4],
      (unsigned)k->missBytes[5], (unsigned)k->missBytes[6], (unsigned)k->missBytes[7], (unsigned)k->missBytes[8], (unsigned)k->missBytes[9],
      (unsigned)k->missBytes[10], (unsigned)k->missBytes[11],
      (unsigned)k->evictBytes[0], (unsigned)k->evictBytes[1], (unsigned)k->evictBytes[2], (unsigned)k->evictBytes[3], (unsigned)k->evictBytes[4],
      (unsigned)k->evictBytes[5], (unsigned)k->evictBytes[6], (unsigned)k->evictBytes[7], (unsigned)k->evictBytes[8], (unsigned)k->evictBytes[9],
      (unsigned)k->evictBytes[10], (unsigned)k->evictBytes[11], k->allocCallSeconds, k->allocMapSeconds);
  {
    const XenosTexLogCounts *g = xenos_gpu_exec_texlog_counts();
    if (g)
      SAY("display: texlog: %u uses, %u first; changed at the same revision %u, at a new one %u; unchanged at the same revision %u "
          "(%.1f MiB hashed), at a new one %u; last same-revision change: name %u picture 0x%08x revision %u (was %u), %u bands\n",
          (unsigned)g->uses, (unsigned)g->first, (unsigned)g->changedSame, (unsigned)g->changedNew, (unsigned)g->keptSame,
          g->keptSameBytes / 1048576.0, (unsigned)g->keptNew, (unsigned)g->lastName, (unsigned)g->lastPicture, (unsigned)g->lastRevision,
          (unsigned)g->lastWas, (unsigned)g->lastBands);
    if (g)
      SAY("display: texlog hash (r22): texels changed at the same revision %u, at a new one %u; equal at the same revision %u, "
          "at a new one %u; last same-revision change: name %u picture 0x%08x revision %u\n", (unsigned)g->hashChangedSame,
          (unsigned)g->hashChangedNew, (unsigned)g->hashKeptSame, (unsigned)g->hashKeptNew, (unsigned)g->hashLastName,
          (unsigned)g->hashLastPicture, (unsigned)g->hashLastRevision);
    if (xenos_compose_whole_textures)
      SAY("display: whole (r15): %u whole textures copied, %u layers shared a copy, %u left as parts\n",
          (unsigned)display.counts.wholeTaken, (unsigned)display.counts.wholeShared, (unsigned)display.counts.wholeNot);
    if (g)
      SAY("display: texlog misses (r14): %u copies of the CPU picture (%.1f MiB), %u textures held under another part (%.1f MiB), "
          "%u other (%.1f MiB; of them %u of a texture seen before, %.1f MiB)\n", (unsigned)g->missPicture, g->missPictureBytes / 1048576.0,
          (unsigned)g->missHeld, g->missHeldBytes / 1048576.0, (unsigned)g->missOther, g->missOtherBytes / 1048576.0,
          (unsigned)g->missOtherSeen, g->missOtherSeenBytes / 1048576.0);
  }
}
/* B-03's next form: the pointer holds (b07) and the lazy direct counts, at the end (when = 1) and at a give-up of the screen
   surface when they changed since the last line (when = 2; for the same reason as the cache's). g3-log.py reads the last. */
static void pointerReport(int when) {
  static uint32_t lastSeen = 0xffffffffu;
  const XenosPointerCounts *p = xenos_gpu_exec_pointer_counts();
  if (!p->holds && !p->refused) return;
  if (when == 2 && p->holds + p->refused == lastSeen) return;
  lastSeen = p->holds + p->refused;
  SAY("display: pointer holds (b07)%s: %u holds, %u taken, %u drawn again, %u at its next move, %u still hidden, %u odd, %u raced; "
      "%u refused (%u busy, last 0x%08x)%s\n", when == 2 ? " at a give-up" : "", (unsigned)p->holds, (unsigned)p->taken, (unsigned)p->drawn,
      (unsigned)p->nextMove, (unsigned)p->stillHidden, (unsigned)p->odd, (unsigned)p->raced, (unsigned)p->refused, (unsigned)p->busy,
      (unsigned)p->lastRefusal, p->off ? ", no longer asked" : "");
}
static void lazyReport(int when) {
  static uint32_t lastSeen = 0xffffffffu;
  const XenosDisplayCounts *c = &display.counts;
  const uint32_t seen = c->directGpuOnly + c->staleRefused + c->staleLater + c->surfaceReads + c->writeBacks + c->writeBackFailures +
                        c->staleEarly;
  if (!display.directLazy || (when == 2 && seen == lastSeen)) return;
  lastSeen = seen;
  SAY("display: lazy direct%s: %u updates without a CPU picture, stale refused %u, later %u; %u surface reads (%u failed), %u write-backs (%u failed); %u asked early\n",
      when == 2 ? " at a give-up" : "", (unsigned)c->directGpuOnly, (unsigned)c->staleRefused, (unsigned)c->staleLater,
      (unsigned)c->surfaceReads, (unsigned)c->surfaceReadFailures, (unsigned)c->writeBacks, (unsigned)c->writeBackFailures,
      (unsigned)c->staleEarly);
}
static void pacedReport(void) {
  const XenosPaceReport *p = &xenos_gpu_exec_pace;
  uint32_t rows, budgetUS;
  if (!p->waited) return;
  rows = p->bottom > p->top ? p->bottom - p->top : 0;
  budgetUS = rows + p->window < 1125 ? (1125 - rows - p->window) * 148 / 10 : 0;
  paced.n++;
  if (p->result == 0) paced.done++; else if (p->result == (int)kIOReturnTimeout) paced.timeouts++; else paced.refused++;
  if (p->notShown) paced.notShown++;
  if (p->still) paced.still++;
  if (p->drawnUS > budgetUS && !p->notShown) paced.late++;
  if (p->laterBatches) paced.split++;
  paced.waitUS += p->waitUS;
  if (p->waitUS > paced.maxWaitUS) paced.maxWaitUS = p->waitUS;
  if (p->drawnUS > paced.maxDrawnUS) paced.maxDrawnUS = p->drawnUS;
  /* b12: one line per update, for g3-log's criterion: a shown surface gets an update within one refresh (16,700 us) from the
     wait's return to its fence, or it can be seen half drawn (b11-6's Dock). Staging comes before the wait since b12. */
  if (!p->notShown && p->drawnUS > 16700) paced.overRefresh++;
  SAY("display: paced update: rows %u to %u, drawn %u us after the wait, staged %u us before it, %u batches%s\n",
      (unsigned)p->top, (unsigned)p->bottom, (unsigned)p->drawnUS, (unsigned)p->stagedUS, (unsigned)p->batches,
      p->notShown ? " (surface not shown yet)" : "");
  if (p->timed)
    SAY("display: staged parts: hash %u, write %u, alloc %u, free %u, arena %u us of %u\n", (unsigned)p->hashUS,
        (unsigned)p->writeUS, (unsigned)p->allocUS, (unsigned)p->releaseUS, (unsigned)p->arenaUS, (unsigned)p->stagedUS);
  if (paced.n <= 5)
    SAY("display: paced: rows %u to %u, wait 0x%x after %u us at line %u, drawn %u us later (budget %u), %u more batches\n",
        (unsigned)p->top, (unsigned)p->bottom, (unsigned)p->result, (unsigned)p->waitUS, (unsigned)p->line, (unsigned)p->drawnUS,
        (unsigned)budgetUS, (unsigned)p->laterBatches);
  if (paced.n % 100 == 0)
    SAY("display: paced %u: %u waited (%u before the surface was shown), %u timeouts (%u scan line still), %u refused, %u late, %u split; wait %u us on average, at most %u; drawn at most %u us, %u shown ones over one refresh\n",
        (unsigned)paced.n, (unsigned)paced.done, (unsigned)paced.notShown, (unsigned)paced.timeouts, (unsigned)paced.still, (unsigned)paced.refused, (unsigned)paced.late,
        (unsigned)paced.split, (unsigned)(paced.waitUS / paced.n), (unsigned)paced.maxWaitUS, (unsigned)paced.maxDrawnUS,
        (unsigned)paced.overRefresh);
}
static int directHook(void *c, int operation, const XenosDisplayLayer *layers, uint32_t count, const XenosShape *shape) {
  XenosRect clips[XP_MAX_RECTS];
  const XenosScreen *screen = screenHook(c);
  uint32_t i, fence = 0;
  int n, overlap = 0, r;
  if (operation == XD_DIRECT_STALE) return directAttached ? xenos_gpu_exec_screen_stale() : XD_GPU_REFUSED;   /* b06 */
  if (operation == XD_DIRECT_DETACH) {
    if (!directAttached) return XD_GPU_REFUSED;
    xenos_gpu_exec_screen_detach();
    directAttached = 0;
    SAY("display: direct: screen surface given up\n");
    cacheReport(2);
    lazyReport(2);
    pointerReport(2);
    return XD_GPU_OK;
  }
  if (screen == NULL) return XD_GPU_REFUSED;
  n = xenos_shape_clips(shape, screen->width, screen->height, clips, &overlap);
  if (n < 0) return XD_GPU_REFUSED;
  for (i = 0; overlap && i < count; i++) if (layers[i].layer.mode != XC_REPLACE) return XD_GPU_REFUSED;
  if (n == 0) return XD_GPU_OK;
  if (!directAttached) {
    r = xenos_gpu_exec_screen_attach();
    if (r != XD_GPU_OK) {
      if (directAttachFailures++ < 3) SAY("display: direct: screen surface attach failed (%d)\n", r);
      return r;
    }
    directAttached = 1;
    SAY("display: direct: screen surface attached\n");
  }
  r = xenos_gpu_exec_screen_compose_clipped(layers, count, shape->bounds.x, shape->bounds.y, clips, (uint32_t)n, &fence);
  pacedReport();
  cacheReport(0);
  if (r != XD_GPU_OK) return r;
  return fence ? xenos_gpu_exec_screen_present(fence) : XD_GPU_OK;
}

/* B-03's check (the referee in direct mode): when the file XENOS_DIRECT_CHECK exists after an update, the whole screen surface
   is read back and compared with Tiger's framebuffer, which holds the CPU pictures; the file is removed. Logged: pixels that
   differ (RGB) by more than 0 and by more than 2, the worst difference and the box around the differing pixels (the
   software cursor is only in the framebuffer); from b07-4 on also the box around those off by more than 2 alone (b07-4's
   box held 1,127 pixels off by 1 or 2, which D-01 allows anywhere, so it could not say where the 194 over 2 lay). */
#ifndef XENOS_DIRECT_CHECK
#define XENOS_DIRECT_CHECK "/var/tmp/xenos-direct-check"
#endif
/* b07-4b: the direct check in bands of rows. b07-4 and b07-4b compared a whole-surface read (seconds, through uncached
   memory) with the framebuffer read at another moment while the owner moved the mouse: the pointer showed in two places
   (194 and 195 pixels over 2, twice the arrow; b07-4b's 400 rows apart). Now each band is one moment: the framebuffer rows
   read (a), the surface's rows taken by one GPU copy (s), the framebuffer rows read again (b); a pixel that changed between
   a and b is moving and not judged (counted). A band with pixels over 2 is measured again after a pause, up to twice, so the
   kernel's re-present of the pointer (on its 15 ms timer) can catch up; a real difference stays and is judged. */
typedef struct {
  uint32_t over0, over2, worst, moving, rereads, bands;
  uint32_t left, top, right, bottom, left2, top2, right2, bottom2;
} XenosCheckCounts;
enum { kCheckBandRows = 64, kCheckTries = 3 };
static uint32_t checkBandCompare(const uint32_t *a, const uint32_t *b, const uint32_t *s, uint32_t width, uint32_t y0, uint32_t rows,
                                 XenosCheckCounts *c, int count) {
  uint32_t x, y, over2 = 0;
  for (y = 0; y < rows; y++)
    for (x = 0; x < width; x++) {
      const uint32_t i = y * width + x, p = s[i], q = b[i];
      uint32_t d = 0, k;
      if (((a[i] ^ b[i]) & 0xffffff) != 0) { if (count) c->moving++; continue; }
      for (k = 0; k < 24; k += 8) {
        const uint32_t u = p >> k & 255, v = q >> k & 255, e = u > v ? u - v : v - u;
        if (e > d) d = e;
      }
      if (d == 0) continue;
      if (d > 2) over2++;
      if (!count) continue;
      c->over0++;
      if (d > c->worst) c->worst = d;
      if (x < c->left) c->left = x;
      if (y0 + y < c->top) c->top = y0 + y;
      if (x + 1 > c->right) c->right = x + 1;
      if (y0 + y + 1 > c->bottom) c->bottom = y0 + y + 1;
      if (d > 2) {
        c->over2++;
        if (x < c->left2) c->left2 = x;
        if (y0 + y < c->top2) c->top2 = y0 + y;
        if (x + 1 > c->right2) c->right2 = x + 1;
        if (y0 + y + 1 > c->bottom2) c->bottom2 = y0 + y + 1;
      }
    }
  return over2;
}
/* All bands; buffers: 3 x width x bandRows words. XD_GPU_OK, or the snapshot's failure. */
static int checkBands(const volatile uint32_t *fb, uint32_t rowWords, uint32_t width, uint32_t height, uint32_t bandRows,
                      int (*snapshot)(const XenosRect *, uint32_t *), void (*pause)(void), uint32_t *buffers, XenosCheckCounts *c) {
  uint32_t *a = buffers, *b = buffers + width * bandRows, *s = buffers + 2 * width * bandRows, y0, x, y;
  memset(c, 0, sizeof *c);
  c->left = c->top = c->left2 = c->top2 = 0xffffffffu;
  for (y0 = 0; y0 < height; y0 += bandRows) {
    const uint32_t rows = height - y0 < bandRows ? height - y0 : bandRows;
    XenosRect band;
    int tries, r;
    band.x = 0; band.y = (int32_t)y0; band.w = (int32_t)width; band.h = (int32_t)rows;
    for (tries = 1; ; tries++) {
      for (y = 0; y < rows; y++) for (x = 0; x < width; x++) a[y * width + x] = fb[(y0 + y) * rowWords + x];
      if ((r = snapshot(&band, s)) != XD_GPU_OK) return r;
      for (y = 0; y < rows; y++) for (x = 0; x < width; x++) b[y * width + x] = fb[(y0 + y) * rowWords + x];
      if (tries == kCheckTries || checkBandCompare(a, b, s, width, y0, rows, c, 0) == 0) break;
      c->rereads++;
      pause();
    }
    (void)checkBandCompare(a, b, s, width, y0, rows, c, 1);
    c->bands++;
  }
  return XD_GPU_OK;
}
static void checkPause(void) { usleep(30000); }

static uint32_t checksLostSeen;
static int checkOwed;
static void directCheck(void) {
  const XenosScreen *screen = screenHook(NULL);
  XenosCheckCounts c;
  uint32_t *buffers;
  int r;
  if (display.lastCheckDone) {          /* b06: the lazy check asked for below ran with this update */
    SAY("display: direct check (stale framebuffer: the update's CPU picture against the surface): %s%u pixels differ, %u by more than 2, worst %u\n",
        display.lastCheckDone < 0 ? "read failed; " : "", (unsigned)display.lastCheckPixels, (unsigned)display.lastCheckOver2,
        (unsigned)display.lastCheckWorst);
    display.lastCheckDone = 0;
    display.checkNext = 0;
  }
  if (display.counts.checksLost != checksLostSeen) {   /* b17: a stale check dropped at a give-up (xenos_display.c) */
    checksLostSeen = display.counts.checksLost;
    checkOwed = 1;
    SAY("display: direct check: the stale check was dropped, the framebuffer written back at a give-up before it (%u so far); "
        "a check in its place at the next attached update\n", (unsigned)checksLostSeen);
  }
  if (!checkOwed) {
    if (access(XENOS_DIRECT_CHECK, F_OK) != 0) return;
    unlink(XENOS_DIRECT_CHECK);
  } else if (!directAttached) {
    return;                             /* b17: the owed check waits for an attached surface */
  }
  checkOwed = 0;
  if (display.stale) {                  /* surface and framebuffer differ by design: the next GPU-drawn update is checked */
    display.checkNext = 1;
    SAY("display: direct check: the framebuffer is stale; the next update drawn by the GPU is checked against its CPU picture\n");
    return;
  }
  if (!directAttached || screen == NULL || screen->width != 1920 || screen->height != 1080) {
    SAY("display: direct check: not possible (attached %d)\n", directAttached);
    return;
  }
  buffers = malloc(3u * 1920u * kCheckBandRows * 4u);
  if (buffers == NULL) return;
  r = checkBands((const volatile uint32_t *)screen->base, screen->rowBytes / 4, 1920, 1080, kCheckBandRows, xenos_gpu_exec_screen_read_rect,
                 checkPause, buffers, &c);
  free(buffers);
  if (r != XD_GPU_OK) {
    SAY("display: direct check: read back failed (%d)\n", r);
    return;
  }
  SAY("display: direct check: %u pixels differ, %u by more than 2, worst %u, box (%u, %u) %u x %u; over 2 in (%u, %u) %u x %u\n",
      (unsigned)c.over0, (unsigned)c.over2, (unsigned)c.worst, c.over0 ? (unsigned)c.left : 0, c.over0 ? (unsigned)c.top : 0,
      c.over0 ? (unsigned)(c.right - c.left) : 0, c.over0 ? (unsigned)(c.bottom - c.top) : 0, c.over2 ? (unsigned)c.left2 : 0,
      c.over2 ? (unsigned)c.top2 : 0, c.over2 ? (unsigned)(c.right2 - c.left2) : 0, c.over2 ? (unsigned)(c.bottom2 - c.top2) : 0);
  SAY("display: direct check bands: %u of %u rows each, %u pixels moving (not judged), %u bands measured again\n", (unsigned)c.bands,
      (unsigned)kCheckBandRows, (unsigned)c.moving, (unsigned)c.rereads);
}

#if defined(XENOS_GLD_WINDOWSERVER) && !defined(XENOS_GLD_PRETEND)
/* b06-4's fault (2026-12-04): IOFramebuffer's software pointer kept out of what the GLD reads and writes in the framebuffer.
   The shared cursor memory is read-only for the GLD (pointer-under guard, 18:36: SIGBUS on its lock), so XenosGPU does it
   (b07, xenos_gpu_exec_pointer_hold): held out before, drawn again after. Refused (a kernel before b07, the lock busy, a
   hold running) and the screen is used as before; the counts are in the report. */
static int pointerHook(const XenosRect *area, int hold) {
  int taken = 0;
  if (!hold) { xenos_gpu_exec_pointer_release(); return 0; }
  if (xenos_gpu_exec_pointer_hold(area, &taken) != XD_GPU_OK) return 0;
  if (taken && xenos_gpu_exec_pointer_counts()->taken % 100 == 1) {
    const XenosPointerCounts *p = xenos_gpu_exec_pointer_counts();
    SAY("display: pointer held out by XenosGPU %u times (%u holds, %u refused, %u drawn again, %u at its next move)\n",
        (unsigned)p->taken, (unsigned)p->holds, (unsigned)p->refused, (unsigned)p->drawn, (unsigned)p->nextMove);
  }
  return 1;
}

/* XenonFramebufferTest's window client, for WindowServer only (include/XenosWindowAperture.h): the linear framebuffer,
   uncached. Opened once. */
static const XenosScreen *screenHook(void *c) {
  static XenosScreen screen;
  static int tried;
  (void)c;
  if (!tried) {
    io_service_t framebuffer = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenonFramebufferTest"));
    io_connect_t port = MACH_PORT_NULL;
    vm_address_t address = 0;
    vm_size_t size = 0;
    kern_return_t kr = KERN_FAILURE;
    tried = 1;
    if (framebuffer) {
      kr = IOServiceOpen(framebuffer, mach_task_self(), kXenosWindowApertureClient, &port);
      if (kr == KERN_SUCCESS) kr = IOConnectMapMemory(port, kXenosWindowApertureMemory, mach_task_self(), &address, &size, kIOMapAnywhere);
    }
    SAY("display: window client 0x%08x, %lu bytes\n", (unsigned)kr, (unsigned long)size);
    if (kr == KERN_SUCCESS && size >= 1920u * 1080u * 4u) {
      screen.base = (volatile uint32_t *)address;
      screen.rowBytes = 1920 * 4;
      screen.width = 1920;
      screen.height = 1080;
      screen.pointer = pointerHook;
    }
    if (framebuffer) IOObjectRelease(framebuffer);
  }
  return screen.base ? &screen : NULL;
}
#else                                    /* test programs, also the pretend build (step 4.3, g3-2): a screen in memory */
static const XenosScreen *screenHook(void *c) {
  static XenosScreen screen;
  const char *text = getenv("XENOS_SCREEN");
  unsigned long base;
  (void)c;
  if (!text || sscanf(text, "%lx,%u,%u,%u", &base, &screen.rowBytes, &screen.width, &screen.height) != 4) return NULL;
  screen.base = (volatile uint32_t *)base;
  return &screen;
}
#endif

/* The lazy CPU path (step 4.3, after G4g): in show mode the CPU path draws only what the GPU part does not hold. Not in the
   G4 scanout test builds, whose one GPU attempt is not the display's GPU hook. */
#if defined(XENOS_GLD_GPU_ALONE) && !defined(XENOS_GLD_LIVE_SCANOUT) && !defined(XENOS_GLD_EAGER_CPU)
static double cpuUpdateSeconds;
static double now(void);
/* The catch-up counts as CPU work of the update, for the slow-CPU latch. */
static int timedPaint(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  const double begin = now();
  const int result = xenos_cpu_paint(layers, count, before, width, height, out);
  cpuUpdateSeconds += now() - begin;
  return result;
}
#endif

static void lazyCpu(void) {
#if defined(XENOS_GLD_GPU_ALONE) && !defined(XENOS_GLD_LIVE_SCANOUT) && !defined(XENOS_GLD_EAGER_CPU)
  display.cpuPaint = timedPaint;
  display.deferCpu = 1;
#if defined(XENOS_GLD_WINDOWSERVER) && !defined(XENOS_GLD_PRETEND)
  display.cpuLimitSeconds = 0.1;         /* h6: one update of more CPU work than this, and WindowServer draws by itself */
#endif
#endif
}

/* B-03's next form (b06, limits word "lazy"): the surface's old pixels for a catch-up while the framebuffer is stale (the
   drawn pointer lifted out of those rows first), clipped to the surface; outside it the picture stays as readUnread left it. */
static int surfaceReadHook(void *c, const XenosRect *b, uint32_t *out) {
  const XenosScreen *screen = screenHook(c);
  XenosRect r;
  uint32_t *part, y;
  int result;
  if (screen == NULL) return XD_GPU_REFUSED;
  r.x = b->x < 0 ? 0 : b->x; r.y = b->y < 0 ? 0 : b->y;
  r.w = (b->x + b->w > (int32_t)screen->width ? (int32_t)screen->width : b->x + b->w) - r.x;
  r.h = (b->y + b->h > (int32_t)screen->height ? (int32_t)screen->height : b->y + b->h) - r.y;
  if (r.w <= 0 || r.h <= 0) return XD_GPU_OK;
  if (xenos_gpu_exec_screen_lift((uint32_t)r.y, (uint32_t)(r.y + r.h)) != XD_GPU_OK) return XD_GPU_REFUSED;
  part = malloc((size_t)r.w * (size_t)r.h * 4);
  if (part == NULL) return XD_GPU_REFUSED;
  result = xenos_gpu_exec_screen_read_rect(&r, part);
  if (result == XD_GPU_OK)
    for (y = 0; y < (uint32_t)r.h; y++)
      memcpy(out + (size_t)(r.y - b->y + (int32_t)y) * (size_t)b->w + (size_t)(r.x - b->x), part + (size_t)y * (size_t)r.w, (size_t)r.w * 4);
  free(part);
  return result;
}
/* ... and the write-back before the surface is given up: the whole surface into Tiger's framebuffer, the pointer lifted, the
   rectangle of IOFramebuffer's own pointer left alone (its pixels are IOFramebuffer's). Slow for now: a GPU copy and two
   million uncached reads (to optimize later: the cached readback of h5). */
static double writeBackClock(void) {     /* seconds; the write-back's own time (b07-6b: "super slow" at the start) */
  struct timeval t;
  gettimeofday(&t, NULL);
  return (double)t.tv_sec + (double)t.tv_usec * 1e-6;
}
static int writeBackHook(void *c) {
  static uint32_t *whole;
  double begin, read, written;
  static const XenosRect all = {0, 0, 1920, 1080};
  const XenosScreen *screen = screenHook(c);
  XenosRect skip;
  uint32_t x, y;
  int held;
  if (screen == NULL || screen->base == NULL || screen->width != 1920 || screen->height != 1080) return XD_GPU_REFUSED;
  if (whole == NULL && (whole = malloc(1920u * 1080u * 4u)) == NULL) return XD_GPU_REFUSED;
  begin = writeBackClock();
  if (xenos_gpu_exec_screen_lift(0, screen->height) != XD_GPU_OK || xenos_gpu_exec_screen_read_back(whole) != XD_GPU_OK) return XD_GPU_REFUSED;
  read = writeBackClock();
  /* b07: the whole screen held, so IOFramebuffer's pointer is taken out and drawn again over the written pixels, saving them
     (closes b06's known limitation: its saved pixels were those of the moment it last drew). Without the hold its box is left
     alone, as in b06. */
  held = screen->pointer != NULL && screen->pointer(&all, 1);
  if (held || xenos_gpu_exec_screen_pointer_rect(&skip) != XD_GPU_OK) skip.x = skip.y = skip.w = skip.h = 0;   /* b07-6c: x, y were unset */
  for (y = 0; y < screen->height; y++) {
    volatile uint32_t *row = (volatile uint32_t *)screen->base + (size_t)y * (screen->rowBytes / 4);
    const int inSkip = skip.w > 0 && (int32_t)y >= skip.y && (int32_t)y < skip.y + skip.h;
    for (x = 0; x < screen->width; x++)
      if (!inSkip || (int32_t)x < skip.x || (int32_t)x >= skip.x + skip.w) row[x] = whole[y * 1920u + x];
  }
  if (held) screen->pointer(NULL, 0);
  written = writeBackClock();
  SAY("display: direct: framebuffer written back from the surface (%s; pointer box (%d, %d) %d x %d left alone)\n",
      held ? "pointer held" : "pointer not held", (int)skip.x, (int)skip.y, (int)skip.w, (int)skip.h);
  SAY("display: direct: write-back took %.1f ms (surface read %.1f ms, framebuffer written %.1f ms)\n", (written - begin) * 1000.0,
      (read - begin) * 1000.0, (written - read) * 1000.0);
  return XD_GPU_OK;
}

static int prepare(void) {
  static const XenosDisplayHooks hooks = {NULL, queryHook, gpuHook, screenHook, directHook, surfaceReadHook, writeBackHook};
#ifdef XENOS_GLD_WINDOWSERVER
  if (ready) return ready == 1;
  ready = 2;
  if (!xenos_gld_is_compositor() || !limitsTaken) return 0;
  xenos_display_init(&display, &hooks, (XenosDisplayMode)takenLimits.mode, takenLimits.updates, takenLimits.pixels);
#ifdef XENOS_GLD_LIVE_SCANOUT
  display.liveScanout = liveScanoutHook;
#ifdef XENOS_GLD_LIVE_PAIR
  display.livePair = 1;
#endif
#endif
  display.fromScreen = 1;
  if (takenLimits.paced) {
    xenos_gpu_exec_screen_pace(1);
    SAY("display: paced (B-09): each direct update waits until the scanout has passed its rows\n");
  }
  if (takenLimits.cache) {
    /* B-06, first form [guess: 48 MiB of the heap's 120 leaves room for the arena (24), the readback target (9) and others] */
    xenos_gpu_exec_screen_cache(1, 48u << 20);
    SAY("display: texture cache (B-06): GPU copies kept between updates, 48 MiB, every use hashed in bands of 16 rows\n");
  }
  if (takenLimits.priv) {
    xenos_gpu_exec_screen_private(1);
    SAY("display: private (b14): each direct update drawn into a private surface, then copied to the screen after the wait\n");
  }
  if (takenLimits.shrink) {
    xenos_compose_shrink_nearest = 1;
    SAY("display: shrink (B-04): nearest stretched copies that shrink are taken\n");
  }
  if (takenLimits.stagetime && takenLimits.cache) {
    xenos_gpu_exec_stagetime(1);
    SAY("display: stagetime: staging's parts per paced update (hash, write, alloc, free, arena), measurement only\n");
  }
  if (takenLimits.shear) {
    xenos_compose_shear = 1;
    SAY("display: shear (r16): textured quads of w 1 with sheared coordinates or off-pixel corners drawn as warps\n");
  }
  if (takenLimits.whole) {
    xenos_compose_whole_textures = 1;
    SAY("display: whole (r15): copies of textures up to %u texels staged whole, one key per texture and update\n",
        (unsigned)XC_WHOLE_MAX_TEXELS);
  }
  if (takenLimits.layers) {
    xenos_compose_max_layers = XC_MAX_LAYERS;
    SAY("display: layers (r14): up to %u layers per update in place of %u\n", (unsigned)XC_MAX_LAYERS, (unsigned)XC_DEFAULT_LAYERS);
  }
  if (takenLimits.reuse && takenLimits.cache) {
    xenos_gpu_exec_reuse(1);
    SAY("display: reuse (decision 21): evicted GPU storage kept in a pool and reused after its last wait completed\n");
  }
  if (takenLimits.doubles) {
    xtc_copy_doubles = 1;
    SAY("display: doubles (decision 16, route 2): rows into GPU memory through the floating-point registers where aligned\n");
  }
  if (takenLimits.texlog && takenLimits.cache) {
    xenos_gpu_exec_texlog(1);
    SAY("display: texlog (decision 16, route 3): the hash's changed bands against GLEngine's texture revision, logging only\n");
  }
  if (takenLimits.alphazero) {
    xenos_compose_alpha_zero = 1;
    SAY("display: alphazero (decision 16, route 1): linear one-to-one alpha-tested premultiplied copies taken without the test "
        "where every texel of alpha 0 has colour 0\n");
  }
#ifdef XENOS_GLD_GPU_ALONE
  if (takenLimits.pictures) {
    xenos_display_picture_layers = 1;
    SAY("display: pictures (B-05): drawings not understood become copies of the CPU picture\n");
  }
#endif
  lazyCpu();
  if (takenLimits.lazy && display.mode == XD_DIRECT && display.deferCpu && display.cpuPaint) {
    display.directLazy = 1;
    xenos_gpu_exec_screen_lazy(1);
    SAY("display: lazy (B-03's next form, b06): no CPU picture for GPU-drawn updates once XenosGPU agrees; pointer drawn by XenosGPU\n");
  } else if (takenLimits.lazy) {
    SAY("display: lazy asked, but this build has no lazy CPU path: off\n");
  }
  if (takenLimits.quick && display.directLazy) {
    display.slowQuick = 1;
    SAY("display: quick (decision 24): a new slow region's next update is its try; slow again, the waits from %u\n",
        (unsigned)XD_SLOW_WAIT_FIRST);
  } else if (takenLimits.quick) {
    SAY("display: quick asked, but lazy is off: off\n");
  }
  if (takenLimits.filter) {
    /* r11: C3's filter shader (closed by the owner, D-03, 2026-12-04), only when the line says "filter"; the 2D path's
       switch exists in the GPU-alone builds (direct) only */
#ifdef XENOS_GLD_GPU_ALONE
    xenos_2d_shader_filter = xenos_compose_shader_filter = 1;
    SAY("display: filter (r11): linear stretched copies drawn through C3's filter shader\n");
#else
    SAY("display: filter (r11) asked, but this build has no 2D path: off\n");
#endif
  }
  if (takenLimits.frac) {
    xenos_compose_fractional = 1;
    SAY("display: frac (r11): axis-aligned rectangles at fractional positions taken as stretched copies%s\n",
        takenLimits.filter ? "" : " (nearest and fills only: linear ones need \"filter\")");
  }
  if (takenLimits.warp) {
    /* r12: quads with w other than 1 (the Dock's genie) through the filter shader, so only together with "filter" */
    xenos_compose_warp = takenLimits.filter && xenos_compose_shader_filter;
    SAY("display: warp (r12): %s\n", xenos_compose_warp ? "quads with w other than 1 drawn row by row as the CPU path draws them"
                                                         : "asked, but filter is off: off");
  }
  if (display.mode == XD_DIRECT && !display.directLazy) {
    /* r11 (E2, 2026-12-12 23:45: without "lazy" the first update, the whole screen, took 7.3 s on the CPU path, became slow
       region 1, and the 995 updates after it were all refused): the first update made no region slow */
    display.slowFirstFree = 1;
    SAY("display: direct without lazy: every update is drawn by the CPU path too; the first update makes no slow region\n");
  }
#if defined(XENOS_GLD_GPU_ALONE) && (defined(XENOS_GLD_PRETEND) || defined(XENOS_GLD_SHADER_FILTER_ON))
  /* C3: linear stretched copies through the filter shader; the 2D path and the compose decision are switched together.
     c3c: in the pretend build (cpu-probe) only when asked (XENOS_SHADER_FILTER=1). c3d: always in the WindowServer variant
     built for it (GLDriverXenos-alonewsfilter); the other WindowServer builds never switch it on. */
  {
#ifdef XENOS_GLD_SHADER_FILTER_ON
    const int on = 1;
#else
    const char *filter = getenv("XENOS_SHADER_FILTER");
    const int on = filter && !strcmp(filter, "1");
#endif
    if (on) {
      xenos_2d_shader_filter = xenos_compose_shader_filter = 1;
      SAY("display: shader filter on (C3)\n");
    }
  }
#endif
  ready = 1;
  return 1;
#else
  const char *text = getenv("XENOS_DISPLAY");
  char mode[16];
  unsigned updates, pixels;
  if (ready) return ready == 1;
  ready = 2;
  if (!text || sscanf(text, "%15[a-z],%u,%u", mode, &updates, &pixels) != 3) return 0;
  xenos_display_init(&display, &hooks, !strcmp(mode, "show") ? XD_SHOW : !strcmp(mode, "check") ? XD_CHECK : !strcmp(mode, "direct") ? XD_DIRECT : XD_REFUSE,
                     updates, pixels);
  {
    const char *shrink = getenv("XENOS_SHRINK");      /* B-04: as the limits word "shrink" (the pretend build, cpu-probe) */
    if (shrink && !strcmp(shrink, "1")) {
      xenos_compose_shrink_nearest = 1;
      SAY("display: shrink (B-04): nearest stretched copies that shrink are taken\n");
    }
  }
  lazyCpu();
  ready = 1;
  return 1;
#endif
}

uint32_t xenos_gld_display_attach(XenosGLDFunction stock, uint32_t plugin, const uint32_t *parameters, uint32_t screen) {
  static uint32_t offscreen[4];
  XenosAttachReason reason;
  uint32_t answer;
  pthread_mutex_lock(&lock);
  owner = 0;
  if (!prepare() || !parameters) {
    pthread_mutex_unlock(&lock);
    return 0x2715;
  }
#ifdef XENOS_GLD_LIVE_REPEAT
  if (display.liveFinished && !display.liveNext && xenos_gpu_exec_live_second_armed()) {
    display.liveFinished = 0;
    display.liveNext = 1;
    SAY("display: live scanout second grant ready\n");
  }
#endif
  reason = xenos_display_attach(&display, parameters[2]);
#ifdef XENOS_GLD_WINDOWSERVER
  SAY("display: attach (%u, %u, %u), screen 0x%x: %s; shape %u: (%d, %d) %d x %d, %u rectangles, options 0x%x\n", (unsigned)parameters[0], (unsigned)parameters[1], (unsigned)parameters[2], (unsigned)screen,
      xenos_attach_name(reason), (unsigned)display.shape.sequence, (int)display.shape.bounds.x, (int)display.shape.bounds.y, (int)display.shape.bounds.w, (int)display.shape.bounds.h, (unsigned)display.shape.count, (unsigned)display.shape.options);
#endif
  if (reason != XD_TAKEN) {
    SAY("display: refused: %s\n", xenos_attach_name(reason));
    pthread_mutex_unlock(&lock);
    /* as the hybrid does: the stock renderer lets go of an old drawable, and refuses */
    stock(plugin, 0x36, 0, screen, 0, 0, 0, 0);
    return 0x2715;
  }
  offscreen[0] = display.width;
  offscreen[1] = display.height;
  offscreen[2] = display.width * 4;
  offscreen[3] = (uint32_t)(uintptr_t)display.picture;
  answer = stock(plugin, 0x35, (uint32_t)(uintptr_t)offscreen, screen, 0, 0, 0, 0);
  if (!xenos_display_stock(&display, answer)) {
    SAY("display: the stock renderer answered 0x%x\n", answer);
    pthread_mutex_unlock(&lock);
    return 0x2715;
  }
  owner = plugin;
  pthread_mutex_unlock(&lock);
  return answer;
}

#ifdef XENOS_GLD_GPU_ALONE
#include <sys/time.h>
/* What the CPU path drew, by kind (the log of what the compositor draws, and the times; step 4.3, G3). */
static struct { uint32_t drawings, pixels; double seconds; } cpuKinds[XCK_KINDS];
static double cpuUpdateSeconds;
static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return (double)t.tv_sec + (double)t.tv_usec * 1e-6;
}

#ifdef XENOS_GLD_WINDOWSERVER
/* Record the same metadata the two texture checks use, without reading any texels. */
static void logCpuTextures(const uint8_t *state, const uint8_t *const containers[XCD_UNITS], const char *stage) {
  unsigned unit;
  for (unit = 0; unit < XCD_UNITS; unit++) {
    const uint32_t target = xgs32(state + XGS_S_TARGETS + unit * XGS_S_UNIT);
    const uint8_t *container = containers[unit];
    if (target == XGS_TARGET_RECTANGLE && container) {
      XenosGLDTexture texture;
      xenos_gld_read_texture(container, &texture);
      SAY("display: CPU texture rejection (%s), unit %u: target 0x%x, container present, name %u, internal 0x%x, format 0x%x, type 0x%x, %ux%u, row %u pixels, picture %s\n",
          stage, unit, (unsigned)target, (unsigned)texture.name, (unsigned)texture.internal, (unsigned)texture.format, (unsigned)texture.type,
          (unsigned)texture.width, (unsigned)texture.height, (unsigned)texture.row, texture.picture ? "present" : "missing");
    } else {
      SAY("display: CPU texture rejection (%s), unit %u: target 0x%x, container %s\n",
          stage, unit, (unsigned)target, container ? "present" : "missing");
    }
  }
}
#endif

/* The CPU path draws the drawing into our picture at once, in GL's order (the GPU part collects it as well). */
static void cpuDraw(uint32_t slot, const uint32_t *args, uint32_t layersBefore) {
  static XenosCpuVertex v[XCD_MAX_VERTICES];
  const uint8_t *plugin = (const uint8_t *)(uintptr_t)args[0], *state = (const uint8_t *)(uintptr_t)xgs32(plugin + kFloatState);
  const uint8_t *containers[XCD_UNITS];
  XenosCpuState cs;
  XenosCpuReason decoded, reason;
  uint32_t count = args[2], i, q, quads;
  int u;
  if (!display.attached) return;
  for (u = 0; u < XCD_UNITS; u++) containers[u] = (const uint8_t *)(uintptr_t)xgs32(state + XGS_S_CONTAINER + u * XGS_S_CONTAINER_STEP);
  decoded = xenos_gld_read_cpu(state, containers, &cs);
  reason = decoded == XCD_OK ? xenos_cpu_check(&cs, slot == XC_SLOT_QUADS ? 4 : count) : decoded;
  if (reason == XCD_OK && slot == XC_SLOT_QUADS && (count % 4 != 0 || count > XCD_MAX_VERTICES)) reason = XCD_COUNT;
  if (reason != XCD_OK) {
    SAY("display: given up: slot %u, %u vertices: %s\n", (unsigned)slot, (unsigned)count, xenos_cpu_name(reason));
#ifdef XENOS_GLD_WINDOWSERVER
    if (reason == XCD_BAD_TEXTURE) logCpuTextures(state, containers, decoded == XCD_OK ? "rasterizer validation" : "GLEngine state");
#endif
    xenos_display_give_up(&display);
    return;
  }
  if (!xenos_display_cpu_needed(&display, layersBefore)) return;      /* the lazy CPU path: the GPU part holds it */
  if (display.broken) return;            /* the catch-up failed: given up */
  quads = slot == XC_SLOT_QUADS ? count / 4 : 1;
  {
  const XenosCpuKind kind = xenos_cpu_kind(&cs);
  const double begin = now();
  uint32_t written = 0;
  for (q = 0; q < quads; q++) {
    const uint32_t n = slot == XC_SLOT_QUADS ? 4 : count;
    for (i = 0; i < n; i++)
      xenos_gld_read_cpu_vertex(slot == XC_SLOT_POINTERS ? (const uint8_t *)(uintptr_t)((const uint32_t *)(uintptr_t)args[1])[i]
                                                         : (const uint8_t *)(uintptr_t)(args[1] + (q * 4 + i) * XGS_VERTEX_BYTES), &v[i]);
    {
      const XenosCpuTarget target = {display.picture, display.width, display.height};
      written += xenos_cpu_draw(&target, &cs, v, n, slot == XC_SLOT_QUADS ? 3 : 0);
    }
  }
  {
    const double spent = now() - begin;
    cpuKinds[kind].drawings++;
    cpuKinds[kind].pixels += written;
    cpuKinds[kind].seconds += spent;
    cpuUpdateSeconds += spent;
#ifdef XENOS_GLD_WINDOWSERVER
    SAY("display: cpu slot %u, %u vertices, %s, units %d%d%d, env %x/%x/%x %x/%x/%x, filter %x/%x, blend %d %x %x, alpha test %d %x %.3f, scissor %d, flat %d, "
        "texture %ux%u, %u pixels, %.0f us\n", (unsigned)slot, (unsigned)count, xenos_cpu_kind_name(kind), cs.unit[0].enabled, cs.unit[1].enabled, cs.unit[2].enabled,
        (unsigned)cs.unit[0].mode, (unsigned)cs.unit[1].mode, (unsigned)cs.unit[2].mode, (unsigned)cs.unit[0].combineRGB, (unsigned)cs.unit[1].combineRGB, (unsigned)cs.unit[2].combineRGB,
        (unsigned)cs.unit[0].texture.minFilter, (unsigned)cs.unit[0].texture.magFilter, cs.blend, (unsigned)cs.srcRGB, (unsigned)cs.dstRGB, cs.alphaTest, (unsigned)cs.alphaFunc, cs.alphaRef,
        cs.scissor, cs.flat, (unsigned)cs.unit[0].texture.width, (unsigned)cs.unit[0].texture.height, (unsigned)written, spent * 1e6);
#endif
  }
  }
}
#endif

static void collect(uint32_t slot, const uint32_t *args) {
  XenosGLDVertex v[4];
  XenosGLDState s;
  XenosGLDTexture t;
  const uint8_t *plugin = (const uint8_t *)(uintptr_t)args[0], *state, *object = NULL;
  uint32_t count = args[2], i, q;
#ifdef XENOS_GLD_GPU_ALONE
  const uint32_t layersBefore = display.layerCount;     /* for the lazy CPU path */
#endif
  if (slot != XC_SLOT_QUADS && slot != XC_SLOT_POLYGON && slot != XC_SLOT_POINTERS) {
#ifdef XENOS_GLD_WINDOWSERVER
    SAY("display: drawing slot %u, not collected\n", (unsigned)slot);
#endif
    xenos_display_refuse(&display, slot);
#ifdef XENOS_GLD_GPU_ALONE
    if (slot != 1 || args[1] != 0) {                 /* nobody else draws it (a clear of nothing excepted) */
      SAY("display: given up: slot %u\n", (unsigned)slot);
      xenos_display_give_up(&display);
    }
#endif
    return;
  }

  state = (const uint8_t *)(uintptr_t)xgs32(plugin + kFloatState);
  xenos_gld_read_state(state, &s);
  if (s.targets[0]) {
#ifdef XENOS_GLD_GPU_ALONE
    /* GLEngine's container of the bound rectangle texture of unit 0, from its own state (not from the renderer) */
    object = (const uint8_t *)(uintptr_t)xgs32(state + XGS_S_CONTAINER);
    if (object) xenos_gld_read_texture(object, &t);
#else
    object = (const uint8_t *)(uintptr_t)xgs32(plugin + XGS_C_TEXTURE0);
    if (object) xenos_gld_read_texture((const uint8_t *)(uintptr_t)xgs32(object) - XGS_T_STATE_OFFSET, &t);
#endif
  }
  if (count == 4 || (slot == XC_SLOT_QUADS && count % 4 == 0 && count <= 64)) {
    for (q = 0; q < count / 4; q++) {
      for (i = 0; i < 4; i++)
        xenos_gld_read_vertex(slot == XC_SLOT_POINTERS ? (const uint8_t *)(uintptr_t)((const uint32_t *)(uintptr_t)args[1])[q * 4 + i]
                                                         : (const uint8_t *)(uintptr_t)(args[1] + (q * 4 + i) * XGS_VERTEX_BYTES), &v[i]);
#ifdef XENOS_GLD_WINDOWSERVER
      const uint32_t had = display.compose.count, pendingHad = display.pendingDrawings;
#endif
      xenos_display_draw(&display, slot, v, 4, &s, object ? &t : NULL);
#ifdef XENOS_GLD_WINDOWSERVER
      /* ", stretched": the drawing became a stretched layer (C2; c2c and c2d count them); wrap and filter since B-04's shadows
         (b03-5's log could not say which wrap modes its refused stretched pieces had).
         b16 (2026-12-07, b21-ws): written only for a drawing the compositor refused or that became a picture layer (drawn by
         the CPU path). b21-ws's display log reached its 16 MiB budget after 1,324 updates with about 40 of these lines each;
         g3-log.py reads none of them, and the host studies need the refused and CPU-drawn ones. Logging only. */
      if (display.pendingDrawings != pendingHad || display.compose.reason != XC_OK)
      SAY("display: drawing slot %u (%.3f,%.3f) (%.3f,%.3f) (%.3f,%.3f) (%.3f,%.3f) w %.3f colour %.3f %.3f %.3f %.3f st %.2f,%.2f target %u env %08x %08x %08x blend %u %x %x scissor %u %u,%u,%u,%u texture %u %ux%u row %u format %x %x wrap %x %x filter %x %x: %s%s%s\n",
          (unsigned)slot, v[0].x, v[0].y, v[1].x, v[1].y, v[2].x, v[2].y, v[3].x, v[3].y, v[0].w, v[0].color[0], v[0].color[1], v[0].color[2], v[0].color[3], v[0].s, v[0].t,
          (unsigned)s.targets[0], (unsigned)s.env[0], (unsigned)s.env[2], (unsigned)s.env[4], (unsigned)s.blendOn, (unsigned)s.srcRGB, (unsigned)s.dstRGB, (unsigned)s.scissorOn,
          (unsigned)s.scissorX, (unsigned)s.scissorY, (unsigned)s.scissorW, (unsigned)s.scissorH, object ? (unsigned)t.name : 0, object ? (unsigned)t.width : 0, object ? (unsigned)t.height : 0,
          object ? (unsigned)t.row : 0, object ? (unsigned)t.format : 0, object ? (unsigned)t.type : 0,
          object ? (unsigned)t.wrapS : 0, object ? (unsigned)t.wrapT : 0, object ? (unsigned)t.minFilter : 0, object ? (unsigned)t.magFilter : 0,
          display.pendingDrawings != pendingHad ? "picture layer for " : "",
          xenos_compose_name(display.pendingDrawings != pendingHad ? display.lastPendingReason : display.compose.reason),
          display.compose.reason == XC_OK && display.compose.count > had ? (display.compose.layer[display.compose.count - 1].warp ? ", warp" : display.compose.layer[display.compose.count - 1].scaled ? ", stretched" : "") : "");
#endif
    }
  } else {
#ifdef XENOS_GLD_WINDOWSERVER
    SAY("display: drawing slot %u with %u vertices\n", (unsigned)slot, (unsigned)count);
#endif
    xenos_display_draw(&display, slot, v, 5, &s, NULL);
  }
#ifdef XENOS_GLD_GPU_ALONE
  cpuDraw(slot, args, layersBefore);     /* after the decision, which keeps the picture as it was before the first drawing */
  xenos_display_drawn(&display);         /* B-05: drawings not understood, now drawn by the CPU path, as copies of the picture */
#endif
}

static void shown(void) {
  XenosShownWhy why = XD_WHY_OK;
  const int drew = display.drew;
#ifdef XENOS_GLD_WINDOWSERVER
  const uint32_t compared = display.counts.compared, wrong = display.counts.wrongPixels, outside = display.counts.outside;
#endif
#ifdef XENOS_GLD_GPU_ALONE
  const double gpuBefore = xenos_gpu_exec_seconds[0] + xenos_gpu_exec_seconds[1] + xenos_gpu_exec_seconds[2];
  const uint32_t pixels = display.width * display.height, catchUps = display.counts.cpuCatchUps;
  xenos_gpu_exec_cached = 0;
#endif
  const XenosShown what = xenos_display_flush(&display, &why);
  const uint32_t *picture = what == XD_SHOWN_GPU && display.mode != XD_DIRECT ? display.gpuPicture : display.picture;
  char where[96];
  if (!drew) return;
#ifdef XENOS_GLD_GPU_ALONE
  SAY("display: update %u: CPU path %.1f ms\n", (unsigned)display.counts.taken, cpuUpdateSeconds * 1e3);
  /* the GPU path's own time (copy in, GPU, read back) and whether the lazy CPU path had to catch up; not with XENOS_CPU */
  SAY("display: update %u: GPU path %.1f ms for %u pixels%s%s\n", (unsigned)display.counts.taken,
      (xenos_gpu_exec_seconds[0] + xenos_gpu_exec_seconds[1] + xenos_gpu_exec_seconds[2] - gpuBefore) * 1e3, (unsigned)pixels,
      xenos_gpu_exec_cached ? " (cached)" : "", display.counts.cpuCatchUps != catchUps ? ", CPU caught up" : "");
  const int slow = xenos_display_cpu_time(&display, cpuUpdateSeconds);
  switch (slow) {
    case 1:
      SAY("display: update %u: CPU work %.1f ms, over %.0f ms: its region (%d, %d) %d x %d left to WindowServer (slow region %u of %u)\n",
          (unsigned)display.counts.taken, cpuUpdateSeconds * 1e3, display.cpuLimitSeconds * 1e3, (int)display.shape.bounds.x, (int)display.shape.bounds.y,
          (int)display.shape.bounds.w, (int)display.shape.bounds.h, (unsigned)display.slowRegions, (unsigned)XD_SLOW_REGIONS);
      break;
    case 5:
      SAY("display: update %u: CPU work %.1f ms, over %.0f ms: the first update, no slow region (r11)\n", (unsigned)display.counts.taken,
          cpuUpdateSeconds * 1e3, display.cpuLimitSeconds * 1e3);
      break;
    case 2:
      SAY("display: update %u: CPU work %.1f ms, over %.0f ms: no more updates taken (slow-CPU latch)\n", (unsigned)display.counts.taken,
          cpuUpdateSeconds * 1e3, display.cpuLimitSeconds * 1e3);
      break;
    case 3:
    case 4: {                              /* directLazy: a slow region tried again */
      const unsigned after = (unsigned)display.slowTriedAfter;
      const unsigned next = 2 * after > XD_SLOW_WAIT_MOST ? (unsigned)XD_SLOW_WAIT_MOST : 2 * after;
      if (slow == 3)
        SAY("display: update %u: slow region (%d, %d) %d x %d tried again after %u refusals: CPU work %.1f ms, under %.0f ms: region dropped\n",
            (unsigned)display.counts.taken, (int)display.slowTried.x, (int)display.slowTried.y, (int)display.slowTried.w,
            (int)display.slowTried.h, after, cpuUpdateSeconds * 1e3, display.cpuLimitSeconds * 1e3);
      else
        SAY("display: update %u: slow region (%d, %d) %d x %d tried again after %u refusals: CPU work %.1f ms, over %.0f ms: region kept (next try after %u)\n",
            (unsigned)display.counts.taken, (int)display.slowTried.x, (int)display.slowTried.y, (int)display.slowTried.w,
            (int)display.slowTried.h, after, cpuUpdateSeconds * 1e3, display.cpuLimitSeconds * 1e3, next);
      break;
    }
  }
  cpuUpdateSeconds = 0;
#endif
  SAY("display: update %u: %s (%s%s%s)\n", (unsigned)display.counts.taken, what == XD_SHOWN_GPU ? "GPU shown" : what == XD_SHOWN_SOFTWARE ? "software shown" : "nothing shown", xenos_why_name(why),
          why == XD_WHY_COMPOSE ? ": " : "", why != XD_WHY_COMPOSE ? "" : display.compose.reason != XC_OK ? xenos_compose_name(display.compose.reason) : "no memory for the texels");
#ifdef XENOS_GLD_WINDOWSERVER
  /* WindowServer can exit without destroying its last GL context, so log each GPU comparison at flush. */
  if (why == XD_WHY_CHECK || (what == XD_SHOWN_GPU && display.mode != XD_DIRECT))
    SAY("display: comparison %u: %u pixels, %u wrong, %u outside\n", (unsigned)display.counts.taken,
        (unsigned)(display.counts.compared - compared), (unsigned)(display.counts.wrongPixels - wrong), (unsigned)(display.counts.outside - outside));
  if ((why == XD_WHY_CHECK || (what == XD_SHOWN_GPU && display.mode != XD_DIRECT)) && display.counts.wrongPixels != wrong) {
    const int32_t *b = display.counts.wrongBox;
    const uint32_t *f = display.counts.wrongFirst;
    SAY("display: comparison %u: wrong within x %d..%d, y %d..%d (from the top); the first (%u,%u): GPU 0x%08x CPU 0x%08x, limit %u, under %u layers\n",
        (unsigned)display.counts.taken, (int)b[0], (int)b[2], (int)b[1], (int)b[3], (unsigned)f[0], (unsigned)f[1], (unsigned)f[2], (unsigned)f[3],
        (unsigned)f[4], (unsigned)f[5]);
  }
#endif
  if (display.mode == XD_DIRECT) directCheck();
  snprintf(where, sizeof where, "%lx,%u,%u,%lx,%u,%u", (unsigned long)picture, (unsigned)display.width, (unsigned)display.height, (unsigned long)display.picture, (unsigned)what, (unsigned)why);
  setenv("XENOS_SHOWN", where, 1);
}

static void report(void) {
  unsigned i, k;
  const XenosDisplayCounts *c = &display.counts;
  if (ready != 1) return;
  SAY("display: %u attaches, %u taken, shown: nothing %u, software %u, GPU %u; compared %u pixels, %u wrong in %u updates, %u outside\n", (unsigned)c->updates, (unsigned)c->taken,
          (unsigned)c->shown[0], (unsigned)c->shown[1], (unsigned)c->shown[2], (unsigned)c->compared, (unsigned)c->wrongPixels, (unsigned)c->wrongUpdates, (unsigned)c->outside);
  for (i = 1; i < XD_ATTACH_REASONS; i++) if (c->attach[i]) SAY("display: refused %u: %s\n", (unsigned)c->attach[i], xenos_attach_name((XenosAttachReason)i));
  for (i = 0; i < XD_WHY_REASONS; i++) if (c->why[i]) SAY("display: why %u: %s\n", (unsigned)c->why[i], xenos_why_name((XenosShownWhy)i));
  for (i = 0; i < XD_LIMITS; i++)
    for (k = 0; k < XD_DIFFERENCES; k++) if (c->differences[i][k]) SAY("display: limit %u, difference %u: %u pixels\n", i, k, (unsigned)c->differences[i][k]);
  SAY("display: seconds: copy in %.3f, GPU %.3f, read back %.3f\n", xenos_gpu_exec_seconds[0], xenos_gpu_exec_seconds[1], xenos_gpu_exec_seconds[2]);
  cacheReport(1);
  if (display.mode == XD_DIRECT)
    SAY("display: direct: %u updates drawn by the GPU, %u CPU pictures uploaded, screen surface given up %u times\n", (unsigned)c->direct,
        (unsigned)c->directUploads, (unsigned)c->directDetaches);
  pointerReport(1);
  lazyReport(1);
  SAY("display: lazy CPU path: %u drawings left to the GPU, %u catch-ups, %u updates shown by the GPU alone\n", (unsigned)display.counts.cpuDeferred,
      (unsigned)display.counts.cpuCatchUps, (unsigned)display.counts.gpuOnly);
  if (xenos_display_picture_layers)
    SAY("display: pictures (B-05): %u drawings taken as copies of the CPU picture, %u pixels\n", (unsigned)display.counts.pictureLayers,
        (unsigned)display.counts.picturePixels);
  if (xenos_compose_alpha_zero)
    SAY("display: alphazero (route 1): %u alpha-tested copies taken without the test, %u left to the CPU path (a texel of alpha 0 with colour)\n",
        (unsigned)display.counts.alphaZeroTaken, (unsigned)display.counts.alphaZeroCpu);
#ifdef XENOS_GLD_GPU_ALONE
  for (i = 0; i < XCK_KINDS; i++)
    if (cpuKinds[i].drawings)
      SAY("display: CPU path, %s: %u drawings, %u pixels, %.3f s, %.0f pixels per second\n", xenos_cpu_kind_name((XenosCpuKind)i), (unsigned)cpuKinds[i].drawings,
          (unsigned)cpuKinds[i].pixels, cpuKinds[i].seconds, cpuKinds[i].seconds > 0 ? cpuKinds[i].pixels / cpuKinds[i].seconds : 0.0);
#endif
}

static uint32_t drawn(uint32_t slot, const uint32_t *args) {
  Context *context;
  XenosGLDFunction original;
  uint32_t result;
  int mine;
  pthread_mutex_lock(&lock);
  context = find(args[0], 0);
  original = context ? context->original[slot] : NULL;
  mine = owner != 0 && args[0] == owner && ready == 1;
  if (mine && slot != 22 && slot != 23 && slot != 24) collect(slot, args);
  pthread_mutex_unlock(&lock);
#ifdef XENOS_GLD_GPU_ALONE
  /* the stock renderer has no rectangle textures: our drawings never reach it (step 4.3, r1) */
  result = mine && slot != 22 && slot != 23 && slot != 24 ? 0 : original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
#else
  result = original ? original(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]) : 0;
#endif
  if (mine && (slot == 22 || slot == 23 || slot == 24)) {
    pthread_mutex_lock(&lock);
    shown();
    pthread_mutex_unlock(&lock);
  }
  return result;
}

#define SHIM(n) static uint32_t shim##n(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) { \
  const uint32_t args[8] = {a, b, c, d, e, f, g, h}; return drawn(n, args); }
SHIM(1) SHIM(2) SHIM(3) SHIM(4) SHIM(6) SHIM(7) SHIM(8) SHIM(9) SHIM(10) SHIM(11) SHIM(12) SHIM(13) SHIM(14) SHIM(15) SHIM(16) SHIM(17)
SHIM(18) SHIM(19) SHIM(20) SHIM(21) SHIM(22) SHIM(23) SHIM(24) SHIM(28)
static const XenosGLDFunction shims[kSlots] = {
  NULL, shim1, shim2, shim3, shim4, NULL, shim6, shim7, shim8, shim9, shim10, shim11, shim12, shim13, shim14, shim15,
  shim16, shim17, shim18, shim19, shim20, shim21, shim22, shim23, shim24, NULL, NULL, NULL, shim28, NULL, NULL, NULL, NULL};

void xenos_gld_draw_take(uint32_t plugin, uint32_t *table) {
  Context *context;
  unsigned i;
  pthread_mutex_lock(&lock);
  context = find(plugin, 1);
  for (i = 0; context && table && i < kSlots; i++)
    if (taken[i] && table[i] && table[i] != (uint32_t)(uintptr_t)shims[i]) {
      context->original[i] = (XenosGLDFunction)(uintptr_t)table[i];
      table[i] = (uint32_t)(uintptr_t)shims[i];
    }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_forget(uint32_t plugin) {
  Context *context;
  unsigned i;
  int others = 0;
  pthread_mutex_lock(&lock);
  if (owner == plugin) owner = 0;
  if ((context = find(plugin, 0)) != NULL) memset(context, 0, sizeof *context);
  for (i = 0; i < kContexts; i++) others += contexts[i].plugin != 0;
  if (!others) {                         /* the last context */
    report();
    if (ready == 1) xenos_display_end(&display);
    xenos_gpu_exec_end();
    if (queryPort != MACH_PORT_NULL) IOServiceClose(queryPort);
    queryPort = MACH_PORT_NULL;
    ready = 2;
  }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_draw_call(uint32_t index, const uint32_t *args) {
  (void)index;
  (void)args;
}
