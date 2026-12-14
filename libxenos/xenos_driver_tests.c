/*
 * xenos_driver_tests.c
 * libxenos: driver tests with several batches and clients (GPU plan step 1.4b part 2). See
 * xenos_driver_tests.h and the plan's 1.4b part 2 log for the pass rules.
 */

#include "xenos_driver_tests.h"
#include "XenosCommandCheck.h"
#include "xenos_2d_catalog.h"
#include "xenos_2d_tests.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const XenosTest *testNamed(const char *name) {
  for (uint32_t i = 0; i < xenos_test_count; i++)
    if (!strcmp(xenos_tests[i].name, name)) return &xenos_tests[i];
  return NULL;
}

static void begin(XenosTestReport *r) {
  memset(r, 0, sizeof *r);
  r->pixels = XENOS_TEST_PIXELS;
}

/* Records one check in the summary; a failed check counts as a mismatch. */
static void check(XenosTestReport *r, int ok, const char *format, ...) {
  char line[96];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof line, format, args);
  va_end(args);
  size_t used = strlen(r->summary);
  snprintf(r->summary + used, sizeof r->summary - used, "%s%s %s", used ? "; " : "", ok ? "ok" : "FAIL", line);
  if (!ok) r->mismatches++;
}

static void finishPicture(XenosTestReport *r) {
  int found = 0;
  r->hash = 2166136261U;
  for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) {
    r->hash = (r->hash ^ r->image[i]) * 16777619U;
    if (r->mask[i] == XENOS_PIXEL_WRONG && !found) {
      found = 1;
      r->firstX = i % XENOS_TEST_SIDE;
      r->firstY = i / XENOS_TEST_SIDE;
      r->observed = r->image[i];
      r->expected = r->reference[i];
    }
  }
}

/* Writes the clear test's commands for seed into buffer (data at memory, commands in buffer). */
static uint32_t buildClear(const XenosTestMemory *memory, const XenosBuffer *commands, uint32_t seed) {
  XenosCmd cmd;
  xenos_test_prepare(memory);
  xenos_cmd_init(&cmd, (uint32_t *)(commands->cpu + XENOS_TEST_COMMANDS / 4), XENOS_TEST_COMMAND_WORDS);
  return testNamed("clear")->build(memory, seed, &cmd);
}

/* ---- Reused allocation ---- */

