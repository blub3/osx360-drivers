/*
 * G4a and G4b: measure readback of a GPU-resolved tiled surface into ordinary CPU memory.
 * The G5 build runs --selftest without XenosGPU. --gpu uses the existing 2D copy
 * commands and an off-screen allocation. --cached compares a separate cached
 * read-only destination with an uncached one.
 */
#include "xenos_2d.h"
#include "XenosReadbackGuard.h"
#ifndef G4_HOST
#include <mach/mach.h>
#include <mach/mach_time.h>
#include "xenos_client.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { Tile = 32, TileWords = Tile * Tile, Trials = 9, GuardWords = 1024 };
static const uint32_t guard = 0x5a5a5a5au;
static const uint32_t sizes[][2] = {{112, 72}, {800, 600}, {1920, 1080}};
static uint16_t tilePixel[TileWords];

static uint32_t pattern(uint32_t x, uint32_t y, uint32_t width, uint32_t seed) {
  return 0xff000000u | (((y * width + x) ^ (seed * 0x00594ddb)) & 0xffffffu);
}

static int initTile(void) {
  unsigned x, y;
  for (x = 0; x < TileWords; x++) tilePixel[x] = TileWords;
  for (y = 0; y < Tile; y++)
    for (x = 0; x < Tile; x++) {
      uint32_t word = xenos_tile_word(x, y);
      if (word >= TileWords || tilePixel[word] != TileWords) return 0;
      tilePixel[word] = (uint16_t)(y * Tile + x);
    }
  return 1;
}

/* The GLD's current loop, with the destination stride exposed for the tests. */
static void readRows(const Xenos2DSurface *surface, const volatile uint32_t *from, uint32_t *out, uint32_t stride) {
  uint32_t x, y;
  for (y = 0; y < surface->height; y++)
    for (x = 0; x < surface->width; x++)
      out[y * stride + x] = from[xenos_2d_word(surface, x, y)];
}

/* Read consecutive words from GPU memory and scatter to a 32 x 32 region in cached memory. */
static void readTiles(const Xenos2DSurface *surface, const volatile uint32_t *from, uint32_t *out, uint32_t stride) {
  uint32_t offset[TileWords], x, y, word;
  for (word = 0; word < TileWords; word++)
    offset[word] = (tilePixel[word] / Tile) * stride + tilePixel[word] % Tile;
  for (y = 0; y < surface->height; y += Tile) {
    const uint32_t height = surface->height - y;
    for (x = 0; x < surface->width; x += Tile, from += TileWords) {
      const uint32_t width = surface->width - x;
      uint32_t *target = out + y * stride + x;
      if (width >= Tile && height >= Tile) {
        for (word = 0; word < TileWords; word++) target[offset[word]] = from[word];
      } else {
        for (word = 0; word < TileWords; word++)
          if (tilePixel[word] / Tile < height && tilePixel[word] % Tile < width)
            target[offset[word]] = from[word];
      }
    }
  }
}

static void setGuard(volatile uint32_t *words, size_t count) {
  size_t i;
  for (i = 0; i < count; i++) words[i] = guard;
}

static int checkGuard(const volatile uint32_t *words, size_t count) {
  size_t i;
  for (i = 0; i < count; i++) if (words[i] != guard) return 0;
  return 1;
}

static int testDestinationGuard(void) {
  uint32_t words[GuardWords] = {0};
  XenosReadbackGuardScan scan = xenos_scan_readback_guard(words, GuardWords);
  if (scan.count != 0) return 0;
  words[0] = 0x12345678u;
  words[GuardWords - 1] = 0xabcdef01u;
  scan = xenos_scan_readback_guard(words, GuardWords);
  return scan.count == 2 && scan.firstWord == 0 && scan.lastWord == GuardWords - 1 && scan.firstValue == words[0];
}

static int checkPicture(const char *method, const uint32_t *out, uint32_t stride, uint32_t width, uint32_t height, uint32_t seed) {
  uint32_t x, y;
  for (y = 0; y < height; y++)
    for (x = 0; x < stride; x++) {
      const uint32_t expected = x < width ? pattern(x, y, width, seed) : guard;
      const uint32_t found = out[y * stride + x];
      if (found != expected) {
        fprintf(stderr, "%s %ux%u seed %u: (%u,%u) expected %08x, got %08x\n",
                method, width, height, seed, x, y, expected, found);
        return 0;
      }
    }
  if (!checkGuard(out - 1, 1) || !checkGuard(out + stride * height, 1)) {
    fprintf(stderr, "%s %ux%u: output guard changed\n", method, width, height);
    return 0;
  }
  return 1;
}

