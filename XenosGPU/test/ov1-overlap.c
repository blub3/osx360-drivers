/*
 * ov1-overlap.c: the overlap test (decision 135; docs/gpusys-inflight2-kernel.md, section 6). A Tiger user program: it
 * loads nothing and changes nothing in the system. One process, one GPU client attached to the whole screen (as fs-test:
 * XenosGPUFullScreenTest true; as root), two threads:
 *   thread A, each frame: the long batch (FILLS whole-surface fills of its own 1920 x 1080 surface: frame N's drawing),
 *     then the copy of a 480 x 270 picture stretched onto the attached back buffer (the presenter's copy), then the
 *     signal "copy submitted" to B, then Present with the copy's fence (it returns once the frame is shown: the flip);
 *   thread B, on A's signal: small batches (BFILLS fills of its own 640 x 360 surface: frame N+1's first batches) back to
 *     back for B_MS (10) ms and, unless --b-strict, on until A's Present has returned (at most 100 ms), so that the flip
 *     falls inside B's window.
 * Every submit waits for the ring to drain under the command gate (XenosGPU_Submit.cpp, step 3): so each frame has
 * submissions that meet the ring not yet drained, and a flip (interrupts off, XenosGPU_Flip.cpp) while B's batches run on
 * the GPU: the condition the dm1 stop of 2026-12-29 15:23:28 may have needed (5 waits in 4 of 7 attaches there).
 *
 *   ov1-overlap --property   the keys, the screen's status and the drain numbers; attaches nothing; exit 0
 *   ov1-overlap run SECONDS [--fills N] [--b-ms MS] [--b-fills N] [--b-strict]
 *                            SECONDS 1 to 3600; FILLS 1 to 64 (8); B_MS 1 to 50 (10); BFILLS 1 to 8 (2)
 *
 * The kernel's own count of the waits is its line "full screen test drain (attach N)" at the detach; the program's own
 * numbers are the call times. A line every 600 frames shows that it still runs; a stop shows as the lines ending.
 * Exit 0: the run ended as planned (its time, or SIGINT, SIGTERM or SIGHUP) with no failed call and the desktop back;
 * 1: a call failed; 2: refused before anything was attached (no XenosGPU, XenosGPUFullScreenTest not true, the screen
 * not free, or a wrong argument).
 *
 * Build (G5, as fs-test):
 *   gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -I XenosGPU/test -o ov1-overlap XenosGPU/test/ov1-overlap.c \
 *       XenosGPU/src/XenosCommandCheck.c libxenos/xenos_client.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *       libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_bands.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include "xenos_client.h"
#include "XenosGPUProtocol.h"
#include "XenosFullScreen.h"
#include "ov1-batch.h"

enum { kSmallWidth = 640, kSmallHeight = 360, kCapMS = 100, kMaxSeconds = 3600, kMaxFills = 64, kMaxBFills = 8 };
enum { kFillBytes = 64 << 10, kCopyBytes = 8 << 10, kSmallBytes = 8 << 10, kScratchParts = 4 };
#define kPresentLimitMS 50.0

static double now(void) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0) mach_timebase_info(&base);
  return (double)mach_absolute_time() * base.numer / base.denom / 1e9;
}

static int byValue(const void *a, const void *b) {
  const double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

/* 1 true (or a number in *number), 0 false or another type, -1 absent, -2 no XenosGPU. As fs-test. */
static int property(const char *name, uint32_t *number) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  CFStringRef key;
  CFTypeRef value;
  SInt64 n = 0;
  int found;
  if (service == 0) return -2;
  key = CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingASCII);
  value = IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0);
  CFRelease(key);
  IOObjectRelease(service);
  if (value == NULL) return -1;
  found = 0;
  if (CFGetTypeID(value) == CFBooleanGetTypeID()) found = CFBooleanGetValue((CFBooleanRef)value) ? 1 : 0;
  else if (CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)value, kCFNumberSInt64Type, &n) &&
           n >= 0 && n <= 0xFFFFFFFF) {
    if (number != NULL) *number = (uint32_t)n;
    found = 1;
  }
  CFRelease(value);
  return found;
}

