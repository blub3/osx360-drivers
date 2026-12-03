/* G4d: draw one fixed scene with the compositor's GPU executor, directly into tiled scanout. */
#include "XenosGPUDebugProtocol.h"
#include "XenosGPUProtocol.h"
#include "xenos_gpu_exec.h"
#include "xenos_2d.h"
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

enum { TextureSide = 96, LayerCount = 7, DisplayBase = 0x2840, SurfaceBase = 0x6110 };

static uint32_t texels[TextureSide * TextureSide];

static void scene(XenosDisplayLayer layers[LayerCount]) {
  static const XenosComposeLayer layout[LayerCount] = {
    {.kind=XC_FILL, .mode=XC_REPLACE, .right=1920, .bottom=1080, .color=0xff202020},
    {.kind=XC_FILL, .mode=XC_REPLACE, .left=96, .top=80, .right=896, .bottom=496, .color=0xffff0000},
    {.kind=XC_FILL, .mode=XC_REPLACE, .left=1024, .top=80, .right=1824, .bottom=496, .color=0xff00ff00},
    {.kind=XC_FILL, .mode=XC_REPLACE, .left=96, .top=584, .right=896, .bottom=1000, .color=0xff0000ff},
    {.kind=XC_FILL, .mode=XC_REPLACE, .left=1024, .top=584, .right=1824, .bottom=1000, .color=0xffffffff},
    {.kind=XC_FILL, .mode=XC_STRAIGHT, .left=256, .top=224, .right=512, .bottom=384, .color=0x80ffffff},
    {.kind=XC_COPY, .mode=XC_REPLACE, .left=912, .top=496, .right=1008, .bottom=592, .alphaTest=1},
  };
  unsigned i, x, y;
  for (i = 0; i < LayerCount; i++) {
    layers[i].layer = layout[i];
    layers[i].texels = layout[i].kind == XC_COPY ? texels : NULL;
  }
  for (y = 0; y < TextureSide; y++) {
    for (x = 0; x < TextureSide; x++) {
      texels[y * TextureSide + x] = ((x / 16 + y / 16) & 1) ? 0x00ffffffu : 0xffffff00u;
    }
  }
}

static int selftest(const XenosDisplayLayer layers[LayerCount]) {
  static const struct { unsigned x, y; uint32_t rgb; } samples[] = {
    {0, 0, 0x202020}, {100, 100, 0xff0000}, {1100, 100, 0x00ff00}, {100, 600, 0x0000ff},
    {1100, 600, 0xffffff}, {300, 240, 0xff8080}, {915, 500, 0xffff00}, {935, 500, 0x202020},
  };
  unsigned i, j;
  for (i = 0; i < sizeof samples / sizeof samples[0]; i++) {
    unsigned x = samples[i].x, y = samples[i].y;
    uint32_t pixel = 0;
    for (j = 0; j < LayerCount; j++) {
      const XenosComposeLayer *l = &layers[j].layer;
      if (x >= l->left && x < l->right && y >= l->top && y < l->bottom) {
        Xenos2DOp op = {.kind=(Xenos2DKind)l->kind, .mode=(Xenos2DMode)l->mode, .color=l->color, .alphaTest=l->alphaTest};
        uint32_t source = 0;
        if (layers[j].texels) source = layers[j].texels[(y - l->top) * (l->right - l->left) + x - l->left];
        pixel = xenos_2d_reference(&op, source, pixel);
      }
    }
    if ((pixel & 0x00ffffff) != samples[i].rgb) {
      fprintf(stderr, "g4-compositor-scanout selftest FAIL at %u,%u: %08x\n", x, y, pixel);
      return 1;
    }
  }
  puts("g4-compositor-scanout selftest PASS (background, four panels, blend and alpha-tested texture)");
  return 0;
}

static int addresses(io_connect_t debug, uint32_t address) {
  unsigned surface, scaler;
  return IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugReadRegister, 1, 1, SurfaceBase, &surface) == KERN_SUCCESS &&
         IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugReadRegister, 1, 1, DisplayBase, &scaler) == KERN_SUCCESS &&
         surface == address && scaler == address;
}

static double now(void) {
  struct timeval time;
  gettimeofday(&time, NULL);
  return time.tv_sec + time.tv_usec * 1e-6;
}

static int observe(io_connect_t debug, uint32_t fence) {
  unsigned stats[6], poll;
  int shown = 0;
  const double start = now();
  double elapsed;
  for (poll = 0; poll < 80; poll++) {
    if (IOConnectMethodScalarIScalarO(debug, kXenosGPUDebugFlipStatistics, 0, 6, &stats[0], &stats[1], &stats[2],
                                     &stats[3], &stats[4], &stats[5]) != KERN_SUCCESS) return 0;
    if (!stats[0]) break;
    if (!shown && stats[1] == 1 && addresses(debug, kXenosGPUTiledTestScanout)) {
      shown = 1;
      printf("g4-compositor-scanout: fence %u, both registers selected 0x%08x at line %u\n",
             fence, kXenosGPUTiledTestScanout, stats[5]);
    }
    usleep(50000);
  }
  elapsed = now() - start;
  if (!shown || stats[0] || stats[1] != 1 || stats[2] || stats[4] || elapsed < 2.5 || elapsed > 4.5 ||
      !addresses(debug, 0x1f800000)) return 0;
  printf("g4-compositor-scanout: one VBlank flip, desktop addresses restored after %.2f s\n", elapsed);
  return 1;
}

static int show(const XenosDisplayLayer layers[LayerCount]) {
  io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenosGPU"));
  io_connect_t debug;
  uint32_t fence;
  int ok = 0;
  if (!service) { fprintf(stderr, "XenosGPU is not loaded\n"); return 1; }
  kern_return_t result = IOServiceOpen(service, mach_task_self(), kXenosGPUDebugClientType, &debug);
  IOObjectRelease(service);
  if (result != KERN_SUCCESS) { fprintf(stderr, "could not open root debug client: 0x%08x\n", result); return 1; }
  if (addresses(debug, 0x1f800000)) {
    puts("Look for red and green above blue and white, a pink inset on red, and yellow checks in the dark center.");
    fflush(stdout);
    if (xenos_gpu_exec_scanout(layers, LayerCount, &fence) == XD_GPU_OK) {
      printf("g4-compositor-scanout: texture upload %.3f ms, GPU submit/wait %.3f ms\n",
             xenos_gpu_exec_seconds[0] * 1000, xenos_gpu_exec_seconds[1] * 1000);
      ok = observe(debug, fence);
    }
  } else {
    fprintf(stderr, "g4-compositor-scanout: could not verify the desktop scanout addresses\n");
  }
  if (!xenos_gpu_exec_scanout_release()) {
    fprintf(stderr, "g4-compositor-scanout: kernel still holds the scanout reservation\n");
    ok = 0;
  }
  xenos_gpu_exec_end();
  IOServiceClose(debug);
  puts(ok ? "g4-compositor-scanout PASS" : "g4-compositor-scanout FAIL");
  return !ok;
}

int main(int argc, char **argv) {
  XenosDisplayLayer layers[LayerCount];
  scene(layers);
  if (argc == 2 && !strcmp(argv[1], "--selftest")) return selftest(layers);
  if (argc == 2 && !strcmp(argv[1], "--show")) return show(layers);
  fprintf(stderr, "usage: g4-compositor-scanout --selftest | --show\n");
  return 2;
}
