/*
 * xenos-test: GPU tests as user programs through XenosGPU's command submission (GPU plan step 1.4).
 * Runs as any user while XenosGPU is loaded.
 *
 *   xenos-test list                          the tests and the reject cases
 *   xenos-test run <name|all> [--seed N] [--repeat N] [--save DIR]
 *                                            (all: the picture tests and the driver tests reuse, clients)
 *                                            draw, wait for the fence, check every pixel
 *   xenos-test reject                        batches the address check must refuse, then a clear
 *   xenos-test staged <name|all> confirm [first [count]]
 *   xenos-test capture NAME SEED FILE       runs a test of run all and saves its memory before and after
 *   xenos-test replay FILE                  runs a captured batch again and compares the memory after
 *   xenos-test bands WIDTH HEIGHT DEPTH SEED [BANDS]   a scene of rectangles drawn in bands, every pixel compared
 *   xenos-test 2d SEED OPERATIONS WHICH [SEPARATE [W H]]   random 2D operations compared with the CPU
 *   xenos-test probe2d N confirm            probe N (1 to 9) for the hang of the faded copy, one thing more than a copy
 *   xenos-test stretchprobe                 B-04 (2026-12-04): which texel the GPU's nearest stretched copy takes per pixel, for
 *                                            shrinking and enlarging factors (C2's proven operation, one small batch each); per case
 *                                            the pixels unlike GL's floor(s0 + (x + 0.5) ds) and the range of d for which every
 *                                            pixel is floor(s + d)
 *   xenos-test stretchprobe sweep           B-04 b04s-2: the same copies with s0 moved in steps of 1/1024 texel, to find how close
 *                                            to a texel edge the GPU's nearest choice stays GL's (along x and along y)
 *   xenos-test stretchprobe random SEED N   B-04 b04s-3: N random nearest stretched copies (1/4 to 6 texels a pixel, x and y at once)
 *                                            against GL's rule, samples within 1/1024 texel of an edge left out
 *   xenos-test formats 8888|565|1555 [ORDER]            how the GPU reads a pixel format
 *                                            batched tests that have not run on hardware through this code yet
 *                                            (step 2.2): only with the owner present, a hang costs the boot
 *   xenos-test context <rounds>               the picture tests through libxenos' XenosContext (step 2.1), four
 *                                            batches in flight, pixels, fences and heap checked
 *   xenos-test status                        running, or lost after a GPU hang (step 1.5)
 *   xenos-test screen SECONDS [keep]         B-01: attach the screen surface (administrator, XenosGPUScreenTest key),
 *                                            show it, draw a moving square into a band of it for SECONDS (1 to 3600)
 *                                            with checked commands, then detach; "keep" exits without detaching (the
 *                                            kernel must show the desktop again when the client closes). Kill it at
 *                                            any time: the desktop must come back.
 *   xenos-test screen SECONDS paced          B-09 (b05): the same, each frame submitted after XenosGPU's screen wait for
 *                                            the band's rows (444 to 636); PASS also needs every wait done in its window
 *                                            (lines 636 to 651), no timeout, and the frame drawn before the scanout could
 *                                            reach the band again
 *   xenos-test screen SECONDS vblank         eye check (2026-12-04): the same, each frame after the wait for the vertical
 *                                            blank (lines 1080 to 1095), drawn before the scanout reaches the band (row 444)
 *   xenos-test screen SECONDS mid            eye check: each frame after the wait for row 540 (the square's middle), so it
 *                                            is drawn while the scanout is inside the square: a tear MUST show there; the
 *                                            frame's timing is not judged, only the waits
 *   xenos-test screen-status [WAIT_MS]      the screen surface: 0 not attached, 1 attached, 2 shown; with WAIT_MS,
 *                                            polls every 10 ms until it is 0 and prints how long that took
 *   xenos-test stress <rounds> [name...]     the tests (all or the named), rounds times, with fence and latency checks;
 *                                            run several at once to test the FIFO across processes
 *
 * --save writes each result as a 32 x 32 PPM (P6) image: DIR/<name>-<seed>.ppm.
 * XENOS_DUMP=DIR writes the test memory 0x1000 to 0x9FFF after each run (staged tests: readback, sample, mips).
 * XENOS_SYNC=0|1|2 selects how cache syncs encode their range (bytes, 256-byte units, whole DRAM),
 * XENOS_SYNC_LAST=1 writes COHER_STATUS_HOST after base and size, XENOS_TC=value the actions of the
 * tests' vertex and texture sync, XENOS_TCINV=0 leaves out the texture cache invalidate, and
 * XENOS_GAP_MS=n waits between runs (step 1.4 cache experiments).
 *
 * Build on the G5 (Mac OS X 10.5 with the 10.4 SDK):
 *   gcc -std=c99 -Wall -arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -I libxenos -I XenosGPU/src -framework IOKit -framework CoreFoundation -o xenos-test \
 *       tools/gpu/xenos-test.c libxenos/xenos_cmd.c libxenos/xenos_tests.c libxenos/xenos_client.c \
 *       libxenos/xenos_driver_tests.c libxenos/xenos_staged_tests.c libxenos/xenos_vertex_tests.c libxenos/xenos_quad_tests.c libxenos/xenos_capture.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c \
 *       libxenos/xenos_2d.c libxenos/xenos_2d_probe.c libxenos/xenos_2d_tests.c libxenos/xenos_2d_catalog.c libxenos/xenos_formats.c libxenos/xenos_state.c libxenos/xenos_edram.c libxenos/xenos_shader.c \
 *       libxenos/xenos_context.c libxenos/xenos_backend_tiger.c XenosGPU/src/XenosCommandCheck.c
 */
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <math.h>
#include "xenos_client.h"
#include "xenos_tests.h"
#include "xenos_driver_tests.h"
#include "xenos_backend_tiger.h"
#include "xenos_staged_tests.h"
#include "xenos_capture.h"
#include "xenos_band_tests.h"
#include "xenos_2d_tests.h"
#include "xenos_2d_probe.h"
#include "xenos_formats.h"
#include "XenosCommandCheck.h"
#include "XenosGPUProtocol.h"

static const char *kReasons[] = {
  "ok", "truncated", "packet type", "opcode", "register", "register value", "constant range",
  "resolve target", "resolve bounds", "vertex fetch", "texture fetch", "shader", "draw", "packet form", "empty", "index buffer"
};

static const char *reasonName(uint32_t reason) {
  return reason < sizeof(kReasons) / sizeof(kReasons[0]) ? kReasons[reason] : "?";
}

static double now(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static XenosClient gClient;
static uint32_t gLastFence;
static unsigned gFenceBackwards;
static uint32_t gLastHash;      /* picture hash of the last finished run */

static void noteFence(void) {
  uint32_t value = gClient.fence[0];
  if ((int32_t)(value - gLastFence) < 0) {
    gFenceBackwards++;
  }
  gLastFence = value;
}

static void savePPM(const char *dir, const XenosTest *test, uint32_t seed, const XenosTestReport *report) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s-%u.ppm", dir, test->name, seed);
  FILE *f = fopen(path, "wb");
  if (f == NULL) {
    perror(path);
    return;
  }
  fprintf(f, "P6\n%d %d\n255\n", XENOS_TEST_SIDE, XENOS_TEST_SIDE);
  for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) {
    unsigned char rgb[3] = { (report->image[i] >> 16) & 0xff, (report->image[i] >> 8) & 0xff,
                             report->image[i] & 0xff };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

typedef struct {
  unsigned runs, passed;
  uint32_t lastSequence;
  unsigned outOfOrder;
  double minUS, maxUS, totalUS;
} RunStats;

/* One run of one test: 0 on pass. */
static int runOne(const XenosTest *test, uint32_t seed, const char *saveDir, int quiet, RunStats *stats) {
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, XENOS_TEST_MEMORY, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("%-10s FAIL allocate: 0x%08x\n", test->name, kr);
    return 1;
  }
  XenosTestMemory memory = { buffer.gpu, buffer.cpu };
  XenosCmd cmd;
  xenos_test_prepare(&memory);
  xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + XENOS_TEST_COMMANDS / 4), XENOS_TEST_COMMAND_WORDS);
  uint32_t words = test->build(&memory, seed, &cmd);
  uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
  int failed = 1;
  double t0 = now();
  kr = words ? xenos_submit(&gClient, &buffer, XENOS_TEST_COMMANDS, words, &sequence, &reason, &word) : KERN_FAILURE;
  if (kr != KERN_SUCCESS) {
    uint32_t detail = 0;
    if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
    printf("%-10s FAIL submit: 0x%08x (reason %u %s, word %u, detail 0x%08x)%s\n", test->name, kr, reason,
           reasonName(reason), word, detail,
           kr == kIOReturnNotResponding ? ": the GPU hung earlier in this boot, reboot to use it again" : "");
  } else if ((kr = xenos_wait(&gClient, sequence, 2000, &completed, &elapsed)) != KERN_SUCCESS) {
    printf("%-10s FAIL wait for fence %u: 0x%08x (completed %u)\n", test->name, sequence, kr, completed);
  } else {
    double us = (now() - t0) * 1e6;
    static XenosTestReport report;
    memset(&report, 0, sizeof report);
    int ok = test->verify(&memory, seed, &report);
    gLastHash = report.hash;
    if (getenv("XENOS_DUMP") != NULL) {                /* the test's memory, 0x1000 to 0x9FFF, big-endian words */
      char path[512];
      snprintf(path, sizeof path, "%s/%s-%u.bin", getenv("XENOS_DUMP"), test->name, seed);
      FILE *f = fopen(path, "wb");
      for (uint32_t i = 0x1000 / 4; f != NULL && i < 0xA000 / 4; i++) {
        uint32_t word = memory.cpu[i];
        fwrite(&word, 4, 1, f);
      }
      if (f != NULL) fclose(f);
    }
    noteFence();
    if (stats != NULL) {
      if (stats->runs != 0 && (int32_t)(sequence - stats->lastSequence) <= 0) stats->outOfOrder++;
      stats->lastSequence = sequence;
      if (stats->runs == 0 || us < stats->minUS) stats->minUS = us;
      if (us > stats->maxUS) stats->maxUS = us;
      stats->totalUS += us;
      stats->runs++;
      stats->passed += ok;
    }
    if (!quiet || !ok) {
      printf("%-10s %s seed %u fence %u, %u words, %.0f us, %u pixels, %u mismatches, hash %08x", test->name,
             ok ? "PASS" : "FAIL", seed, sequence, words, us, report.pixels, report.mismatches, report.hash);
      if (!ok) printf(" (first (%u,%u) 0x%08x, expected 0x%08x)", report.firstX, report.firstY, report.observed,
                      report.expected);
      printf("\n");
    }
    if (saveDir != NULL) savePPM(saveDir, test, seed, &report);
    failed = !ok;
  }
  if (xenos_free(&gClient, &buffer) != KERN_SUCCESS) {
    printf("%-10s note: free refused (in flight or mapped); the driver frees it on exit\n", test->name);
  }
  return failed;
}

