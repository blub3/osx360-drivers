/*
 * xenos-damage: measurements for the damage copy (GPU plan step 1.6 part 2, docs/gpu-driver-plan.md).
 * Reads only; changes nothing in the driver or on the screen.
 *
 *   xenos-damage gpu [samples]     share of samples with the GPU busy (RBBM_STATUS bit 31); root, XenosGPU loaded
 *   xenos-damage watch [seconds]   the screen refresh rectangles CoreGraphics reports, checked against changes
 *                                  in the framebuffer (8 x 8 tiles, every 4th row); run in the owner's session.
 *                                  XD_MODE=wait uses CGWaitForScreenRefreshRects in a thread, XD_MODE=events runs
 *                                  a Carbon event loop for the callbacks (which a plain tool does not receive).
 *                                  XD_DELAY=1 also measures how long after drawing the report arrives.
 *                                  XD_NOSCAN=1 leaves out the tile scan, which blocks the event thread and
 *                                  inflates the delay.
 *                                  XD_IGNORE=1 drops the reports (negative control). A tile counts as covered if
 *                                  a rectangle touches it, so a partly covered tile is not flagged.
 *
 * Build on the G5 (Mac OS X 10.5 with the 10.4 SDK):
 *   gcc -std=gnu99 -O2 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -I XenosGPU/src -framework IOKit -framework Carbon -o xenos-damage tools/gpu/xenos-damage.c
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <pthread.h>
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

/* ---- GPU busy share ---- */

static int cmdGPU(unsigned samples) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  io_connect_t connection = 0;
  if (service == 0 || IOServiceOpen(service, mach_task_self(), kXenosGPUDebugClientType, &connection) != KERN_SUCCESS) {
    fprintf(stderr, "cannot open XenosGPU's debug client (root, XenosGPU loaded?)\n");
    return 1;
  }
  unsigned busy = 0, f0 = 0, f1 = 0, x;
  IOConnectMethodScalarIScalarO(connection, kXenosGPUDebugStatistics, 0, 6, &f0, &x, &x, &x, &x, &x);
  double t0 = now();
  srandom((unsigned)t0);
  for (unsigned i = 0; i < samples; i++) {
    /* Random moments: the sleep is coarse, so a short random spin decorrelates it from the 15 ms present. */
    usleep(1000 + random() % 9000);
    double until = now() + (random() % 16000) / 1e6;
    while (now() < until) {
    }
    unsigned value = 0;
    if (IOConnectMethodScalarIScalarO(connection, kXenosGPUDebugReadRegister, 1, 1, 0x1740, &value) != KERN_SUCCESS) {
      fprintf(stderr, "register read failed\n");
      return 1;
    }
    busy += value >> 31;
  }
  double seconds = now() - t0;
  IOConnectMethodScalarIScalarO(connection, kXenosGPUDebugStatistics, 0, 6, &f1, &x, &x, &x, &x, &x);
  IOServiceClose(connection);
  printf("gpu: %u samples in %.1f s, busy in %u = %.1f%%, %.1f presents/s\n", samples, seconds, busy,
         100.0 * busy / samples, (f1 - f0) / seconds);
  return 0;
}

/* ---- Refresh rectangles against framebuffer changes ---- */

enum { kTile = 8, kMaxTilesX = 256, kMaxTilesY = 160, kMaxRects = 65536 };
typedef struct { double time; CGRect rect; } Report;

static Report gReports[kMaxRects];
static unsigned gReportCount, gLost, gCallbacks;
static double gArea;
static size_t gWidth, gHeight, gRowBytes;
static const unsigned char *gBase;
static uint32_t gHash[kMaxTilesY][kMaxTilesX];
static int gPending[kMaxTilesY][kMaxTilesX];          /* changed, waiting for a covering rectangle */
static double gPendingTime[kMaxTilesY][kMaxTilesX];
static double gLastScan, gScanSeconds;
static unsigned gScans, gChanged, gUncovered, gPrinted;
static CGPoint gPointer;

static void refreshed(CGRectCount count, const CGRect *rects, void *unused) {
  double t = now();
  gCallbacks++;
  for (CGRectCount i = 0; i < count; i++) {
    gArea += rects[i].size.width * rects[i].size.height;
    if (getenv("XD_IGNORE") != NULL) continue;      /* negative control: changes must then show as uncovered */
    if (gReportCount < kMaxRects) {
      gReports[gReportCount].time = t;
      gReports[gReportCount++].rect = rects[i];
    } else {
      gLost++;
    }
  }
}