static int runReuse(XenosClient *a, uint32_t seed, XenosTestReport *r) {
  static XenosTestReport one;
  const XenosTest *clear = testNamed("clear");
  uint32_t sequence = 0, reason = 0, word = 0, detail = 0, completed = 0, elapsed = 0, words = 0;
  begin(r);
  XenosBuffer buffer;
  if (xenos_alloc(a, XENOS_TEST_MEMORY, &buffer) != KERN_SUCCESS) {
    check(r, 0, "allocate");
    return 0;
  }
  XenosTestMemory memory = { buffer.gpu, buffer.cpu };

  /* 1. Three clears in the same allocation; each fills a band of the picture. */
  int clears = 0;
  for (uint32_t k = 0; k < 3; k++) {
    uint32_t colourSeed = seed * 3 + k + 1;
    words = buildClear(&memory, &buffer, colourSeed);
    kern_return_t kr = xenos_submit(a, &buffer, XENOS_TEST_COMMANDS, words, &sequence, &reason, &word);
    if (kr == KERN_SUCCESS) kr = xenos_wait(a, sequence, 2000, &completed, &elapsed);
    memset(&one, 0, sizeof one);
    int ok = kr == KERN_SUCCESS && clear->verify(&memory, colourSeed, &one);
    clears += ok;
    r->fence = sequence;
    r->submissions++;
    uint32_t firstRow = k * 32 / 3, endRow = k == 2 ? 32 : (k + 1) * 32 / 3;   /* rows 0-9, 10-20, 21-31 */
    for (uint32_t y = firstRow; y < endRow; y++) {
      for (uint32_t x = 0; x < 32; x++) {
        uint32_t i = y * 32 + x;
        r->image[i] = one.image[i];
        r->reference[i] = one.reference[i];
        r->mask[i] = kr == KERN_SUCCESS ? one.mask[i] : XENOS_PIXEL_WRONG;
      }
    }
    if (!ok) r->mismatches += kr == KERN_SUCCESS ? one.mismatches : 1;
  }
  size_t used = strlen(r->summary);
  snprintf(r->summary + used, sizeof r->summary - used, "%s 3 clears in one allocation: %d right",
           clears == 3 ? "ok" : "FAIL", clears);
  uint32_t before[XENOS_TEST_PIXELS];
  for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) before[i] = buffer.cpu[XENOS_TEST_READBACK / 4 + i];

  /* 2. A second client: the first client's handle, then its memory by address. */
  XenosClient b;
  XenosBuffer other;
  if (xenos_open(&b) != KERN_SUCCESS) {
    check(r, 0, "second client");
  } else if (xenos_alloc(&b, XENOS_TEST_MEMORY, &other) != KERN_SUCCESS) {
    check(r, 0, "second client allocate");
    xenos_close(&b);
  } else {
    kern_return_t kr = xenos_submit(&b, &buffer, XENOS_TEST_COMMANDS, words, &sequence, &reason, &word);
    check(r, kr == kIOReturnNotFound, "foreign handle 0x%08x", kr);
    XenosTestMemory intoA = { buffer.gpu, other.cpu };   /* addresses in A, data and commands in B */
    uint32_t intoWords = buildClear(&intoA, &other, seed + 99);
    kr = xenos_submit(&b, &other, XENOS_TEST_COMMANDS, intoWords, &sequence, &reason, &word);
    reason = 0;
    if (kr != KERN_SUCCESS) xenos_last_refusal(&b, &reason, &word, &detail);
    r->submissions += 2;
    check(r, kr == kIOReturnBadArgument && (reason == kXenosCheckResolveTarget || reason == kXenosCheckVertexFetch ||
                                            reason == kXenosCheckTextureFetch),
          "into its memory refused, reason %u", reason);
    uint32_t changed = 0;
    for (uint32_t i = 0; i < XENOS_TEST_PIXELS; i++) changed += buffer.cpu[XENOS_TEST_READBACK / 4 + i] != before[i];
    check(r, changed == 0, "its memory unchanged (%u words)", changed);
    xenos_free(&b, &other);
    xenos_close(&b);
  }

  /* 3. The first client frees the allocation and tries its handle again. */
  kern_return_t kr = xenos_free(a, &buffer);
  check(r, kr == KERN_SUCCESS, "free 0x%08x", kr);
  kr = xenos_submit(a, &buffer, XENOS_TEST_COMMANDS, words, &sequence, &reason, &word);
  r->submissions++;
  check(r, kr == kIOReturnNotFound, "stale handle 0x%08x", kr);
  finishPicture(r);
  return r->mismatches == 0;
}

/* ---- Several clients ---- */

enum { kClients = 4 };