typedef void (*Readback)(const Xenos2DSurface *, const volatile uint32_t *, uint32_t *, uint32_t);
static const Readback readers[] = {readRows, readTiles};
static const char *const names[] = {"rows", "tiles"};

static int testMemory(uint32_t width, uint32_t height) {
  Xenos2DSurface surface;
  const uint32_t stride = width + 7, bytes = xenos_2d_surface_init(&surface, 0, width, height);
  uint32_t *tiled = malloc(bytes), *buffer = malloc((stride * height + 2) * sizeof *buffer), x, y, i;
  int ok = 0;
  if (!tiled || !buffer) goto done;
  setGuard(tiled, bytes / 4);
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) tiled[xenos_2d_word(&surface, x, y)] = pattern(x, y, width, 1);
  for (i = 0; i < 2; i++) {
    setGuard(buffer, stride * height + 2);
    readers[i](&surface, tiled, buffer + 1, stride);
    if (!checkPicture(names[i], buffer + 1, stride, width, height, 1)) goto done;
  }
  ok = 1;
done:
  free(buffer);
  free(tiled);
  return ok;
}

static int selftest(void) {
  static const uint32_t edges[][2] = {{1, 1}, {31, 33}, {32, 32}, {64, 32}, {65, 63}, {63, 65}};
  unsigned i;
  for (i = 0; i < sizeof edges / sizeof *edges; i++)
    if (!testMemory(edges[i][0], edges[i][1])) return 1;
  for (i = 0; i < sizeof sizes / sizeof *sizes; i++)
    if (!testMemory(sizes[i][0], sizes[i][1])) return 1;
  if (!testDestinationGuard()) {
    fprintf(stderr, "g4-readback selftest FAIL (GPU destination guard diagnostics)\n");
    return 1;
  }
  printf("g4-readback selftest PASS (both methods at nine sizes, exact pixels and output guards)\n");
  printf("g4-readback GPU destination guard diagnostics selftest PASS\n");
  return 0;
}

#ifndef G4_HOST
enum { CommandBytes = 0x10000, GuardBytes = GuardWords * 4 };

/* Cached targets are read-only, so dcbf has no dirty CPU data to write back.
 * Step by 32 bytes to cover every line on both the G5 and Xbox. This cost is timed.
 */
static void invalidate(const volatile uint32_t *buffer, uint32_t bytes) {
  const volatile uint8_t *base = (const volatile uint8_t *)buffer;
  uint32_t offset;
  __asm__ volatile("sync" ::: "memory");
  for (offset = 0; offset < bytes; offset += 32)
    __asm__ volatile("dcbf 0,%0" :: "r"(base + offset) : "memory");
  __asm__ volatile("sync" ::: "memory");
}

static int cacheSelftest(void) {
  Xenos2DSurface surface;
  const uint32_t width = 65, height = 63;
  const uint32_t bytes = xenos_2d_surface_init(&surface, 0, width, height);
  vm_address_t address = 0;
  uint32_t *linear = malloc((width * height + 2) * sizeof *linear), *tiled;
  unsigned x, y, seed, method;
  int ok = 0;
  if (!linear) return 1;
  if (vm_allocate(mach_task_self(), &address, bytes, 1) != KERN_SUCCESS) {
    free(linear);
    return 1;
  }
  tiled = (uint32_t *)address;
  for (seed = 1; seed <= 2; seed++) {
    if (vm_protect(mach_task_self(), address, bytes, 0, VM_PROT_READ | VM_PROT_WRITE) != KERN_SUCCESS) goto done;
    for (y = 0; y < height; y++)
      for (x = 0; x < width; x++) tiled[xenos_2d_word(&surface, x, y)] = pattern(x, y, width, seed);
    if (vm_protect(mach_task_self(), address, bytes, 0, VM_PROT_READ) != KERN_SUCCESS) goto done;
    for (method = 0; method < 2; method++) {
      setGuard(linear, width * height + 2);
      invalidate(tiled, bytes);
      readers[method](&surface, tiled, linear + 1, width);
      if (!checkPicture(names[method], linear + 1, width, width, height, seed)) goto done;
    }
  }
  ok = 1;
done:
  vm_deallocate(mach_task_self(), address, bytes);
  free(linear);
  printf("g4-readback cached selftest %s (read-only CPU mapping, two generations)\n", ok ? "PASS" : "FAIL");
  return !ok;
}

