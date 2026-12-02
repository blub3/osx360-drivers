/*
 * xenos_gpu_exec.c: see xenos_gpu_exec.h. As xenos_gld_check.c does it (GPU plan step 4.3, g1d), but for other sizes.
 */
#include "xenos_gpu_exec.h"
#include "xenos_2d.h"
#include "xenos_client.h"
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

enum { kArena = 24 << 20, kCommands = 0x10000 };
static XenosClient client;
static XenosBuffer arena;
static int state;                       /* 0 not tried, 1 open, 2 unusable */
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
  state = 2;
}

int xenos_gpu_exec(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out) {
  Xenos2DSurface target;
  Xenos2DOp op;
  Xenos2DScratch scratch;
  volatile uint32_t *cpu;
  uint32_t used, i, x, y, lost = 0, frames = 0, completed = 0;
  double t0 = now(), t1;
  if (!openOnce()) return XD_GPU_REFUSED;
  if (xenos_status(&client, &lost, &frames, &completed) != KERN_SUCCESS || lost) return XD_GPU_LOST;
  used = kCommands + XENOS_2D_SCRATCH;
  i = xenos_2d_surface_init(&target, arena.gpu + used, width, height);
  if (i == 0 || used + i > kArena) return XD_GPU_REFUSED;
  cpu = arena.cpu + used / 4;
  used += (i + 4095) & ~4095u;
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) cpu[xenos_2d_word(&target, x, y)] = before[y * width + x];
  scratch.gpu = arena.gpu + kCommands;
  scratch.cpu = arena.cpu + kCommands / 4;
  xenos_gpu_exec_seconds[0] += now() - t0;
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    uint32_t chunk, chunks;
    memset(&op, 0, sizeof op);
    op.kind = l->kind == XC_FILL ? XENOS_2D_FILL : XENOS_2D_COPY;
    op.mode = (Xenos2DMode)l->mode;
    op.dst = target;
    op.rect.left = l->left; op.rect.top = l->top; op.rect.right = l->right; op.rect.bottom = l->bottom;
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
    }
  }
  t1 = now();
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++) out[y * width + x] = cpu[xenos_2d_word(&target, x, y)];
  xenos_gpu_exec_seconds[2] += now() - t1;
  return XD_GPU_OK;
}