/* A driver test (several batches or clients): 0 on pass. */
static int runDriverTest(const XenosDriverTest *test, uint32_t seed) {
  static XenosTestReport report;
  double t0 = now();
  int ok = test->run(&gClient, seed, &report);
  noteFence();
  printf("%-10s %s seed %u fence %u, %u batches, %.0f us: %s\n", test->name, ok ? "PASS" : "FAIL", seed, report.fence,
         report.submissions, (now() - t0) * 1e6, report.summary);
  return !ok;
}

static int cmdRun(int argc, char **argv) {
  const char *name = argc > 2 ? argv[2] : "all", *saveDir = NULL;
  uint32_t seed = 0, repeat = 1;
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoul(argv[++i], NULL, 0);
    else if (!strcmp(argv[i], "--repeat") && i + 1 < argc) repeat = strtoul(argv[++i], NULL, 0);
    else if (!strcmp(argv[i], "--save") && i + 1 < argc) saveDir = argv[++i];
  }
  unsigned failures = 0, runs = 0;
  for (uint32_t r = 0; r < repeat; r++) {
    for (uint32_t t = 0; t < xenos_test_count; t++) {
      if (strcmp(name, "all") && strcmp(name, xenos_tests[t].name)) continue;
      failures += runOne(&xenos_tests[t], seed + r, saveDir, 0, NULL);
      if (getenv("XENOS_GAP_MS") != NULL) usleep(1000 * atoi(getenv("XENOS_GAP_MS")));
      runs++;
    }
    for (uint32_t t = 0; t < xenos_driver_test_count; t++) {
      if (strcmp(name, "all") && strcmp(name, xenos_driver_tests[t].name)) continue;
      failures += runDriverTest(&xenos_driver_tests[t], seed + r);
      runs++;
    }
  }
  if (runs == 0) {
    fprintf(stderr, "no test named %s\n", name);
    return 2;
  }
  printf("run: %u runs, %u failed, fence went backwards %u times\n", runs, failures, gFenceBackwards);
  return failures != 0 || gFenceBackwards != 0;
}

static int cmdReject(void) {
  unsigned failures = 0;
  for (uint32_t i = 0; i < xenos_reject_count; i++) {
    XenosBuffer buffer;
    if (xenos_alloc(&gClient, XENOS_TEST_MEMORY, &buffer) != KERN_SUCCESS) {
      printf("FAIL allocate\n");
      return 1;
    }
    XenosTestMemory memory = { buffer.gpu, buffer.cpu };
    XenosCmd cmd;
    xenos_test_prepare(&memory);
    xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + XENOS_TEST_COMMANDS / 4), XENOS_TEST_COMMAND_WORDS);
    uint32_t words = xenos_reject_cases[i].build(&memory, &cmd);
    uint32_t sequence, reason, word;
    kern_return_t kr = xenos_submit(&gClient, &buffer, XENOS_TEST_COMMANDS, words, &sequence, &reason, &word);
    uint32_t detail = 0;
    if (kr != KERN_SUCCESS) {
      xenos_last_refusal(&gClient, &reason, &word, &detail);
    }
    int ok = kr == kIOReturnBadArgument && reason == xenos_reject_cases[i].reason && sequence == 0;
    printf("  %s %-46s 0x%08x, reason %u %s (expected %u), word %u, detail 0x%08x\n", ok ? "ok:  " : "FAIL:",
           xenos_reject_cases[i].name, kr, reason, reasonName(reason), xenos_reject_cases[i].reason, word, detail);
    failures += !ok;
    xenos_free(&gClient, &buffer);
  }
  printf("after the refusals:\n");
  failures += runOne(&xenos_tests[0], 0, NULL, 0, NULL);
  printf("reject: %s (%u failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}

/* Step 2.3: capture NAME SEED FILE runs a test of run all and saves its memory before and after the batch.
   A batch's memory is zeroed first, so that a capture depends on the test alone. */
static int cmdCapture(const char *name, uint32_t seed, const char *path) {
  for (uint32_t t = 0; t < xenos_test_count; t++) {
    const XenosTest *test = &xenos_tests[t];
    if (strcmp(test->name, name)) continue;
    XenosBuffer buffer;
    kern_return_t kr = xenos_alloc(&gClient, XENOS_TEST_MEMORY, &buffer);
    if (kr != KERN_SUCCESS) {
      printf("capture: allocate: 0x%08x\n", kr);
      return 1;
    }
    uint32_t words = XENOS_TEST_MEMORY / 4, count, sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    uint32_t *before = malloc(XENOS_TEST_MEMORY), *after = malloc(XENOS_TEST_MEMORY);
    uint8_t *file = malloc(xenos_capture_file_bytes(XENOS_TEST_MEMORY));
    XenosTestMemory memory = { buffer.gpu, buffer.cpu };
    XenosCmd cmd;
    for (uint32_t i = 0; i < words; i++) buffer.cpu[i] = 0;
    xenos_test_prepare(&memory);
    xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + XENOS_TEST_COMMANDS / 4), XENOS_TEST_COMMAND_WORDS);
    count = test->build(&memory, seed, &cmd);
    for (uint32_t i = 0; i < words; i++) before[i] = buffer.cpu[i];
    kr = count ? xenos_submit(&gClient, &buffer, XENOS_TEST_COMMANDS, count, &sequence, &reason, &word) : KERN_FAILURE;
    if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 2000, &completed, &elapsed);
    int failed = kr != KERN_SUCCESS;
    if (failed) printf("capture: %s seed %u: submit or wait 0x%08x (reason %u %s)\n", name, seed, kr, reason, reasonName(reason));
    for (uint32_t i = 0; i < words; i++) after[i] = buffer.cpu[i];
    static XenosTestReport report;
    memset(&report, 0, sizeof report);
    if (!failed && !test->verify(&memory, seed, &report)) printf("capture: %s seed %u: the test itself fails\n", name, seed);
    XenosCaptureInfo info = { "", seed, buffer.gpu, XENOS_TEST_MEMORY, XENOS_TEST_COMMANDS, count, 0, 4096 };   /* the discard page */
    snprintf(info.name, sizeof info.name, "%s", name);
    uint32_t length = failed ? 0 : xenos_capture_write(file, &info, before, after);
    FILE *f = length ? fopen(path, "wb") : NULL;
    if (length && (f == NULL || fwrite(file, 1, length, f) != length)) {
      printf("capture: cannot write %s\n", path);
      failed = 1;
    }
    if (f != NULL) fclose(f);
    xenos_free(&gClient, &buffer);
    free(before);
    free(after);
    free(file);
    if (!failed) printf("capture: %s seed %u, GPU address 0x%08x, %u command words, %u bytes\n", name, seed, info.gpu, count, length);
    return failed;
  }
  printf("no test named %s in run all\n", name);
  return 2;
}

/* replay FILE: runs a captured batch again from its saved memory, at whatever address the driver gives, and
   compares the memory afterwards with the capture, outside the command words. */
static int cmdReplay(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL) {
    printf("replay: cannot open %s\n", path);
    return 1;
  }
  uint32_t limit = xenos_capture_file_bytes(XENOS_CAPTURE_MAX_BYTES), length;
  uint8_t *file = malloc(limit);
  length = (uint32_t)fread(file, 1, limit, f);
  fclose(f);
  XenosCaptureInfo info;
  XenosCaptureResult result = xenos_capture_check(file, length, &info);
  if (result != XENOS_CAPTURE_OK) {
    printf("replay: %s: %s\n", path, xenos_capture_result_name(result));
    free(file);
    return 1;
  }
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, info.bytes + XENOS_CAPTURE_ALIGN, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("replay: allocate: 0x%08x\n", kr);
    free(file);
    return 1;
  }
  /* The same place within 8 KiB as in the capture. */
  uint32_t skip = (info.gpu - buffer.gpu) & (XENOS_CAPTURE_ALIGN - 1), gpu = buffer.gpu + skip, words = info.bytes / 4;
  volatile uint32_t *cpu = buffer.cpu + skip / 4;
  uint32_t *commands = malloc(info.commandWords * 4), bad = 0, sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
  uint32_t different = 0, first = 0;
  for (uint32_t i = 0; i < info.commandWords; i++)
    commands[i] = xenos_capture_word(file, &info, 0, info.commandOffset / 4 + i);
  result = xenos_capture_relocate(commands, info.commandWords, info.gpu, info.bytes, gpu, &bad);
  int failed = result != XENOS_CAPTURE_OK;
  if (failed) printf("replay: relocation: %s at word %u\n", xenos_capture_result_name(result), bad);
  for (uint32_t i = 0; i < words; i++) cpu[i] = xenos_capture_word(file, &info, 0, i);
  for (uint32_t i = 0; i < info.commandWords; i++) cpu[info.commandOffset / 4 + i] = commands[i];
  if (!failed) {
    kr = xenos_submit(&gClient, &buffer, skip + info.commandOffset, info.commandWords, &sequence, &reason, &word);
    if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 2000, &completed, &elapsed);
    failed = kr != KERN_SUCCESS;
    if (failed) printf("replay: submit or wait 0x%08x (reason %u %s)\n", kr, reason, reasonName(reason));
  }
  if (!failed) {
    for (uint32_t i = 0; i < words; i++) {
      if (i >= info.commandOffset / 4 && i < info.commandOffset / 4 + info.commandWords) continue;
      if (i >= info.ignoreOffset / 4 && i < (info.ignoreOffset + info.ignoreBytes) / 4) continue;
      if (cpu[i] != xenos_capture_word(file, &info, 1, i) && different++ == 0) first = 4 * i;
    }
    failed = different != 0;
    printf("replay: %s seed %u %s, %u command words, from 0x%08x to 0x%08x", info.name, info.seed, failed ? "FAIL" : "PASS",
           info.commandWords, info.gpu, gpu);
    if (failed) printf(", %u words differ, the first at 0x%04x", different, first);
    printf("\n");
  }
  free(commands);
  free(file);
  xenos_free(&gClient, &buffer);
  return failed;
}

