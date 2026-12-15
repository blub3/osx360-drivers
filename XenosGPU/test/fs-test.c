/*
 * fs-test.c: the program of the full-screen test (docs/gpusys-fullscreen-test-plan.md; XenosGPU/src/XenosFullScreen.h has
 * the kernel's rules). Tiger, as root (user: as the login user), on a boot whose XenosGPU has XenosGPUFullScreenTest true
 * (a test archive only).
 *
 *   fs-test --property        reads XenosGPUFullScreenTest, XenosGPUScreenTest and XenosGPUFullScreenWatchdogMS
 *   fs-test short [FRAMES]    FRAMES frames (600) with the bar, then a detach
 *   fs-test long SECONDS      frames with the bar for SECONDS (1 to 3600), then a detach
 *   fs-test compare [FRAMES]  FRAMES frames (600), each in one colour, the kernel reading each back before its flip (its
 *                             counts are in its "full screen test off" line in system.log)
 *   fs-test kill [ROUNDS]     ROUNDS rounds (10): a child process draws; after its 120th frame it is killed (SIGKILL); the
 *                             time until ScreenStatus is 0 (the desktop's buffer shows the desktop again)
 *   fs-test stall             a child attaches, presents one frame and stops; the time until ScreenStatus is 0 (the
 *                             watchdog); then the child's Present and a frame into its old buffer must both be refused
 *   fs-test copy [FRAMES]     (fs2) FRAMES frames (300) with the bar, each drawn by the CPU into a linear 1920 x 1080
 *                             source in this program's own allocation and copied by the GPU into the buffer not shown:
 *                             the game's path, a frame of Apple's renderer (gpu's note of 2026-12-15 17:24)
 *   fs-test scaled [FRAMES]   (fs2) the same from a 960 x 540 source, stretched by the GPU to the whole screen
 *   fs-test memcpy [FRAMES] [WIDTH]  (fs4) as copy (WIDTH 1920) or scaled (960), but the CPU draws in ordinary memory and
 *                             copies the finished frame into the source with one memcpy, timed apart: what a GLD pays to
 *                             hand a frame of Apple's renderer to the GPU
 *   fs-test again [FRAMES]    (fs4) FRAMES frames (300), no present past the watchdog (the desktop comes back), then the
 *                             same client attaches again, draws FRAMES frames and detaches (a game's long load)
 *   fs-test user [FRAMES]     (fs4) as short, but as the login user, not root: needs XenosGPU 0.0.6d6's key
 *                             XenosGPUFullScreenUser (a console user's process may attach)
 *
 * The screen calls are libxenos' named full-screen calls (xenos_fullscreen_*, from fs4).
 *
 * A frame: fs-frame.h, recorded into the buffer not shown (the attach's and each present's answer), submitted, then
 * Present with its fence, which returns once the frame is shown (fs3: the kernel waits for the fence and the blank; with
 * FS_TEST_WAIT=1 fs-test first waits for the fence itself, as in row 173). Each mode prints its numbers and "fs-test MODE: PASS" or "FAIL" by
 * the limits below (the queue row's criteria); exit 0 PASS, 1 FAIL, 2 refused before anything was attached (not root, no
 * XenosGPU, XenosGPUFullScreenTest not true, or the screen surface not free).
 *
 * Build (G5, as gs1-submit):
 *   gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -I XenosGPU/test -o fs-test XenosGPU/test/fs-test.c \
 *       XenosGPU/src/XenosCommandCheck.c libxenos/xenos_client.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *       libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include "xenos_client.h"
#include "XenosGPUProtocol.h"
#include "XenosFullScreen.h"
#include "fs-frame.h"

/* The limits (the queue row's criteria). */
#define kDetachLimitMS   50.0    /* short and long: the desktop back after the detach */
#define kKillLimitMS     100.0   /* kill: the desktop back after SIGKILL */
#define kStallSlackMS    300.0   /* stall: the desktop back at most this long after the watchdog's time */
#define kStallEarlyMS    50.0    /* stall: and not earlier than the watchdog's time less this */
#define kPresentLimitMS  50.0    /* every frame's Present (the wait for its blank) */
enum { kKillFrame = 120, kCommands = 64 << 10, kAllocBytes = (64 << 10) + XENOS_2D_SCRATCH };