static int runClients(XenosClient *a, uint32_t seed, XenosTestReport *r) {
  static XenosTestReport one;
  const XenosTest *clear = testNamed("clear");
  XenosClient extra[kClients - 1];
  XenosClient *clients[kClients];
  XenosBuffer buffers[kClients];
  uint32_t sequences[kClients], seeds[kClients], words[kClients];
  int opened[kClients], allocated[kClients];
  uint32_t heap = 0, freeStart = 0, allocations = 0, largest = 0;
  begin(r);
  memset(opened, 0, sizeof opened);
  memset(allocated, 0, sizeof allocated);
  memset(sequences, 0, sizeof sequences);
  xenos_heap(a, &heap, &freeStart, &allocations, &largest);

  clients[0] = a;
  opened[0] = 1;
  for (int i = 1; i < kClients; i++) {
    clients[i] = &extra[i - 1];
    opened[i] = xenos_open(clients[i]) == KERN_SUCCESS;
  }
  int ready = 1;
  for (int i = 0; i < kClients; i++) {
    allocated[i] = opened[i] && xenos_alloc(clients[i], XENOS_TEST_MEMORY, &buffers[i]) == KERN_SUCCESS;
    ready &= allocated[i];
  }
  check(r, ready, "%d clients with memory", kClients);

  /* Back to back: all four submit before anyone waits. */
  int submitted = 0;
  for (int i = 0; ready && i < kClients; i++) {
    XenosTestMemory memory = { buffers[i].gpu, buffers[i].cpu };
    uint32_t reason, word;
    seeds[i] = seed * kClients + i + 1;
    words[i] = buildClear(&memory, &buffers[i], seeds[i]);
    submitted += xenos_submit(clients[i], &buffers[i], XENOS_TEST_COMMANDS, words[i], &sequences[i], &reason,
                              &word) == KERN_SUCCESS;
  }
  r->submissions = submitted;
  int inOrder = submitted == kClients;
  for (int i = 1; inOrder && i < kClients; i++) inOrder = (int32_t)(sequences[i] - sequences[i - 1]) > 0;
  if (ready) {
    check(r, inOrder, "fences in submission order (%u %u %u %u)", sequences[0], sequences[1], sequences[2],
          sequences[3]);
  }

  /* Each client's colour in its quarter of the picture. */
  int right = 0;
  for (int i = 0; ready && i < kClients; i++) {
    uint32_t completed = 0, elapsed = 0;
    XenosTestMemory memory = { buffers[i].gpu, buffers[i].cpu };
    memset(&one, 0, sizeof one);
    int ok = sequences[i] != 0 && xenos_wait(clients[i], sequences[i], 2000, &completed, &elapsed) == KERN_SUCCESS &&
             clear->verify(&memory, seeds[i], &one);
    right += ok;
    r->fence = sequences[i] > r->fence ? sequences[i] : r->fence;
    for (uint32_t y = (i / 2) * 16; y < (i / 2) * 16 + 16; y++) {
      for (uint32_t x = (i % 2) * 16; x < (i % 2) * 16 + 16; x++) {
        uint32_t p = y * 32 + x;
        r->image[p] = one.image[p];
        r->reference[p] = one.reference[p];
        r->mask[p] = ok ? one.mask[p] : XENOS_PIXEL_WRONG;
      }
    }
  }
  if (ready) check(r, right == kClients, "%d of %d colours right", right, kClients);

  /* The three extra clients unmap and close without freeing; the app's client frees its own. */
  for (int i = kClients - 1; i >= 0; i--) {
    if (i == 0) {
      if (allocated[0]) xenos_free(a, &buffers[0]);
    } else if (opened[i]) {
      if (allocated[i]) xenos_unmap(clients[i], &buffers[i]);
      xenos_close(clients[i]);
    }
  }
  uint32_t freeNow = 0, waited = 0;
  for (; waited <= 2000; waited += 50) {
    xenos_heap(a, &heap, &freeNow, &allocations, &largest);
    if (freeNow == freeStart) break;
    usleep(50000);
  }
  check(r, freeNow == freeStart, "memory of closed clients freed after %u ms", waited);
  finishPicture(r);
  return r->mismatches == 0;
}

/* ---- Copy in tiles (gpu-window-tile-capture) ---- */

enum { kTileSide = 256, kTilesAcross = 4, kTileSize = 60, kTilesFrom = 8, kTileScratch = 0x10000, kTileCommands = 0x20000,
       kTileDst = 0x40000, kTileSrc = 0x80000, kTileCommandBytes = 0x2000 };