/* Step 2.4: bands WIDTH HEIGHT DEPTH SEED [BANDS] draws rectangles with depth (DEPTH 1) into a picture in bands (as
   planned, or about BANDS) and compares every pixel with the rectangles. */
enum { kBandRectOffset = 0x1000, kBandVertexOffset = 0x2000, kBandCommandOffset = 0x12000, kBandDestOffset = 0x40000 };

static int cmdBands(uint32_t width, uint32_t height, int depth, uint32_t seed, uint32_t forced) {
  XenosBands plan;
  if (forced ? !xenos_bands_plan_forced(&plan, width, height, depth, forced) : !xenos_bands_plan(&plan, width, height, depth)) {
    printf("bands: this size or division is not possible\n");
    return 2;
  }
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, kBandDestOffset + plan.destBytes, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("bands: allocate %u bytes: 0x%08x\n", kBandDestOffset + plan.destBytes, kr);
    return 1;
  }
  XenosBandMemory memory = { buffer.gpu, buffer.cpu, kBandRectOffset, kBandVertexOffset, kBandDestOffset };
  XenosBandScene scene;
  XenosCmd cmd;
  uint32_t words, sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0, mismatches = 0, first = 0, firstSeen = 0;
  volatile uint32_t *dest = buffer.cpu + kBandDestOffset / 4;
  for (uint32_t i = 0; i < plan.destBytes / 4; i++) dest[i] = 0xa5a5a5a5u;
  xenos_band_scene(&scene, &plan, seed);
  xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + kBandCommandOffset / 4), 4096);
  words = xenos_band_build(&memory, &plan, &scene, &cmd);
  double t0 = now();
  kr = words ? xenos_submit(&gClient, &buffer, kBandCommandOffset, words, &sequence, &reason, &word) : KERN_FAILURE;
  int failed = kr != KERN_SUCCESS;
  if (failed) {
    uint32_t detail = 0;
    if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
    printf("bands: submit 0x%08x (reason %u %s, word %u, detail 0x%08x)\n", kr, reason, reasonName(reason), word, detail);
  } else if ((kr = xenos_wait(&gClient, sequence, 4000, &completed, &elapsed)) != KERN_SUCCESS) {
    printf("bands: wait 0x%08x (completed %u)\n", kr, completed);
    failed = 1;
  } else {
    double us = (now() - t0) * 1e6;
    noteFence();
    for (uint32_t y = 0; y < height; y++)
      for (uint32_t x = 0; x < width; x++) {
        uint32_t seen = dest[xenos_band_word(&plan, x, y)], want = xenos_band_expected(&plan, &scene, x, y);
        if (seen != want && mismatches++ == 0) {
          first = y * width + x;
          firstSeen = seen;
        }
      }
    failed = mismatches != 0;
    printf("bands: %s %ux%u depth %d seed %u: %u bands of %u rows, %u rectangles, %u words, %.0f us, %u mismatches", failed ? "FAIL" : "PASS",
           width, height, depth, seed, plan.bands, plan.bandRows, scene.count, words, us, mismatches);
    if (failed) printf(" (first (%u,%u) 0x%08x, expected 0x%08x)", first % width, first / width, firstSeen,
                       xenos_band_expected(&plan, &scene, first % width, first / width));
    printf("\n");
  }
  xenos_free(&gClient, &buffer);
  return failed;
}

/* Step 2.5: 2d SEED OPERATIONS WHICH [SEPARATE [W H]] draws random 2D operations (xenos_2d_tests.h: WHICH 0 any, 1 fills, 2 copies,
   3 blended fills, 4 blended copies, 5 copies within a surface,
   6 the operations of xenos_2d_whole_op on the first one, 7 to 10 copies from a linear ARGB, BGRA, 565 or 1555 source, 11 faded copies, 12 and 13 faded ones from a linear
   ARGB or BGRA source) on two surfaces with sizes from the seed (W x H for the first
   one, if given), SEPARATE 1 one batch per chunk. After each operation every pixel, the padding and the guard pages around the surfaces are compared
   with the CPU result; blended pixels may be 1 off, and the reference continues from what the GPU wrote. */
enum { k2DGuard = 4096, k2DCommands = 0, k2DCommandBytes = 0x10000, k2DScratch = 0x10000 };

/* B-04: the measurement of nearest stretched copies. Source: srcW x 8 texels, texel x has green x (and alpha 255, blue 0x5A); target
   dstW x 8. Row 4 of the target is read; every row samples the same texels in x. */
/* One nearest stretched copy through xenos_2d (C2's operation): source texel n has green n (255 beyond); along x (vertical 0,
   8 rows) or along y (vertical 1, 8 columns), with s = s0 + (i + 1/2) ds at target pixel i. Reads row 4 (column 4) back into
   got[] (green, or -1 for a word that is not the copy's). Returns the kernel's answer. */
static kern_return_t stretchOnce(XenosBuffer *buffer, uint32_t srcAt, uint32_t dstAt, uint32_t total, uint32_t srcN, uint32_t dstN,
                                 float s0, float ds, int vertical, int *got) {
  Xenos2DScratch scratch = { buffer->gpu + k2DScratch, buffer->cpu + k2DScratch / 4 };
  Xenos2DSurface src, dst;
  xenos_2d_surface_init(&src, buffer->gpu + srcAt, vertical ? 8 : srcN, vertical ? srcN : 8);
  xenos_2d_surface_init(&dst, buffer->gpu + dstAt, vertical ? 8 : dstN, vertical ? dstN : 8);
  for (uint32_t i = 0; i < total / 4; i++) buffer->cpu[i] = 0xD0D0D0D0u ^ i;
  for (uint32_t y = 0; y < src.rows; y++)
    for (uint32_t x = 0; x < src.pitch; x++) {
      const uint32_t n = vertical ? y : x;
      buffer->cpu[srcAt / 4 + xenos_2d_word(&src, x, y)] = 0xFF00005Au | (n < 256 ? n : 255) << 8;
    }
  Xenos2DOp op;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.dst = dst;
  op.src = src;
  op.rect.right = vertical ? 8 : dstN;
  op.rect.bottom = vertical ? dstN : 8;
  op.scaled = 1;
  op.s0 = vertical ? 0 : s0;
  op.ds = vertical ? 1 : ds;
  op.t0 = vertical ? s0 : 0;
  op.dt = vertical ? ds : 1;
  uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
  XenosCmd cmd;
  xenos_cmd_init(&cmd, (uint32_t *)buffer->cpu + k2DCommands / 4, 4096);
  for (uint32_t k = 0; k < xenos_2d_chunks(&op); k++) xenos_2d_record(&cmd, &op, k, &scratch);
  kern_return_t kr = cmd.overflow || xenos_2d_chunks(&op) == 0 ? KERN_FAILURE : xenos_submit(&gClient, buffer, k2DCommands, cmd.count, &sequence, &reason, &word);
  if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 4000, &completed, &elapsed);
  noteFence();
  if (kr != KERN_SUCCESS) {
    uint32_t detail = 0;
    if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
    printf("stretchprobe: %u -> %u s0 %.6f ds %.6f%s: submit or wait 0x%08x (reason %u %s, word %u, detail 0x%08x, chunks %u)\n", srcN,
           dstN, s0, ds, vertical ? " down" : "", kr, reason, reasonName(reason), word, detail, xenos_2d_chunks(&op));
    return kr;
  }
  for (uint32_t i = 0; i < dstN; i++) {
    const uint32_t w = buffer->cpu[dstAt / 4 + xenos_2d_word(&dst, vertical ? 4 : i, vertical ? i : 4)];
    got[i] = (w & 0xFF0000FFu) != 0xFF00005Au || (w >> 16 & 255) != 0 ? -1 : (int)(w >> 8 & 255);
  }
  return KERN_SUCCESS;
}

static int cmdStretchProbe(void) {
  static const struct { uint32_t srcW, dstW; float s0, ds; } cases[] = {
    {96, 88, 0, 96.0f / 88}, {96, 84, 0, 96.0f / 84}, {96, 80, 0, 96.0f / 80}, {96, 77, 0, 96.0f / 77}, {88, 32, 0, 2.75f},
    {96, 48, 0, 2.0f}, {96, 64, 0, 1.5f}, {96, 76, 0, 1.25f}, {96, 90, 0, 1.0625f}, {96, 96, 0, 1.0f}, {72, 96, 0, 0.75f},
    {96, 32, 0, 3.0f}, {128, 32, 0, 4.0f}, {96, 88, 0.25f, 96.0f / 88}, {88, 31, 0.25f, 2.75f}, {96, 47, 0.5f, 2.0f},
    {200, 160, 0, 1.25f}, {250, 91, 0, 2.75f}};
  const uint32_t nCases = sizeof cases / sizeof cases[0];
  const uint32_t srcAt = k2DScratch + XENOS_2D_SCRATCH + k2DGuard, dstAt = srcAt + 0x40000, total = dstAt + 0x40000;
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, total, &buffer);
  int failed = 0;
  if (kr != KERN_SUCCESS) {
    printf("stretchprobe: allocate %u bytes: 0x%08x\n", total, kr);
    return 1;
  }
  for (uint32_t c = 0; c < nCases && !failed; c++) {
    int got[256];
    if (stretchOnce(&buffer, srcAt, dstAt, total, cases[c].srcW, cases[c].dstW, cases[c].s0, cases[c].ds, 0, got) != KERN_SUCCESS) {
      failed = 1;
      break;
    }
    double lo = -1e9, hi = 1e9;
    uint32_t unlike = 0, odd = 0, firstUnlike = 0;
    char row[512];
    int at = 0;
    for (uint32_t x = 0; x < cases[c].dstW; x++) {
      const double sPos = (double)cases[c].s0 + (x + 0.5) * (double)cases[c].ds;
      int64_t gl = (int64_t)floor(sPos);
      const int k = got[x];
      if (gl > (int64_t)cases[c].srcW - 1) gl = cases[c].srcW - 1;
      if (k < 0) { odd++; continue; }
      if ((int64_t)k != gl && unlike++ == 0) firstUnlike = x;
      if (k > 0 && (uint32_t)k < cases[c].srcW - 1) {    /* inside: the clamp says nothing about d */
        if (k - sPos > lo) lo = k - sPos;
        if (k + 1 - sPos < hi) hi = k + 1 - sPos;
      }
      if (at < (int)sizeof row - 8) at += snprintf(row + at, sizeof row - at, "%s%d", x ? "," : "", k - (int)gl);
    }
    printf("stretchprobe: %u -> %u s0 %.4f ds %.6f: %u of %u unlike GL (first at x %u), %u odd words; floor(s + d) fits for d in "
           "[%.4f, %.4f)%s\n", cases[c].srcW, cases[c].dstW, cases[c].s0, cases[c].ds, unlike, cases[c].dstW, firstUnlike, odd, lo, hi,
           lo < hi ? "" : " (no constant d)");
    printf("stretchprobe:   GPU minus GL per pixel: %s\n", row);
  }
  printf("stretchprobe: %s\n", failed ? "FAIL (stopped)" : "done");
  xenos_free(&gClient, &buffer);
  return failed;
}

