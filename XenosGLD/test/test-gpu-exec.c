/*
 * test-gpu-exec.c: xenos_gpu_exec (GPU plan step 4.3, h6) with a stand-in for XenosGPU's client, on the G5. Every batch it
 * submits goes through the real address check (XenosCommandCheck.c) with the client's allocations, so no GPU write may land
 * outside them. The stand-in GPU draws nothing; what is read back shows which memory the picture came from:
 *   - cached readback refused: the uncached path as before (the picture before, copied in tiled and read back);
 *   - cached readback given: before goes into the arena as rows, the GPU copy and the layers target the cached buffer, and
 *     the picture is read from that buffer (the stand-in fills it with a pattern of its own).
 */
#include "../src/xenos_gpu_exec.c"       /* included, so that the test can open it again (state) */
#include "xenos_client.h"
#include "XenosCommandCheck.h"
#include "XenosGPUProtocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, failures;
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

enum { kArenaGPU = 0x10000000, kReadbackGPU = 0x30000000 };
static int giveCached, submits, refusedBatches, cachedAsked, readbackFreed, waits, longBatches, scratchReused;
/* vertex addresses of the batches since the last wait: the GPU reads them later, so none may be written for another chunk
   before the wait (the scratch slot of a chunk is its own) */
static uint32_t inFlight[8192];
static unsigned inFlightCount;
static uint32_t resolvesInto[3];         /* resolves seen with their target in the arena, the readback buffer, the screen surface */
static XenosCheckRegion regions[64];
static unsigned regionCount;
static volatile uint32_t *arenaCPU, *readbackCPU;
static uint32_t fetchSeen[16][4];        /* C2: texture fetch constants submitted (SET_CONSTANT 0x00010000), the last 16 */
static unsigned fetchCount;
static unsigned filterLoads;             /* C3: loads of the 57-word filter pixel shader */

kern_return_t xenos_open(XenosClient *client) { memset(client, 0, sizeof *client); return KERN_SUCCESS; }
void xenos_close(XenosClient *client) { (void)client; }
/* B-06: allocations other than the arena (24 MiB) are the texture cache's: more regions of this client, at kHeapGPU on. */
enum { kHeapGPU = 0x20000000 };
static uint32_t heapNext = kHeapGPU;
static long heapAllocs, heapFrees;
static unsigned regionsBeforeScreen;
double (*xenos_alloc_clock)(void);   /* libxenos's (decision 21), unused by the fakes */
double xenos_alloc_split[2];
kern_return_t xenos_alloc(XenosClient *client, uint32_t bytes, XenosBuffer *buffer) {
  (void)client;
  memset(buffer, 0, sizeof *buffer);
  if (bytes != (24u << 20)) {
    if (regionCount >= 64) return KERN_FAILURE;
    buffer->cpu = calloc(bytes / 4, 4);
    if (!buffer->cpu) return KERN_FAILURE;
    buffer->gpu = heapNext;
    buffer->size = bytes;
    heapNext += (bytes + 4095) & ~4095u;
    regions[regionCount].base = buffer->gpu; regions[regionCount].size = bytes; regionCount++;
    heapAllocs++;
    return KERN_SUCCESS;
  }
  buffer->cpu = arenaCPU = calloc(bytes / 4, 4);
  buffer->gpu = kArenaGPU;
  buffer->size = bytes;
  regions[0].base = kArenaGPU; regions[0].size = bytes; regionCount = 1;
  return arenaCPU ? KERN_SUCCESS : KERN_FAILURE;
}
kern_return_t xenos_alloc_readback(XenosClient *client, uint32_t bytes, int cached, XenosBuffer *buffer) {
  (void)client;
  cachedAsked += cached != 0;
  if (!cached || !giveCached) return kIOReturnNotPermitted;
  memset(buffer, 0, sizeof *buffer);
  buffer->cpu = readbackCPU = calloc(bytes / 4, 4);
  buffer->gpu = kReadbackGPU;
  buffer->size = bytes;
  regions[1].base = kReadbackGPU; regions[1].size = bytes; regionCount = 2;
  return readbackCPU ? KERN_SUCCESS : KERN_FAILURE;
}
kern_return_t xenos_free(XenosClient *client, XenosBuffer *buffer) {
  unsigned i;
  (void)client;
  if (buffer->gpu == kReadbackGPU) readbackFreed++;
  if (buffer->gpu >= kHeapGPU && buffer->gpu < kReadbackGPU)
    for (i = 0; i < regionCount; i++)
      if (regions[i].base == buffer->gpu) {
        memmove(&regions[i], &regions[i + 1], (regionCount - i - 1) * sizeof regions[0]);
        regionCount--;
        if (i < regionsBeforeScreen) regionsBeforeScreen--;
        heapFrees++;
        break;
      }
  free((void *)buffer->cpu);
  buffer->cpu = NULL;
  return KERN_SUCCESS;
}
kern_return_t xenos_scanout_test(XenosClient *client, uint32_t operation, uint32_t fence) { (void)client; (void)operation; (void)fence; return KERN_FAILURE; }
/* B-03: the screen surface as XenosGPU grants it (B-01): attached, it is one more region of this client. */
static int giveScreen, screenAttaches, screenPresents, screenDetaches;
static int screenWaits, screenWaitRefuse;
static uint32_t screenWaitSpan;
static int screenWaitSubmits;
static long screenWaitAllocs;             /* b12: the heap allocations when the wait came */
static uint32_t screenWaitArenaHash;      /* b12: the arena past the command area and the scratch then (if asked) */
static int hashArenaAtWait;
static long screenResolves, screenResolvesAtWait;   /* b14: resolves into the screen surface, and their count when the wait came */
static uint32_t arenaHash(void);
static int screenStales, screenLifts, screenLiftSubmits, screenLiftWaits, pointerShown;
static kern_return_t staleAnswer = KERN_SUCCESS;
static uint32_t screenLiftSpan;
/* b07's pointer hold, as XenosGPU answers it (or refuses: busy, unsupported) */
static int pointerCalls;
static uint32_t pointerOp, pointerXY, pointerWH, pointerTakenAnswer = 1, pointerReleaseAnswer = kXenosGPUPointerDrawn;
static kern_return_t pointerAnswer = KERN_SUCCESS;
kern_return_t xenos_pointer(XenosClient *client, uint32_t operation, uint32_t xy, uint32_t wh, uint32_t *value) {
  (void)client;
  pointerCalls++;
  pointerOp = operation; pointerXY = xy; pointerWH = wh;
  if (value) *value = 0;
  if (pointerAnswer != KERN_SUCCESS) return pointerAnswer;
  if (value) *value = operation == kXenosGPUPointerHold ? pointerTakenAnswer : pointerReleaseAnswer;
  return KERN_SUCCESS;
}

