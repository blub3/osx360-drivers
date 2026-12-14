/* cpu-draw-equal.c (r13): the CPU rasterizer XenosGLD/src/xenos_cpu_draw.c against an older one, pixel by pixel. The older one:
     git show d3f91d9:XenosGLD/src/xenos_cpu_draw.c > old_cpu_draw.c   (r12), compiled with its symbols renamed:
     gcc -O2 -I XenosGLD/src -c old_cpu_draw.c -Dxenos_cpu_draw=old_cpu_draw -Dxenos_cpu_check=old_cpu_check -Dxenos_cpu_name=old_cpu_name \
         -Dxenos_cpu_kind=old_cpu_kind -Dxenos_cpu_kind_name=old_cpu_kind_name -o old.o
     gcc -O2 -I XenosGLD/src -o cpu-draw-equal tools/gpu/cpu-draw-equal.c XenosGLD/src/xenos_cpu_draw.c old.o -lm   */
#include "xenos_cpu_draw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint32_t old_cpu_draw(const XenosCpuTarget *, const XenosCpuState *, const XenosCpuVertex *, uint32_t, uint32_t);
enum { W = 96, H = 80, TW = 37, TH = 29 };
static unsigned long long rs = 88172645463325252ull;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)rs; }
static double ur(double a, double b) { return a + (b - a) * (rnd() / 4294967296.0); }
static double coord(double a, double b) { double v = ur(a, b); switch (rnd() % 4) { case 0: return (int)v; case 1: return (int)v + 0.5; default: return (float)v; } }
static uint32_t pick(const uint32_t *v, int n) { return v[rnd() % n]; }
int main(int argc, char **argv) {
  long n = argc > 1 ? atol(argv[1]) : 200000, i, bad = 0, px = 0, written = 0;
  static uint32_t a[W * H], b[W * H], tex[TW * TH]; static uint8_t alpha[TW * TH];
  const uint32_t filters[] = {XCD_NEAREST, XCD_LINEAR}, wraps[] = {XCD_CLAMP, XCD_CLAMP_TO_EDGE, XCD_CLAMP_TO_BORDER},
    factors[] = {XCD_ZERO, XCD_ONE, XCD_SRC_ALPHA, XCD_ONE_MINUS_SRC_ALPHA}, funcs[] = {XCD_NEVER, XCD_LESS, XCD_EQUAL, XCD_LEQUAL, XCD_GREATER, XCD_NOTEQUAL, XCD_GEQUAL, XCD_ALWAYS},
    modes[] = {XCD_MODULATE, XCD_REPLACE};
  for (i = 0; i < n; i++) {
    XenosCpuState s; XenosCpuVertex v[8]; XenosCpuTarget ta = {a, W, H}, tb = {b, W, H};
    int k, j, count = 3 + rnd() % 4;
    memset(&s, 0, sizeof s); memset(v, 0, sizeof v);
    for (k = 0; k < W * H; k++) a[k] = b[k] = rnd();
    for (k = 0; k < TW * TH; k++) { tex[k] = rnd(); alpha[k] = (uint8_t)rnd(); }
    if (rnd() % 4) {
      s.unit[0].enabled = 1; s.unit[0].texture.format = rnd() % 3; s.unit[0].texture.pixels = s.unit[0].texture.format == XCD_TEX_ALPHA ? (void *)alpha : (void *)tex;
      s.unit[0].texture.width = TW - rnd() % 3; s.unit[0].texture.height = TH - rnd() % 3; s.unit[0].texture.row = TW;
      s.unit[0].texture.magFilter = pick(filters, 2); s.unit[0].texture.minFilter = pick(filters, 2);
      s.unit[0].texture.wrapS = pick(wraps, 3); s.unit[0].texture.wrapT = pick(wraps, 3); s.unit[0].mode = pick(modes, 2);
    }
    s.blend = rnd() % 2; s.srcRGB = pick(factors, 4); s.dstRGB = pick(factors, 4); s.srcAlpha = pick(factors, 4); s.dstAlpha = pick(factors, 4);
    s.alphaTest = rnd() % 2; s.alphaFunc = pick(funcs, 8); s.alphaRef = (rnd() % 3 ? (rnd() % 256) / 255.0 : ur(0, 1));
    s.scissor = rnd() % 3 == 0; s.scissorX = rnd() % W; s.scissorY = rnd() % H; s.scissorW = rnd() % W; s.scissorH = rnd() % H;
    s.colorMask = rnd() % 4 ? 15 : rnd() % 16; s.flat = rnd() % 5 == 0;
    { int shape = rnd() % 3; double cx = ur(-10, W + 10), cy = ur(-10, H + 10), r = ur(0.3, 60);
      for (k = 0; k < count; k++) {
        if (shape == 0) { const double x0 = coord(-8, W), y0 = coord(-8, H); v[k].x = k == 0 || k == 3 ? x0 : x0 + 40; v[k].y = k < 2 ? y0 : y0 + 30; if (k == 1) v[k].x = coord(x0, x0 + 60), v[2].x = v[k].x; }
        else { v[k].x = shape == 1 ? coord(cx - r, cx + r) : cx + r * __builtin_cos(6.2831853 * k / count); v[k].y = shape == 1 ? coord(cy - r, cy + r) : cy + r * __builtin_sin(6.2831853 * k / count); }
        for (j = 0; j < 4; j++) v[k].color[j] = rnd() % 4 ? (rnd() % 256) / 255.0 : ur(-0.2, 1.2);
        v[k].st[0][0] = coord(-5, TW + 5) * (rnd() % 8 == 0 ? 3 : 1); v[k].st[0][1] = coord(-5, TH + 5);
      }
      if (shape == 0 && count >= 4) { v[3].x = v[0].x; v[2].y = v[3].y; }
    }
    written += xenos_cpu_draw(&ta, &s, v, count, rnd() % count);
    old_cpu_draw(&tb, &s, v, count, 0 + (rs = rs, 0));
    /* the provoking vertex must be the same: redo both with the same one */
    { uint32_t p = rnd() % count; for (k = 0; k < W * H; k++) a[k] = b[k] = (uint32_t)(k * 2654435761u);
      xenos_cpu_draw(&ta, &s, v, count, p); old_cpu_draw(&tb, &s, v, count, p); }
    for (k = 0; k < W * H; k++) { px++; if (a[k] != b[k]) { if (bad < 5) printf("draw %ld pixel %d: new %08x old %08x\n", i, k, a[k], b[k]); bad++; } }
  }
  printf("cpu-draw-equal: %s (%ld draws, %ld pixels compared, %ld differ, %ld written)\n", bad ? "FAIL" : "PASS", n, px, bad, written);
  return bad != 0;
}
