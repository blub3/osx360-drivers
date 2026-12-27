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
 *   sleep-probe --done N...   (0.0.6d11) waits that complete, for the two clocks: a timed-out wait answers with an error,
 *     and an error answer carries no output values (the call's reply holds only its return code), so the kernel's
 *     elapsed time of row 215's waits read 0. Per N (100 to 10000 ms): a child process sleeps N ms, then opens a client
 *     of its own, submits one type-2 NOP (a 4 KiB allocation) and ends; the parent waits meanwhile for the next fence
 *     (the one completed + 1, limit N + 2000 ms). Per wait one line:
 *     "done N: answer 0x..., kernel US, process US, child 0x..."; another client's submit may end a wait earlier (its
 *     process time then shows it). exit 0 when every wait answered 0 and every child submitted; 1 otherwise.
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
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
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

/* --done's child: after ms, one NOP from a client of its own. Exit 0 if the submit was accepted, 1 if not, 2 without a
   client or memory. */
static int doneChild(long ms) {
  XenosClient own;
  XenosBuffer buffer;
  uint32_t sequence = 0, reason = 0, word = 0;
  kern_return_t kr;
  usleep((useconds_t)ms * 1000);
  if (xenos_open(&own) != KERN_SUCCESS) return 2;
  if (xenos_alloc(&own, 4096, &buffer) != KERN_SUCCESS) {
    xenos_close(&own);
    return 2;
  }
  buffer.cpu[0] = 0x80000000u;                 /* a type-2 NOP */
  kr = xenos_submit(&own, &buffer, 0, 1, &sequence, &reason, &word);
  if (kr == KERN_SUCCESS) {
    uint32_t completed = 0, elapsed = 0;
    xenos_wait(&own, sequence, 2000, &completed, &elapsed);   /* the allocation is freed only after its fence anyway */
  }
  xenos_free(&own, &buffer);
  xenos_close(&own);
  return kr == KERN_SUCCESS ? 0 : 1;
}

static int doneMode(XenosClient *client, int argc, char **argv) {
  uint32_t lost = 0, frames = 0, completed = 0;
  int i, bad = 0;
  for (i = 2; i < argc; i++) {
    const long n = strtol(argv[i], NULL, 10);
    uint32_t done = 0, kernelUS = 0;
    double t0, t1;
    kern_return_t kr;
    pid_t child;
    int status = 0;
    if (n < 100 || n > 10000) {
      printf("done %s: not from 100 to 10000\n", argv[i]);
      bad = 1;
      continue;
    }
    if (xenos_status(client, &lost, &frames, &completed) != KERN_SUCCESS) {
      printf("done %ld: no status\n", n);
      bad = 1;
      continue;
    }
    fflush(stdout);
    child = fork();
    if (child == 0) _exit(doneChild(n));
    if (child < 0) {
      printf("done %ld: no child\n", n);
      bad = 1;
      continue;
    }
    t0 = now_us();
    kr = IOConnectMethodScalarIScalarO(client->connection, kXenosGPUWait, 2, 2, completed + 1, (uint32_t)(n + 2000), &done,
                                       &kernelUS);
    t1 = now_us();
    waitpid(child, &status, 0);
    printf("done %ld: answer 0x%08x, kernel %u us, process %.0f us, child 0x%08x\n", n, kr, kernelUS, t1 - t0,
           (unsigned)status);
    fflush(stdout);
    if (kr != KERN_SUCCESS || !WIFEXITED(status) || WEXITSTATUS(status) != 0) bad = 1;
  }
  return bad;
}

int main(int argc, char **argv) {
  XenosClient client;
  uint32_t lost = 0, frames = 0, completed = 0;
  double perSleepUS = 0;                       /* the longest per-sleep time seen so far, for the 85.9 s guard */
  int i, bad = 0;
  if (argc < 2 || (strcmp(argv[1], "--done") == 0 && argc < 3)) {
    printf("usage: sleep-probe N...   (N from 1 to 10000 ms) | sleep-probe --done N...   (N from 100 to 10000 ms)\n");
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
  if (strcmp(argv[1], "--done") == 0) {
    bad = doneMode(&client, argc, argv);
    xenos_close(&client);
    return bad;
  }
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
