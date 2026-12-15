/*
 * gs1-submit.c: the submission test of the test entry gs1 (A1, decision 50; docs/gpusys-larger-submission.md,
 * section 10, part 1). A Tiger user-space program; it loads nothing and changes nothing in the system.
 *
 *   gs1-submit [COUNT]      COUNT batches of each size (default 1000)
 *   gs1-submit --property   only reads XenosGPUSubmitWords and says what it found
 *
 * It refuses to run (exit 2, nothing submitted) unless XenosGPU publishes XenosGPUSubmitWords between 4,096 and 7,680:
 * on a kernel without A1 (the default l3s) the property is absent. Then, through the GPU client (libxenos):
 *   - batches of type-2 NOPs of 1, 4,096, 4,097, 6,144 and the limit's words, COUNT of each: every submit accepted, every
 *     fence completed within 100 ms, the time from submit to the wait's return per batch;
 *   - the limit + 1 words: kIOReturnBadArgument with no check (reason 0), LastRefusal unchanged;
 *   - the limit's words with a type-1 header at word 7000: refused by the check (reason 2, word 7000), so the check
 *     reads past word 4096 (one "refused a batch" line in system.log);
 *   - one NOP afterwards still completes; Status: lost 0 throughout, the frames' rate during the run.
 * Prints one line per criterion and "gs1-submit: PASS" or "FAIL". Exit 0 PASS, 1 FAIL, 2 refused to run.
 *
 * Build (G5, as XenosGLD/make-gld.sh builds its programs):
 *   gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -o gs1-submit XenosGPU/test/gs1-submit.c \
 *       libxenos/xenos_client.c -framework IOKit -framework CoreFoundation
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mach/mach_time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include "xenos_client.h"
#include "XenosCommandCheck.h"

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

  /* (5): one word over the limit, refused before the check. */
  kr = xenos_submit(&client, &buffer, 0, limit + 1, &sequence, &reason, &word);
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
