/*
 * G4a: measure readback of a GPU-resolved tiled surface into ordinary CPU memory.
 * The G5 build runs --selftest without XenosGPU. --gpu uses the existing 2D copy
 * commands and an off-screen allocation, with no display or mapping changes.
 */
#include "xenos_2d.h"
#ifndef G4_HOST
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
  printf("g4-readback selftest PASS (both methods at nine sizes, exact pixels and output guards)\n");
  return 0;
}

#ifndef G4_HOST
enum { CommandBytes = 0x10000, GuardBytes = GuardWords * 4 };

static double milliseconds(void) {
  static mach_timebase_info_data_t scale;
  if (!scale.denom) mach_timebase_info(&scale);
  return mach_absolute_time() * ((double)scale.numer / scale.denom / 1e6);
}

static int order(const void *p, const void *q) {
  double a = *(const double *)p, b = *(const double *)q;
  return (a > b) - (a < b);
}

static int draw(XenosClient *client, XenosBuffer *buffer, const Xenos2DOp *op, const Xenos2DScratch *scratch) {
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
  }
  return 1;
}

static int measure(XenosClient *client, uint32_t width, uint32_t height) {
  Xenos2DOp op;
  XenosBuffer memory;
  Xenos2DScratch scratch;
  uint32_t dst, src, dstBytes, srcBytes, seed, x, y, pass;
  double times[4][Trials];
  uint32_t *picture;
  int ok = 0;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_COPY;
  op.mode = XENOS_2D_REPLACE;
  op.rect.right = width;
  op.rect.bottom = height;
  dstBytes = xenos_2d_surface_init(&op.dst, 0, width, height);
  srcBytes = xenos_2d_linear_init(&op.src, 0, width, height, (width + 63) & ~63u, XENOS_2D_ARGB);
  dst = CommandBytes + XENOS_2D_SCRATCH + GuardBytes;
  src = dst + dstBytes + GuardBytes;
  picture = malloc((width * height + 2) * sizeof *picture);
  if (!picture) return 0;
  if (!dstBytes || !srcBytes || xenos_alloc(client, src + srcBytes + GuardBytes, &memory) != KERN_SUCCESS) {
    fprintf(stderr, "could not allocate surfaces for %ux%u\n", width, height);
    free(picture);
    return 0;
  }
  scratch.gpu = memory.gpu + CommandBytes;
  scratch.cpu = memory.cpu + CommandBytes / 4;
  op.dst.gpu = memory.gpu + dst;
  op.src.gpu = memory.gpu + src;
  setGuard(memory.cpu + dst / 4 - GuardWords, GuardWords);
  setGuard(memory.cpu + src / 4 - GuardWords, GuardWords);
  setGuard(memory.cpu + (src + srcBytes) / 4, GuardWords);
  for (seed = 0; seed <= Trials; seed++) {            /* warm-up, then nine measured trials */
    volatile uint32_t *linear = memory.cpu + src / 4;
    double start = milliseconds();
    for (y = 0; y < height; y++)
      for (x = 0; x < width; x++) linear[y * op.src.pitch + x] = pattern(x, y, width, seed);
    if (seed) times[3][seed - 1] = milliseconds() - start;
    start = milliseconds();
    if (!draw(client, &memory, &op, &scratch)) {
      fprintf(stderr, "%ux%u seed %u: tiled resolve failed\n", width, height, seed);
      goto done;
    }
    if (seed) times[2][seed - 1] = milliseconds() - start;
    for (pass = 0; pass < 2; pass++) {
      const unsigned method = (pass + seed) % 2;
      /* Fill before timing so both paths must write all pixels and see a warm destination. */
      setGuard(picture, width * height + 2);
      start = milliseconds();
      readers[method](&op.dst, memory.cpu + dst / 4, picture + 1, width);
      if (seed) times[method][seed - 1] = milliseconds() - start;
      if (!checkPicture(names[method], picture + 1, width, width, height, seed)) goto done;
    }
    if (!checkGuard(memory.cpu + dst / 4 - GuardWords, GuardWords) ||
        !checkGuard(memory.cpu + src / 4 - GuardWords, GuardWords) ||
        !checkGuard(memory.cpu + (src + srcBytes) / 4, GuardWords)) {
      fprintf(stderr, "%ux%u: GPU allocation guard changed\n", width, height);
      goto done;
    }
  }
  for (pass = 0; pass < 4; pass++) qsort(times[pass], Trials, sizeof times[pass][0], order);
  printf("%ux%u: %d trials, exact pixels and guards, median ms: upload %.3f, submit/wait %.3f, rows %.3f, tiles %.3f\n",
         width, height, Trials, times[3][Trials / 2], times[2][Trials / 2], times[0][Trials / 2], times[1][Trials / 2]);
  ok = 1;
done:
  if (xenos_free(client, &memory) != KERN_SUCCESS) {
    fprintf(stderr, "%ux%u: GPU allocation could not be freed\n", width, height);
    ok = 0;
  }
  free(picture);
  return ok;
}

static int gpu(void) {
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
    if (!measure(&client, sizes[i][0], sizes[i][1])) goto done;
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
  if (argc == 2 && !strcmp(argv[1], "--gpu")) return gpu();
#endif
  fprintf(stderr, "usage: g4-readback --selftest"
#ifndef G4_HOST
          " | --gpu"
#endif
          "\n");
  return 2;
}
