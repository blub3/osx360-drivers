/*
 * gs1-submit.c: the submission test of the test entry gs1 (A1, decision 50; docs/gpusys-larger-submission.md,
 * section 10, part 1). A Tiger user-space program; it loads nothing and changes nothing in the system.
 *
 *   gs1-submit [COUNT]                 COUNT batches of each size (default 1000)
 *   gs1-submit --property              only reads XenosGPUSubmitWords and says what it found
 *   sudo gs1-submit --fences [ROUNDS]  the ring test (the lead's condition 3; default 5 rounds), below
 *   gs1-submit --sizes LIST COUNT      part 1b (decision 52): COUNT NOP batches at each size of LIST, the times split
 *                                      (the submit call, the kernel's wait) and the longest time without a new frame
 *   gs1-submit --over                  (row 215, 2026-12-27) only criterion 5: the limit + 1 words straight to the kernel
 *                                      (kIOReturnBadArgument, no check, LastRefusal 0/0/0), then one NOP completes and
 *                                      Status lost 0 (criterion 5c). Any limit from 4,096 to kXenosCheckLimitWords.
 *
 * It refuses to run (exit 2, nothing submitted) unless XenosGPU publishes XenosGPUSubmitWords between 4,096 and 7,680:
 * on a kernel without A1 (the default l3s) the property is absent. Then, through the GPU client (libxenos):
 *   - batches of type-2 NOPs of 1, 4,096, 4,097, 6,144 and the limit's words, COUNT of each: every submit accepted, every
 *     fence completed within 100 ms, the time from submit to the wait's return per batch;
 *   - the limit + 1 words: kIOReturnBadArgument with no check (reason 0), LastRefusal unchanged;
 *   - the limit's words with a type-1 header at word 7000: refused by the check (reason 2, word 7000), so the check
 *     reads past word 4096 (one "refused a batch" line in system.log);
 *   - one NOP afterwards still completes; Status: lost 0 throughout, the frames' rate during the run.
 * --fences (root: the debug client): ROUNDS times, a batch of the limit's words that keeps the GPU busy (34 fills of a
 * 1920 x 1080 surface, gs1-batch.h; the last fill in this round's colour), then at once, back to back, 200 debug GPU writes
 * (a value per slot of a check buffer) each followed by a debug fence: 1,200 ring words behind a batch that leaves 135
 * free, so the kernel's room wait must hold them back (a call answered kIOReturnBusy wrote nothing and is tried again, up to
 * 10 times; the busy answers are counted). Then: every pair accepted, the fences increasing, the last one done within 1 s, every slot written, the surface in this round's last colour at nine points, Status lost 0. An overwrite of
 * ring words the command processor had not yet read would show as: the surface not in the round's last colour (the
 * command processor takes the write pointer passing its read position as a nearly empty ring and skips the rest of the
 * batch), a slot or a fence missing or out of order, or a hang (Status lost 1, a "GPU hang" line). Whether the full ring
 * was reached shows in system.log: "XenosGPU: ring room: wait N ..." (the first 10 waits).
 * Prints one line per criterion and "gs1-submit: PASS" or "FAIL". Exit 0 PASS, 1 FAIL, 2 refused to run.
 *
 * Build (G5, as XenosGLD/make-gld.sh builds its programs):
 *   gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -o gs1-submit XenosGPU/test/gs1-submit.c \
 *       XenosGPU/src/XenosCommandCheck.c libxenos/xenos_client.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_cmd.c libxenos/xenos_state.c \
 *       libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <unistd.h>
#include "xenos_client.h"
#include "XenosCommandCheck.h"
#include "XenosGPUProtocol.h"
#include "XenosGPUDebugProtocol.h"
#include "gs1-batch.h"

enum { kNop = 0x80000000u, kType1 = 0x40000000u, kBadWord = 7000, kWaitMS = 100 };

static unsigned failures;

static void criterion(int ok, const char *name, const char *what) {
  printf("%s %s: %s\n", ok ? "PASS" : "FAIL", name, what);
  if (!ok) failures++;
}

/* XenosGPUSubmitWords: 1 and the value if XenosGPU publishes a number, 0 if the property is absent, -1 without XenosGPU. */
static int readLimit(uint32_t *value) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  CFTypeRef property;
  SInt64 number = 0;
  int found = 0;
  if (service == 0) {
    return -1;
  }
  property = IORegistryEntryCreateCFProperty(service, CFSTR("XenosGPUSubmitWords"), kCFAllocatorDefault, 0);
  IOObjectRelease(service);
  if (property != NULL) {
    if (CFGetTypeID(property) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)property, kCFNumberSInt64Type,
                                                                         &number) && number >= 0 && number <= 0xFFFFFFFF) {
      *value = (uint32_t)number;
      found = 1;
    }
    CFRelease(property);
  }
  return found;
}