kern_return_t xenos_screen(XenosClient *client, uint32_t operation, uint32_t argument, uint32_t *value) {
  (void)client;
  if (value) *value = 0;
  if (operation == kXenosGPUScreenAttach) {
    if (!giveScreen) return kIOReturnNotPermitted;
    screenAttaches++;
    regionsBeforeScreen = regionCount;
    regions[regionCount].base = kXenosGPUScreenAddress; regions[regionCount].size = 0x800000; regionCount++;
    if (value) *value = (uint32_t)++submits;
    return KERN_SUCCESS;
  }
  if (operation == kXenosGPUScreenPresent) { if (argument == 0) return kIOReturnNotReady; screenPresents++; return KERN_SUCCESS; }
  if (operation == kXenosGPUScreenDetach) {          /* the screen's region goes, the cache's allocations stay */
    unsigned i;
    screenDetaches++;
    for (i = 0; i < regionCount; i++)
      if (regions[i].base == kXenosGPUScreenAddress) {
        memmove(&regions[i], &regions[i + 1], (regionCount - i - 1) * sizeof regions[0]);
        regionCount--;
        break;
      }
    return KERN_SUCCESS;
  }
  if (operation == kXenosGPUScreenStale) {       /* b06: answered as asked; b05 says "bad argument" */
    screenStales++;
    if (value) *value = 0x2103;
    return staleAnswer;
  }
  if (operation == kXenosGPUScreenLift) {
    screenLifts++;
    screenLiftSpan = argument;
    screenLiftSubmits = submits;
    screenLiftWaits = screenWaits;
    return KERN_SUCCESS;
  }
  if (operation == kXenosGPUScreenPointerRect) {
    if (value) *value = pointerShown ? (argument == 0 ? 10u << 16 | 20u : 26u << 16 | 36u) : 0;
    return KERN_SUCCESS;
  }
  if (operation == kXenosGPUScreenWait) {        /* B-09: answered as b05 would, or refused as b04 does */
    screenWaits++;
    screenWaitSpan = argument;
    screenWaitSubmits = submits;
    screenWaitAllocs = heapAllocs;
    screenResolvesAtWait = screenResolves;
    if (hashArenaAtWait) screenWaitArenaHash = arenaHash();
    if (value) *value = (argument & 0xffff) + 3;
    return screenWaitRefuse ? kIOReturnBadArgument : KERN_SUCCESS;
  }
  return KERN_FAILURE;
}
kern_return_t xenos_status(XenosClient *client, uint32_t *lost, uint32_t *frames, uint32_t *completed) {
  (void)client; *lost = 0; *frames = 1; *completed = (uint32_t)submits; return KERN_SUCCESS;
}
kern_return_t xenos_submit(XenosClient *client, const XenosBuffer *buffer, uint32_t offset, uint32_t words, uint32_t *sequence,
                           uint32_t *reason, uint32_t *word) {
  XenosCheckContext context;
  XenosCheckResult result;
  uint8_t used[sizeof regions / sizeof regions[0]];     /* one per region: the checker marks each one referenced (b12: was 2) */
  const uint32_t *commands = (const uint32_t *)buffer->cpu + offset / 4;
  uint32_t i, r;
  (void)client;
  context.displayWidth = 1920; context.displayHeight = 1080;
  memset(used, 0, sizeof used);
  context.regions = regions; context.regionCount = regionCount; context.used = used;
  if (words > 4096) longBatches++;
  if (buffer->gpu == kArenaGPU && offset + words * 4 > kCommands) longBatches++;    /* past the command area: the scratch */
  r = xenosCheckCommands(commands, words, &context, &result);
  if (r != kXenosCheckOK) { refusedBatches++; *reason = r; *word = result.word; return kIOReturnBadArgument; }
  /* which allocation the resolve wrote into: xenos_resolve_target's SET_CONSTANT of RB_COPY_CONTROL, then the destination */
  for (i = 0; i + 3 < words; i++)
    if ((commands[i] >> 30) == 3 && ((commands[i] >> 8) & 0x7f) == XENOS_OP_SET_CONSTANT && commands[i + 1] == ((4u << 16) | (XENOS_REG_RB_COPY_CONTROL - 0x2000)))
    {
      resolvesInto[commands[i + 3] >= kReadbackGPU ? 1 : commands[i + 3] >= kHeapGPU ? 2 : commands[i + 3] >= kArenaGPU ? 0 : 2]++;   /* b14: the heap (private surface) is not the arena */
      if (commands[i + 3] >= kXenosGPUScreenAddress && commands[i + 3] < kXenosGPUScreenAddress + 0x800000u) screenResolves++;
    }
  for (i = 0; i + 5 < words; i++)
    if ((commands[i] >> 30) == 3 && ((commands[i] >> 8) & 0x7f) == XENOS_OP_SET_CONSTANT && commands[i + 1] == 0x00010000u) {
      memcpy(fetchSeen[fetchCount % 16], &commands[i + 2], 16);
      fetchCount++;
    }
  for (i = 0; i + 2 < words; i++)
    if ((commands[i] >> 30) == 3 && ((commands[i] >> 8) & 0x7f) == XENOS_OP_IM_LOAD_IMMEDIATE && commands[i + 1] == 1 && commands[i + 2] == 57)
      filterLoads++;
  /* xenos_vertices: SET_CONSTANT of fetch constant 0x78, then the positions' address | 3 */
  for (i = 0; i + 2 < words; i++)
    if ((commands[i] >> 30) == 3 && ((commands[i] >> 8) & 0x7f) == XENOS_OP_SET_CONSTANT && commands[i + 1] == ((1u << 16) | 0x78)) {
      const uint32_t at = commands[i + 2] & ~3u;
      unsigned k;
      for (k = 0; k < inFlightCount; k++) if (inFlight[k] == at) { scratchReused++; break; }
      if (inFlightCount < sizeof inFlight / sizeof inFlight[0]) inFlight[inFlightCount++] = at;
    }
  *sequence = (uint32_t)++submits;
  return KERN_SUCCESS;
}
kern_return_t xenos_wait(XenosClient *client, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsedUS) {
  (void)client; (void)timeoutMS; waits++; inFlightCount = 0; *completed = sequence; *elapsedUS = 1; return KERN_SUCCESS;
}

static uint32_t before[1920 * 1080], out[1920 * 1080];