/* XD_MODE=wait: the blocking API in its own thread. */
static unsigned gWaitErrors;
static CGError gWaitLast;
static void *waiter(void *unused) {
  for (;;) {
    CGRect *rects = NULL;
    CGRectCount count = 0;
    CGError error = CGWaitForScreenRefreshRects(&rects, &count);
    if (error != kCGErrorSuccess || rects == NULL) {
      gWaitLast = error;
      if (++gWaitErrors > 1000) return NULL;
      usleep(10000);
      continue;
    }
    refreshed(count, rects, NULL);
    CGReleaseScreenRefreshRects(rects);
  }
}

/* Delay: a thread polls two framebuffer rows every few ms and notes when they change (drawing on screen). */
enum { kMaxChanges = 4096, kProbeRows = 2 };
static const size_t kProbe[kProbeRows] = { 300, 500 };
static struct { double time; size_t row; } gChanges[kMaxChanges];
static unsigned gChangeCount;
static double gPollSlowest;
static void *prober(void *unused) {
  uint32_t last[kProbeRows] = { 0, 0 };
  int first = 1;
  for (;;) {
    double start = now();
    for (int r = 0; r < kProbeRows; r++) {
      const uint32_t *row = (const uint32_t *)(gBase + kProbe[r] * gRowBytes);
      uint32_t hash = 2166136261u;
      for (size_t x = 0; x < gWidth; x++) hash = (hash ^ row[x]) * 16777619u;
      if (!first && hash != last[r] && gChangeCount < kMaxChanges) {
        gChanges[gChangeCount].time = now();
        gChanges[gChangeCount++].row = kProbe[r];
      }
      last[r] = hash;
    }
    first = 0;
    if (now() - start > gPollSlowest) gPollSlowest = now() - start;
    usleep(2000);
  }
}

static int compareDouble(const void *a, const void *b) {
  double d = *(const double *)a - *(const double *)b;
  return d < 0 ? -1 : d > 0;
}

/* For each change on a probe row, the first report touching that row at or after it (within 2 s). */
static void printDelays(void) {
  static double delays[kMaxChanges];
  unsigned n = 0, none = 0;
  for (unsigned c = 0; c < gChangeCount; c++) {
    double found = -1;
    for (unsigned i = 0; i < gReportCount; i++) {
      CGRect r = gReports[i].rect;
      if (gReports[i].time >= gChanges[c].time - 0.02 && gReports[i].time < gChanges[c].time + 2 &&
          r.origin.y <= gChanges[c].row && r.origin.y + r.size.height > gChanges[c].row) {
        found = gReports[i].time - gChanges[c].time;
        break;
      }
    }
    if (found < -0.5) none++; else delays[n++] = found;
  }
  qsort(delays, n, sizeof delays[0], compareDouble);
  printf("delay: %u changes on the probe rows, %u never reported within 2 s", gChangeCount, none);
  if (n) printf("; report after drawing: median %.0f ms, 90%% %.0f ms, max %.0f ms", delays[n / 2] * 1000,
                delays[n * 9 / 10] * 1000, delays[n - 1] * 1000);
  printf(" (probe reads up to %.0f ms)\n", gPollSlowest * 1000);
}

static int covered(unsigned tx, unsigned ty, double from, double to) {
  CGRect tile = CGRectMake(tx * kTile, ty * kTile, kTile, kTile);
  for (unsigned i = gReportCount; i-- > 0;) {
    if (gReports[i].time < from) break;
    if (gReports[i].time <= to && CGRectIntersectsRect(gReports[i].rect, tile)) return 1;
  }
  return 0;
}

static void scan(CFRunLoopTimerRef timer, void *info) {
  double start = now();
  unsigned tilesX = (gWidth + kTile - 1) / kTile, tilesY = (gHeight + kTile - 1) / kTile;
  /* Tiles that changed in the last scan have had until now to be reported. */
  for (unsigned ty = 0; ty < tilesY; ty++) {
    for (unsigned tx = 0; tx < tilesX; tx++) {
      if (!gPending[ty][tx]) continue;
      gPending[ty][tx] = 0;
      if (covered(tx, ty, gPendingTime[ty][tx], start)) continue;
      float dx = tx * kTile + kTile / 2 - gPointer.x, dy = ty * kTile + kTile / 2 - gPointer.y;
      int nearPointer = dx * dx + dy * dy < 80 * 80;
      if (nearPointer) continue;
      gUncovered++;
      if (gPrinted++ < 20) printf("  uncovered tile (%u,%u) = pixels (%u,%u)\n", tx, ty, tx * kTile, ty * kTile);
    }
  }
  for (unsigned ty = 0; ty < tilesY; ty++) {
    for (unsigned tx = 0; tx < tilesX; tx++) {
      uint32_t hash = 2166136261u;
      for (size_t y = ty * kTile; y < (ty + 1) * kTile && y < gHeight; y += 4) {
        const uint32_t *row = (const uint32_t *)(gBase + y * gRowBytes) + tx * kTile;
        for (unsigned x = 0; x < kTile && tx * kTile + x < gWidth; x++) hash = (hash ^ row[x]) * 16777619u;
      }
      if (gScans > 0 && hash != gHash[ty][tx]) {
        gChanged++;
        gPending[ty][tx] = 1;
        gPendingTime[ty][tx] = gLastScan - 0.25;      /* changed after the previous scan began */
      }
      gHash[ty][tx] = hash;
    }
  }
  CGEventRef event = CGEventCreate(NULL);
  if (event != NULL) {
    gPointer = CGEventGetLocation(event);
    CFRelease(event);
  }
  gLastScan = start;
  gScanSeconds += now() - start;
  gScans++;
}