static void printProperty(const char *name) {
  uint32_t n = 0xFFFFFFFFu;
  const int found = property(name, &n);
  if (found == -2) printf("%s: no XenosGPU\n", name);
  else if (found == -1) printf("%s: absent\n", name);
  else if (n != 0xFFFFFFFFu) printf("%s: %u\n", name, n);
  else printf("%s: %s\n", name, found == 1 ? "true" : "false");
}

static uint32_t screenStatus(XenosClient *client) {
  uint32_t status = 9;
  if (xenos_fullscreen_status(client, &status) != KERN_SUCCESS) return 9;
  return status;
}

/* Call times in microseconds: counts below each edge, and above the last. */
static const double kEdges[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000, 50000, 100000 };
enum { kBins = sizeof kEdges / sizeof kEdges[0] + 1 };
typedef struct {
  uint32_t count[kBins], n;
  double max;
} Hist;

static void histAdd(Hist *h, double us) {
  uint32_t i = 0;
  while (i + 1 < kBins && us >= kEdges[i]) i++;
  h->count[i]++;
  h->n++;
  if (us > h->max) h->max = us;
}

static void histPrint(const char *name, const Hist *h) {
  uint32_t i;
  printf("ov1 run: %s: %u calls, the longest %.0f us; under 50 us %u", name, h->n, h->max, h->count[0]);
  for (i = 1; i + 1 < kBins; i++) printf(", %.0f to %.0f %u", kEdges[i - 1], kEdges[i], h->count[i]);
  printf(", over %.0f %u\n", kEdges[kBins - 2], h->count[kBins - 1]);
}

static void percentiles(const char *name, double *v, uint32_t n) {
  qsort(v, n, sizeof *v, byValue);
  if (n == 0) {
    printf("ov1 run: %s ms: none\n", name);
    return;
  }
  printf("ov1 run: %s ms: min %.2f, median %.2f, p90 %.2f, p99 %.2f, max %.2f\n", name, v[0], v[n / 2], v[n * 9 / 10],
         v[n * 99 / 100], v[n - 1]);
}

/* Between the threads: A's frame counts, under the lock. */
static struct {
  pthread_mutex_t lock;
  pthread_cond_t cond;
  uint32_t copied;   /* frames whose copy A has submitted */
  uint32_t shown;    /* frames whose Present has returned */
  int stop;
} gShared = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, 0, 0 };

static volatile sig_atomic_t gSignal;
static void onSignal(int sig) { gSignal = sig; }

static void stopAll(void) {
  pthread_mutex_lock(&gShared.lock);
  gShared.stop = 1;
  pthread_cond_broadcast(&gShared.cond);
  pthread_mutex_unlock(&gShared.lock);
}

typedef struct {
  XenosClient *client;
  XenosBuffer *buffer;
  uint32_t words;
  double ms;
  int strict;
  Hist submit;
  uint32_t submits, busy, failed, windows, inside, insideFirst, capped, mostInWindow;
  kern_return_t firstFailure;
} ThreadB;