static void run(int cached, uint32_t w, uint32_t h, int withFill) {
  XenosDisplayLayer layer;
  Xenos2DSurface s;
  uint32_t i, x, y, wrong = 0;
  int r;
  const unsigned submitsBefore = (unsigned)submits;
  for (i = 0; i < w * h; i++) { before[i] = 0xff000000u ^ (i * 2654435761u); out[i] = 0; }
  if (cached && readbackCPU) {           /* the stand-in GPU's result in the cached buffer */
    xenos_2d_surface_init(&s, kReadbackGPU, w, h);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) readbackCPU[xenos_2d_word(&s, x, y)] = 0x5a000000u ^ (y << 12) ^ x;
  }
  memset(&layer, 0, sizeof layer);
  layer.layer.kind = XC_FILL; layer.layer.mode = XC_REPLACE;
  layer.layer.left = 0; layer.layer.top = 0; layer.layer.right = w < 40 ? w : 40; layer.layer.bottom = h < 30 ? h : 30;
  layer.layer.color = 0xff112233u;
  r = xenos_gpu_exec(&layer, withFill ? 1 : 0, before, w, h, out);
  expect(r == XD_GPU_OK, "the GPU path answered", r, (long)w);
  expect(xenos_gpu_exec_cached == cached, "the path taken", xenos_gpu_exec_cached, cached);
  expect(refusedBatches == 0, "every batch passed the address check", refusedBatches, (long)w);
  expect(scratchReused == 0, "no scratch slot written again before the GPU read it", scratchReused, (long)w);
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      wrong += out[y * w + x] != (cached ? (0x5a000000u ^ (y << 12) ^ x) : before[y * w + x]);
  expect(wrong == 0, cached ? "read back from the cached buffer" : "read back from the arena as before", (long)wrong, (long)w);
  if (cached) {
    /* before went into the arena as rows (the staging copy's source), pitch rounded to 64 pixels */
    const uint32_t pitch = (w + 63) & ~63u, base = (0x10000 + XENOS_2D_SCRATCH) / 4;   /* r19: the scratch is 256 KiB */
    unsigned rows = 0;
    for (y = 0; y < h; y++) rows += arenaCPU[base + y * pitch] == before[y * w] && arenaCPU[base + y * pitch + w - 1] == before[y * w + w - 1];
    expect(rows == h, "before copied in as rows", (long)rows, (long)h);
    expect((unsigned)submits > submitsBefore, "the GPU copy was submitted", submits, (long)submitsBefore);
  } else {
    expect((unsigned)submits == submitsBefore + (withFill ? 1u : 0u) || withFill, "nothing submitted without layers", submits, (long)submitsBefore);
  }
}

/* A: many layers in one update: few submissions, one wait while the 64 scratch slots last, a second wait after them. */
static void many(int cached, unsigned count) {
  static XenosDisplayLayer layers[256];
  unsigned i;
  int r;
  const int waitsBefore = waits, submitsBefore = submits;
  for (i = 0; i < count; i++) {
    memset(&layers[i], 0, sizeof layers[i]);
    layers[i].layer.kind = XC_FILL; layers[i].layer.mode = i % 2 ? XC_PREMULTIPLIED : XC_REPLACE;
    layers[i].layer.left = i % 40; layers[i].layer.top = i % 30; layers[i].layer.right = layers[i].layer.left + 8; layers[i].layer.bottom = layers[i].layer.top + 6;
    layers[i].layer.color = 0x80112233u + i;
  }
  for (i = 0; i < 64 * 48; i++) before[i] = i;
  r = xenos_gpu_exec(layers, count, before, 64, 48, out);
  expect(r == XD_GPU_OK, "many layers: the GPU path answered", r, (long)count);
  expect(refusedBatches == 0 && longBatches == 0, "many layers: every batch checked and at most 4,096 words", refusedBatches, longBatches);
  expect(scratchReused == 0, "many layers: no scratch slot written again before the GPU read it", scratchReused, (long)count);
  expect(waits - waitsBefore == (int)((count + (cached ? 1 : 0) + 63) / 64), "many layers: one wait per 64 chunks", waits - waitsBefore, (long)count);
  expect(submits - submitsBefore < (int)count, "many layers: fewer submissions than layers", submits - submitsBefore, (long)count);
}

/* A refusal halfway (a layer the 2D path cannot do, after enough layers for a batch to have gone out): what was submitted is
   waited for before the answer, so the next update cannot overwrite memory the GPU still reads. */
static void refusedHalfway(void) {
  static XenosDisplayLayer layers[XC_MAX_LAYERS];
  static uint32_t texel[4];
  unsigned i;
  int r;
  const int waitsBefore = waits, submitsBefore = submits;
  for (i = 0; i < 40; i++) {
    memset(&layers[i], 0, sizeof layers[i]);
    layers[i].layer.kind = XC_FILL; layers[i].layer.mode = XC_PREMULTIPLIED;
    layers[i].layer.left = i % 40; layers[i].layer.top = i % 30; layers[i].layer.right = layers[i].layer.left + 8; layers[i].layer.bottom = layers[i].layer.top + 6;
    layers[i].layer.color = 0x80112233u;
  }
  memset(&layers[40], 0, sizeof layers[40]);
  layers[40].layer.kind = XC_COPY; layers[40].layer.mode = XC_PREMULTIPLIED; layers[40].layer.right = 2; layers[40].layer.bottom = 2;
  layers[40].layer.fade = 300;                          /* no 2D operation for it: refused there */
  layers[40].texels = texel;
  r = xenos_gpu_exec(layers, 41, before, 64, 48, out);
  expect(r == XD_GPU_REFUSED, "refused halfway: refused", r, 0);
  expect(submits > submitsBefore && waits == waitsBefore + 1, "refused halfway: what went out was waited for", waits - waitsBefore, submits - submitsBefore);
  expect(xenos_gpu_exec(layers, 40, before, 64, 48, out) == XD_GPU_OK && scratchReused == 0, "refused halfway: the next update is fine", scratchReused, 0);
}

/* C2: stretched copies go out through the address check with the sampler's size, clamping and filter set, and their source
   region staged at its own size (7 x 5 texels for a 60 x 40 layer). C3, filter: with xenos_2d_shader_filter the two linear ones
   through the filter shader, with a point sampling sampler. */
