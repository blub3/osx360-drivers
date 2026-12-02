/* xenos_cpu_paint.c: see xenos_cpu_paint.h. */
#include "xenos_cpu_paint.h"
#include "xenos_2d.h"
#include <string.h>

int xenos_cpu_paint(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  uint32_t i, x, y;
  memcpy(out, before, (size_t)width * height * 4);
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    Xenos2DOp op;
    memset(&op, 0, sizeof op);
    op.kind = l->kind == XC_FILL ? XENOS_2D_FILL : XENOS_2D_COPY;
    op.mode = (Xenos2DMode)l->mode;
    op.color = l->color;
    op.fade = l->fade;
    op.alphaTest = l->alphaTest;
    if (l->right > width || l->bottom > height) return XD_GPU_REFUSED;
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++) {
        const uint32_t source = l->kind == XC_COPY ? layers[i].texels[(y - l->top) * (l->right - l->left) + x - l->left] : 0;
        out[y * width + x] = xenos_2d_reference(&op, source, out[y * width + x]);
      }
  }
  return XD_GPU_OK;
}
