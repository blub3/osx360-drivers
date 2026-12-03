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
static int giveCached, submits, refusedBatches, cachedAsked, readbackFreed;
static uint32_t resolvesInto[2];         /* resolves seen with their target in the arena, in the readback buffer */
static XenosCheckRegion regions[2];
static unsigned regionCount;
static volatile uint32_t *arenaCPU, *readbackCPU;

kern_return_t xenos_open(XenosClient *client) { memset(client, 0, sizeof *client); return KERN_SUCCESS; }
void xenos_close(XenosClient *client) { (void)client; }
kern_return_t xenos_alloc(XenosClient *client, uint32_t bytes, XenosBuffer *buffer) {
  (void)client;
  memset(buffer, 0, sizeof *buffer);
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
  (void)client;
  if (buffer->gpu == kReadbackGPU) readbackFreed++;
  free((void *)buffer->cpu);
  buffer->cpu = NULL;
  return KERN_SUCCESS;
}
kern_return_t xenos_scanout_test(XenosClient *client, uint32_t operation, uint32_t fence) { (void)client; (void)operation; (void)fence; return KERN_FAILURE; }
kern_return_t xenos_status(XenosClient *client, uint32_t *lost, uint32_t *frames, uint32_t *completed) {
  (void)client; *lost = 0; *frames = 1; *completed = (uint32_t)submits; return KERN_SUCCESS;
}
kern_return_t xenos_submit(XenosClient *client, const XenosBuffer *buffer, uint32_t offset, uint32_t words, uint32_t *sequence,
                           uint32_t *reason, uint32_t *word) {
  XenosCheckContext context;
  XenosCheckResult result;
  uint8_t used[2] = {0, 0};
  const uint32_t *commands = (const uint32_t *)buffer->cpu + offset / 4;
  uint32_t i, r;
  (void)client;
  context.displayWidth = 1920; context.displayHeight = 1080;
  context.regions = regions; context.regionCount = regionCount; context.used = used;
  r = xenosCheckCommands(commands, words, &context, &result);
  if (r != kXenosCheckOK) { refusedBatches++; *reason = r; *word = result.word; return kIOReturnBadArgument; }
  /* which allocation the resolve wrote into: xenos_resolve_target's SET_CONSTANT of RB_COPY_CONTROL, then the destination */
  for (i = 0; i + 3 < words; i++)
    if ((commands[i] >> 30) == 3 && ((commands[i] >> 8) & 0x7f) == XENOS_OP_SET_CONSTANT && commands[i + 1] == ((4u << 16) | (XENOS_REG_RB_COPY_CONTROL - 0x2000)))
      resolvesInto[commands[i + 3] >= kReadbackGPU ? 1 : 0]++;
  *sequence = (uint32_t)++submits;
  return KERN_SUCCESS;
}
kern_return_t xenos_wait(XenosClient *client, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsedUS) {
  (void)client; (void)timeoutMS; *completed = sequence; *elapsedUS = 1; return KERN_SUCCESS;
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
  for (y = 0; y < h; y++)
    for (x = 0; x < w; x++)
      wrong += out[y * w + x] != (cached ? (0x5a000000u ^ (y << 12) ^ x) : before[y * w + x]);
  expect(wrong == 0, cached ? "read back from the cached buffer" : "read back from the arena as before", (long)wrong, (long)w);
  if (cached) {
    /* before went into the arena as rows (the staging copy's source), pitch rounded to 64 pixels */
    const uint32_t pitch = (w + 63) & ~63u, base = (0x10000 + 65536) / 4;
    unsigned rows = 0;
    for (y = 0; y < h; y++) rows += arenaCPU[base + y * pitch] == before[y * w] && arenaCPU[base + y * pitch + w - 1] == before[y * w + w - 1];
    expect(rows == h, "before copied in as rows", (long)rows, (long)h);
    expect((unsigned)submits > submitsBefore, "the GPU copy was submitted", submits, (long)submitsBefore);
  } else {
    expect((unsigned)submits == submitsBefore + (withFill ? 1u : 0u) || withFill, "nothing submitted without layers", submits, (long)submitsBefore);
  }
}

int main(void) {
  static const uint32_t sizes[][2] = {{1, 1}, {48, 40}, {113, 77}, {460, 461}, {1920, 1080}};
  unsigned i;
  for (giveCached = 0; giveCached <= 1; giveCached++) {
    resolvesInto[0] = resolvesInto[1] = 0;
    expect(openOnce() && (readbackCPU != NULL) == giveCached, "opened, with the cached buffer if given", (long)(readbackCPU != NULL), giveCached);
    for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
      run(giveCached, sizes[i][0], sizes[i][1], 0);
      run(giveCached, sizes[i][0], sizes[i][1], 1);
    }
    expect(cachedAsked == 1 + giveCached, "the cached buffer asked for once at the opening", cachedAsked, giveCached);
    if (giveCached) expect(resolvesInto[1] > 0 && resolvesInto[0] == 0, "every resolve into the cached buffer", (long)resolvesInto[0], (long)resolvesInto[1]);
    else expect(resolvesInto[1] == 0 && resolvesInto[0] > 0, "every resolve into the arena", (long)resolvesInto[0], (long)resolvesInto[1]);
    xenos_gpu_exec_end();
    expect(readbackFreed == giveCached, "the cached buffer freed at the end", readbackFreed, giveCached);
    readbackCPU = NULL; regionCount = 1;
    state = 0;                           /* the next phase opens it anew */
  }
  printf("test-gpu-exec: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