static void stretchedLayers(int filter) {
  static XenosDisplayLayer layers[3];
  static uint32_t texels[7 * 5];
  unsigned i, found = 0, bilinear = 0;
  int r;
  xenos_2d_shader_filter = filter;
  filterLoads = 0;
  for (i = 0; i < 35; i++) texels[i] = 0xff000000u | (i * 0x030507u);
  for (i = 0; i < 3; i++) {
    memset(&layers[i], 0, sizeof layers[i]);
    layers[i].layer.kind = XC_COPY; layers[i].layer.mode = i == 0 ? XC_PREMULTIPLIED : XC_REPLACE;
    layers[i].layer.left = 2; layers[i].layer.top = 3; layers[i].layer.right = 62; layers[i].layer.bottom = 43;
    layers[i].layer.scaled = 1; layers[i].layer.linear = i != 1; layers[i].layer.alphaTest = i == 1; layers[i].layer.fade = i == 2 ? 40 : 0;
    layers[i].layer.srcW = 7; layers[i].layer.srcH = 5;
    layers[i].layer.s0 = 0.3f; layers[i].layer.t0 = 0.2f; layers[i].layer.ds = 7.0f / 60; layers[i].layer.dt = -5.0f / 40;
    layers[i].texels = texels;
  }
  fetchCount = 0;
  r = xenos_gpu_exec(layers, 3, before, 64, 48, out);
  expect(r == XD_GPU_OK && refusedBatches == 0 && scratchReused == 0, "stretched: the GPU path answered, every batch checked", r, refusedBatches);
  for (i = 0; i < (fetchCount < 16 ? fetchCount : 16u); i++) {
    const uint32_t *f = fetchSeen[i];
    if ((f[0] >> 10 & 63) != (2u | 2u << 3)) continue;                  /* the stretched ones: clamp mode 2 in x and y */
    found++;
    expect(f[2] == ((4u << 13) | 6u), "stretched: the sampler is 7 x 5", (long)f[2], (long)((4u << 13) | 6u));
    expect((f[3] >> 19 & 3) == (f[3] >> 21 & 3) && (f[3] >> 19 & 3) <= 1, "stretched: one filter for both", (long)f[3], 0);
    bilinear += (f[3] >> 19 & 3) == 1;
    {
      const uint32_t offset = ((f[1] & ~0xfffu) - kArenaGPU) / 4, pitch = (f[0] >> 22 & 0x1ff) * 32;
      unsigned wrong = 0, x, y;
      for (y = 0; y < 5; y++) for (x = 0; x < 7; x++) wrong += arenaCPU[offset + y * pitch + x] != texels[y * 7 + x];
      expect(pitch == 64 && wrong == 0, "stretched: the 7 x 5 texels staged", (long)pitch, (long)wrong);
    }
  }
  expect(found == 3, "stretched: three stretched samplers submitted", found, 3);
  expect(bilinear == (filter ? 0u : 2u) && filterLoads == (filter ? 2u : 0u), "C3: the linear ones through the filter shader if on, else bilinear",
         (long)bilinear, (long)filterLoads);
  xenos_2d_shader_filter = 0;
}

/* B-03: the update's layers drawn into the screen surface inside the clip rectangles, through the real address check. */
/* B-03's check: the surface copied into the arena and read back. No GPU runs here, so the bytes the GPU would write are
   planted: the calibration in the scanout's byte order as the hardware might give it (bytes reversed), the surface's words. */
static uint32_t swapped(uint32_t v) { return v >> 24 | (v >> 8 & 0xff00u) | (v << 8 & 0xff0000u) | v << 24; }
static void screenReadBack(int lazy) {
  const uint32_t base = kCommands + XENOS_2D_SCRATCH;
  Xenos2DSurface target;
  uint32_t i, x, y, into[3], wrong = 0;
  int r;
  xenos_2d_surface_init(&target, 0, 1920, 1080);
  for (i = 0; i < 1024; i++) arena.cpu[(base + 4096) / 4 + i] = 0;
  memcpy(into, resolvesInto, sizeof into);
  refusedBatches = 0;
  /* b06: lazy with the cached target, the surface is copied there (h6) and read in the GPU's order; else into the arena */
  volatile uint32_t *planted = lazy && readbackCPU != NULL ? (volatile uint32_t *)readbackCPU : arena.cpu + (base + 8192) / 4;
  const uint32_t cachedResolves = lazy && readbackCPU != NULL ? 1 : 0;
  xenos_gpu_exec_screen_lazy(lazy);
  r = xenos_gpu_exec_screen_read_back(out);
  expect(r == XD_GPU_REFUSED && refusedBatches == 0, "screen read back: no calibration, refused", r, refusedBatches);
  expect(resolvesInto[0] - into[0] == 3 - cachedResolves && resolvesInto[1] - into[1] == cachedResolves && resolvesInto[2] == into[2],
         "screen read back: three resolves, into the arena (the last into the cached target if given)",
         (long)(resolvesInto[0] - into[0]), (long)(resolvesInto[1] - into[1]));
  for (i = 0; i < 1024; i++) arena.cpu[(base + 4096) / 4 + i] = swapped(0x11223344u);
  for (y = 0; y < 1080; y++)
    for (x = 0; x < 1920; x++) planted[xenos_2d_word(&target, x, y)] = swapped(0xff000000u | y << 12 | x);
  r = xenos_gpu_exec_screen_read_back(out);
  for (y = 0; y < 1080; y++)
    for (x = 0; x < 1920; x++) wrong += out[y * 1920 + x] != (0xff000000u | y << 12 | x);
  expect(r == XD_GPU_OK && wrong == 0 && refusedBatches == 0, "screen read back: every pixel in ARGB", r, (long)wrong);
  {                                    /* a rectangle: the GPU copies it to the target's origin; planted there */
    static const XenosRect inside = {1880, 1050, 40, 30}, bad[4] = {{1900, 0, 40, 10}, {0, 1075, 10, 10}, {-1, 0, 4, 4}, {0, 0, 0, 4}};
    Xenos2DSurface small;
    xenos_2d_surface_init(&small, 0, 40, 30);
    for (y = 0; y < 30; y++)
      for (x = 0; x < 40; x++) planted[xenos_2d_word(&small, x, y)] = swapped(0xff000000u | (y + 1050) << 12 | (x + 1880));
    wrong = 0;
    r = xenos_gpu_exec_screen_read_rect(&inside, out);
    for (y = 0; y < 30; y++)
      for (x = 0; x < 40; x++) wrong += out[y * 40 + x] != (0xff000000u | (y + 1050) << 12 | (x + 1880));
    expect(r == XD_GPU_OK && wrong == 0 && refusedBatches == 0, "screen read rect: the corner rectangle in ARGB", r, (long)wrong);
    for (i = 0; i < 4; i++)
      expect(xenos_gpu_exec_screen_read_rect(&bad[i], out) == XD_GPU_REFUSED, "screen read rect: outside or empty refused", (long)i, 0);
  }
  resolvesInto[0] = into[0];          /* the read back always resolves into the arena; main counts the composition's resolves */
  xenos_gpu_exec_screen_lazy(0);
}