static double now(void) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0) mach_timebase_info(&base);
  return (double)mach_absolute_time() * base.numer / base.denom / 1e9;
}

static int byValue(const void *a, const void *b) {
  const double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

/* 1 true, 0 false or another type, -1 absent, -2 no XenosGPU. A number: *number. */
static int property(const char *name, uint32_t *number) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  CFStringRef key;
  CFTypeRef value;
  SInt64 n = 0;
  int found = -1;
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

static uint32_t watchdogMS(void) {
  uint32_t value = 0;
  return xenosFullScreenWatchdogMS(property("XenosGPUFullScreenWatchdogMS", &value) == 1, value);
}

static uint32_t screenStatus(XenosClient *client) {
  uint32_t status = 9;
  if (xenos_fullscreen_status(client, &status) != KERN_SUCCESS) return 9;
  return status;
}

/* Polls ScreenStatus every millisecond until 0; seconds from t0, or -1 after limitS. */
static double untilDesktop(XenosClient *client, double t0, double limitS) {
  for (;;) {
    if (screenStatus(client) == 0) return now() - t0;
    if (now() - t0 > limitS) return -1;
    usleep(1000);
  }
}

typedef struct {
  uint32_t frames, refused, waitFailed, presentFailed, timeouts, busy, wrong, slow, firstShown;
  kern_return_t lastPresent;
  double *present, *frame, *cpu;     /* ms, one per frame; cpu: the CPU's drawing of a copied frame */
  double *copy;                      /* fs4 memcpy: the memcpy alone, ms */
  uint32_t capacity;
  double seconds;
} Run;

/* The drawing loop: attach, then frames until maxFrames or maxSeconds or a failure. At frame reportAt (if > 0) one byte
   is written to reportFd. Returns 1 if attached; *back is the next buffer to draw into, *sequence the last fence. */
static int draw(XenosClient *client, XenosBuffer *buffer, int compare, uint32_t maxFrames, double maxSeconds, uint32_t reportAt,
                int reportFd, Run *run, uint32_t *back, uint32_t *sequence, const Xenos2DSurface *src,
                volatile uint32_t *srcWords, uint32_t *cached) {
  const Xenos2DScratch scratch = { buffer->gpu + kCommands, buffer->cpu + kCommands / 4 };
  kern_return_t kr = xenos_fullscreen_attach(client, compare ? XENOS_FULLSCREEN_COMPARE : 0, back);
  double t0;
  printf("attach 0x%08x, the first buffer 0x%08x\n", kr, *back);
  if (kr != KERN_SUCCESS) return 0;
  t0 = now();
  while (run->frames < maxFrames && now() - t0 < maxSeconds) {
    Xenos2DSurface dst;
    XenosCmd cmd;
    uint32_t reason = 0, word = 0, detail = 0, completed = 0, elapsed = 0, next = 0;
    const double f0 = now();
    double p0, ms;
    int fits;
    fs_surface(&dst, *back);
    xenos_cmd_init(&cmd, (uint32_t *)buffer->cpu, xenos_submit_words(client));
    if (src != NULL) {                       /* fs2: the CPU draws the frame, the GPU copies it */
      if (cached != NULL) {                  /* fs4 memcpy: drawn in ordinary memory, then one memcpy into the source */
        double c0;
        fs_draw_linear(cached, src->width, src->height, src->pitch, run->frames);
        c0 = now();
        memcpy((void *)srcWords, cached, (size_t)src->pitch * src->height * 4);
        if (run->copy != NULL && run->frames < run->capacity) run->copy[run->frames] = (now() - c0) * 1e3;
      } else {
        fs_draw_linear(srcWords, src->width, src->height, src->pitch, run->frames);
      }
      if (run->cpu != NULL && run->frames < run->capacity) run->cpu[run->frames] = (now() - f0) * 1e3;
      fits = fs_record_copy(&cmd, &dst, src, &scratch);
    } else {
      fits = fs_record_frame(&cmd, &dst, &scratch, run->frames, !compare);
    }
    if (!fits) {
      printf("frame %u: does not fit\n", run->frames);
      run->refused++;
      break;
    }
    kr = xenos_submit(client, buffer, 0, cmd.count, sequence, &reason, &word);
    if (kr != KERN_SUCCESS) {
      xenos_last_refusal(client, &reason, &word, &detail);
      printf("frame %u: submit 0x%08x (reason %u, word %u, detail 0x%08x)\n", run->frames, kr, reason, word, detail);
      run->refused++;
      break;
    }
    /* fs3: Present waits for the frame's fence itself, in the kernel's interruptible sleep. The fence wait (xenos_wait)
       sleeps uninterruptibly for every client, which the stall logger reports as UWAIT; FS_TEST_WAIT=1 waits first, as
       row 173's fs-test did. */
    if (getenv("FS_TEST_WAIT") != NULL) {
      kr = xenos_wait(client, *sequence, 2000, &completed, &elapsed);
      if (kr != KERN_SUCCESS) {
        printf("frame %u: wait 0x%08x\n", run->frames, kr);
        run->waitFailed++;
        break;
      }
    }
    p0 = now();
    kr = xenos_fullscreen_present(client, *sequence, &next);
    ms = (now() - p0) * 1e3;
    run->lastPresent = kr;
    if (kr == kIOReturnBusy) run->busy++;
    if (kr == kIOReturnTimeout) run->timeouts++;
    if (kr != KERN_SUCCESS) {
      printf("frame %u: present 0x%08x after %.1f ms\n", run->frames, kr, ms);
      run->presentFailed++;
      break;
    }
    if (next == *back || (next != kXenosGPUScreenAddress && next != 0x1F800000u)) {
      if (run->wrong++ < 3) printf("frame %u: the next buffer 0x%08x after 0x%08x\n", run->frames, next, *back);
    }
    *back = next;
    if (run->frames < run->capacity) {
      run->present[run->frames] = ms;
      run->frame[run->frames] = (now() - f0) * 1e3;
    }
    if (ms > kPresentLimitMS) run->slow++;
    run->frames++;
    if (run->frames == 1 && screenStatus(client) == 2) run->firstShown = 1;
    if (reportAt != 0 && run->frames == reportAt) {
      const char byte = 'K';
      if (write(reportFd, &byte, 1) != 1) break;
    }
    if (run->frames % 600 == 0) printf("%u frames, %.0f s\n", run->frames, now() - t0);
  }
  run->seconds = now() - t0;
  return 1;
}

static void percentiles(double *v, uint32_t n, double *out) {   /* min, median, p90, p99, max */
  qsort(v, n, sizeof *v, byValue);
  out[0] = n ? v[0] : 0;
  out[1] = n ? v[n / 2] : 0;
  out[2] = n ? v[n * 9 / 10] : 0;
  out[3] = n ? v[n * 99 / 100] : 0;
  out[4] = n ? v[n - 1] : 0;
}

static int verdict(const char *mode, int ok) {
  printf("fs-test %s: %s\n", mode, ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}

/* short, long, compare, user; copy and scaled (sourceWidth 1920 or 960: the CPU draws, the GPU copies); memcpy (viaCache:
   the CPU draws in ordinary memory and copies the finished frame into the source with memcpy, as a GLD would copy a frame of
   Apple's renderer). */
static int drawMode(const char *mode, uint32_t frames, double seconds, int compare, uint32_t sourceWidth, int viaCache) {
  uint32_t *cached = NULL;
  XenosClient client;
  XenosBuffer buffer, source;
  Xenos2DSurface src;
  double c[5] = { 0, 0, 0, 0, 0 }, m[5] = { 0, 0, 0, 0, 0 };
  Run run;
  uint32_t back = 0, sequence = 0;
  double p[5], f[5], back0, toDesktop;
  kern_return_t kr;
  memset(&run, 0, sizeof run);
  run.capacity = frames != 0xFFFFFFFFu ? frames : (uint32_t)(seconds * 70);
  run.present = calloc(run.capacity, sizeof(double));
  run.frame = calloc(run.capacity, sizeof(double));
  run.cpu = sourceWidth != 0 ? calloc(run.capacity, sizeof(double)) : NULL;
  run.copy = viaCache ? calloc(run.capacity, sizeof(double)) : NULL;
  if (run.present == NULL || run.frame == NULL || (sourceWidth != 0 && run.cpu == NULL) || xenos_open(&client) != KERN_SUCCESS)
    return verdict(mode, 0);
  kr = xenos_alloc(&client, kAllocBytes, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("allocation 0x%08x\n", kr);
    return verdict(mode, 0);
  }
  memset(&source, 0, sizeof source);
  if (sourceWidth != 0) {
    /* The kernel's check counts a texture's rows rounded up to 32 (1080 -> 1088, 540 -> 544): the allocation must
       hold them, or the copy is refused with reason 10 (row 175, 18:16). */
    const uint32_t height = sourceWidth * kFsHeight / kFsWidth, pitch = (sourceWidth + 63) & ~63u;
    const uint32_t bytes = pitch * ((height + 31) & ~31u) * 4;
    uint32_t needed = 0;
    kr = xenos_alloc(&client, bytes, &source);
    if (kr != KERN_SUCCESS ||
        (needed = xenos_2d_linear_init(&src, source.gpu, sourceWidth, height, pitch, XENOS_2D_ARGB)) == 0 || needed > bytes) {
      printf("source allocation 0x%08x (%u x %u, %u bytes, %u needed)\n", kr, sourceWidth, height, bytes, needed);
      return verdict(mode, 0);
    }
    printf("source: %u x %u, linear ARGB at 0x%08x, %u bytes (%u needed)\n", sourceWidth, height, source.gpu, bytes, needed);
    if (viaCache) {
      cached = malloc(bytes);
      if (cached == NULL || run.copy == NULL) {
        printf("no ordinary memory for the frame (%u bytes)\n", bytes);
        return verdict(mode, 0);
      }
      memset(cached, 0, bytes);
      printf("the frame is drawn in ordinary memory and copied with memcpy: %u bytes a frame\n", pitch * height * 4);
    }
  }
  if (!draw(&client, &buffer, compare, frames, seconds, 0, -1, &run, &back, &sequence, sourceWidth != 0 ? &src : NULL,
            sourceWidth != 0 ? (volatile uint32_t *)source.cpu : NULL, cached))
    return verdict(mode, 0);
  printf("status before the detach %u\n", screenStatus(&client));
  back0 = now();
  kr = xenos_fullscreen_detach(&client);
  toDesktop = untilDesktop(&client, back0, 1.0);
  if (sourceWidth != 0) xenos_free(&client, &source);
  xenos_free(&client, &buffer);
  xenos_close(&client);
  {
    const uint32_t n = run.frames < run.capacity ? run.frames : run.capacity;
    percentiles(run.present, n, p);
    percentiles(run.frame, n, f);
    if (run.cpu != NULL) percentiles(run.cpu, n, c);
    if (run.copy != NULL) percentiles(run.copy, n, m);
  }
  free(cached);
  printf("%s: %u frames in %.1f s (%.1f a second); shown after the first frame: %s\n", mode, run.frames, run.seconds,
         run.seconds > 0 ? run.frames / run.seconds : 0, run.firstShown ? "yes" : "no");
  printf("%s: present (the wait for its blank) ms: min %.2f, median %.2f, p90 %.2f, p99 %.2f, max %.2f; over %.0f ms: %u\n",
         mode, p[0], p[1], p[2], p[3], p[4], kPresentLimitMS, run.slow);
  printf("%s: frame ms: min %.2f, median %.2f, p90 %.2f, p99 %.2f, max %.2f\n", mode, f[0], f[1], f[2], f[3], f[4]);
  if (run.cpu != NULL)
    printf("%s: the CPU's drawing ms (recorded, not judged): min %.2f, median %.2f, p90 %.2f, p99 %.2f, max %.2f\n", mode,
           c[0], c[1], c[2], c[3], c[4]);
  if (run.copy != NULL)
    printf("%s: the memcpy ms (recorded, not judged): min %.2f, median %.2f, p90 %.2f, p99 %.2f, max %.2f\n", mode,
           m[0], m[1], m[2], m[3], m[4]);
  printf("%s: refused %u, waits failed %u, presents failed %u (busy %u, timeouts %u), wrong next buffer %u\n", mode,
         run.refused, run.waitFailed, run.presentFailed, run.busy, run.timeouts, run.wrong);
  printf("%s: detach 0x%08x, the desktop back after %.1f ms (limit %.0f)\n", mode, kr, toDesktop * 1e3, kDetachLimitMS);
  return verdict(mode, run.frames == (frames != 0xFFFFFFFFu ? frames : run.frames) && run.frames > 0 && run.refused == 0 &&
                         run.waitFailed == 0 && run.presentFailed == 0 && run.wrong == 0 && run.slow == 0 &&
                         run.firstShown && kr == KERN_SUCCESS && toDesktop >= 0 && toDesktop * 1e3 <= kDetachLimitMS);
}

/* The children (fork, then exec of this program, so that the child's IOKit and CoreFoundation start fresh). */
static pid_t child(const char *self, const char *mode, int fds[2]) {
  char fd[16];
  pid_t pid;
  if (pipe(fds) != 0) return -1;
  pid = fork();
  if (pid == 0) {
    close(fds[0]);
    snprintf(fd, sizeof fd, "%d", fds[1]);
    execl(self, self, "--child", mode, fd, (char *)NULL);
    _exit(127);
  }
  close(fds[1]);
  return pid;
}

/* Reads up to size - 1 bytes or a newline, within seconds. Returns the bytes read. */
static int readReport(int fd, char *line, int size, double seconds) {
  int n = 0;
  const double t0 = now();
  while (n < size - 1) {
    fd_set set;
    struct timeval tv = { 0, 100000 };
    FD_ZERO(&set);
    FD_SET(fd, &set);
    if (now() - t0 > seconds) break;
    if (select(fd + 1, &set, NULL, NULL, &tv) <= 0) continue;
    if (read(fd, line + n, 1) != 1) break;
    if (line[n++] == '\n') break;
    if (n == 1 && line[0] == 'K') break;
  }
  line[n] = 0;
  return n;
}

static int childMain(const char *mode, int fd) {
  XenosClient client;
  XenosBuffer buffer;
  Run run;
  uint32_t back = 0, sequence = 0, wait = watchdogMS();
  char line[96];
  memset(&run, 0, sizeof run);
  if (xenos_open(&client) != KERN_SUCCESS || xenos_alloc(&client, kAllocBytes, &buffer) != KERN_SUCCESS) return 1;
  if (strcmp(mode, "kill") == 0) {
    draw(&client, &buffer, 0, 0xFFFFFFFFu, 3600, kKillFrame, fd, &run, &back, &sequence, NULL, NULL, NULL);
    return 1;                                /* only if drawing ended by itself */
  }
  if (!draw(&client, &buffer, 0, 1, 10, 0, -1, &run, &back, &sequence, NULL, NULL, NULL) || run.frames != 1) return 1;
  if (write(fd, "P\n", 2) != 2) return 1;
  usleep((useconds_t)(wait + 1000) * 1000);  /* stands still past the watchdog */
  {
    uint32_t next = 0, reason = 0, word = 0, seq = 0;
    Xenos2DSurface dst;
    XenosCmd cmd;
    const Xenos2DScratch scratch = { buffer.gpu + kCommands, buffer.cpu + kCommands / 4 };
    const kern_return_t present = xenos_fullscreen_present(&client, sequence, &next);
    kern_return_t submit;
    fs_surface(&dst, back);
    xenos_cmd_init(&cmd, (uint32_t *)buffer.cpu, xenos_submit_words(&client));
    fs_record_frame(&cmd, &dst, &scratch, 1, 1);
    submit = xenos_submit(&client, &buffer, 0, cmd.count, &seq, &reason, &word);
    snprintf(line, sizeof line, "R 0x%08x 0x%08x %u 0x%08x\n", present, submit, reason, back);
    if (write(fd, line, strlen(line)) < 0) return 1;
  }
  return 0;
}

static int killMode(const char *self, uint32_t rounds) {
  XenosClient client;
  uint32_t r, good = 0;
  double worst = 0;
  if (xenos_open(&client) != KERN_SUCCESS) return verdict("kill", 0);
  for (r = 1; r <= rounds; r++) {
    int fds[2], status = 0;
    char line[8];
    double t0, back;
    const pid_t pid = child(self, "kill", fds);
    if (pid < 0) break;
    if (readReport(fds[0], line, sizeof line, 20) != 1 || line[0] != 'K') {
      printf("round %u: the child did not reach frame %u\n", r, kKillFrame);
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
      close(fds[0]);
      break;
    }
    t0 = now();
    kill(pid, SIGKILL);
    back = untilDesktop(&client, t0, 2.0);
    waitpid(pid, &status, 0);
    close(fds[0]);
    printf("round %u: killed after frame %u, the desktop back after %.1f ms\n", r, kKillFrame, back * 1e3);
    if (back >= 0 && back * 1e3 <= kKillLimitMS) good++;
    if (back < 0 || back > worst) worst = back < 0 ? 99 : back;
    if (back < 0) break;
    sleep(1);
  }
  xenos_close(&client);
  printf("kill: %u of %u rounds with the desktop back within %.0f ms; the longest %.1f ms\n", good, rounds, kKillLimitMS,
         worst * 1e3);
  return verdict("kill", good == rounds);
}

static int stallMode(const char *self) {
  XenosClient client;
  int fds[2], status = 0, ok = 0;
  char line[96];
  const uint32_t wait = watchdogMS();
  double t0, back = -1;
  unsigned present = 0, submit = 0, reason = 0, buffer = 0;
  pid_t pid;
  if (xenos_open(&client) != KERN_SUCCESS) return verdict("stall", 0);
  pid = child(self, "stall", fds);
  if (pid < 0) return verdict("stall", 0);
  if (readReport(fds[0], line, sizeof line, 20) == 2 && line[0] == 'P') {
    t0 = now();
    back = untilDesktop(&client, t0, (wait + 2000) / 1000.0);
    printf("stall: the child presented one frame and stopped; the desktop back after %.1f ms (the watchdog %u ms, limits "
           "%.0f to %.0f)\n", back * 1e3, wait, wait - kStallEarlyMS, wait + kStallSlackMS);
    if (readReport(fds[0], line, sizeof line, (wait + 5000) / 1000.0) > 0 &&
        sscanf(line, "R %x %x %u %x", &present, &submit, &reason, &buffer) == 4) {
      printf("stall: afterwards the child's present 0x%08x (0x%08x expected), its frame into 0x%08x 0x%08x (0x%08x "
             "expected, reason %u)\n", present, kIOReturnNotPermitted, buffer, submit, kIOReturnBadArgument, reason);
      ok = back >= 0 && back * 1e3 >= wait - kStallEarlyMS && back * 1e3 <= wait + kStallSlackMS &&
           present == (unsigned)kIOReturnNotPermitted && submit == (unsigned)kIOReturnBadArgument;
    } else {
      printf("stall: no second report from the child\n");
    }
  } else {
    printf("stall: the child did not present\n");
  }
  kill(pid, SIGKILL);
  waitpid(pid, &status, 0);
  close(fds[0]);
  printf("stall: status after %u\n", screenStatus(&client));
  xenos_close(&client);
  return verdict("stall", ok);
}

/* fs4 again: frames, then no present past the watchdog (the desktop comes back by itself), then the same client attaches
   again and draws frames, then detaches: a game that shows the desktop during a long load and comes back. */
static int againMode(uint32_t frames) {
  XenosClient client;
  XenosBuffer buffer;
  Run first, second;
  const uint32_t wait = watchdogMS();
  uint32_t back = 0, sequence = 0, next = 0, tries = 0, status = 9;
  double t0, toDesktop1, back0, toDesktop2;
  kern_return_t gone, kr;
  int attached = 0;
  memset(&first, 0, sizeof first);
  memset(&second, 0, sizeof second);
  first.capacity = second.capacity = frames;
  first.present = calloc(frames, sizeof(double));
  first.frame = calloc(frames, sizeof(double));
  second.present = calloc(frames, sizeof(double));
  second.frame = calloc(frames, sizeof(double));
  if (first.present == NULL || first.frame == NULL || second.present == NULL || second.frame == NULL ||
      xenos_open(&client) != KERN_SUCCESS || xenos_alloc(&client, kAllocBytes, &buffer) != KERN_SUCCESS)
    return verdict("again", 0);
  if (!draw(&client, &buffer, 0, frames, 3600, 0, -1, &first, &back, &sequence, NULL, NULL, NULL)) return verdict("again", 0);
  printf("again: the first run %u frames in %.1f s; now no present for %u ms\n", first.frames, first.seconds, wait + 1000);
  t0 = now();
  usleep((useconds_t)(wait + 1000) * 1000);
  gone = xenos_fullscreen_present(&client, sequence, &next);
  toDesktop1 = untilDesktop(&client, t0, 2.0);
  printf("again: after the stand-still the present 0x%08x (0x%08x expected); the desktop %s\n", gone, kIOReturnNotPermitted,
         toDesktop1 >= 0 ? "back" : "NOT back");
  for (tries = 1; tries <= 20 && !attached; tries++) {
    attached = draw(&client, &buffer, 0, frames, 3600, 0, -1, &second, &back, &sequence, NULL, NULL, NULL);
    if (!attached) usleep(100000);
  }
  printf("again: attached again %s (%u tries); the second run %u frames in %.1f s\n", attached ? "yes" : "NO", tries - 1,
         second.frames, second.seconds);
  back0 = now();
  kr = xenos_fullscreen_detach(&client);
  toDesktop2 = untilDesktop(&client, back0, 1.0);
  xenos_fullscreen_status(&client, &status);
  xenos_free(&client, &buffer);
  xenos_close(&client);
  printf("again: refused %u, presents failed %u, slow %u, wrong %u; detach 0x%08x, the desktop back after %.1f ms (limit %.0f)"
         "; status %u\n", first.refused + second.refused, first.presentFailed + second.presentFailed, first.slow + second.slow,
         first.wrong + second.wrong, kr, toDesktop2 * 1e3, kDetachLimitMS, status);
  return verdict("again", first.frames == frames && second.frames == frames && attached && gone == kIOReturnNotPermitted &&
                          toDesktop1 >= 0 && first.refused + second.refused == 0 &&
                          first.presentFailed + second.presentFailed == 0 && first.slow + second.slow == 0 &&
                          first.wrong + second.wrong == 0 && kr == KERN_SUCCESS && toDesktop2 >= 0 &&
                          toDesktop2 * 1e3 <= kDetachLimitMS);
}

int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "";
  int full, screen;
  uint32_t value = 0;
  if (strcmp(mode, "--child") == 0 && argc == 4) return childMain(argv[2], atoi(argv[3]));
  full = property("XenosGPUFullScreenTest", NULL);
  screen = property("XenosGPUScreenTest", NULL);
  if (strcmp(mode, "--property") == 0) {
    const int found = property("XenosGPUFullScreenWatchdogMS", &value);
    printf("XenosGPUFullScreenTest %s, XenosGPUScreenTest %s, XenosGPUFullScreenWatchdogMS %s: the watchdog %u ms\n",
           full == 1 ? "true" : full == 0 ? "not true" : full == -1 ? "absent" : "(no XenosGPU)",
           screen == 1 ? "true" : screen == 0 ? "not true" : screen == -1 ? "absent" : "(no XenosGPU)",
           found == 1 ? "set" : "absent", watchdogMS());
    return full == 1 && screen == 1 ? 0 : 2;
  }
  if (strcmp(mode, "short") != 0 && strcmp(mode, "long") != 0 && strcmp(mode, "compare") != 0 &&
      strcmp(mode, "kill") != 0 && strcmp(mode, "stall") != 0 && strcmp(mode, "copy") != 0 && strcmp(mode, "scaled") != 0 &&
      strcmp(mode, "memcpy") != 0 && strcmp(mode, "again") != 0 && strcmp(mode, "user") != 0) {
    printf("usage: fs-test --property | short [FRAMES] | long SECONDS | compare [FRAMES] | kill [ROUNDS] | stall | "
           "copy [FRAMES] | scaled [FRAMES] | memcpy [FRAMES] [1920|960] | again [FRAMES] | user [FRAMES] (not as root)\n");
    return 2;
  }
  {
    XenosClient client;
    uint32_t status = 9;
    /* user (fs4): the attach as a console user's process, which needs XenosGPUFullScreenUser; every other mode as root. */
    const int user = strcmp(mode, "user") == 0, userKey = property("XenosGPUFullScreenUser", NULL);
    const char *refusal = user && geteuid() == 0 ? "user runs as the login user, not as root" :
                          !user && geteuid() != 0 ? "needs root" : full == -2 ? "no XenosGPU" :
                          full != 1 ? "XenosGPUFullScreenTest is not true" : screen != 1 ? "XenosGPUScreenTest is not true" :
                          user && userKey != 1 ? "XenosGPUFullScreenUser is not true" : NULL;
    if (refusal == NULL) {
      if (xenos_open(&client) != KERN_SUCCESS) refusal = "the GPU client did not open";
      else {
        status = screenStatus(&client);
        xenos_close(&client);
        if (status != 0) refusal = "the screen surface is not free";
      }
    }
    if (refusal != NULL) {
      printf("fs-test %s: REFUSED, nothing attached: %s (status %u)\n", mode, refusal, status);
      return 2;
    }
  }
  if (strcmp(mode, "user") == 0 || strcmp(mode, "again") == 0) {
    const uint32_t frames = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 300;
    if (frames < 1 || frames > 36000) {
      printf("fs-test %s: REFUSED: 1 to 36000 frames\n", mode);
      return 2;
    }
    return strcmp(mode, "user") == 0 ? drawMode(mode, frames, 3600, 0, 0, 0) : againMode(frames);
  }
  if (strcmp(mode, "memcpy") == 0) {
    const uint32_t frames = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 300;
    const uint32_t width = argc > 3 ? (uint32_t)strtoul(argv[3], NULL, 10) : kFsWidth;
    if (frames < 1 || frames > 36000 || (width != kFsWidth && width != 960)) {
      printf("fs-test memcpy: REFUSED: 1 to 36000 frames, width 1920 or 960\n");
      return 2;
    }
    return drawMode(mode, frames, 3600, 0, width, 1);
  }
  if (strcmp(mode, "short") == 0 || strcmp(mode, "compare") == 0) {
    const uint32_t frames = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 600;
    if (frames < 1 || frames > 36000) {
      printf("fs-test %s: REFUSED: 1 to 36000 frames\n", mode);
      return 2;
    }
    return drawMode(mode, frames, 3600, strcmp(mode, "compare") == 0, 0, 0);
  }
  if (strcmp(mode, "copy") == 0 || strcmp(mode, "scaled") == 0) {
    const uint32_t frames = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 300;
    if (frames < 1 || frames > 36000) {
      printf("fs-test %s: REFUSED: 1 to 36000 frames\n", mode);
      return 2;
    }
    return drawMode(mode, frames, 3600, 0, strcmp(mode, "copy") == 0 ? kFsWidth : 960, 0);
  }
  if (strcmp(mode, "long") == 0) {
    const uint32_t seconds = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 0;
    if (seconds < 1 || seconds > 3600) {
      printf("fs-test long: REFUSED: 1 to 3600 seconds\n");
      return 2;
    }
    return drawMode(mode, 0xFFFFFFFFu, seconds, 0, 0, 0);
  }
  if (strcmp(mode, "kill") == 0) {
    const uint32_t rounds = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 10;
    if (rounds < 1 || rounds > 100) {
      printf("fs-test kill: REFUSED: 1 to 100 rounds\n");
      return 2;
    }
    return killMode(argv[0], rounds);
  }
  return stallMode(argv[0]);
}
