/* xenos_tile_read (GPU plan step 4.3, h6) against xenos_2d_word, pixel by pixel, at many sizes; the output's guards. */
#include "xenos_tile_read.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  static const uint32_t sizes[][2] = {{1, 1}, {31, 1}, {32, 32}, {33, 33}, {65, 63}, {100, 50}, {112, 72}, {289, 457}, {512, 512},
                                      {800, 600}, {1920, 1080}, {1, 1080}, {1920, 1}};
  unsigned i, checks = 0, failures = 0;
  for (i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    Xenos2DSurface s;
    const uint32_t w = sizes[i][0], h = sizes[i][1], stride = w + 3, bytes = xenos_2d_surface_init(&s, 0, w, h);
    uint32_t *tiled = malloc(bytes), *out = malloc((size_t)(stride * h + 2) * 4), x, y, wrong = 0;
    for (x = 0; x < bytes / 4; x++) tiled[x] = 0xdead0000u ^ x;           /* words outside the picture too */
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) tiled[xenos_2d_word(&s, x, y)] = (y << 16) ^ x ^ 0x5a000000u;
    for (x = 0; x < stride * h + 2; x++) out[x] = 0x11111111u;
    xenos_tile_read(&s, tiled, out + 1, stride);
    for (y = 0; y < h; y++)
      for (x = 0; x < stride; x++) wrong += out[1 + y * stride + x] != (x < w ? ((y << 16) ^ x ^ 0x5a000000u) : 0x11111111u);
    wrong += out[0] != 0x11111111u || out[1 + stride * h] != 0x11111111u;
    checks++;
    if (wrong) { failures++; printf("FAIL %ux%u: %u wrong\n", w, h, wrong); }
    free(tiled); free(out);
  }
  printf("test-tile-read: %s (%u sizes, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