static double toUS(uint64_t ticks) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0) mach_timebase_info(&base);
  return (double)ticks * base.numer / base.denom / 1000.0;
}

static int compare(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

enum { kSlots = 200, kTries = 10, kFirst = 0xFF00FF00u, kRoundColour0 = 0xFF0000FFu, kRoundColour1 = 0xFFFF0000u,
       kScratchBytes = 256 << 10, kSurfaceWidth = 1920, kSurfaceHeight = 1080 };

static int channelsNear(uint32_t a, uint32_t b) {
  unsigned shift;
  for (shift = 0; shift < 32; shift += 8) {
    int d = (int)(a >> shift & 255) - (int)(b >> shift & 255);
    if (d > 2 || d < -2) return 0;
  }
  return 1;
}

/* The ring test (--fences). Returns the failures. */
static unsigned fences(XenosClient *client, uint32_t limit, uint32_t rounds) {
  XenosBuffer surfaceBuffer, scratchBuffer, commandBuffer, checkBuffer;
  Xenos2DSurface surface;
  Xenos2DScratch scratch;
  Xenos2DOp reference;
  XenosCmd cmd;
  io_service_t service;
  io_connect_t debug = 0;
  uint32_t bytes, r, i, perFill = 0, chunks = 0, fills = 0, sequence, reason, word, completed, elapsed, lost = 0;
  uint32_t sequences[kSlots];
  unsigned before = failures;
  char line[240];
  static const uint32_t xs[3] = { 0, kSurfaceWidth / 2, kSurfaceWidth - 1 }, ys[3] = { 0, kSurfaceHeight / 2, kSurfaceHeight - 1 };

  bytes = xenos_2d_surface_init(&surface, 0, kSurfaceWidth, kSurfaceHeight);
  if (xenos_alloc(client, bytes, &surfaceBuffer) != KERN_SUCCESS || xenos_alloc(client, kScratchBytes, &scratchBuffer) !=
      KERN_SUCCESS || xenos_alloc(client, limit * 4, &commandBuffer) != KERN_SUCCESS ||
      xenos_alloc(client, kSlots * 4, &checkBuffer) != KERN_SUCCESS) {
    criterion(0, "12", "GPU memory for the ring test");
    return failures - before;
  }
  xenos_2d_surface_init(&surface, surfaceBuffer.gpu, kSurfaceWidth, kSurfaceHeight);
  scratch.gpu = scratchBuffer.gpu;
  scratch.cpu = scratchBuffer.cpu;
  service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  if (service == 0 || IOServiceOpen(service, mach_task_self(), kXenosGPUDebugClientType, &debug) != KERN_SUCCESS) {
    criterion(0, "12", "the debug client opens");
    return failures - before;
  }
  IOObjectRelease(service);
  memset(&reference, 0, sizeof(reference));
  reference.kind = XENOS_2D_FILL;
  reference.mode = XENOS_2D_REPLACE;
  reference.dst = surface;

  for (r = 0; r <= rounds; r++) {           /* round 0: the batch alone, for its time */
    const uint32_t colour = (r & 1) ? kRoundColour1 : kRoundColour0;
    uint32_t accepted = 0, busy = 0, other = 0, increasing = 1, waited, written = 0, pixels = 0, last = 0, x, y;
    uint64_t t0, t1, t2;
    xenos_cmd_init(&cmd, (uint32_t *)commandBuffer.cpu, limit);
    fills = gs1_fill_batch(&cmd, limit, &surface, &scratch, kScratchBytes, kFirst, colour, &perFill, &chunks);
    for (i = 0; i < kSlots; i++) checkBuffer.cpu[i] = 0;
    __asm__ volatile("sync" ::: "memory");
    if (fills < 2) {
      criterion(0, "12", "the batch of fills is built");
      break;
    }
    t0 = mach_absolute_time();
    if (xenos_submit(client, &commandBuffer, 0, limit, &sequence, &reason, &word) != KERN_SUCCESS) {
      snprintf(line, sizeof(line), "round %u: the batch of %u fills refused, reason %u word %u", r, fills, reason, word);
      criterion(0, "12", line);
      break;
    }
    for (i = 0; r > 0 && i < kSlots; i++) {
      kern_return_t a, b = KERN_FAILURE;
      uint32_t tries = 0;
      do {                                 /* kIOReturnBusy: nothing was written; the caller tries again */
        a = IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugGPUWrite, 2, 0, checkBuffer.gpu + 4 * i, (r << 16) | (i + 1));
        busy += a == kIOReturnBusy;
      } while (a == kIOReturnBusy && ++tries < kTries);
      if (a == KERN_SUCCESS) {
        tries = 0;
        do {
          b = IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugSubmitFence, 0, 1, &sequences[i]);
          busy += b == kIOReturnBusy;
        } while (b == kIOReturnBusy && ++tries < kTries);
      }
      if (a == KERN_SUCCESS && b == KERN_SUCCESS) {
        if (accepted > 0 && (int32_t)(sequences[i] - last) <= 0) increasing = 0;
        last = sequences[i];
        accepted++;
      } else if (other++ < 3) {
        printf("  round %u pair %u: GPU write 0x%08x, fence 0x%08x\n", r, i, a, b);
      }
    }
    t1 = mach_absolute_time();
    if (r > 0) {
      waited = accepted > 0 && IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugWaitFence, 2, 2, last, 1000, &elapsed,
                                                             &completed) == KERN_SUCCESS && (int32_t)(completed - last) >= 0;
    } else {
      waited = xenos_wait(client, sequence, 1000, &completed, &elapsed) == KERN_SUCCESS && (int32_t)(completed - sequence) >= 0;
    }
    t2 = mach_absolute_time();
    for (i = 0; r > 0 && i < kSlots; i++) written += checkBuffer.cpu[i] == ((r << 16) | (i + 1));
    reference.color = colour;
    for (y = 0; y < 3; y++)
      for (x = 0; x < 3; x++) pixels += channelsNear(surfaceBuffer.cpu[xenos_2d_word(&surface, xs[x], ys[y])],
                                                      xenos_2d_reference(&reference, 0, 0));
    xenos_status(client, &lost, &word, &completed);
    if (r == 0) {
      snprintf(line, sizeof(line), "round 0, the batch alone: %u fills of %u words, done %u, submit to wait %.1f ms, "
               "pixels %u of 9, lost %u", fills, perFill, waited, toUS(t2 - t0) / 1000, pixels, lost);
      criterion(waited && pixels == 9 && lost == 0, "12", line);
      continue;
    }
    snprintf(line, sizeof(line), "round %u: %u of %u write+fence pairs accepted (busy answers %u, retried), fences increasing %u, "
             "done %u, slots %u of %u, pixels %u of 9, lost %u; sent in %.1f ms, done %.1f ms after the batch's submit", r,
             accepted, kSlots, busy, increasing, waited, written, kSlots, pixels, lost, toUS(t1 - t0) / 1000,
             toUS(t2 - t0) / 1000);
    criterion(accepted == kSlots && increasing && waited && written == kSlots && pixels == 9 && lost == 0, "12", line);
  }
  IOServiceClose(debug);
  xenos_free(client, &checkBuffer);
  xenos_free(client, &commandBuffer);
  xenos_free(client, &scratchBuffer);
  xenos_free(client, &surfaceBuffer);
  return failures - before;
}