static uint32_t arenaHash(void) {
  uint32_t i, h = 2166136261u;
  for (i = (kCommands + XENOS_2D_SCRATCH) / 4; i < kArena / 4; i++) h = (h ^ arenaCPU[i]) * 16777619u;
  return h;
}

/* b12 (b11-6: the Dock seen half drawn): every copy source of an update is staged before the paced wait, and only batches
   follow it. 40 copy layers of their own textures, each drawn in 6 rectangles: several batches and a full scratch on the way.
   With the cache, no copy is made after the wait; without it, the arena's staging is not written after the wait. */
static void stagedFirst(int cached, const XenosDisplayLayer *copy) {
  static uint32_t many[40][64 * 64];
  static XenosDisplayLayer dock[40];
  XenosRect strips[6];
  unsigned j, i;
  uint32_t fence = 0;
  long allocs = heapAllocs;
  int before = submits, r;
  for (j = 0; j < 40; j++) {
    for (i = 0; i < 64 * 64; i++) many[j][i] = 0xff000000u | ((j * 64 * 64 + i) * 2654435761u >> 8) | (unsigned)cached;
    dock[j] = *copy;
    dock[j].texels = many[j];
    dock[j].layer.texture.name = 1000 + j;
    dock[j].layer.left = 10 + j * 46; dock[j].layer.right = dock[j].layer.left + 64;
    dock[j].layer.top = 0; dock[j].layer.bottom = 64;
  }
  for (i = 0; i < 6; i++) { strips[i].x = (int32_t)(i * 320); strips[i].y = 900 + (int32_t)i * 10; strips[i].w = 320; strips[i].h = 10; }
  xenos_gpu_exec_screen_pace(1);
  screenWaits = 0;
  hashArenaAtWait = !cached;
  refusedBatches = 0;
  r = xenos_gpu_exec_screen_compose_clipped(dock, 40, 0, 896, strips, 6, &fence);
  hashArenaAtWait = 0;
  xenos_gpu_exec_screen_pace(0);
  expect(r == XD_GPU_OK && refusedBatches == 0 && screenWaits == 1 && screenWaitSubmits == before,
         cached ? "b12, cached: drawn, one wait before the first batch" : "b12: drawn, one wait before the first batch", r, screenWaits);
  expect(xenos_gpu_exec_pace.batches >= 3 && (int)xenos_gpu_exec_pace.batches == submits - before &&
         xenos_gpu_exec_pace.laterBatches == xenos_gpu_exec_pace.batches - 1,
         cached ? "b12, cached: several batches, all after the wait" : "b12: several batches, all after the wait",
         (long)xenos_gpu_exec_pace.batches, (long)(submits - before));
  if (cached)
    expect(heapAllocs == allocs + 40 && screenWaitAllocs == heapAllocs, "b12, cached: all 40 copies made before the wait",
           heapAllocs - allocs, screenWaitAllocs - allocs);
  else
    expect(screenWaitArenaHash == arenaHash(), "b12: the arena's staging not written after the wait", 0, 0);
}

/* b14: the private surface. Off: nothing allocated. On: the update's rectangles copied in, its layers drawn there, nothing
   resolved into the screen before the paced wait, then copies into the screen after it; every batch passes the check; the
   surface freed when switched off and at a detach. */
static void privateSurfaceTest(const XenosDisplayLayer *layers, const XenosRect *clips) {
  uint32_t fence = 0;
  long allocs = heapAllocs, frees, resolves;
  int r, before;
  r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
  expect(r == XD_GPU_OK && heapAllocs == allocs, "b14: private off by default, nothing allocated", r, heapAllocs - allocs);
  xenos_gpu_exec_screen_private(1);
  xenos_gpu_exec_screen_pace(1);
  screenWaits = 0; refusedBatches = 0; before = submits; resolves = screenResolves;
  r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
  expect(r == XD_GPU_OK && refusedBatches == 0 && heapAllocs == allocs + 1, "b14: private on, one surface, every batch passes the check",
         r, refusedBatches);
  expect(screenWaits == 1 && screenWaitSubmits > before && screenResolvesAtWait == resolves && screenResolves >= resolves + 2,
         "b14: drawn in private before the wait, only the rectangles' copies into the screen after it",
         screenResolvesAtWait - resolves, screenResolves - resolves);
  expect(xenos_gpu_exec_pace.waited && xenos_gpu_exec_pace.laterBatches == 0, "b14: the copies after the wait in one batch",
         xenos_gpu_exec_pace.waited, (long)xenos_gpu_exec_pace.laterBatches);
  r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
  expect(r == XD_GPU_OK && heapAllocs == allocs + 1, "b14: the surface kept for the next update", r, heapAllocs - allocs);
  frees = heapFrees;
  xenos_gpu_exec_screen_private(0);
  xenos_gpu_exec_screen_pace(0);
  expect(heapFrees == frees + 1, "b14: private off again, the surface freed", heapFrees - frees, 0);
  xenos_gpu_exec_screen_private(1);
  r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
  frees = heapFrees;
  xenos_gpu_exec_screen_detach();
  expect(r == XD_GPU_OK && heapFrees == frees + 1, "b14: freed at a detach", r, heapFrees - frees);
  xenos_gpu_exec_screen_private(0);
  expect(xenos_gpu_exec_screen_attach() == XD_GPU_OK, "b14: attached again after the private test", 0, 0);
  screenAttaches--; screenDetaches--;      /* the counts the later checks of screenDirect expect, as if this test had not run */
}