static void *threadB(void *argument) {
  ThreadB *b = (ThreadB *)argument;
  uint32_t seen = 0;
  for (;;) {
    uint32_t frame, inWindow = 0;
    int firstChecked = 0;
    double t0;
    pthread_mutex_lock(&gShared.lock);
    while (!gShared.stop && gShared.copied == seen) pthread_cond_wait(&gShared.cond, &gShared.lock);
    if (gShared.stop) {
      pthread_mutex_unlock(&gShared.lock);
      break;
    }
    frame = seen = gShared.copied;
    pthread_mutex_unlock(&gShared.lock);
    b->windows++;
    t0 = now();
    for (;;) {
      uint32_t sequence = 0, reason = 0, word = 0;
      const double t = (now() - t0) * 1e3;
      int shown, stop;
      kern_return_t kr;
      double s0;
      pthread_mutex_lock(&gShared.lock);
      shown = gShared.shown >= frame;
      stop = gShared.stop;
      pthread_mutex_unlock(&gShared.lock);
      if (stop) break;
      if (t >= b->ms && !firstChecked) {
        firstChecked = 1;
        if (shown) b->insideFirst++;     /* the flip came inside the first B_MS ms */
      }
      if (t >= b->ms && (b->strict || shown)) {
        if (shown) b->inside++;          /* the flip came while B still submitted */
        break;
      }
      if (t >= kCapMS) {
        b->capped++;
        break;
      }
      s0 = now();
      kr = xenos_submit(b->client, b->buffer, 0, b->words, &sequence, &reason, &word);
      histAdd(&b->submit, (now() - s0) * 1e6);
      b->submits++;
      inWindow++;
      if (kr == kIOReturnBusy) {
        b->busy++;                       /* the kernel's drain wait gave up after 100 ms */
      } else if (kr != KERN_SUCCESS) {
        if (b->failed++ == 0) {
          b->firstFailure = kr;
          printf("B: submit 0x%08x (reason %u, word %u) in frame %u\n", kr, reason, word, frame);
        }
        stopAll();
        break;
      }
    }
    if (inWindow > b->mostInWindow) b->mostInWindow = inWindow;
  }
  return NULL;
}

static int verdict(const char *what, int code) {
  printf("ov1 run: %s\n", what);
  return code;
}

static int propertyMode(void) {
  XenosClient client;
  static const char *names[] = { "XenosGPUFullScreenTest", "XenosGPUFullScreenUser", "XenosGPUFullScreenWatchdogMS",
                                 "XenosGPUFullScreenFlipIdle", "XenosGPUSubmitWords", "XenosGPUDrainSubmits",
                                 "XenosGPUDrainWaited", "XenosGPUDrainBusy", "XenosGPUDrainLongestUS" };
  uint32_t i;
  for (i = 0; i < sizeof names / sizeof names[0]; i++) printProperty(names[i]);
  if (xenos_open(&client) != KERN_SUCCESS) {
    printf("screen status: no client\n");
    return 0;
  }
  printf("screen status: %u\n", screenStatus(&client));
  xenos_close(&client);
  return 0;
}