static double milliseconds(void) {
  static mach_timebase_info_data_t scale;
  if (!scale.denom) mach_timebase_info(&scale);
  return mach_absolute_time() * ((double)scale.numer / scale.denom / 1e6);
}

static int order(const void *p, const void *q) {
  double a = *(const double *)p, b = *(const double *)q;
  return (a > b) - (a < b);
}

static int draw(XenosClient *client, XenosBuffer *buffer, const Xenos2DOp *op, const Xenos2DScratch *scratch,
                uint32_t *fence) {
  uint32_t i, chunks = xenos_2d_chunks(op);
  if (!chunks) return 0;
  for (i = 0; i < chunks; i++) {
    XenosCmd cmd;
    uint32_t sequence = 0, reason = 0, word = 0, completed = 0, elapsed = 0;
    kern_return_t result;
    xenos_cmd_init(&cmd, (uint32_t *)buffer->cpu, CommandBytes / 4);
    if (!xenos_2d_record(&cmd, op, i, scratch) || cmd.overflow || cmd.count > 4096) return 0;
    result = xenos_submit(client, buffer, 0, cmd.count, &sequence, &reason, &word);
    if (result != KERN_SUCCESS) {
      fprintf(stderr, "copy submission failed: 0x%08x (reason %u, word %u)\n", result, reason, word);
      return 0;
    }
    result = xenos_wait(client, sequence, 1000, &completed, &elapsed);
    if (result != KERN_SUCCESS) {
      fprintf(stderr, "copy fence %u failed: 0x%08x (completed %u)\n", sequence, result, completed);
      return 0;
    }
    *fence = sequence;
  }
  return 1;
}

typedef struct {
  double gpu[Trials], read[2][Trials], invalidate[2][Trials], total[2][Trials];
} ReadbackTimes;

static int checkDestinationGuards(const Xenos2DSurface *surface, const XenosBuffer *target, uint32_t seed,
                                  int cached, const char *stage, uint32_t fence, int logMappedTail) {
  static const char *const sides[] = {"leading", "trailing"};
  const uint32_t offsets[] = {0, target->size - GuardBytes};
  const uint32_t payloadBytes = surface->pitch * surface->rows * 4;
  unsigned side;
  int ok = 1;
  for (side = 0; side < 2; side++) {
    const XenosReadbackGuardScan scan = xenos_scan_readback_guard(target->cpu + offsets[side] / 4, GuardWords);
    const uint32_t firstByte = offsets[side] + scan.firstWord * 4;
    if (side == 1 && logMappedTail) {
      fprintf(stderr, "g4-readback: %ux%u user-after-map handle=%u allocation=0x%08x bytes=%u tail=0x%08x"
                      " nonzero=%u/%u first-word=%u first-value=0x%08x\n",
              surface->width, surface->height, target->handle, target->gpu, target->size, target->gpu + offsets[side],
              scan.count, GuardWords, scan.firstWord, scan.firstValue);
    }
    if (scan.count == 0) continue;
    fprintf(stderr, "%ux%u seed %u: %s GPU destination %s guard changed %s (fence %u)\n"
                    "  allocation GPU 0x%08x size %u, surface GPU 0x%08x size %u, pitch %u rows %u\n"
                    "  %u/%u nonzero words, first guard word %u at allocation byte +0x%08x (GPU 0x%08x),"
                    " expected 00000000, got %08x, last guard word %u\n",
            surface->width, surface->height, seed, cached ? "cached" : "uncached", sides[side], stage, fence,
            target->gpu, target->size, target->gpu + GuardBytes, payloadBytes, surface->pitch, surface->rows,
            scan.count, GuardWords, scan.firstWord, firstByte, target->gpu + firstByte, scan.firstValue, scan.lastWord);
    ok = 0;
  }
  return ok;
}