static void screenDirect(void) {
  static uint32_t texels[90 * 50];
  XenosDisplayLayer layers[3];
  XenosRect clips[2] = {{0, 100, 40, 30}, {50, 120, 300, 20}}, outside = {1900, 1070, 30, 20};
  uint32_t i, fence = 0, into[3];
  int r;
  for (i = 0; i < 90 * 50; i++) texels[i] = 0x80000000u | (i * 2654435761u >> 8);
  memset(layers, 0, sizeof layers);
  layers[0].layer.kind = XC_FILL; layers[0].layer.mode = XC_REPLACE; layers[0].layer.right = 400; layers[0].layer.bottom = 60;
  layers[0].layer.color = 0xff203040u;
  layers[1].layer.kind = XC_COPY; layers[1].layer.mode = XC_STRAIGHT; layers[1].layer.left = 10; layers[1].layer.top = 5;
  layers[1].layer.right = 100; layers[1].layer.bottom = 55; layers[1].texels = texels;
  layers[2] = layers[1]; layers[2].layer.mode = XC_REPLACE; layers[2].layer.left = 300; layers[2].layer.right = 390;
  giveScreen = screenAttaches = screenPresents = screenDetaches = 0;
  expect(xenos_gpu_exec_screen_attach() == XD_GPU_REFUSED && screenAttaches == 0, "screen: attach refused without the grant", 0, 0);
  expect(xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence) == XD_GPU_REFUSED, "screen: nothing to draw into", 0, 0);
  giveScreen = 1;
  expect(xenos_gpu_exec_screen_attach() == XD_GPU_OK && screenAttaches == 1, "screen: attached", screenAttaches, 0);
  expect(xenos_gpu_exec_screen_attach() == XD_GPU_OK && screenAttaches == 1, "screen: attached once", screenAttaches, 0);
  memcpy(into, resolvesInto, sizeof into);
  refusedBatches = 0;
  r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
  expect(r == XD_GPU_OK && fence != 0 && refusedBatches == 0, "screen: three layers in two rectangles pass the check", r, refusedBatches);
  expect(resolvesInto[2] > into[2] && resolvesInto[0] == into[0] && resolvesInto[1] == into[1], "screen: every resolve into the surface",
         (long)(resolvesInto[2] - into[2]), (long)(resolvesInto[0] - into[0]));
  expect(xenos_gpu_exec_screen_present(fence) == XD_GPU_OK && screenPresents == 1, "screen: presented", screenPresents, 0);
  expect(xenos_gpu_exec_screen_compose_clipped(layers, 3, 0, 0, &outside, 1, &fence) == XD_GPU_REFUSED, "screen: a clip off the surface", 0, 0);
  expect(xenos_gpu_exec_screen_compose_clipped(layers, 3, 5000, 0, clips, 2, &fence) == XD_GPU_OK && fence == 0,
         "screen: layers outside every clip draw nothing", (long)fence, 0);
  /* B-09: paced, one wait for the clips' rows (100 to 140) before the first batch; refused, drawn all the same */
  {
    const int before = submits;
    xenos_gpu_exec_screen_pace(1);
    screenWaits = 0;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && screenWaits == 1 && screenWaitSpan == (100u << 16 | 140u) && screenWaitSubmits == before && submits > before,
           "pace: one wait for rows 100 to 140 before the first batch", screenWaits, (long)screenWaitSpan);
    expect(xenos_gpu_exec_pace.waited && xenos_gpu_exec_pace.result == 0 && xenos_gpu_exec_pace.line == 143 &&
           xenos_gpu_exec_pace.top == 100 && xenos_gpu_exec_pace.bottom == 140, "pace: the report", xenos_gpu_exec_pace.result,
           (long)xenos_gpu_exec_pace.line);
    screenWaitRefuse = 1;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && fence != 0 && screenWaits == 2 && xenos_gpu_exec_pace.result == (int)kIOReturnBadArgument,
           "pace: a kernel without the wait (b04) refuses it, the update is drawn", r, xenos_gpu_exec_pace.result);
    screenWaitRefuse = 0;
    expect(xenos_gpu_exec_screen_compose_clipped(layers, 3, 5000, 0, clips, 2, &fence) == XD_GPU_OK && screenWaits == 2,
           "pace: nothing drawn, no wait", screenWaits, 0);
    xenos_gpu_exec_screen_pace(0);
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && screenWaits == 2 && !xenos_gpu_exec_pace.waited, "pace: off, no wait", screenWaits, 0);
  }
  /* b06 (lazy): one lift of the clips' rows before the first batch, before the pace wait; stale answered as the kernel says */
  {
    int before = submits;
    XenosRect p;
    screenLifts = screenStales = 0;
    xenos_gpu_exec_screen_lazy(1);
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && screenLifts == 1 && screenLiftSpan == (100u << 16 | 140u) && screenLiftSubmits == before && submits > before,
           "lazy: one lift of rows 100 to 140 before the first batch", screenLifts, (long)screenLiftSpan);
    xenos_gpu_exec_screen_pace(1);
    screenWaits = 0;
    before = submits;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && screenLifts == 2 && screenLiftWaits == 0 && screenWaits == 1 && screenLiftSubmits == before,
           "lazy and paced: the lift, then the wait, then the batches", screenLifts, screenWaits);
    xenos_gpu_exec_screen_pace(0);
    expect(xenos_gpu_exec_screen_compose_clipped(layers, 3, 5000, 0, clips, 2, &fence) == XD_GPU_OK && screenLifts == 3,
           "lazy: lifted even when nothing is drawn (the rows are asked for)", screenLifts, 0);
    xenos_gpu_exec_screen_lazy(0);
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && screenLifts == 3, "lazy: off, no lift", screenLifts, 0);
    staleAnswer = KERN_SUCCESS;
    expect(xenos_gpu_exec_screen_stale() == XD_GPU_OK, "stale: agreed", screenStales, 0);
    staleAnswer = kIOReturnNotReady;
    expect(xenos_gpu_exec_screen_stale() == XD_GPU_AGAIN, "stale: not ready, asked again later", screenStales, 0);
    staleAnswer = kIOReturnBusy;
    expect(xenos_gpu_exec_screen_stale() == XD_GPU_AGAIN, "stale: busy, asked again later", screenStales, 0);
    staleAnswer = kIOReturnBadArgument;
    expect(xenos_gpu_exec_screen_stale() == XD_GPU_REFUSED, "stale: a kernel without it (b05) refuses", screenStales, 0);
    staleAnswer = kIOReturnUnsupported;
    expect(xenos_gpu_exec_screen_stale() == XD_GPU_REFUSED && screenStales == 5, "stale: unsupported refuses", screenStales, 0);
    staleAnswer = KERN_SUCCESS;
    expect(xenos_gpu_exec_screen_lift(50, 40) == XD_GPU_REFUSED && xenos_gpu_exec_screen_lift(0, 1080) == XD_GPU_OK && screenLifts == 4,
           "lift: an empty span refused, a good one asked", screenLifts, 0);
    pointerShown = 1;
    expect(xenos_gpu_exec_screen_pointer_rect(&p) == XD_GPU_OK && p.x == 10 && p.y == 20 && p.w == 16 && p.h == 16,
           "pointer rect: (10, 20) 16 x 16", p.x, p.w);
    pointerShown = 0;
    expect(xenos_gpu_exec_screen_pointer_rect(&p) == XD_GPU_OK && p.w == 0 && p.h == 0, "pointer rect: none shown", p.w, 0);
    /* b07: the hold packs the area (x and y as signed 16 bits), counts its answers, and stops asking after two refusals of
       the "not there" kind in a row; busy is only counted. Once: screenDirect runs for both cached settings. */
    static int pointerTested;
    if (!pointerTested++) {
      const XenosRect area = {-5, 30, 100, 2000}, empty = {0, 0, 0, 5};
      const XenosPointerCounts *c = xenos_gpu_exec_pointer_counts();
      int taken = 0, calls;
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_OK && taken == 1 && pointerOp == kXenosGPUPointerHold &&
             pointerXY == (0xfffbu << 16 | 30u) && pointerWH == (100u << 16 | 2000u) && c->holds == 1 && c->taken == 1,
             "pointer hold: area packed, taken", (long)pointerXY, (long)pointerWH);
      xenos_gpu_exec_pointer_release();
      expect(pointerOp == kXenosGPUPointerRelease && c->drawn == 1, "pointer release: drawn again counted", c->drawn, 0);
      pointerTakenAnswer = 0; pointerReleaseAnswer = kXenosGPUPointerNotTaken | kXenosGPUPointerRaced;
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_OK && taken == 0 && c->holds == 2 && c->taken == 1,
             "pointer hold: far away, held but not taken", c->holds, c->taken);
      xenos_gpu_exec_pointer_release();
      expect(c->notTaken == 1 && c->raced == 1, "pointer release: not taken and raced counted", c->notTaken, c->raced);
      calls = pointerCalls;
      expect(xenos_gpu_exec_pointer_hold(&empty, &taken) == XD_GPU_REFUSED && pointerCalls == calls, "pointer hold: an empty area not asked", pointerCalls, calls);
      pointerAnswer = kIOReturnBusy;
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED && xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED &&
             xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED && c->busy == 3 && !c->off, "pointer hold: busy refused, asked again", c->busy, c->off);
      pointerAnswer = kIOReturnUnsupported;          /* a kernel before b07: no method 9 */
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED && !c->off, "pointer hold: one unsupported, asked again", c->off, 0);
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED && c->off, "pointer hold: two unsupported in a row, off", c->off, 0);
      calls = pointerCalls;
      pointerAnswer = KERN_SUCCESS;
      expect(xenos_gpu_exec_pointer_hold(&area, &taken) == XD_GPU_REFUSED && pointerCalls == calls, "pointer hold: off, not asked again", pointerCalls, calls);
    }
  }
  /* B-06: with the texture cache, the copies read from heap allocations the checker knows; an unchanged update writes
     nothing, one changed texel one band; the cache's copy holds the texels */
  {
    const XtcCounts *k;
    uint32_t written;
    long allocsBefore = heapAllocs;
    expect(xenos_gpu_exec_cache_counts() == NULL, "cache: off by default", 0, 0);
    xenos_gpu_exec_screen_cache(1, 8u << 20);
    refusedBatches = 0;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    k = xenos_gpu_exec_cache_counts();
    expect(r == XD_GPU_OK && refusedBatches == 0 && k && k->misses == 1 && k->hits == 1 && heapAllocs == allocsBefore + 1,
           "cache: two copies of one source, one copy made, the batches pass the check", k ? (long)k->misses : -1, refusedBatches);
    written = k ? k->bandsWritten : 0;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && refusedBatches == 0 && k->bandsWritten == written && k->misses == 1, "cache: unchanged, nothing written",
           (long)(k->bandsWritten - written), 0);
    texels[17 * 90 + 3] ^= 0x00010203u;
    r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
    expect(r == XD_GPU_OK && refusedBatches == 0 && k->bandsWritten == written + 1, "cache: one texel changed, one band written",
           (long)(k->bandsWritten - written), 0);
    {
      unsigned e, x, y, equal = 0;
      for (e = 0; e < XTC_MAX_ENTRIES; e++) {
        const XtcEntry *t = &texCache.entry[e];
        if (!t->used) continue;
        equal = t->width == 90 && t->height == 50;
        for (y = 0; equal && y < 50; y++)
          for (x = 0; x < 90; x++)
            if (t->storage.cpu[y * t->pitch + x] != texels[y * 90 + x]) { equal = 0; break; }
      }
      expect(equal, "cache: the copy holds the texels", 0, 0);
    }
    stagedFirst(1, &layers[1]);
    {                                    /* decision 16, route 3: the texlog's four kinds of use, from deltas */
      const XenosTexLogCounts *g;
      XenosTexLogCounts was;
      unsigned i;
      expect(xenos_gpu_exec_texlog_counts() == NULL, "texlog: off by default", 0, 0);
      xenos_gpu_exec_texlog(1);
      g = xenos_gpu_exec_texlog_counts();
      r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);      /* the sources' first uses */
      expect(r == XD_GPU_OK && g && g->first >= 1 && g->changedSame == 0, "texlog: first uses", g ? (long)g->first : -1, 0);
      if (g) {                           /* r15: a texture the cache never had: a miss of "other", never seen */
        const XenosTexLogCounts before = *g;
        for (i = 0; i < 3; i++) layers[i].layer.texture.name += 1000;
        r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
        expect(r == XD_GPU_OK && g->missOther > before.missOther && g->missOtherSeen == before.missOtherSeen,
               "texlog: a new texture's miss is other, never seen (r15)", (long)(g->missOther - before.missOther),
               (long)(g->missOtherSeen - before.missOtherSeen));
        for (i = 0; i < 3; i++) layers[i].layer.texture.name -= 1000;
      }
      was = *g;
      r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
      expect(r == XD_GPU_OK && g->keptSame > was.keptSame && g->changedSame == 0 && g->changedNew == 0 && g->keptNew == 0,
             "texlog: unchanged at the same revision", (long)(g->keptSame - was.keptSame), (long)g->changedSame);
      expect(g->hashKeptSame > was.hashKeptSame && g->hashChangedSame == 0 && g->hashChangedNew == 0,
             "texlog hash (r22): equal texels at the same revision", (long)(g->hashKeptSame - was.hashKeptSame), (long)g->hashChangedSame);
      was = *g;
      texels[3 * 90 + 5] ^= 0x00102030u;
      r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
      expect(r == XD_GPU_OK && g->changedSame == was.changedSame + 1 && g->lastBands == 1, "texlog: a change at the same revision counted",
             (long)(g->changedSame - was.changedSame), (long)g->lastBands);
      expect(g->hashChangedSame == was.hashChangedSame + 1 && g->hashLastName == g->lastName,
             "texlog hash (r22): changed texels at the same revision", (long)(g->hashChangedSame - was.hashChangedSame), 0);
      was = *g;
      for (i = 0; i < 3; i++) layers[i].layer.texture.revision++;
      texels[40 * 90 + 7] ^= 0x00102030u;
      r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
      expect(r == XD_GPU_OK && g->changedNew == was.changedNew + 1 && g->changedSame == was.changedSame, "texlog: a change at a new revision",
             (long)(g->changedNew - was.changedNew), 0);
      expect(g->hashChangedNew == was.hashChangedNew + 1 && g->hashChangedSame == was.hashChangedSame,
             "texlog hash (r22): changed texels at a new revision", (long)(g->hashChangedNew - was.hashChangedNew), 0);
      was = *g;
      for (i = 0; i < 3; i++) layers[i].layer.texture.revision++;
      r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
      expect(r == XD_GPU_OK && g->keptNew == was.keptNew + 1 && g->changedSame == was.changedSame && g->changedNew == was.changedNew,
             "texlog: unchanged at a new revision", (long)(g->keptNew - was.keptNew), 0);
      expect(g->hashKeptNew == was.hashKeptNew + 1 && g->hashChangedSame == was.hashChangedSame,
             "texlog hash (r22): equal texels at a new revision", (long)(g->hashKeptNew - was.hashKeptNew), 0);
      {                                  /* r14: a miss for another part of a texture the cache holds */
        was = *g;
        for (i = 0; i < 3; i++)
          if (layers[i].layer.kind == XC_COPY) layers[i].layer.srcX += 8;   /* the key's part (unscaled copies here) */
        r = xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence);
        expect(r == XD_GPU_OK && g->missHeld > was.missHeld && g->missOther == was.missOther && g->missPicture == was.missPicture &&
               g->missHeldBytes > was.missHeldBytes, "texlog: another part of a held texture", (long)(g->missHeld - was.missHeld),
               (long)(g->missOther - was.missOther));
        for (i = 0; i < 3; i++)
          if (layers[i].layer.kind == XC_COPY) layers[i].layer.srcX -= 8;
        expect(g->missOther + g->missHeld + g->missPicture > 0, "texlog: misses counted", (long)g->missOther, (long)g->missHeld);
      }
      {                                  /* r15: two parts of one texture staged once from its whole copy, under one key */
        static uint32_t wholeTexels[120 * 60];
        XenosDisplayLayer w[3];
        const XtcCounts *k = xenos_gpu_exec_cache_counts();
        uint32_t missesBefore, hitsBefore;
        memcpy(w, layers, sizeof w);
        for (i = 0; i < 120 * 60; i++) wholeTexels[i] = 0xff000000u | (i * 2654435761u >> 8);
        for (i = 1; i < 3; i++) {
          w[i].layer.texture.name = 77; w[i].layer.texture.width = 120; w[i].layer.texture.height = 60; w[i].layer.texture.row = 120;
          w[i].whole = wholeTexels; w[i].wholeGen = 0;
        }
        w[2].layer.srcX = 20;
        xenos_compose_whole_textures = 1;
        refusedBatches = 0;
        missesBefore = k->misses; hitsBefore = k->hits;
        r = xenos_gpu_exec_screen_compose_clipped(w, 3, -30, 100, clips, 2, &fence);
        expect(r == XD_GPU_OK && refusedBatches == 0 && k->misses == missesBefore + 1 && k->hits == hitsBefore,
               "r15: two parts staged once from the whole texture", (long)(k->misses - missesBefore), (long)(k->hits - hitsBefore));
        r = xenos_gpu_exec_screen_compose_clipped(w, 3, -30, 100, clips, 2, &fence);
        expect(r == XD_GPU_OK && refusedBatches == 0 && k->misses == missesBefore + 1 && k->hits == hitsBefore + 1,
               "r15: the next update hits the whole texture's key", (long)(k->misses - missesBefore), (long)(k->hits - hitsBefore));
        xenos_compose_whole_textures = 0;
      }
      xenos_gpu_exec_texlog(0);
      expect(xenos_gpu_exec_texlog_counts() == NULL, "texlog: off again", 0, 0);
    }
    xenos_gpu_exec_screen_cache(0, 0);
    expect(heapFrees == heapAllocs && xenos_gpu_exec_cache_counts() == NULL, "cache: off again, every copy freed", heapFrees, heapAllocs);
  }
  stagedFirst(0, &layers[1]);
  privateSurfaceTest(layers, clips);
  xenos_gpu_exec_screen_detach();
  expect(screenDetaches == 1 && xenos_gpu_exec_screen_compose_clipped(layers, 3, -30, 100, clips, 2, &fence) == XD_GPU_REFUSED,
         "screen: detached", screenDetaches, 0);
  expect(xenos_gpu_exec_screen_attach() == XD_GPU_OK && screenAttaches == 2, "screen: attached again", screenAttaches, 0);
  screenReadBack(0);
  screenReadBack(1);
  xenos_gpu_exec_screen_detach();
  expect(xenos_gpu_exec_screen_read_back(out) == XD_GPU_REFUSED, "screen read back: refused when detached", 0, 0);
  giveScreen = 0;
}