/* B-04 b04s-2 (2026-12-04): how close to a texel edge GL's sample may lie before the GPU's nearest choice can differ. Per
   factor, the copy is repeated with s0 moved by j/1024 texel (j from -24 to 24), so that the samples which land on edges at
   s0 0 come at every distance up to 24/1024 on both sides. Per factor it prints: the pixels below GL (the GPU took floor(s) - 1)
   with the largest s - floor(s) among them, the pixels above GL (floor(s) + 1) with the largest ceil(s) - s, and the closest
   samples on each side where the GPU still agreed. */
static int cmdStretchSweep(void) {
  static const struct { uint32_t srcN, dstN; double ds; int vertical; } cases[] = {
    {96, 88, 96.0 / 88, 0}, {96, 77, 96.0 / 77, 0}, {88, 32, 2.75, 0}, {200, 160, 1.25, 0}, {128, 32, 4, 0}, {96, 48, 2, 0},
    {250, 225, 250.0 / 225, 0}, {240, 180, 4.0 / 3, 0}, {72, 96, 0.75, 0}, {96, 96, 1, 0}, {96, 88, 96.0 / 88, 1}, {96, 48, 2, 1}};
  const uint32_t nCases = sizeof cases / sizeof cases[0];
  const uint32_t srcAt = k2DScratch + XENOS_2D_SCRATCH + k2DGuard, dstAt = srcAt + 0x40000, total = dstAt + 0x40000;
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, total, &buffer);
  int failed = 0;
  if (kr != KERN_SUCCESS) {
    printf("stretchprobe: allocate %u bytes: 0x%08x\n", total, kr);
    return 1;
  }
  for (uint32_t c = 0; c < nCases && !failed; c++) {
    uint32_t pixels = 0, below = 0, above = 0, odd = 0, xBelow = 0, xAbove = 0;
    double worstBelow = 0, worstAbove = 0, closeUp = 1, closeDown = 1;   /* closest agreeing: just above an edge, just below one */
    char perOffset[256];
    int at = 0;
    for (int j = -24; j <= 24 && !failed; j++) {
      const float s0 = (float)(j / 1024.0), ds = (float)cases[c].ds;
      int got[256];
      uint32_t here = 0;
      if (stretchOnce(&buffer, srcAt, dstAt, total, cases[c].srcN, cases[c].dstN, s0, ds, cases[c].vertical, got) != KERN_SUCCESS) {
        failed = 1;
        break;
      }
      for (uint32_t i = 0; i < cases[c].dstN; i++) {
        const double s = (double)s0 + (i + 0.5) * (double)ds, f = s - floor(s);
        const int64_t gl = (int64_t)floor(s);
        if (got[i] < 0) { odd++; continue; }
        if (gl < 1 || gl > (int64_t)cases[c].srcN - 2) continue;             /* the clamp at either end says nothing */
        pixels++;
        if (got[i] == gl - 1) {
          below++, here++;
          if (f > worstBelow) worstBelow = f, xBelow = i;
        } else if (got[i] == gl + 1) {
          above++, here++;
          if (1 - f > worstAbove) worstAbove = 1 - f, xAbove = i;
        } else if (got[i] == gl) {
          if (f < closeUp) closeUp = f;
          if (1 - f < closeDown) closeDown = 1 - f;
        } else {
          odd++;
        }
      }
      if (at < (int)sizeof perOffset - 8) at += snprintf(perOffset + at, sizeof perOffset - at, "%s%u", j > -24 ? "," : "", here);
    }
    if (failed) break;
    printf("stretchsweep: %u -> %u%s ds %.6f: %u pixels, %u odd; GPU below GL %u (largest s - floor(s) %.5f at %u), above GL %u "
           "(largest ceil(s) - s %.5f at %u); agreed down to %.5f above and %.5f below an edge\n", cases[c].srcN, cases[c].dstN,
           cases[c].vertical ? " down" : "", cases[c].ds, pixels, odd, below, worstBelow, xBelow, above, worstAbove, xAbove, closeUp,
           closeDown);
    printf("stretchsweep:   unlike GL per offset j/1024 from -24: %s\n", perOffset);
  }
  printf("stretchsweep: %s\n", failed ? "FAIL (stopped)" : "done");
  xenos_free(&gClient, &buffer);
  return failed;
}

/* B-04 b04s-3 (2026-12-04): random nearest stretched copies, shrinking and enlarging along x and y at once (ds and dt from 1/4
   to 6 texels a pixel, any s0 and t0), each against GL's rule: texel (floor(s), floor(t)) clamped to the source, with
   s = s0 + (x + 1/2) ds, t = t0 + (y + 1/2) dt. The source's texel (x, y) holds green x and red y. Samples within 1/1024 texel
   of an edge are left out and counted (b04s-2: the GPU agreed at every sample 1/1024 or more from an edge). */
static int cmdStretchRandom(uint32_t seed, uint32_t runs) {
  const uint32_t srcAt = k2DScratch + XENOS_2D_SCRATCH + k2DGuard, dstAt = srcAt + 0x40000, total = dstAt + 0x40000;
  const double margin = 1.0 / 1024;
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, total, &buffer);
  uint32_t state = seed * 2654435761u + 17, failedRuns = 0, shrinking = 0, pixels = 0, edges = 0, unlike = 0, odd = 0, stopped = 0;
  if (kr != KERN_SUCCESS) {
    printf("stretchrandom: allocate %u bytes: 0x%08x\n", total, kr);
    return 1;
  }
  Xenos2DScratch scratch = { buffer.gpu + k2DScratch, buffer.cpu + k2DScratch / 4 };
  for (uint32_t run = 0; run < runs; run++) {
    #define NEXT() (state = state * 1664525u + 1013904223u, state >> 8)
    const uint32_t dstW = 8 + NEXT() % 193, dstH = 8 + NEXT() % 57;
    const float ds = 0.25f + (float)(NEXT() % 5751) / 1000.0f, dt = 0.25f + (float)(NEXT() % 5751) / 1000.0f;
    const float s0 = (float)(NEXT() % 4000) / 997.0f, t0 = (float)(NEXT() % 4000) / 991.0f;
    uint32_t srcW = (uint32_t)ceil(s0 + dstW * (double)ds) + 1 - NEXT() % 3, srcH = (uint32_t)ceil(t0 + dstH * (double)dt) + 1 - NEXT() % 3;
    #undef NEXT
    if (srcW > 250) srcW = 250;                       /* beyond: the clamp to the last texel */
    if (srcH > 250) srcH = 250;
    Xenos2DSurface src, dst;
    xenos_2d_surface_init(&src, buffer.gpu + srcAt, srcW, srcH);
    xenos_2d_surface_init(&dst, buffer.gpu + dstAt, dstW, dstH);
    if (src.pitch * src.rows * 4 > 0x40000 || dst.pitch * dst.rows * 4 > 0x40000) continue;
    for (uint32_t i = 0; i < total / 4; i++) buffer.cpu[i] = 0xD0D0D0D0u ^ i;
    for (uint32_t y = 0; y < src.rows; y++)
      for (uint32_t x = 0; x < src.pitch; x++)
        buffer.cpu[srcAt / 4 + xenos_2d_word(&src, x, y)] = 0xFF00005Au | (y < 256 ? y : 255) << 16 | (x < 256 ? x : 255) << 8;
    Xenos2DOp op;
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.mode = XENOS_2D_REPLACE;
    op.dst = dst;
    op.src = src;
    op.rect.right = dstW;
    op.rect.bottom = dstH;
    op.scaled = 1;
    op.s0 = s0;
    op.t0 = t0;
    op.ds = ds;
    op.dt = dt;
    uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    XenosCmd cmd;
    xenos_cmd_init(&cmd, (uint32_t *)buffer.cpu + k2DCommands / 4, 4096);
    for (uint32_t k = 0; k < xenos_2d_chunks(&op); k++) xenos_2d_record(&cmd, &op, k, &scratch);
    kr = cmd.overflow || xenos_2d_chunks(&op) == 0 ? KERN_FAILURE : xenos_submit(&gClient, &buffer, k2DCommands, cmd.count, &sequence, &reason, &word);
    if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 4000, &completed, &elapsed);
    noteFence();
    if (kr != KERN_SUCCESS) {
      uint32_t detail = 0;
      if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
      printf("stretchrandom: run %u (%u x %u from %u x %u, ds %.4f dt %.4f): submit or wait 0x%08x (reason %u %s, word %u, detail 0x%08x, "
             "chunks %u, overflow %d)\n", run, dstW, dstH, srcW, srcH, ds, dt, kr, reason, reasonName(reason), word, detail,
             xenos_2d_chunks(&op), cmd.overflow);
      stopped = 1;
      break;
    }
    uint32_t runUnlike = 0, runOdd = 0, fx = 0, fy = 0;
    int64_t fgot = 0;
    shrinking += ds > 1 || dt > 1;
    for (uint32_t y = 0; y < dstH; y++) {
      const double tv = (double)t0 + (y + 0.5) * (double)dt;
      const double ft = tv - floor(tv);
      int64_t gy = (int64_t)floor(tv);
      if (gy > (int64_t)srcH - 1) gy = srcH - 1;
      for (uint32_t x = 0; x < dstW; x++) {
        const double sv = (double)s0 + (x + 0.5) * (double)ds, fs = sv - floor(sv);
        int64_t gx = (int64_t)floor(sv);
        const uint32_t w = buffer.cpu[dstAt / 4 + xenos_2d_word(&dst, x, y)];
        if (gx > (int64_t)srcW - 1) gx = srcW - 1;
        if ((w & 0xFF0000FFu) != 0xFF00005Au) { runOdd++; continue; }
        if ((fs < margin || fs > 1 - margin) && gx < (int64_t)srcW - 1) { edges++; continue; }
        if ((ft < margin || ft > 1 - margin) && gy < (int64_t)srcH - 1) { edges++; continue; }
        pixels++;
        if ((int64_t)(w >> 8 & 255) != gx || (int64_t)(w >> 16 & 255) != gy) {
          if (runUnlike++ == 0) fx = x, fy = y, fgot = (int64_t)(w >> 8 & 255) - gx + 1000 * ((int64_t)(w >> 16 & 255) - gy);
        }
      }
    }
    unlike += runUnlike;
    odd += runOdd;
    if (runUnlike || runOdd) {
      failedRuns++;
      if (failedRuns <= 20)
        printf("stretchrandom: run %u: %u x %u from %u x %u, s0 %.5f t0 %.5f ds %.4f dt %.4f: %u unlike GL (first at %u, %u: "
               "GPU minus GL %lld + 1000 x rows), %u odd words\n", run, dstW, dstH, srcW, srcH, s0, t0, ds, dt, runUnlike, fx, fy,
               (long long)fgot, runOdd);
    }
  }
  printf("stretchrandom: seed %u, %u runs (%u shrinking in x or y): %u pixels compared, %u within 1/1024 of an edge left out, "
         "%u unlike GL, %u odd words; %u runs unlike; %s\n", seed, runs, shrinking, pixels, edges, unlike, odd, failedRuns,
         stopped ? "FAIL (stopped)" : failedRuns ? "done, NOT as GL" : "done, as GL");
  xenos_free(&gClient, &buffer);
  return stopped || failedRuns;
}