static int readTarget(const Xenos2DOp *op, const XenosBuffer *target, uint32_t *picture,
                      uint32_t seed, int cached, uint32_t fence, ReadbackTimes *times) {
  const uint32_t width = op->dst.width, height = op->dst.height;
  const volatile uint32_t *tiled = target->cpu + GuardWords;
  unsigned pass;
  for (pass = 0; pass < 2; pass++) {
    const unsigned method = (pass + seed) % 2;
    double start, beforeInvalidate = 0, finished;
    setGuard(picture, width * height + 2);
    if (cached) {
      start = milliseconds();
      beforeInvalidate = start;
      invalidate(target->cpu, target->size);
      if (seed) times->invalidate[method][seed - 1] = milliseconds() - start;
    }
    start = milliseconds();
    readers[method](&op->dst, tiled, picture + 1, width);
    finished = milliseconds();
    if (seed) {
      times->read[method][seed - 1] = finished - start;
      if (cached) times->total[method][seed - 1] = finished - beforeInvalidate;
    }
    if (!checkPicture(names[method], picture + 1, width, width, height, seed)) return 0;
  }
  return checkDestinationGuards(&op->dst, target, seed, cached, "after CPU readback", fence, 0);
}

static double median(double *values) {
  qsort(values, Trials, sizeof *values, order);
  return values[Trials / 2];
}

static int measure(XenosClient *client, uint32_t width, uint32_t height, int compareCache) {
  Xenos2DOp op;
  XenosBuffer work, targets[2];
  Xenos2DScratch scratch;
  const unsigned targetCount = compareCache ? 2 : 1;
  const uint32_t src = CommandBytes + XENOS_2D_SCRATCH + GuardBytes;
  uint32_t dstBytes, srcBytes, seed, x, y, pass;
  uint32_t fence = 0;
  unsigned held = 0;
  ReadbackTimes times[2];
  double upload[Trials];
  uint32_t *picture;
  int ok = 0;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.rect.right = width;
  op.rect.bottom = height;
  dstBytes = xenos_2d_surface_init(&op.dst, 0, width, height);
  srcBytes = xenos_2d_linear_init(&op.src, 0, width, height, (width + 63) & ~63u, XENOS_2D_ARGB);
  picture = malloc((width * height + 2) * sizeof *picture);
  if (!picture) return 0;
  if (!dstBytes || !srcBytes || xenos_alloc(client, src + srcBytes + GuardBytes, &work) != KERN_SUCCESS) {
    fprintf(stderr, "could not allocate upload and command memory for %ux%u\n", width, height);
    free(picture);
    return 0;
  }
  while (held < targetCount) {
    const int cached = held != 0;
    XenosBuffer *target = &targets[held];
    kern_return_t result = xenos_alloc_readback(client, dstBytes + 2 * GuardBytes, cached, target);
    if (result != KERN_SUCCESS) {
      fprintf(stderr, "%ux%u: %s allocation or mapping failed: 0x%08x\n",
              width, height, cached ? "cached read-only" : "uncached", result);
      goto done;
    }
    held++;
    if (!cached && !checkDestinationGuards(&op.dst, target, 0, cached, "after user mapping", fence, compareCache)) goto done;
  }
  scratch.gpu = work.gpu + CommandBytes;
  scratch.cpu = work.cpu + CommandBytes / 4;
  op.src.gpu = work.gpu + src;
  setGuard(work.cpu + src / 4 - GuardWords, GuardWords);
  setGuard(work.cpu + (src + srcBytes) / 4, GuardWords);
  for (seed = 0; seed <= Trials; seed++) {              /* warm-up, then nine measured trials */
    volatile uint32_t *linear = work.cpu + src / 4;
    double start = milliseconds();
    for (y = 0; y < height; y++)
      for (x = 0; x < width; x++) linear[y * op.src.pitch + x] = pattern(x, y, width, seed);
    if (seed) upload[seed - 1] = milliseconds() - start;
    /* Alternate which destination goes first. Commands and uploads stay in the normal mapping. */
    for (pass = 0; pass < targetCount; pass++) {
      const unsigned cache = (pass + seed) % targetCount;
      const XenosBuffer *target = &targets[cache];
      op.dst.gpu = target->gpu + GuardBytes;
      /* Probe the uncached target outside the timed work. Cached probes stay after readback. */
      if (!cache && !checkDestinationGuards(&op.dst, target, seed, cache, "before resolve", fence, 0)) goto done;
      start = milliseconds();
      if (!draw(client, &work, &op, &scratch, &fence)) {
        fprintf(stderr, "%ux%u seed %u: tiled resolve failed\n", width, height, seed);
        goto done;
      }
      if (seed) times[cache].gpu[seed - 1] = milliseconds() - start;
      if (!cache && !checkDestinationGuards(&op.dst, target, seed, cache, "after resolve", fence, 0)) goto done;
      if (!readTarget(&op, target, picture, seed, cache, fence, &times[cache])) goto done;
    }
    if (!checkGuard(work.cpu + src / 4 - GuardWords, GuardWords) ||
        !checkGuard(work.cpu + (src + srcBytes) / 4, GuardWords)) {
      fprintf(stderr, "%ux%u: GPU upload guard changed\n", width, height);
      goto done;
    }
  }
  printf("%ux%u: %d trials, exact pixels and guards, median ms: upload %.3f, submit/wait %.3f, rows %.3f, tiles %.3f\n",
         width, height, Trials, median(upload), median(times[0].gpu), median(times[0].read[0]), median(times[0].read[1]));
  if (compareCache) {
    const double rows = median(times[1].read[0]), tiles = median(times[1].read[1]);
    const double flushRows = median(times[1].invalidate[0]), flushTiles = median(times[1].invalidate[1]);
    printf("%ux%u: cached, median ms: submit/wait %.3f, rows %.3f (invalidate %.3f, total %.3f),"
           " tiles %.3f (invalidate %.3f, total %.3f)\n",
           width, height, median(times[1].gpu), rows, flushRows, median(times[1].total[0]),
           tiles, flushTiles, median(times[1].total[1]));
  }
  ok = 1;
done:
  while (held != 0) {
    XenosBuffer *target = &targets[--held];
    if (held == 1) invalidate(target->cpu, target->size);
    if (xenos_free(client, target) != KERN_SUCCESS) {
      fprintf(stderr, "%ux%u: GPU destination could not be freed\n", width, height);
      ok = 0;
    }
  }
  if (xenos_free(client, &work) != KERN_SUCCESS) {
    fprintf(stderr, "%ux%u: GPU upload allocation could not be freed\n", width, height);
    ok = 0;
  }
  free(picture);
  return ok;
}

