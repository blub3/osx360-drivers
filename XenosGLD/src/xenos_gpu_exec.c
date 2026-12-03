/*
 * xenos_gpu_exec.c: see xenos_gpu_exec.h. As xenos_gld_check.c does it (GPU plan step 4.3, g1d), but for other sizes.
 */
#include "xenos_gpu_exec.h"
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"
#include "xenos_2d.h"
#include "xenos_client.h"
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

enum { kArena = 24 << 20, kCommands = 0x10000 };
static XenosClient client;
static XenosBuffer arena;
static int state;                       /* 0 not tried, 1 open, 2 unusable */
static int scanoutLeased;
double xenos_gpu_exec_seconds[3];

static double now(void) {
  struct timeval t;
  gettimeofday(&t, NULL);
  return t.tv_sec + t.tv_usec * 1e-6;
}

static int openOnce(void) {
  if (state == 0) {
    state = 2;
    if (xenos_open(&client) == KERN_SUCCESS) {
      if (xenos_alloc(&client, kArena, &arena) == KERN_SUCCESS) state = 1;
      else xenos_close(&client);
    }
    xenos_2d_allow_fade = 1;
  }
  return state == 1;
}

void xenos_gpu_exec_end(void) {
  if (state == 1) {
    xenos_free(&client, &arena);
    xenos_close(&client);
  }
  scanoutLeased = 0;
  state = 2;
}

static int drawLayers(const XenosDisplayLayer *layers, uint32_t count, const Xenos2DSurface *target, uint32_t used,
                       uint32_t originX, uint32_t originY, uint32_t *lastFence) {
  Xenos2DOp op;
  const Xenos2DScratch scratch = {arena.gpu + kCommands, arena.cpu + kCommands / 4};
  uint32_t i, x, y, completed;
  double t0;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    uint32_t chunk, chunks;
    memset(&op, 0, sizeof op);
    op.kind = l->kind == XC_FILL ? XENOS_2D_FILL : XENOS_2D_COPY;
    op.mode = (Xenos2DMode)l->mode;
    op.dst = *target;
    op.rect.left = originX + l->left; op.rect.top = originY + l->top;
    op.rect.right = originX + l->right; op.rect.bottom = originY + l->bottom;
    op.color = l->color;
    op.fade = l->fade;
    op.alphaTest = l->alphaTest;
    if (l->kind == XC_COPY) {
      const uint32_t w = l->right - l->left, h = l->bottom - l->top, pitch = (w + 63) & ~63u, bytes = (pitch * 4 * h + 4095) & ~4095u;
      volatile uint32_t *to = arena.cpu + used / 4;
      if (used + bytes > kArena || !xenos_2d_linear_init(&op.src, arena.gpu + used, w, h, pitch, XENOS_2D_ARGB)) return XD_GPU_REFUSED;
      t0 = now();
      for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) to[y * pitch + x] = layers[i].texels[y * w + x];
      xenos_gpu_exec_seconds[0] += now() - t0;
      used += bytes;
    }
    chunks = xenos_2d_chunks(&op);
    if (chunks == 0) return XD_GPU_REFUSED;
    for (chunk = 0; chunk < chunks; chunk++) {
      XenosCmd cmd;
      uint32_t sequence = 0, reason = 0, word = 0, elapsed = 0;
      kern_return_t kr;
      xenos_cmd_init(&cmd, (uint32_t *)arena.cpu, kCommands / 4);
      if (!xenos_2d_record(&cmd, &op, chunk, &scratch) || cmd.overflow || cmd.count > 4096) return XD_GPU_REFUSED;
      t0 = now();
      kr = xenos_submit(&client, &arena, 0, cmd.count, &sequence, &reason, &word);
      if (kr != KERN_SUCCESS) {
        fprintf(stderr, "gpu: layer %u refused: 0x%08x (reason %u)\n", (unsigned)i, kr, (unsigned)reason);
        return kr == kIOReturnBadArgument ? XD_GPU_REFUSED : XD_GPU_LOST;
      }
      kr = xenos_wait(&client, sequence, 1000, &completed, &elapsed);
      xenos_gpu_exec_seconds[1] += now() - t0;
      if (kr != KERN_SUCCESS) {
        fprintf(stderr, "gpu: layer %u: 0x%08x\n", (unsigned)i, kr);
        return XD_GPU_LOST;
      }
      *lastFence = sequence;
    }
  }
  return XD_GPU_OK;
}