int main(void) {
  static const uint32_t sizes[][2] = {{1, 1}, {48, 40}, {113, 77}, {460, 461}, {1920, 1080}};
  unsigned i;
  for (giveCached = 0; giveCached <= 1; giveCached++) {
    resolvesInto[0] = resolvesInto[1] = resolvesInto[2] = 0;
    expect(openOnce() && (readbackCPU != NULL) == giveCached, "opened, with the cached buffer if given", (long)(readbackCPU != NULL), giveCached);
    for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
      run(giveCached, sizes[i][0], sizes[i][1], 0);
      run(giveCached, sizes[i][0], sizes[i][1], 1);
    }
    many(giveCached, 40);
    refusedHalfway();
    many(giveCached, 64);
    many(giveCached, 100);              /* C1: the magnified Dock drew up to 90 (h9) */
    many(giveCached, 200);
    stretchedLayers(0);
    stretchedLayers(1);
    screenDirect();
    expect(cachedAsked == 1 + giveCached, "the cached buffer asked for once at the opening", cachedAsked, giveCached);
    if (giveCached) expect(resolvesInto[1] > 0 && resolvesInto[0] == 0, "every resolve into the cached buffer", (long)resolvesInto[0], (long)resolvesInto[1]);
    else expect(resolvesInto[1] == 0 && resolvesInto[0] > 0, "every resolve into the arena", (long)resolvesInto[0], (long)resolvesInto[1]);
    expect(screenDetaches == 2, "screen: detached each time", screenDetaches, giveCached);
    xenos_gpu_exec_end();
    expect(readbackFreed == giveCached, "the cached buffer freed at the end", readbackFreed, giveCached);
    readbackCPU = NULL; regionCount = 1;
    state = 0;                           /* the next phase opens it anew */
  }
  printf("test-gpu-exec: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