static int gpu(int cached) {
  XenosClient client;
  uint32_t lost, frames, completed, heap, available, allocations, largest, freeBefore, allocationsBefore;
  unsigned i;
  int result = 1;
  if (xenos_open(&client) != KERN_SUCCESS) {
    fprintf(stderr, "could not open XenosGPU\n");
    return 1;
  }
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost ||
      xenos_heap(&client, &heap, &freeBefore, &allocationsBefore, &largest) != KERN_SUCCESS) {
    fprintf(stderr, "could not verify GPU and heap before the test\n");
    goto done;
  }
  for (i = 0; i < sizeof sizes / sizeof *sizes; i++)
    if (!measure(&client, sizes[i][0], sizes[i][1], cached)) goto done;
  if (xenos_heap(&client, &heap, &available, &allocations, &largest) != KERN_SUCCESS ||
      available != freeBefore || allocations != allocationsBefore ||
      xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) {
    fprintf(stderr, "GPU or heap did not return to its starting state\n");
    goto done;
  }
  printf("g4-readback PASS (GPU running, heap back to %u KiB free, %u allocations)\n", available / 1024, allocations);
  result = 0;
done:
  xenos_close(&client);
  return result;
}
#endif

int main(int argc, char **argv) {
  if (!initTile()) { fprintf(stderr, "tile layout is not a permutation\n"); return 1; }
  if (argc == 2 && !strcmp(argv[1], "--selftest")) return selftest();
#ifndef G4_HOST
  if (argc == 2 && !strcmp(argv[1], "--gpu")) return gpu(0);
  if (argc == 2 && !strcmp(argv[1], "--cached-selftest")) return cacheSelftest();
  if (argc == 2 && !strcmp(argv[1], "--cached")) return gpu(1);
#endif
  fprintf(stderr, "usage: g4-readback --selftest"
#ifndef G4_HOST
          " | --gpu | --cached-selftest | --cached"
#endif
          "\n");
  return 2;
}