static int runMode(uint32_t seconds, uint32_t fills, uint32_t bMS, uint32_t bFills, int strict) {
  XenosClient client;
  XenosBuffer commands, copies, smallCommands, surfaceBuffer, smallBuffer, sourceBuffer, scratchBuffer;
  Xenos2DSurface surface, small, src;
  Xenos2DScratch scratch[kScratchParts];
  XenosCmd cmd;
  ThreadB b;
  pthread_t thread;
  Hist fillHist, copyHist;
  double *present, *copy, t0, back0, toDesktop = -1;
  uint32_t capacity, frames = 0, back = 0, fillWords, copyWords[2], limit, i, status, slow = 0, wrong = 0;
  const uint32_t buffers[2] = { kXenosGPUScreenAddress, 0x1F800000u };
  kern_return_t kr;
  int failed = 0, started = 0;
  char failure[160] = "";

  memset(&b, 0, sizeof b);
  memset(&fillHist, 0, sizeof fillHist);
  memset(&copyHist, 0, sizeof copyHist);
  if (property("XenosGPUFullScreenTest", NULL) != 1) return verdict("refused: XenosGPUFullScreenTest is not true", 2);
  if (xenos_open(&client) != KERN_SUCCESS) return verdict("refused: no GPU client", 2);
  status = screenStatus(&client);
  if (status != 0) {
    printf("screen status %u (0: the desktop, nobody attached)\n", status);
    xenos_close(&client);
    return verdict("refused: the screen is not free", 2);
  }
  capacity = seconds * 70 + 16;
  present = calloc(capacity, sizeof(double));
  copy = calloc(capacity, sizeof(double));
  {
    const uint32_t surfaceBytes = xenos_2d_surface_init(&surface, 0, kFsWidth, kFsHeight);
    const uint32_t smallBytes = xenos_2d_surface_init(&small, 0, kSmallWidth, kSmallHeight);
    const uint32_t sourceBytes = kOv1SourcePitch * ((kOv1SourceHeight + 31) & ~31u) * 4;
    if (present == NULL || copy == NULL || surfaceBytes == 0 || smallBytes == 0 ||
        xenos_alloc(&client, kFillBytes, &commands) != KERN_SUCCESS ||
        xenos_alloc(&client, kCopyBytes, &copies) != KERN_SUCCESS ||
        xenos_alloc(&client, kSmallBytes, &smallCommands) != KERN_SUCCESS ||
        xenos_alloc(&client, surfaceBytes, &surfaceBuffer) != KERN_SUCCESS ||
        xenos_alloc(&client, smallBytes, &smallBuffer) != KERN_SUCCESS ||
        xenos_alloc(&client, sourceBytes, &sourceBuffer) != KERN_SUCCESS ||
        xenos_alloc(&client, kScratchParts * XENOS_2D_SCRATCH, &scratchBuffer) != KERN_SUCCESS) {
      xenos_close(&client);
      return verdict("refused: GPU memory", 2);
    }
    xenos_2d_surface_init(&surface, surfaceBuffer.gpu, kFsWidth, kFsHeight);
    xenos_2d_surface_init(&small, smallBuffer.gpu, kSmallWidth, kSmallHeight);
    if (ov1_source(&src, sourceBuffer.gpu) == 0) {
      xenos_close(&client);
      return verdict("refused: the copy's source", 2);
    }
    for (i = 0; i < kScratchParts; i++) {
      scratch[i].gpu = scratchBuffer.gpu + i * XENOS_2D_SCRATCH;
      scratch[i].cpu = scratchBuffer.cpu + i * XENOS_2D_SCRATCH / 4;
    }
  }

  signal(SIGINT, onSignal);
  signal(SIGTERM, onSignal);
  signal(SIGHUP, onSignal);
  signal(SIGPIPE, SIG_IGN);
  kr = xenos_fullscreen_attach(&client, 0, &back);
  printf("attach 0x%08x, the first buffer 0x%08x\n", kr, back);
  if (kr != KERN_SUCCESS) {
    xenos_close(&client);
    return verdict("refused: the attach", 2);
  }
  /* The batches, recorded once the limit of the attached client is known. */
  limit = xenos_submit_words(&client);
  xenos_cmd_init(&cmd, (uint32_t *)commands.cpu, limit < kFillBytes / 4 ? limit : kFillBytes / 4);
  if (!ov1_fills(&cmd, &surface, &scratch[0], XENOS_2D_SCRATCH, fills, 0xFF102030u)) {
    snprintf(failure, sizeof failure, "FAIL: %u fills do not fit %u words", fills, limit);
    failed = 1;
  }
  fillWords = cmd.count;
  for (i = 0; i < 2 && !failed; i++) {
    xenos_cmd_init(&cmd, (uint32_t *)copies.cpu + i * (kCopyBytes / 8), kCopyBytes / 8);
    if (!ov1_copy(&cmd, buffers[i], &src, &scratch[1 + i])) {
      snprintf(failure, sizeof failure, "FAIL: the copy into 0x%08x does not fit", buffers[i]);
      failed = 1;
    }
    copyWords[i] = cmd.count;
  }
  xenos_cmd_init(&cmd, (uint32_t *)smallCommands.cpu, kSmallBytes / 4);
  if (!failed && !ov1_fills(&cmd, &small, &scratch[3], XENOS_2D_SCRATCH, bFills, 0xFF405060u)) {
    snprintf(failure, sizeof failure, "FAIL: %u small fills do not fit", bFills);
    failed = 1;
  }
  printf("ov1 run: limit %u words; the long batch %u fills of 1920 x 1080 (%u words); the copy %u x %u stretched (%u words); "
         "B: %u fills of %u x %u (%u words) for %u ms%s\n", limit, fills, fillWords, kOv1SourceWidth, kOv1SourceHeight,
         failed ? 0 : copyWords[0], bFills, kSmallWidth, kSmallHeight, cmd.count, bMS,
         strict ? " (strict)" : ", then on until the flip (at most 100 ms)");
  b.client = &client;
  b.buffer = &smallCommands;
  b.words = cmd.count;
  b.ms = bMS;
  b.strict = strict;
  if (!failed) {
    started = pthread_create(&thread, NULL, threadB, &b) == 0;
    if (!started) {
      snprintf(failure, sizeof failure, "FAIL: thread B");
      failed = 1;
    }
  }
  t0 = now();
  while (!failed && !gSignal && now() - t0 < seconds) {
    uint32_t sequence = 0, reason = 0, word = 0, next = 0, which;
    double s0, ms;
    int stop;
    pthread_mutex_lock(&gShared.lock);
    stop = gShared.stop;
    pthread_mutex_unlock(&gShared.lock);
    if (stop) break;                                   /* B failed */
    if (back != buffers[0] && back != buffers[1]) {
      snprintf(failure, sizeof failure, "FAIL: frame %u: the back buffer 0x%08x", frames, back);
      failed = 1;
      break;
    }
    which = back == buffers[1];
    fs_draw_linear(sourceBuffer.cpu, kOv1SourceWidth, kOv1SourceHeight, kOv1SourcePitch, frames);
    s0 = now();
    kr = xenos_submit(&client, &commands, 0, fillWords, &sequence, &reason, &word);
    histAdd(&fillHist, (now() - s0) * 1e6);
    if (kr != KERN_SUCCESS) {
      snprintf(failure, sizeof failure, "FAIL: frame %u: the long batch 0x%08x (reason %u, word %u)", frames, kr, reason, word);
      failed = 1;
      break;
    }
    s0 = now();
    kr = xenos_submit(&client, &copies, which * (kCopyBytes / 2), copyWords[which], &sequence, &reason, &word);
    ms = (now() - s0) * 1e3;
    histAdd(&copyHist, ms * 1e3);
    if (frames < capacity) copy[frames] = ms;
    if (kr != KERN_SUCCESS) {
      snprintf(failure, sizeof failure, "FAIL: frame %u: the copy 0x%08x (reason %u, word %u)", frames, kr, reason, word);
      failed = 1;
      break;
    }
    pthread_mutex_lock(&gShared.lock);
    gShared.copied = frames + 1;
    pthread_cond_broadcast(&gShared.cond);
    pthread_mutex_unlock(&gShared.lock);
    s0 = now();
    kr = xenos_fullscreen_present(&client, sequence, &next);
    ms = (now() - s0) * 1e3;
    pthread_mutex_lock(&gShared.lock);
    gShared.shown = frames + 1;
    pthread_mutex_unlock(&gShared.lock);
    if (kr != KERN_SUCCESS) {
      snprintf(failure, sizeof failure, "FAIL: frame %u: present 0x%08x after %.1f ms", frames, kr, ms);
      failed = 1;
      break;
    }
    if (frames < capacity) present[frames] = ms;
    if (ms > kPresentLimitMS) slow++;
    if (next == back && wrong++ < 3) printf("frame %u: the next buffer 0x%08x after 0x%08x\n", frames, next, back);
    back = next;
    frames++;
    if (frames % 600 == 0)
      printf("ov1: %u frames, %.0f s; B: %u submits, %u over 100 us, flips inside its window %u\n", frames, now() - t0,
             b.submits, b.submit.n - b.submit.count[0] - b.submit.count[1], b.inside);
  }
  {
    const double seconds = now() - t0;
    const uint32_t n = frames < capacity ? frames : capacity;
    if (gSignal) printf("ov1 run: signal %d\n", (int)gSignal);
    stopAll();
    if (started) pthread_join(thread, NULL);
    status = screenStatus(&client);
    back0 = now();
    kr = xenos_fullscreen_detach(&client);
    while (now() - back0 < 1.0) {
      if (screenStatus(&client) == 0) {
        toDesktop = (now() - back0) * 1e3;
        break;
      }
      usleep(1000);
    }
    printf("ov1 run: %u frames in %.1f s (%.1f a second); status before the detach %u, detach 0x%08x, the desktop back "
           "after %.1f ms\n", frames, seconds, seconds > 0 ? frames / seconds : 0, status, kr, toDesktop);
    percentiles("present (the wait for its flip)", present, n);
    printf("ov1 run: presents over %.0f ms: %u\n", kPresentLimitMS, slow);
    percentiles("the copy's submit (it waits for the long batch to drain)", copy, n);
    histPrint("the long batch's submit", &fillHist);
    histPrint("the copy's submit", &copyHist);
    histPrint("B's submit", &b.submit);
    printf("ov1 run: B: %u windows, %u submits (the most in one window %u), %u busy, %u failed\n", b.windows, b.submits,
           b.mostInWindow, b.busy, b.failed);
    printf("ov1 run: flips inside B's window: %u of %u frames; inside its first %u ms: %u; windows at the cap (100 ms): %u\n",
           b.inside, frames, bMS, b.insideFirst, b.capped);
  }
  xenos_free(&client, &scratchBuffer);
  xenos_free(&client, &sourceBuffer);
  xenos_free(&client, &smallBuffer);
  xenos_free(&client, &surfaceBuffer);
  xenos_free(&client, &smallCommands);
  xenos_free(&client, &copies);
  xenos_free(&client, &commands);
  xenos_close(&client);
  free(present);
  free(copy);
  if (failed) return verdict(failure, 1);
  if (b.failed) return verdict("FAIL: a submit of B failed", 1);
  if (toDesktop < 0) return verdict("FAIL: the desktop not back within 1 s of the detach", 1);
  return verdict("DONE", 0);
}