static int cmdWatch(double seconds) {
  CGDirectDisplayID display = CGMainDisplayID();
  gWidth = CGDisplayPixelsWide(display);
  gHeight = CGDisplayPixelsHigh(display);
  gRowBytes = CGDisplayBytesPerRow(display);
  gBase = CGDisplayBaseAddress(display);
  if (gBase == NULL || gWidth == 0 || gWidth > kMaxTilesX * kTile || gHeight > kMaxTilesY * kTile) {
    fprintf(stderr, "no readable framebuffer (%lux%lu at %p)\n", (unsigned long)gWidth, (unsigned long)gHeight, gBase);
    return 1;
  }
  const char *mode = getenv("XD_MODE");
  int wait = mode != NULL && !strcmp(mode, "wait");
  pthread_t thread;
  CGError error = wait ? (CGError)pthread_create(&thread, NULL, waiter, NULL)
                       : CGRegisterScreenRefreshCallback(refreshed, NULL);
  if (error != kCGErrorSuccess) {
    /* Tiger 10.4.11 returned 0x601560 here, no CGError value; whether callbacks arrive is the real test. */
    printf("watch: CGRegisterScreenRefreshCallback returned %d (0x%x), continuing\n", (int)error, (unsigned)error);
  }
  CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.5, 0.5, 0, 0, scan, NULL);
  if (getenv("XD_NOSCAN") == NULL) CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, kCFRunLoopDefaultMode);
  pthread_t probe;
  if (getenv("XD_DELAY") != NULL) pthread_create(&probe, NULL, prober, NULL);
  double t0 = now();
  if (mode != NULL && !strcmp(mode, "events")) {
    /* XD_MODE=events: a foreground process running the Carbon event loop, for the callback API. */
    ProcessSerialNumber psn = { 0, kCurrentProcess };
    OSStatus status = TransformProcessType(&psn, kProcessTransformToForegroundApplication);
    printf("watch: TransformProcessType %ld\n", (long)status);
    while (now() - t0 < seconds) {
      EventRef event;
      if (ReceiveNextEvent(0, NULL, 0.2, true, &event) == noErr) {
        SendEventToEventTarget(event, GetEventDispatcherTarget());
        ReleaseEvent(event);
      }
    }
  }
  while (now() - t0 < seconds) CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
  double took = now() - t0;
  if (!wait) CGUnregisterScreenRefreshCallback(refreshed, NULL);
  if (getenv("XD_DELAY") != NULL) printDelays();
  if (wait) printf("watch: wait errors %u, last %d\n", gWaitErrors, (int)gWaitLast);
  printf("watch: %.1f s, %lux%lu, %u callbacks, %u rectangles (%u lost), %.2f screens of reported area\n", took,
         (unsigned long)gWidth, (unsigned long)gHeight, gCallbacks, gReportCount, gLost, gArea / (gWidth * gHeight));
  printf("watch: %u scans of %.0f ms, %u changed tiles, %u uncovered outside the pointer\n", gScans,
         gScans ? 1000 * gScanSeconds / gScans : 0, gChanged, gUncovered);
  printf("watch: 66.7 presents/s would copy %.0f screens; reported area is %.3f%% of that\n", took * 66.7,
         100 * gArea / (gWidth * gHeight) / (took * 66.7));
  return 0;
}

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (argc > 1 && !strcmp(argv[1], "gpu")) return cmdGPU(argc > 2 ? strtoul(argv[2], NULL, 0) : 4000);
  if (argc > 1 && !strcmp(argv[1], "watch")) return cmdWatch(argc > 2 ? atof(argv[2]) : 60);
  fprintf(stderr, "usage: %s gpu [samples] | watch [seconds]\n", argv[0]);
  return 2;
}