/* --sizes LIST COUNT (part 1b of row 166, decision 52): COUNT batches of type-2 NOPs at each size of LIST (comma-separated,
   1 to the limit), back to back as in the main run. Per batch: the submit call's time, the kernel's own time inside
   waitFence (its "elapsed": a fence not yet done at the first look costs an IOSleep(1), so 1,000 us or more), and the
   time from submit to the wait's return; after each batch, outside the timed part, Status's frame counter, for the longest
   time without a new frame (to the resolution of one batch). One "1b" line per size: all accepted, all completed within
   kWaitMS, lost 0. The times are recorded, not judged. */
static void percentiles(double *v, uint32_t n, double *out) {   /* min, p10, median, p90, max */
  qsort(v, n, sizeof(double), compare);
  out[0] = v[0]; out[1] = v[n / 10]; out[2] = v[n / 2]; out[3] = v[n * 9 / 10]; out[4] = v[n - 1];
}

static int sizesRun(XenosClient *client, uint32_t limit, const char *list, uint32_t count) {
  XenosBuffer buffer;
  double *total = malloc(count * sizeof(double)), *sub = malloc(count * sizeof(double)), *kern = malloc(count * sizeof(double));
  double p[5], ps[5], pk[5];
  uint32_t sizes[16], n = 0, i, s, sequence, reason, word, elapsed, completed, lost = 0, frames, lastFrames;
  char line[200];
  const char *c = list;
  while (*c != '\0' && n < 16) {
    sizes[n] = (uint32_t)strtoul(c, NULL, 10);
    if (sizes[n] == 0 || sizes[n] > limit) {
      printf("gs1-submit --sizes: REFUSED, nothing submitted: size %u outside 1..%u\n", sizes[n], limit);
      return 2;
    }
    n++;
    while (*c != '\0' && *c != ',') c++;
    if (*c == ',') c++;
  }
  if (n == 0 || total == NULL || sub == NULL || kern == NULL || xenos_alloc(client, (limit + 1) * 4, &buffer) != KERN_SUCCESS) {
    printf("gs1-submit --sizes: FAIL: no sizes, or no memory\n");
    return 1;
  }
  for (i = 0; i <= limit; i++) buffer.cpu[i] = kNop;
  __asm__ volatile("sync" ::: "memory");
  for (s = 0; s < n; s++) {
    uint32_t accepted = 0, waited = 0, above = 0, slept = 0, framesStart;
    uint64_t start = mach_absolute_time(), lastNew = start, gap = 0;
    xenos_status(client, &lost, &framesStart, &completed);
    lastFrames = framesStart;
    for (i = 0; i < count; i++) {
      uint64_t t0 = mach_absolute_time(), t1, t2, now;
      elapsed = 0;
      kern_return_t kr = xenos_submit(client, &buffer, 0, sizes[s], &sequence, &reason, &word);
      t1 = mach_absolute_time();
      if (kr == KERN_SUCCESS) {
        accepted++;
        if (xenos_wait(client, sequence, kWaitMS, &completed, &elapsed) == KERN_SUCCESS &&
            (int32_t)(completed - sequence) >= 0) {
          waited++;
        }
      }
      t2 = mach_absolute_time();
      total[i] = toUS(t2 - t0);
      sub[i] = toUS(t1 - t0);
      kern[i] = (double)elapsed;
      if (elapsed >= 1000) slept++;
      xenos_status(client, &lost, &frames, &completed);
      now = mach_absolute_time();
      if (frames != lastFrames) {
        if (now - lastNew > gap) gap = now - lastNew;
        lastFrames = frames;
        lastNew = now;
      }
      if (lost != 0) break;
    }
    uint64_t end = mach_absolute_time();
    if (end - lastNew > gap) gap = end - lastNew;
    double seconds = toUS(end - start) / 1e6;
    uint32_t done = i < count ? i + 1 : count;
    percentiles(total, done, p);
    for (i = 0; i < done; i++) if (total[i] > p[0] + 500.0) above++;
    percentiles(sub, done, ps);
    percentiles(kern, done, pk);
    printf("%5u words: %u of %u accepted, %u completed within %u ms, lost %u\n", sizes[s], accepted, count, waited, kWaitMS,
           lost);
    printf("  submit to the wait's return, us: min %.1f p10 %.1f median %.1f p90 %.1f max %.1f; above min + 500 us: %u\n",
           p[0], p[1], p[2], p[3], p[4], above);
    printf("  the submit call, us: min %.1f median %.1f p90 %.1f max %.1f\n", ps[0], ps[2], ps[3], ps[4]);
    printf("  the kernel's wait, us: min %.0f median %.0f p90 %.0f max %.0f; 1000 us or more: %u\n", pk[0], pk[2], pk[3],
           pk[4], slept);
    printf("  frames %u in %.2f s (%.1f a second); the longest time without a new frame: %.1f ms\n", lastFrames - framesStart,
           seconds, (lastFrames - framesStart) / seconds, toUS(gap) / 1000.0);
    snprintf(line, sizeof(line), "%u words: %u accepted, %u completed within %u ms, of %u, lost %u", sizes[s], accepted,
             waited, kWaitMS, count, lost);
    criterion(accepted == count && waited == count && lost == 0, "1b", line);
    if (lost != 0) break;
  }
  xenos_free(client, &buffer);
  free(total); free(sub); free(kern);
  return failures ? 1 : 0;
}

