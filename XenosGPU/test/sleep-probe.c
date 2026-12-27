/*
 * sleep-probe.c (2026-12-27, gpusys; the lead's job 3 of 03:29): what IOSleep(1) lasts on this machine, by a call the
 * kernel has already, without loading anything. XenosGPU's fence wait (XenosGPU::waitFence), outside the full screen,
 * sleeps IOSleep(1) between its looks at the fence; up to 0.0.6d8 (and in 0.0.5, the default's) its limit counts those
 * sleeps, so a wait for a fence that never comes, with a limit of N ms, makes exactly N IOSleep(1) calls and returns
 * kIOReturnTimeout. This tool asks for such a wait (a sequence 2^30 past the one completed) and times the call with this
 * process's clock (mach_absolute_time, converted by the kernel's own time base frequency); the kernel's own elapsed time
 * (the time base / 50, so 0.25 % short on l3t's 49.875 MHz) comes back with the answer. From 0.0.6d9 the limit is counted
 * by the time base instead, so there the call lasts N ms and shows that fix; the sleeps are then not counted.
 *   sleep-probe N...   one wait per N (1 to 10000 ms), in order; per wait one line:
 *     "probe N: answer 0x..., kernel US, process US, per sleep US.UU"
 *   An N whose wait could pass the kernel's 32-bit time base (85.9 s) is skipped once an earlier wait shows it would:
 *   "probe N: skipped (...)". exit 0 when every wait answered kIOReturnTimeout; 1 otherwise; 2 without XenosGPU.
 * It opens one XenosGPU client (any user may; no full-screen attach, no submit, no allocation) and closes it.
 * The wait is uninterruptible on these versions: the stall logger may name this tool UWAIT during it.
 * Build (G5): gcc-4.0 -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk -std=gnu99 -Wall \
 *   -Wextra -I libxenos -I XenosGPU/src -Wl,-dead_strip -Wl,-dead_strip_dylibs -o sleep-probe \
 *   XenosGPU/test/sleep-probe.c libxenos/xenos_client.c -framework IOKit -framework CoreFoundation
 *   (-dead_strip drops libxenos' unused calls, among them its 64-bit clock, so that libgcc_s is not linked: it then links
 *   only IOKit, CoreFoundation and libSystem, as fs-test and fs-props do)
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <mach/mach_time.h>
#include "xenos_client.h"
#include "XenosGPUProtocol.h"

/* This process's clock in microseconds, in doubles (no 64-bit division or conversion: either would link libgcc_s, which
   the other tools of this folder do not need). A double holds whole microseconds exactly for far longer than any probe. */
static double now_us(void) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0 && mach_timebase_info(&base) != KERN_SUCCESS) return 0;
  if (base.denom == 0) return 0;
  const uint64_t ticks = mach_absolute_time();  /* in two 32-bit halves: a 64-bit conversion would also need libgcc_s */
  const double whole = (double)(uint32_t)(ticks >> 32) * 4294967296.0 + (double)(uint32_t)ticks;
  return whole * (double)base.numer / (double)base.denom / 1000.0;
}

int main(int argc, char **argv) {
  XenosClient client;
  uint32_t lost = 0, frames = 0, completed = 0;
  double perSleepUS = 0;                       /* the longest per-sleep time seen so far, for the 85.9 s guard */
  int i, bad = 0;
  if (argc < 2) {
    printf("usage: sleep-probe N...   (N from 1 to 10000 ms)\n");
    return 2;
  }
  if (xenos_open(&client) != KERN_SUCCESS) {
    printf("sleep-probe: no XenosGPU client\n");
    return 2;
  }
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS) {
    printf("sleep-probe: no status\n");
    xenos_close(&client);
    return 2;
  }
  printf("sleep-probe: lost %u, frames %u, completed %u\n", lost, frames, completed);
  for (i = 1; i < argc; i++) {
    const long n = strtol(argv[i], NULL, 10);
    uint32_t done = 0, kernelUS = 0;
    double t0, t1;
    kern_return_t kr;
    if (n < 1 || n > 10000) {
      printf("probe %s: not from 1 to 10000\n", argv[i]);
      bad = 1;
      continue;
    }
    if (perSleepUS * (double)n > 80e6) {       /* the kernel's elapsed time would pass the 32-bit time base's wrap */
      printf("probe %ld: skipped (%.0f us a sleep so far: over 80 s)\n", n, perSleepUS);
      continue;
    }
    if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS) {
      printf("probe %ld: no status\n", n);
      bad = 1;
      continue;
    }
    t0 = now_us();
    /* The kernel's wait itself (method kXenosGPUWait), not libxenos' xenos_wait, which waits again after an abort. */
    kr = IOConnectMethodScalarIScalarO(client.connection, kXenosGPUWait, 2, 2, completed + 0x40000000u, (uint32_t)n, &done,
                                       &kernelUS);
    t1 = now_us();
    if ((t1 - t0) / (double)n > perSleepUS) perSleepUS = (t1 - t0) / (double)n;
    printf("probe %ld: answer 0x%08x, kernel %u us, process %.0f us, per sleep %.2f us\n", n, kr, kernelUS, t1 - t0,
           (t1 - t0) / (double)n);
    fflush(stdout);
    if (kr != (kern_return_t)0xe00002d6) bad = 1; /* kIOReturnTimeout */
  }
  xenos_close(&client);
  return bad;
}