static int number(const char *text, uint32_t low, uint32_t high, uint32_t *out) {
  char *end;
  const unsigned long n = strtoul(text, &end, 10);
  if (*text == 0 || *end != 0 || n < low || n > high) return 0;
  *out = (uint32_t)n;
  return 1;
}

int main(int argc, char **argv) {
  uint32_t seconds = 0, fills = 8, bMS = 10, bFills = 2;
  int strict = 0, i;
  setvbuf(stdout, NULL, _IOLBF, 0);
  if (argc == 2 && strcmp(argv[1], "--property") == 0) return propertyMode();
  if (argc < 3 || strcmp(argv[1], "run") != 0 || !number(argv[2], 1, kMaxSeconds, &seconds)) goto usage;
  for (i = 3; i < argc; i++) {
    if (strcmp(argv[i], "--b-strict") == 0) strict = 1;
    else if (i + 1 < argc && strcmp(argv[i], "--fills") == 0 && number(argv[i + 1], 1, kMaxFills, &fills)) i++;
    else if (i + 1 < argc && strcmp(argv[i], "--b-ms") == 0 && number(argv[i + 1], 1, 50, &bMS)) i++;
    else if (i + 1 < argc && strcmp(argv[i], "--b-fills") == 0 && number(argv[i + 1], 1, kMaxBFills, &bFills)) i++;
    else goto usage;
  }
  return runMode(seconds, fills, bMS, bFills, strict);
usage:
  fprintf(stderr, "usage: ov1-overlap --property\n"
                  "       ov1-overlap run SECONDS [--fills N] [--b-ms MS] [--b-fills N] [--b-strict]\n");
  return 2;
}