static int cmd2D(uint32_t seed, uint32_t operations, uint32_t which, int separate, uint32_t width, uint32_t height) {
  Xenos2DSurface surface[2];
  uint32_t offset[2], bytes[2], state = seed * 2654435761u + 7, at = k2DScratch + XENOS_2D_SCRATCH + k2DGuard, total;
  uint32_t w0 = 8 + (state >> 4) % 693, h0 = 8 + (state >> 9) % 300, w1 = 8 + (state >> 14) % 300, h1 = 8 + (state >> 19) % 400;
  if (width != 0) {
    w0 = width;
    h0 = height;
  }
  bytes[0] = xenos_2d_surface_init(&surface[0], 0, w0, h0);
  offset[0] = at;
  at += bytes[0] + k2DGuard;
  if (which >= XENOS_2D_FADED) {
    if (getenv("XENOS_FADE") == NULL || strcmp(getenv("XENOS_FADE"), "confirm")) {
      printf("2d: faded copies have not passed on the Xbox; XENOS_FADE=confirm runs them, a hang costs the boot\n");
      return 2;
    }
    xenos_2d_allow_fade = 1;
  }
  const int linear = which >= 7 && which != XENOS_2D_FADED;
  if (linear) {                                          /* a linear source in format which - 6, or - 11 faded */
    Xenos2DFormat format = (Xenos2DFormat)(which > XENOS_2D_FADED ? which - XENOS_2D_FADED : which - 6);
    uint32_t unit = 256 / xenos_2d_pixel_bytes(format);
    bytes[1] = xenos_2d_linear_init(&surface[1], 0, w1, h1, ((w1 + unit - 1) / unit + (state >> 3) % 3) * unit, format);
  } else {
    bytes[1] = xenos_2d_surface_init(&surface[1], 0, w1, h1);
  }
  offset[1] = at;
  at += bytes[1] + k2DGuard;
  total = (at + 4095) & ~4095U;
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, total, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("2d: allocate %u bytes: 0x%08x\n", total, kr);
    return 1;
  }
  uint32_t *pixels[2], words = total / 4, done = 0, worst = 0, failed = 0, chunksMost = 0;
  Xenos2DScratch scratch = { buffer.gpu + k2DScratch, buffer.cpu + k2DScratch / 4 };
  for (int s = 0; s < 2; s++) {
    surface[s].gpu = buffer.gpu + offset[s];
    pixels[s] = malloc(bytes[s]);
  }
  for (uint32_t i = 0; i < words; i++) buffer.cpu[i] = 0xD0D0D0D0u ^ i;
  for (int s = 0; s < 2; s++)
    for (uint32_t i = 0; i < bytes[s] / 4; i++) {
      state = state * 1664525u + 1013904223u;
      pixels[s][i] = state ^ (state << 13);
      buffer.cpu[offset[s] / 4 + i] = pixels[s][i];
    }
  double gpuSeconds = 0;
  for (uint32_t n = 0; n < operations && !failed; n++) {
    Xenos2DOp op;
    int dst = 0, src = 0;
    if (which == XENOS_2D_WHOLE) xenos_2d_whole_op(&surface[0], n % XENOS_2D_WHOLE_COUNT, &op);
    else if (linear)
      do xenos_2d_random_op(surface, &state, which > XENOS_2D_FADED ? XENOS_2D_FADED : which <= 8 && n % 2 ? XENOS_2D_BLENDED_COPIES : XENOS_2D_COPIES, &op, &dst, &src);
      while (dst != 0 || src != 1);
    else xenos_2d_random_op(surface, &state, which, &op, &dst, &src);
    chunksMost = xenos_2d_chunks(&op) > chunksMost ? xenos_2d_chunks(&op) : chunksMost;
    uint32_t chunks = xenos_2d_chunks(&op), sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    xenos_2d_cpu(&op, pixels[dst], pixels[src]);
    for (uint32_t first = 0; first < chunks && !failed;) {
      XenosCmd cmd;
      uint32_t last = separate ? first + 1 : chunks;
      xenos_cmd_init(&cmd, (uint32_t *)buffer.cpu + k2DCommands / 4, 4096);
      for (uint32_t c = first; c < last; c++) xenos_2d_record(&cmd, &op, c, &scratch);
      double t0 = now();
      kr = cmd.overflow ? KERN_FAILURE : xenos_submit(&gClient, &buffer, k2DCommands, cmd.count, &sequence, &reason, &word);
      if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 4000, &completed, &elapsed);
      gpuSeconds += now() - t0;
      if (kr != KERN_SUCCESS) {
        uint32_t detail = 0;
        if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
        printf("2d: submit or wait 0x%08x (reason %u %s, word %u, detail 0x%08x, overflow %d)\n", kr, reason, reasonName(reason), word,
               detail, cmd.overflow);
        failed = 1;
      }
      first = last;
    }
    noteFence();
    /* Everything from the scratch on: surfaces, padding and guard pages. */
    /* Faded and blended: 2, the owner's limit of 2026-12-01 (the GPU rounds the faded source before it blends). */
    uint32_t limit = op.mode == XENOS_2D_REPLACE && !op.fade ? 0 : op.fade && op.mode != XENOS_2D_REPLACE ? 2 : 1;
    for (uint32_t i = (k2DScratch + XENOS_2D_SCRATCH) / 4; i < words && !failed; i++) {
      uint32_t want = 0xD0D0D0D0u ^ i, seen = buffer.cpu[i];
      int in = -1;
      for (int s = 0; s < 2; s++)
        if (i >= offset[s] / 4 && i < offset[s] / 4 + bytes[s] / 4) {
          want = pixels[s][i - offset[s] / 4];
          in = s;
        }
      if (seen == want) continue;
      uint32_t delta = 0;
      for (unsigned shift = 0; shift < 32; shift += 8) {
        uint32_t a = (seen >> shift) & 0xff, b = (want >> shift) & 0xff, d = a > b ? a - b : b - a;
        if (d > delta) delta = d;
      }
      if (delta > worst && in >= 0) worst = delta;
      if (in == dst && delta <= limit) {
        pixels[in][i - offset[in] / 4] = seen;
        continue;
      }
      uint32_t x = 0, y = 0;
      for (uint32_t k = 0; in >= 0 && surface[in].format == XENOS_2D_TILED && k < surface[in].pitch * surface[in].rows; k++)
        if (xenos_2d_word(&surface[in], k % surface[in].pitch, k / surface[in].pitch) == i - offset[in] / 4) {
          x = k % surface[in].pitch;
          y = k / surface[in].pitch;
          break;
        }
      printf("2d: FAIL seed %u operation %u kind %d mode %d dst %d src %d rect %u,%u,%u,%u source %u,%u: %s word %u (%u,%u) 0x%08x, expected 0x%08x\n",
             seed, n, op.kind, op.mode, dst, src, op.rect.left, op.rect.top, op.rect.right, op.rect.bottom, op.srcX, op.srcY,
             in < 0 ? "guard" : "surface", i, x, y, seen, want);
      failed = 1;
    }
    if (!failed) done++;
  }
  printf("2d: %s seed %u: %u operations (which %u, %s), surfaces %ux%u and %ux%u, up to %u chunks, worst blended difference %u, %.1f ms\n", failed ? "FAIL" : "PASS", seed,
         done, which, separate ? "one batch per chunk" : "one batch", w0, h0, w1, h1, chunksMost, worst, gpuSeconds * 1e3);
  free(pixels[0]);
  free(pixels[1]);
  xenos_free(&gClient, &buffer);
  return failed;
}

