/* cpu-draw-bench.c (r13): the CPU rasterizer's cost per pixel for the Dock look's heaviest drawing (2026-12-13): a 256x55 quad at x 16.036, linear,
   blended premultiplied, alpha test GREATER 0, from a 256x256 RGBA texture; repeated N times */
#include "xenos_cpu_draw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
static double now(void) { struct timeval t; gettimeofday(&t, NULL); return t.tv_sec + t.tv_usec * 1e-6; }
int main(int argc, char **argv) {
  enum { W = 1920, H = 1080, TW = 256 };
  int n = argc > 1 ? atoi(argv[1]) : 20, i, k, linear = argc > 2 ? atoi(argv[2]) : 1;
  uint32_t *target = calloc(W * H, 4), *tex = malloc(TW * TW * 4), written = 0;
  XenosCpuState s; XenosCpuVertex v[4]; XenosCpuTarget t = { target, W, H };
  for (i = 0; i < TW * TW; i++) tex[i] = 0x80000000u | (uint32_t)(i * 2654435761u >> 8);
  memset(&s, 0, sizeof s); memset(v, 0, sizeof v);
  s.unit[0].enabled = 1; s.unit[0].texture.pixels = tex; s.unit[0].texture.width = TW; s.unit[0].texture.height = TW; s.unit[0].texture.row = TW;
  s.unit[0].texture.magFilter = s.unit[0].texture.minFilter = linear ? XCD_LINEAR : XCD_NEAREST;
  s.unit[0].texture.wrapS = s.unit[0].texture.wrapT = XCD_CLAMP_TO_EDGE; s.unit[0].texture.format = XCD_TEX_RGBA; s.unit[0].mode = XCD_MODULATE;
  s.blend = 1; s.srcRGB = s.srcAlpha = XCD_ONE; s.dstRGB = s.dstAlpha = XCD_ONE_MINUS_SRC_ALPHA; s.alphaTest = 1; s.alphaFunc = XCD_GREATER;
  s.scissor = 1; s.scissorX = 16; s.scissorY = 24; s.scissorW = 1421; s.scissorH = 622; s.colorMask = 15;
  { const double x[4] = {16.036, 272.023, 272.023, 16.036}, y[4] = {389.997, 389.997, 335.0, 335.0}, st[4][2] = {{0,0},{256,0},{256,55},{0,55}};
    for (i = 0; i < 4; i++) { v[i].x = x[i]; v[i].y = y[i]; for (k = 0; k < 4; k++) v[i].color[k] = 1; v[i].st[0][0] = st[i][0]; v[i].st[0][1] = st[i][1]; } }
  double b = now();
  for (i = 0; i < n; i++) written += xenos_cpu_draw(&t, &s, v, 4, 3);
  double e = now() - b;
  printf("%s: %u pixels in %.1f ms: %.3f us per pixel\n", linear ? "linear" : "nearest", written, e * 1e3, e * 1e6 / written);
  return 0;
}