int xenos_gpu_exec(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out) {
  Xenos2DSurface target;
  const uint32_t base = kCommands + XENOS_2D_SCRATCH;
  volatile uint32_t *cpu;
  uint32_t bytes, x, y, lost = 0, frames = 0, completed = 0, fence = 0;
  double t0 = now();
  int result;
  if (!openOnce()) return XD_GPU_REFUSED;
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) return XD_GPU_LOST;
  bytes = xenos_2d_surface_init(&target, arena.gpu + base, width, height);
  if (bytes == 0 || base + bytes > kArena) return XD_GPU_REFUSED;
  cpu = arena.cpu + base / 4;
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) cpu[xenos_2d_word(&target, x, y)] = before[y * width + x];
  xenos_gpu_exec_seconds[0] += now() - t0;
  result = drawLayers(layers, count, &target, base + ((bytes + 4095) & ~4095u), 0, 0, &fence);
  if (result != XD_GPU_OK) return result;
  t0 = now();
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) out[y * width + x] = cpu[xenos_2d_word(&target, x, y)];
  xenos_gpu_exec_seconds[2] += now() - t0;
  return XD_GPU_OK;
}

int xenos_gpu_exec_scanout(const XenosDisplayLayer *layers, uint32_t count, uint32_t *fence) {
  Xenos2DSurface target;
  uint32_t i;
  int result;
  kern_return_t kr;
  *fence = 0;
  if (!layers || count == 0 || count > XC_MAX_LAYERS || scanoutLeased) return XD_GPU_REFUSED;
  /* The first layer initializes the whole visible surface on the GPU. */
  const XenosComposeLayer *first = &layers[0].layer;
  if (first->kind != XC_FILL || first->mode != XC_REPLACE || first->alphaTest || first->fade ||
      first->left != 0 || first->top != 0 || first->right != kXenosGPUTiledTestWidth ||
      first->bottom != kXenosGPUTiledTestHeight || (first->color >> 24) != 255) return XD_GPU_REFUSED;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    if ((unsigned)l->kind > XC_COPY || (unsigned)l->mode > XC_PREMULTIPLIED || l->right > kXenosGPUTiledTestWidth ||
        l->bottom > kXenosGPUTiledTestHeight || l->left >= l->right || l->top >= l->bottom ||
        (l->kind == XC_COPY && !layers[i].texels)) return XD_GPU_REFUSED;
  }
  if (!openOnce()) return XD_GPU_REFUSED;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutAcquire, 0);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: scanout reservation failed: 0x%08x\n", kr);
    return XD_GPU_REFUSED;
  }
  scanoutLeased = 1;
  xenos_2d_surface_init(&target, kXenosGPUTiledTestScanout, kXenosGPUTiledTestWidth, kXenosGPUTiledTestHeight);
  target.format = XENOS_2D_SCANOUT;
  result = drawLayers(layers, count, &target, kCommands + XENOS_2D_SCRATCH, 0, 0, fence);
  if (result != XD_GPU_OK) return result;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutShow, *fence);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: scanout display request for fence %u failed: 0x%08x\n", *fence, kr);
    return XD_GPU_REFUSED;
  }
  return XD_GPU_OK;
}

int xenos_gpu_exec_scanout_release(void) {
  if (scanoutLeased && xenos_scanout_test(&client, kXenosGPUScanoutRelease, 0) != KERN_SUCCESS) return 0;
  scanoutLeased = 0;
  return 1;
}

int xenos_gpu_exec_live_second_armed(void) {
  return state == 1 && !scanoutLeased && xenos_scanout_test(&client, kXenosGPUScanoutSecondArmed, 0) == KERN_SUCCESS;
}

int xenos_gpu_exec_live_seed(void) {
  kern_return_t kr;
  if (scanoutLeased || !openOnce()) return XD_GPU_REFUSED;
  kr = xenos_scanout_test(&client, kXenosGPUScanoutAcquireLive, 0);
  if (kr != KERN_SUCCESS) {
    fprintf(stderr, "gpu: live scanout reservation failed: 0x%08x\n", kr);
    return XD_GPU_REFUSED;
  }
  scanoutLeased = 1;
  return XD_GPU_OK;
}

int xenos_gpu_exec_live_draw(const XenosDisplayLayer *layer, uint32_t x, uint32_t *fence) {
  Xenos2DSurface target;
  *fence = 0;
  if (!scanoutLeased || (x != XD_LIVE_X && x != XD_LIVE_RIGHT_X)) return XD_GPU_REFUSED;
  xenos_2d_surface_init(&target, kXenosGPUTiledTestScanout, kXenosGPUTiledTestWidth, kXenosGPUTiledTestHeight);
  target.format = XENOS_2D_SCANOUT;
  return drawLayers(layer, 1, &target, kCommands + XENOS_2D_SCRATCH, x, XD_LIVE_Y, fence);
}

int xenos_gpu_exec_live_show(uint32_t fence) {
  if (!scanoutLeased || xenos_scanout_test(&client, kXenosGPUScanoutShow, fence) != KERN_SUCCESS) return 0;
  scanoutLeased = 0;  /* the kernel timer now owns restoration and release */
  return 1;
}