/* Step 4.3 g1b: one probe (libxenos/xenos_2d_probe.c): a 64 x 64 copy with one thing more, compared pixel by pixel. */
static int cmdProbe2D(uint32_t n) {
  const uint32_t first = k2DScratch + XENOS_2D_SCRATCH + k2DGuard, second = first + 64 * 64 * 4 + k2DGuard, total = second + 64 * 64 * 4 + k2DGuard;
  const Xenos2DProbe *probe = &xenos_2d_probes[n - 1];
  uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0, wrong = 0, outside = 0, shown = 0, worst = 0;
  Xenos2DOp op;
  XenosBuffer buffer;
  XenosCmd cmd;
  kern_return_t kr = xenos_alloc(&gClient, total, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("probe2d: allocate: 0x%08x\n", kr);
    return 1;
  }
  printf("probe2d %u: %s\n", n, probe->name);
  fflush(stdout);
  memset(&op, 0, sizeof op);
  xenos_2d_surface_init(&op.dst, buffer.gpu + first, 64, 64);
  xenos_2d_surface_init(&op.src, buffer.gpu + second, 64, 64);
  op.kind = XENOS_2D_COPY;
  op.rect.right = op.rect.bottom = 64;
  for (uint32_t i = 0; i < total / 4; i++) buffer.cpu[i] = 0xD0D0D0D0u ^ i;
  for (uint32_t i = 0; i < 4096; i++) buffer.cpu[second / 4 + i] = i * 2654435761u;
  Xenos2DScratch scratch = { buffer.gpu + k2DScratch, buffer.cpu + k2DScratch / 4 };
  xenos_cmd_init(&cmd, (uint32_t *)buffer.cpu + k2DCommands / 4, 4096);
  xenos_2d_probe = probe;
  xenos_2d_record(&cmd, &op, 0, &scratch);
  xenos_2d_probe = NULL;
  kr = cmd.overflow ? KERN_FAILURE : xenos_submit(&gClient, &buffer, k2DCommands, cmd.count, &sequence, &reason, &word);
  if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 4000, &completed, &elapsed);
  if (kr != KERN_SUCCESS) {
    printf("probe2d %u: FAIL submit or wait 0x%08x (reason %u %s, word %u)\n", n, kr, reason, reasonName(reason), word);
    return 1;
  }
  noteFence();
  for (uint32_t i = (k2DScratch + XENOS_2D_SCRATCH) / 4; i < total / 4; i++) {
    const uint32_t seen = buffer.cpu[i];
    if (i >= first / 4 && i < first / 4 + 4096) {
      const uint32_t source = (i - first / 4) * 2654435761u, want = xenos_2d_probe_pixel(probe, source);
      if (!probe->exact && shown < 4 && i % 997 == 0) {
        printf("probe2d %u: source 0x%08x became 0x%08x\n", n, source, seen);
        shown++;
      }
      for (unsigned shift = 0; shift < 32; shift += 8) {
        uint32_t a = (seen >> shift) & 0xff, b = (want >> shift) & 0xff, d = a > b ? a - b : b - a;
        if (d > worst) worst = d;
      }
      wrong += seen != want;
    } else if (seen != (i >= second / 4 && i < second / 4 + 4096 ? (i - second / 4) * 2654435761u : 0xD0D0D0D0u ^ i)) {
      outside++;
    }
  }
  xenos_free(&gClient, &buffer);
  const int failed = outside != 0 || (probe->exact && (probe->lastWord == 0xE2000000u ? wrong != 0 : worst > 1));
  printf("probe2d %u: %s, %u of 4096 pixels differ, worst channel %u, %u words outside changed%s\n", n, failed ? "FAIL" : "PASS", wrong, worst, outside,
         probe->exact ? "" : " (the pixels are not judged)");
  return failed;
}

/* Step 2.5 part 2: formats NAME [ORDER] draws a texture of NAME (8888, 565, 1555) with every byte order and every assignment of
   its components to the colour channels and compares with the CPU conversion (xenos_formats.h). */
static int cmdFormats(const char *name, uint32_t order) {
  static const char *names[XENOS_PROBE_KINDS] = { "8888", "565", "1555" };
  uint32_t kind = 0, combos = 0, runs = 0;
  while (kind < XENOS_PROBE_KINDS && strcmp(names[kind], name)) kind++;
  if (kind == XENOS_PROBE_KINDS) return 2;
  XenosBuffer buffer;
  kern_return_t kr = xenos_alloc(&gClient, XENOS_PROBE_BYTES, &buffer);
  if (kr != KERN_SUCCESS) {
    printf("formats: allocate: 0x%08x\n", kr);
    return 1;
  }
  XenosProbeMemory memory = { buffer.gpu, buffer.cpu };
  uint32_t found = 0, failed = 0, best = 0, bestEndian = 0, bestSwizzle[4] = { 0, 0, 0, 0 };
  int bestVersion = 0;
  xenos_probe_write(&memory, kind, order);
  for (uint32_t endian = 0; endian < 4 && !failed; endian++)
    for (uint32_t r = 0; r < 4 && !failed; r++)
      for (uint32_t g = 0; g < 4 && !failed; g++)
        for (uint32_t b = 0; b < 4 && !failed; b++) {
          if (r == g || g == b || r == b) continue;
          uint32_t swizzle[4] = { r, g, b, kind == XENOS_PROBE_8888 ? 6 - r - g - b : 5 };   /* the fourth, or one */
          uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
          XenosCmd cmd;
          xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + XENOS_PROBE_COMMANDS / 4), XENOS_PROBE_COMMAND_WORDS);
          for (uint32_t i = 0; i < XENOS_PROBE_PIXELS; i += 64) buffer.cpu[xenos_probe_result_word(i)] = 0xa5a5a5a5u;
          uint32_t count = xenos_probe_build(&memory, kind, endian, swizzle, &cmd);
          kr = count ? xenos_submit(&gClient, &buffer, XENOS_PROBE_COMMANDS, count, &sequence, &reason, &word) : KERN_FAILURE;
          if (kr == KERN_SUCCESS) kr = xenos_wait(&gClient, sequence, 2000, &completed, &elapsed);
          combos++;
          if (kr != KERN_SUCCESS) {
            printf("formats: submit or wait 0x%08x (reason %u %s)\n", kr, reason, reasonName(reason));
            failed = 1;
            break;
          }
          runs++;
          for (int version = 0; version < (kind == XENOS_PROBE_8888 ? 1 : 2); version++) {
            uint32_t equal = 0;
            for (uint32_t i = 0; i < XENOS_PROBE_PIXELS; i++)
              equal += buffer.cpu[xenos_probe_result_word(i)] == xenos_probe_convert(kind, xenos_probe_value(kind, order, i), version);
            if (equal > best) {
              best = equal;
              bestEndian = endian;
              bestVersion = version;
              for (int k = 0; k < 4; k++) bestSwizzle[k] = swizzle[k];
            }
            if (equal == XENOS_PROBE_PIXELS) {
              found++;
              printf("formats: %s order %u: endian %u, R G B A from components %u %u %u %u, %s: all %u equal\n", name, order, endian,
                     swizzle[0], swizzle[1], swizzle[2], swizzle[3], version ? "bits repeated" : "rounded", equal);
            }
          }
        }
  noteFence();
  if (!failed)
    printf("formats: %s order %u: %u batches, %u complete matches, best %u of %u (endian %u, components %u %u %u %u, %s)\n", name, order, runs, found,
           best, XENOS_PROBE_PIXELS, bestEndian, bestSwizzle[0], bestSwizzle[1], bestSwizzle[2], bestSwizzle[3],
           bestVersion ? "bits repeated" : "rounded");
  xenos_free(&gClient, &buffer);
  return failed || found == 0;
}

/* Step 2.2: the staged tests over seeds first to first + count - 1; stops at the first failure. Different
   pictures are counted by hash, so a test that ignores its seed shows up. */
static int cmdStaged(const char *name, uint32_t first, uint32_t count) {
  unsigned ran = 0;
  for (uint32_t t = 0; t < xenos_staged_test_count; t++) {
    const XenosTest *test = &xenos_staged_tests[t];
    if (strcmp(name, "all") && strcmp(name, test->name)) continue;
    uint32_t *hashes = calloc(count, sizeof *hashes);
    uint32_t different = 0;
    ran++;
    for (uint32_t n = 0; n < count; n++) {
      RunStats stats;
      memset(&stats, 0, sizeof stats);
      if (runOne(test, first + n, NULL, count > 1, &stats)) {
        printf("staged: stopped at %s, seed %u\n", test->name, first + n);
        free(hashes);
        return 1;
      }
      uint32_t k = 0;
      while (k < different && hashes[k] != gLastHash) k++;
      if (k == different) hashes[different++] = gLastHash;
    }
    if (count > 1) printf("%-15s %u seeds from %u: PASS, %u different pictures\n", test->name, count, first, different);
    free(hashes);
  }
  return ran == 0 ? 2 : 0;
}

/* Step 2.1: the same batches as "run", through XenosContext: recorded in its command slots, up to four in
   flight, buffers released with a deferred free. */