int main(int argc, char **argv) {
  XenosClient client;
  XenosBuffer buffer;
  uint32_t limit = 0, count = 1000, lost = 0, frames0 = 0, frames1 = 0, completed = 0, i, s;
  uint32_t sizes[5], sequence, reason, word, detail, elapsed, lostSeen = 0;
  double *times, median[5], worst[5];
  char line[200];
  int found = readLimit(&limit);
  kern_return_t kr;

  if (argc > 1 && strcmp(argv[1], "--property") == 0) {
    if (found == 1) printf("XenosGPUSubmitWords = %u\n", limit);
    else printf("XenosGPUSubmitWords %s\n", found == 0 ? "absent" : "absent: no XenosGPU service");
    return found == 1 ? 0 : 2;
  }
  if (argc > 1 && strcmp(argv[1], "--fences") == 0) {
    uint32_t rounds = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 5;
    if (found != 1 || limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords || rounds == 0 || rounds > 100 ||
        geteuid() != 0) {
      printf("gs1-submit --fences: REFUSED, nothing submitted: %s\n", found != 1 ? "XenosGPUSubmitWords absent" :
             limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords ? "XenosGPUSubmitWords outside 4096..kXenosCheckLimitWords" :
             rounds == 0 || rounds > 100 ? "rounds outside 1..100" : "needs root (the debug client)");
      return 2;
    }
    if (xenos_open(&client) != KERN_SUCCESS) {
      printf("FAIL open\ngs1-submit: FAIL\n");
      return 1;
    }
    fences(&client, limit, rounds);
    xenos_status(&client, &lost, &frames1, &completed);
    criterion(lost == 0, "12", (snprintf(line, sizeof(line), "Status lost %u after the ring test", lost), line));
    xenos_close(&client);
    printf("gs1-submit: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
  }
  if (argc > 1 && strcmp(argv[1], "--over") == 0) {
    if (found != 1 || limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords || argc != 2) {
      printf("gs1-submit --over: REFUSED, nothing submitted: %s\n", found != 1 ? "XenosGPUSubmitWords absent" :
             argc != 2 ? "usage: gs1-submit --over" : "XenosGPUSubmitWords outside 4096..kXenosCheckLimitWords");
      return 2;
    }
    if (xenos_open(&client) != KERN_SUCCESS || xenos_alloc(&client, (limit + 1) * 4, &buffer) != KERN_SUCCESS) {
      printf("FAIL open or allocation\ngs1-submit: FAIL\n");
      return 1;
    }
    for (i = 0; i <= limit; i++) buffer.cpu[i] = kNop;
    __asm__ volatile("sync" ::: "memory");
    printf("XenosGPUSubmitWords = %u\n", limit);
    sequence = reason = word = detail = 0;
    kr = IOConnectMethodScalarIScalarO(client.connection, kXenosGPUSubmit, 3, 3, buffer.handle, 0, limit + 1, &sequence,
                                       &reason, &word);
    xenos_last_refusal(&client, &reason, &word, &detail);
    snprintf(line, sizeof(line), "%u words: 0x%08x (kIOReturnBadArgument 0x%08x), LastRefusal %u/%u/0x%08x (0/0/0)",
             limit + 1, kr, kIOReturnBadArgument, reason, word, detail);
    criterion(kr == kIOReturnBadArgument && reason == 0 && word == 0 && detail == 0, "5", line);
    kr = xenos_submit(&client, &buffer, 0, 1, &sequence, &reason, &word);
    completed = 0;
    if (kr == KERN_SUCCESS) xenos_wait(&client, sequence, kWaitMS, &completed, &elapsed);
    xenos_status(&client, &lost, &frames1, &completed);
    snprintf(line, sizeof(line), "one NOP afterwards: 0x%08x, completed %s; Status lost %u", kr,
             kr == KERN_SUCCESS && (int32_t)(completed - sequence) >= 0 ? "yes" : "no", lost);
    criterion(kr == KERN_SUCCESS && (int32_t)(completed - sequence) >= 0 && lost == 0, "5c", line);
    xenos_free(&client, &buffer);
    xenos_close(&client);
    printf("gs1-submit: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
  }
  if (argc > 1 && strcmp(argv[1], "--sizes") == 0) {
    uint32_t n = argc > 3 ? (uint32_t)strtoul(argv[3], NULL, 10) : 0;
    if (found != 1 || limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords || argc != 4 || n == 0 || n > 100000) {
      printf("gs1-submit --sizes: REFUSED, nothing submitted: %s\n", found != 1 ? "XenosGPUSubmitWords absent" :
             limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords ? "XenosGPUSubmitWords outside 4096..kXenosCheckLimitWords" :
             "usage: gs1-submit --sizes LIST COUNT (COUNT 1..100000)");
      return 2;
    }
    if (xenos_open(&client) != KERN_SUCCESS) {
      printf("FAIL open\ngs1-submit: FAIL\n");
      return 1;
    }
    int r = sizesRun(&client, limit, argv[2], n);
    xenos_close(&client);
    if (r == 2) return 2;
    printf("gs1-submit: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
  }
  if (argc > 1) count = (uint32_t)strtoul(argv[1], NULL, 10);
  if (found != 1 || limit < kXenosCheckMaxWords || limit > kXenosCheckLimitWords || limit <= kBadWord || count == 0 ||
      count > 100000) {
    printf("gs1-submit: REFUSED, nothing submitted: XenosGPUSubmitWords %s (a gs1 kernel publishes 7680)\n",
           found == 1 ? "outside 4096..7680" : found == 0 ? "absent" : "absent: no XenosGPU service");
    return 2;
  }
  criterion(limit == 7680, "2", (snprintf(line, sizeof(line), "XenosGPUSubmitWords = %u (7680)", limit), line));

  kr = xenos_open(&client);
  if (kr != KERN_SUCCESS) {
    printf("FAIL open: 0x%08x\ngs1-submit: FAIL\n", kr);
    return 1;
  }
  kr = xenos_alloc(&client, (limit + 1) * 4, &buffer);
  times = malloc(count * sizeof(double));
  if (kr != KERN_SUCCESS || times == NULL) {
    printf("FAIL alloc: 0x%08x\ngs1-submit: FAIL\n", kr);
    xenos_close(&client);
    return 1;
  }
  for (i = 0; i <= limit; i++) buffer.cpu[i] = kNop;
  __asm__ volatile("sync" ::: "memory");
  xenos_status(&client, &lost, &frames0, &completed);
  lostSeen |= lost;
  uint64_t start = mach_absolute_time();

  /* (4) and (7): COUNT batches of each size. */
  sizes[0] = 1; sizes[1] = kXenosCheckMaxWords; sizes[2] = kXenosCheckMaxWords + 1; sizes[3] = 6144; sizes[4] = limit;
  for (s = 0; s < 5; s++) {
    uint32_t accepted = 0, waited = 0, shown = 0;
    for (i = 0; i < count; i++) {
      uint64_t t0 = mach_absolute_time();
      kr = xenos_submit(&client, &buffer, 0, sizes[s], &sequence, &reason, &word);
      if (kr == KERN_SUCCESS) {
        accepted++;
        if (xenos_wait(&client, sequence, kWaitMS, &completed, &elapsed) == KERN_SUCCESS &&
            (int32_t)(completed - sequence) >= 0) {
          waited++;
        }
      } else if (shown++ < 3) {
        printf("  submit of %u words: 0x%08x reason %u word %u\n", sizes[s], kr, reason, word);
      }
      times[i] = toUS(mach_absolute_time() - t0);
      if ((i & 63) == 0) {
        xenos_status(&client, &lost, &frames1, &completed);
        lostSeen |= lost;
      }
    }
    qsort(times, count, sizeof(double), compare);
    median[s] = times[count / 2];
    worst[s] = times[count - 1];
    printf("  %4u words: %u of %u accepted, %u completed within %u ms; submit to wait's return: median %.1f us, "
           "p90 %.1f us, max %.1f us\n", sizes[s], accepted, count, waited, kWaitMS, median[s], times[count * 9 / 10],
           worst[s]);
    snprintf(line, sizeof(line), "%u words: %u accepted, %u completed within %u ms, of %u", sizes[s], accepted, waited,
             kWaitMS, count);
    criterion(accepted == count && waited == count, "4", line);
  }
  double seconds = toUS(mach_absolute_time() - start) / 1e6;
  xenos_status(&client, &lost, &frames1, &completed);
  lostSeen |= lost;
  criterion(lostSeen == 0, "4", (snprintf(line, sizeof(line), "Status lost %u throughout", lostSeen), line));
  snprintf(line, sizeof(line), "frames %.1f a second during the %.1f s of batches (at least 30)",
           (frames1 - frames0) / seconds, seconds);
  criterion((frames1 - frames0) / seconds >= 30.0, "6", line);
  snprintf(line, sizeof(line), "median %u words %.1f us, at most 2 x median %u words %.1f us", limit, median[4],
           kXenosCheckMaxWords, median[1]);
  criterion(median[4] <= 2.0 * median[1], "7", line);

  /* (5): one word over the limit, refused before the check. Straight to the kernel: libxenos since the client half of A1
     refuses it itself, without a kernel call. (Row 166's binary, 7ba5605a..., was built from 86c7414 with the client
     before that half, which passed it to the kernel the same way.) */
  sequence = reason = word = 0;
  kr = IOConnectMethodScalarIScalarO(client.connection, kXenosGPUSubmit, 3, 3, buffer.handle, 0, limit + 1, &sequence,
                                     &reason, &word);
  xenos_last_refusal(&client, &reason, &word, &detail);
  snprintf(line, sizeof(line), "%u words: 0x%08x (kIOReturnBadArgument 0x%08x), LastRefusal %u/%u/0x%08x (0/0/0)",
           limit + 1, kr, kIOReturnBadArgument, reason, word, detail);
  criterion(kr == kIOReturnBadArgument && reason == 0 && word == 0 && detail == 0, "5", line);

  /* (5b): the check reads past word 4096: a type-1 header at word 7000 of a batch of the limit's size. */
  buffer.cpu[kBadWord] = kType1;
  __asm__ volatile("sync" ::: "memory");
  kr = xenos_submit(&client, &buffer, 0, limit, &sequence, &reason, &word);
  buffer.cpu[kBadWord] = kNop;
  __asm__ volatile("sync" ::: "memory");
  xenos_last_refusal(&client, &reason, &word, &detail);
  snprintf(line, sizeof(line), "type 1 at word %u of %u: 0x%08x, LastRefusal %u/%u/0x%08x (%u/%u/0x%08x)", kBadWord, limit,
           kr, reason, word, detail, kXenosCheckPacketType, kBadWord, kType1);
  criterion(kr == kIOReturnBadArgument && reason == kXenosCheckPacketType && word == kBadWord && detail == kType1, "5b",
            line);

  /* Afterwards one NOP still completes. */
  kr = xenos_submit(&client, &buffer, 0, 1, &sequence, &reason, &word);
  if (kr == KERN_SUCCESS) kr = xenos_wait(&client, sequence, kWaitMS, &completed, &elapsed);
  xenos_status(&client, &lost, &frames1, &completed);
  snprintf(line, sizeof(line), "a NOP after the refusals: 0x%08x, lost %u", kr, lost);
  criterion(kr == KERN_SUCCESS && lost == 0, "4", line);

  xenos_free(&client, &buffer);
  xenos_close(&client);
  free(times);
  printf("gs1-submit: %s\n", failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