static int runCopyTiles(XenosClient *client, uint32_t seed, XenosTestReport *r) {
  static uint32_t want[kTileSide * kTileSide], source[kTileSide * kTileSide];
  Xenos2DSurface dst, src;
  uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0, submitted = 0, bad = 0, sourceBad = 0;
  begin(r);
  XenosBuffer buffer;
  uint32_t bytes = kTileSrc + kTileSide * kTileSide * 4;
  if (xenos_alloc(client, bytes, &buffer) != KERN_SUCCESS) {
    check(r, 0, "allocate");
    return 0;
  }
  xenos_2d_surface_init(&dst, buffer.gpu + kTileDst, kTileSide, kTileSide);
  xenos_2d_surface_init(&src, buffer.gpu + kTileSrc, kTileSide, kTileSide);
  for (uint32_t y = 0; y < kTileSide; y++)
    for (uint32_t x = 0; x < kTileSide; x++) {
      uint32_t at = xenos_2d_word(&dst, x, y);
      buffer.cpu[kTileDst / 4 + at] = want[at] = xenos_2d_pattern(seed, 0, x, y);
      buffer.cpu[kTileSrc / 4 + at] = source[at] = xenos_2d_pattern(seed, 1, x, y);
    }
  /* 16 pieces of 60 x 60 pixels, one submission each, queued without waiting in between. */
  kern_return_t kr = KERN_SUCCESS;
  for (uint32_t t = 0; t < kTilesAcross * kTilesAcross && kr == KERN_SUCCESS; t++) {
    Xenos2DOp op;
    XenosCmd cmd;
    Xenos2DScratch scratch = { buffer.gpu + kTileScratch + t * XENOS_2D_SCRATCH_CHUNK, buffer.cpu + (kTileScratch + t * XENOS_2D_SCRATCH_CHUNK) / 4 };
    memset(&op, 0, sizeof op);
    op.kind = XENOS_2D_COPY;
    op.dst = dst;
    op.src = src;
    op.rect.left = kTilesFrom + (t % kTilesAcross) * kTileSize;
    op.rect.top = kTilesFrom + (t / kTilesAcross) * kTileSize;
    op.rect.right = op.rect.left + kTileSize;
    op.rect.bottom = op.rect.top + kTileSize;
    op.srcX = op.rect.left + 3;
    op.srcY = op.rect.top + 5;
    xenos_cmd_init(&cmd, (uint32_t *)(buffer.cpu + (kTileCommands + t * kTileCommandBytes) / 4), kTileCommandBytes / 4);
    if (!xenos_2d_record(&cmd, &op, 0, &scratch) || cmd.overflow) {
      kr = KERN_FAILURE;
      break;
    }
    kr = xenos_submit(client, &buffer, kTileCommands + t * kTileCommandBytes, cmd.count, &sequence, &reason, &word);
    submitted += kr == KERN_SUCCESS;
    xenos_2d_cpu(&op, want, source);
  }
  r->submissions = submitted;
  r->fence = sequence;
  check(r, submitted == kTilesAcross * kTilesAcross, "%u submissions", submitted);
  if (kr == KERN_SUCCESS) kr = xenos_wait(client, sequence, 4000, &completed, &elapsed);
  check(r, kr == KERN_SUCCESS, "wait 0x%08x", kr);
  for (uint32_t i = 0; i < kTileSide * kTileSide; i++) {
    bad += buffer.cpu[kTileDst / 4 + i] != want[i];
    sourceBad += buffer.cpu[kTileSrc / 4 + i] != source[i];
  }
  /* The picture: every eighth pixel of the 256 x 256. */
  for (uint32_t y = 0; y < 32; y++)
    for (uint32_t x = 0; x < 32; x++) {
      uint32_t i = y * 32 + x, at = xenos_2d_word(&dst, 4 + 8 * x, 4 + 8 * y);
      r->image[i] = buffer.cpu[kTileDst / 4 + at];
      r->reference[i] = want[at];
      r->mask[i] = r->image[i] == want[at] ? XENOS_PIXEL_OK : XENOS_PIXEL_WRONG;
    }
  r->pixels = kTileSide * kTileSide;
  check(r, bad == 0, "65536 pixels, %u wrong", bad);
  check(r, sourceBad == 0, "source unchanged, %u wrong", sourceBad);
  xenos_free(client, &buffer);
  finishPicture(r);
  return r->mismatches == 0;
}

const XenosDriverTest xenos_driver_tests[] = {
  { "reuse", "Driver", "Reused allocation", "gpu-reusable-surface", runReuse },
  { "clients", "Driver", "Several clients", "gpu-multi-client", runClients },
  { "copytiles", "2D", "Copy in tiles", "gpu-window-tile-capture", runCopyTiles },
};
const uint32_t xenos_driver_test_count = sizeof(xenos_driver_tests) / sizeof(xenos_driver_tests[0]);