static int cmdContext(uint32_t rounds) {
  static XenosContext context;
  static XenosTestReport report;
  struct { XenosBuffer buffer; uint32_t fence, seed, test; int used; } flight[4];
  uint32_t heap, start = 0, allocations, largest, now_ = 0, failed = 0, runs = 0, outOfOrder = 0, last = 0;
  XenosBackend backend;
  XenosResult result;
  memset(flight, 0, sizeof flight);
  xenos_heap(&gClient, &heap, &start, &allocations, &largest);
  xenos_backend_tiger(&backend, &gClient);
  if ((result = xenos_context_init(&context, &backend)) != XENOS_OK) {
    printf("context init: %s\n", xenos_result_name(result));
    return 1;
  }
  xenos_context_precheck(&context, 1920, 1080);
  for (uint32_t n = 0; n < rounds * xenos_test_count + 4 && failed < 20; n++) {
    uint32_t slot = n % 4;
    if (flight[slot].used) {
      const XenosTest *test = &xenos_tests[flight[slot].test];
      XenosTestMemory memory = { flight[slot].buffer.gpu, flight[slot].buffer.cpu };
      result = xenos_context_wait(&context, flight[slot].fence, 2000);
      memset(&report, 0, sizeof report);
      int ok = result == XENOS_OK && test->verify(&memory, flight[slot].seed, &report);
      runs++;
      if (!ok) {
        failed++;
        printf("%-10s FAIL seed %u fence %u: %s, %u mismatches\n", test->name, flight[slot].seed, flight[slot].fence,
               xenos_result_name(result), report.mismatches);
      }
      flight[slot].used = 0;
      if ((result = xenos_buffer_release(&context, &flight[slot].buffer)) != XENOS_OK) {
        printf("release: %s\n", xenos_result_name(result));
        failed++;
      }
    }
    if (n >= rounds * xenos_test_count) continue;
    uint32_t t = n % xenos_test_count, seed = n / xenos_test_count;
    XenosCmd *cmd;
    if ((result = xenos_buffer_create(&context, XENOS_TEST_MEMORY, &flight[slot].buffer)) != XENOS_OK ||
        (cmd = xenos_begin(&context)) == NULL) {
      printf("begin: %s\n", xenos_result_name(context.lastError));
      failed++;
      break;
    }
    XenosTestMemory memory = { flight[slot].buffer.gpu, flight[slot].buffer.cpu };
    xenos_test_prepare(&memory);
    xenos_tests[t].build(&memory, seed, cmd);
    if ((result = xenos_submit_batch(&context, &flight[slot].fence)) != XENOS_OK) {
      printf("submit: %s (reason %u %s)\n", xenos_result_name(result), context.refusal.reason,
             reasonName(context.refusal.reason));
      failed++;
      break;
    }
    if (last != 0 && (int32_t)(flight[slot].fence - last) <= 0) outOfOrder++;
    last = flight[slot].fence;
    flight[slot].seed = seed;
    flight[slot].test = t;
    flight[slot].used = 1;
  }
  result = xenos_context_destroy(&context);
  xenos_heap(&gClient, &heap, &now_, &allocations, &largest);
  printf("context: %u runs, %u failed, %u fences out of order, destroy %s, heap %s\n", runs, failed, outOfOrder,
         xenos_result_name(result), now_ == start ? "back at its start value" : "NOT back at its start value");
  return failed != 0 || outOfOrder != 0 || result != XENOS_OK || now_ != start || runs != rounds * xenos_test_count;
}

static int selected(int argc, char **argv, int first, const char *name) {
  if (argc <= first) return 1;
  for (int i = first; i < argc; i++)
    if (!strcmp(argv[i], name)) return 1;
  return 0;
}

static int cmdStress(uint32_t rounds, int argc, char **argv) {
  RunStats stats;
  memset(&stats, 0, sizeof stats);
  uint32_t perRound = 0;
  for (uint32_t t = 0; t < xenos_test_count; t++) perRound += selected(argc, argv, 3, xenos_tests[t].name);
  double t0 = now();
  for (uint32_t r = 0; r < rounds; r++)
    for (uint32_t t = 0; t < xenos_test_count; t++)
      if (selected(argc, argv, 3, xenos_tests[t].name)) runOne(&xenos_tests[t], r, NULL, 1, &stats);
  double seconds = now() - t0;
  printf("stress pid %d: %u runs, %u passed, %u out of order, fence backwards %u, latency min %.0f avg %.0f "
         "max %.0f us, %.1f runs/s, last fence %u\n", (int)getpid(), stats.runs, stats.passed, stats.outOfOrder,
         gFenceBackwards, stats.minUS, stats.runs ? stats.totalUS / stats.runs : 0, stats.maxUS,
         stats.runs / seconds, stats.lastSequence);
  return stats.passed != rounds * perRound || stats.outOfOrder || gFenceBackwards;
}

/* B-01: the screen surface. The band is 768 x 192 at (576, 444); the square 128 x 128 moves 8 pixels a frame. */
static int cmdScreen(uint32_t seconds, int keep, int paced) {
  enum { BandX = 576, BandY = 444, BandW = 768, BandH = 192, Square = 128 };
  Xenos2DSurface screen;
  XenosBuffer buffer;
  uint32_t status = 9, seed = 0, completed = 0, elapsed = 0, frames = 0, refused = 0, slow = 0, x = 0, shownAt = 0;
  uint32_t waitsDone = 0, waitTimeouts = 0, waitOther = 0, outsideWindow = 0, late = 0, lineMin = 0xffff, lineMax = 0;
  uint32_t waitsNotShown = 0, waitsStill = 0;
  int waitedNotShown = 0;
  double t0, worst = 0, waitSum = 0, drawnWorst = 0;
  kern_return_t kr;
  if (seconds < 1 || seconds > 3600) { fprintf(stderr, "screen: 1 to 3600 seconds\n"); return 2; }
  /* paced 1: after the band's rows (drawn before the scanout reaches the band again, 1125 - 192 - 16 lines of 14.8 us later);
     2: after the start of the vertical blank (drawn before row 444: 45 blank lines and 444 rows, less the 16-line window);
     3: after row 540, inside the square: drawn while the scanout is there (a tear by design; the timing is not judged) */
  const uint32_t waitTop = paced == 2 ? 0 : BandY, waitBottom = paced == 2 ? 1080 : paced == 3 ? BandY + 96 : BandY + BandH;
  /* b07: the window is wider for the band (XENOS_GPU_WAIT_WINDOW: 64 lines), so its budget is smaller (16 before) */
  const double budget = paced == 2 ? (45 - XENOS_GPU_WAIT_WINDOW(1080u, 0u, 1080u) + BandY) * 14.8e-6
                                   : (1125 - BandH - XENOS_GPU_WAIT_WINDOW(1080u, (uint32_t)BandY, (uint32_t)(BandY + BandH))) * 14.8e-6;
  xenos_2d_surface_init(&screen, kXenosGPUScreenAddress, 1920, 1080);
  screen.format = XENOS_2D_SCANOUT;
  kr = xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status);
  printf("screen: status before %u (0x%08x)\n", status, kr);
  if (kr != KERN_SUCCESS || status != 0) return 1;
  kr = xenos_alloc(&gClient, k2DScratch + XENOS_2D_SCRATCH, &buffer);
  if (kr != KERN_SUCCESS) { printf("screen: allocation 0x%08x\n", kr); return 1; }
  Xenos2DScratch scratch = { buffer.gpu + k2DScratch, buffer.cpu + k2DScratch / 4 };
  kr = xenos_screen(&gClient, kXenosGPUScreenAttach, 0, &seed);
  printf("screen: attach 0x%08x, seed fence %u\n", kr, seed);
  if (kr != KERN_SUCCESS) { xenos_free(&gClient, &buffer); return 1; }
  kr = xenos_wait(&gClient, seed, 2000, &completed, &elapsed);
  if (kr != KERN_SUCCESS) { printf("screen: seed wait 0x%08x\n", kr); return 1; }   /* closing restores */
  t0 = now();
  for (;;) {
    double f0 = now(), dt;
    uint32_t sequence = 0, reason = 0, word = 0, detail = 0, c;
    Xenos2DOp op[2];
    XenosCmd cmd;
    if (f0 - t0 >= seconds) break;
    memset(op, 0, sizeof op);
    op[0].kind = op[1].kind = XENOS_2D_FILL;
    op[0].dst = op[1].dst = screen;
    op[0].rect = (Xenos2DRect){ BandX, BandY, BandX + BandW, BandY + BandH };
    op[0].color = 0xFF202830;
    x = (frames * 8) % (BandW - Square);
    op[1].rect = (Xenos2DRect){ BandX + x, BandY + 32, BandX + x + Square, BandY + 32 + Square };
    op[1].color = 0xFF000000 | ((frames * 3) & 0xFF) << 16 | 0x80 << 8 | (255 - ((frames * 3) & 0xFF));
    xenos_cmd_init(&cmd, (uint32_t *)buffer.cpu + k2DCommands / 4, 4096);
    /* each operation its own scratch slots: chunk c of an operation writes its vertices (and a fill's colour) at slot c of the
       scratch it is given, and nothing is drawn before the submit. With one scratch for both, the square's chunks overwrote the
       band's and the band's commands drew the square's quads (run sheet step 3 on 2026-12-04: no band, a trail of squares). */
    for (int o = 0, slot = 0; o < 2; o++) {
      const uint32_t chunks = xenos_2d_chunks(&op[o]);
      const Xenos2DScratch mine = { scratch.gpu + slot * XENOS_2D_SCRATCH_CHUNK, scratch.cpu + slot * XENOS_2D_SCRATCH_CHUNK / 4 };
      if (chunks == 0 || slot + chunks > XENOS_2D_MAX_CHUNKS) { cmd.overflow = 1; break; }
      for (c = 0; c < chunks; c++) xenos_2d_record(&cmd, &op[o], c, &mine);
      slot += chunks;
    }
    double waited = 0;
    if (paced && !cmd.overflow) {
      uint32_t line = 0;
      const double w0 = now();
      kern_return_t wr = xenos_screen(&gClient, kXenosGPUScreenWait, waitTop << 16 | waitBottom, &line);
      waited = now();
      waitSum += waited - w0;
      /* b07: before the surface is shown the wait returns at once (flag); a still scan line ends it early (flag); the window
         after the rows is XENOS_GPU_WAIT_WINDOW lines (16 in b05 and b06; a kernel before b07 returns no flags) */
      const uint32_t flags = line & ~kXenosGPUWaitLineMask, window = XENOS_GPU_WAIT_WINDOW(1080u, waitTop, waitBottom);
      line &= kXenosGPUWaitLineMask;
      waitedNotShown = (flags & kXenosGPUWaitNotShown) != 0;
      if (waitedNotShown) waitsNotShown++;
      if (flags & kXenosGPUWaitStill) waitsStill++;
      if (wr == KERN_SUCCESS) waitsDone++; else if (wr == kIOReturnTimeout) waitTimeouts++; else waitOther++;
      if (wr == KERN_SUCCESS && !(flags & kXenosGPUWaitNotShown) && (line < waitBottom || line >= waitBottom + window)) outsideWindow++;
      if (!(flags & kXenosGPUWaitNotShown) && line < lineMin) lineMin = line;
      if (!(flags & kXenosGPUWaitNotShown) && line > lineMax) lineMax = line;
      if (wr != KERN_SUCCESS && waitTimeouts + waitOther <= 3) printf("screen: frame %u wait 0x%08x at line %u\n", frames, wr, line);
    }
    kr = cmd.overflow ? KERN_FAILURE : xenos_submit(&gClient, &buffer, k2DCommands, cmd.count, &sequence, &reason, &word);
    if (kr != KERN_SUCCESS) {
      if (kr == kIOReturnBadArgument) xenos_last_refusal(&gClient, &reason, &word, &detail);
      printf("screen: frame %u submit 0x%08x (reason %u %s, word %u, detail 0x%08x, overflow %d)\n", frames, kr, reason,
             reasonName(reason), word, detail, cmd.overflow);
      refused++;
      break;
    }
    kr = xenos_wait(&gClient, sequence, 2000, &completed, &elapsed);
    if (paced && waited > 0) {
      /* the band again after (1125 - 192 - 16) lines of 14.8 us (1080p, 60 Hz); the time includes the fence wait's own delay */
      const double drawn = now() - waited;
      if (drawn > drawnWorst) drawnWorst = drawn;
      if (paced != 3 && drawn > budget && !waitedNotShown) late++;
    }
    if (kr == KERN_SUCCESS) kr = xenos_screen(&gClient, kXenosGPUScreenPresent, sequence, NULL);
    if (kr != KERN_SUCCESS) { printf("screen: frame %u wait or present 0x%08x\n", frames, kr); refused++; break; }
    frames++;
    if (shownAt == 0 && xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status) == KERN_SUCCESS && status == 2) {
      shownAt = frames;
      printf("screen: shown after %u frames, %.0f ms\n", frames, (now() - t0) * 1e3);
    }
    if (frames % 600 == 0) printf("screen: %u frames, %.0f s\n", frames, now() - t0);
    dt = now() - f0;
    if (dt > worst) worst = dt;
    if (dt > 0.1) slow++;
    if (!paced && dt < 1.0 / 60) usleep((useconds_t)((1.0 / 60 - dt) * 1e6));
  }
  if (paced) {
    printf("screen: paced: %u waits done (%u before the surface was shown), %u timeouts (%u scan line still), %u other; lines %u "
           "to %u, %u outside the window; wait %.2f ms on average; drawn at most %.2f ms after the wait, %u late\n", waitsDone,
           waitsNotShown, waitTimeouts, waitsStill, waitOther, lineMin, lineMax, outsideWindow,
           frames ? waitSum * 1e3 / frames : 0.0, drawnWorst * 1e3, late);
    if (waitTimeouts || waitOther || outsideWindow || late || waitsDone != frames) refused++;
  }
  xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status);
  printf("screen: %u frames in %.1f s, worst frame %.1f ms, %u over 100 ms, status %u before %s\n", frames, now() - t0,
         worst * 1e3, slow, status, keep ? "closing without a detach" : "the detach");
  if (keep) return refused != 0 || shownAt == 0;
  kr = xenos_screen(&gClient, kXenosGPUScreenDetach, 0, NULL);
  xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status);
  printf("screen: detach 0x%08x, status after %u\n", kr, status);
  xenos_free(&gClient, &buffer);
  printf("screen: %s\n", refused == 0 && shownAt != 0 && kr == KERN_SUCCESS && status == 0 ? "PASS" : "FAIL");
  return !(refused == 0 && shownAt != 0 && kr == KERN_SUCCESS && status == 0);
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s list | run <name|all> [--seed N] [--repeat N] [--save DIR] | reject | stress N\n",
            argv[0]);
    return 2;
  }
  if (!strcmp(argv[1], "list")) {
    for (uint32_t t = 0; t < xenos_test_count; t++)
      printf("%-10s %-12s %-32s (%s)\n", xenos_tests[t].name, xenos_tests[t].group, xenos_tests[t].title,
             xenos_tests[t].source);
    for (uint32_t t = 0; t < xenos_driver_test_count; t++)
      printf("%-10s %-12s %-32s (%s)\n", xenos_driver_tests[t].name, xenos_driver_tests[t].group,
             xenos_driver_tests[t].title, xenos_driver_tests[t].source);
    for (uint32_t i = 0; i < xenos_reject_count; i++)
      printf("reject     %s\n", xenos_reject_cases[i].name);
    return 0;
  }
  if (getenv("XENOS_SYNC") != NULL) {
    xenos_sync_mode = atoi(getenv("XENOS_SYNC"));
  }
  if (getenv("XENOS_SYNC_LAST") != NULL) {
    xenos_sync_status_last = atoi(getenv("XENOS_SYNC_LAST"));
  }
  if (getenv("XENOS_TCINV") != NULL) {
    xenos_texture_cache_invalidate = atoi(getenv("XENOS_TCINV"));
  }
  if (getenv("XENOS_TC") != NULL) {
    xenos_texture_sync_actions = strtoul(getenv("XENOS_TC"), NULL, 0);
  }
  kern_return_t kr = xenos_open(&gClient);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "cannot open XenosGPU's GPU client: 0x%08x\n", kr);
    return 1;
  }
  gLastFence = gClient.fence[0];
  int result;
  if (!strcmp(argv[1], "run")) result = cmdRun(argc, argv);
  else if (!strcmp(argv[1], "reject")) result = cmdReject();
  else if (!strcmp(argv[1], "stress") && argc > 2) result = cmdStress(strtoul(argv[2], NULL, 0), argc, argv);
  else if (!strcmp(argv[1], "staged") && argc >= 4 && !strcmp(argv[3], "confirm"))
    result = cmdStaged(argv[2], argc > 4 ? strtoul(argv[4], NULL, 0) : 1, argc > 5 ? strtoul(argv[5], NULL, 0) : 1);
  else if (!strcmp(argv[1], "staged")) {
    fprintf(stderr, "staged tests have not run on hardware; with the owner present: staged <name|all> confirm\n");
    for (uint32_t t = 0; t < xenos_staged_test_count; t++) printf("%s\n", xenos_staged_tests[t].name);
    result = 2;
  } else if (!strcmp(argv[1], "context") && argc > 2) result = cmdContext(strtoul(argv[2], NULL, 0));
  else if (!strcmp(argv[1], "capture") && argc == 5) result = cmdCapture(argv[2], strtoul(argv[3], NULL, 0), argv[4]);
  else if (!strcmp(argv[1], "bands") && (argc == 6 || argc == 7))
    result = cmdBands(strtoul(argv[2], NULL, 0), strtoul(argv[3], NULL, 0), atoi(argv[4]), strtoul(argv[5], NULL, 0),
                      argc == 7 ? strtoul(argv[6], NULL, 0) : 0);
  else if (!strcmp(argv[1], "2d") && (argc == 5 || argc == 6 || argc == 8))
    result = cmd2D(strtoul(argv[2], NULL, 0), strtoul(argv[3], NULL, 0), strtoul(argv[4], NULL, 0), argc >= 6 && atoi(argv[5]),
                   argc == 8 ? strtoul(argv[6], NULL, 0) : 0, argc == 8 ? strtoul(argv[7], NULL, 0) : 0);
  else if (!strcmp(argv[1], "stretchprobe") && argc == 2)
    result = cmdStretchProbe();
  else if (!strcmp(argv[1], "stretchprobe") && argc == 3 && !strcmp(argv[2], "sweep"))
    result = cmdStretchSweep();
  else if (!strcmp(argv[1], "stretchprobe") && argc == 5 && !strcmp(argv[2], "random"))
    result = cmdStretchRandom(strtoul(argv[3], NULL, 0), strtoul(argv[4], NULL, 0));
  else if (!strcmp(argv[1], "probe2d") && argc == 4 && !strcmp(argv[3], "confirm") && atoi(argv[2]) >= 1 && atoi(argv[2]) <= XENOS_2D_PROBES)
    result = cmdProbe2D(atoi(argv[2]));
  else if (!strcmp(argv[1], "formats") && (argc == 3 || argc == 4))
    result = cmdFormats(argv[2], argc == 4 ? strtoul(argv[3], NULL, 0) : 0);
  else if (!strcmp(argv[1], "replay") && argc == 3) result = cmdReplay(argv[2]);
  else if (!strcmp(argv[1], "screen-status") && argc <= 3) {
    uint32_t status = 9, limit = argc == 3 ? strtoul(argv[2], NULL, 0) : 0;
    double t0 = now();
    kr = xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status);
    while (kr == KERN_SUCCESS && status != 0 && (now() - t0) * 1e3 < limit) {
      usleep(10000);
      kr = xenos_screen(&gClient, kXenosGPUScreenStatus, 0, &status);
    }
    printf("screen-status: %u after %.0f ms (0x%08x)\n", status, (now() - t0) * 1e3, kr);
    result = kr != KERN_SUCCESS || (limit != 0 && status != 0);
  }
  else if (!strcmp(argv[1], "screen") && (argc == 3 || (argc == 4 && (!strcmp(argv[3], "keep") || !strcmp(argv[3], "paced") ||
                                                                       !strcmp(argv[3], "vblank") || !strcmp(argv[3], "mid")))))
    result = cmdScreen(strtoul(argv[2], NULL, 0), argc == 4 && !strcmp(argv[3], "keep"),
                       argc < 4 ? 0 : !strcmp(argv[3], "paced") ? 1 : !strcmp(argv[3], "vblank") ? 2 : !strcmp(argv[3], "mid") ? 3 : 0);
  else if (!strcmp(argv[1], "status")) {
    uint32_t lost = 0, frames = 0, completed = 0;
    kr = xenos_status(&gClient, &lost, &frames, &completed);
    printf("status: GPU %s, %u frames, fence %u completed (0x%08x)\n",
           lost ? "LOST after a hang (CPU refresh until the next boot)" : "running", frames, completed, kr);
    result = kr != KERN_SUCCESS || lost;
  } else {
    fprintf(stderr, "unknown command\n");
    result = 2;
  }
  xenos_close(&gClient);
  return result;
}
