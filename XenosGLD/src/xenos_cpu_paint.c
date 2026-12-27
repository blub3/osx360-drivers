/* xenos_cpu_paint.c: see xenos_cpu_paint.h. */
#include "xenos_cpu_paint.h"
#include "xenos_compose_op.h"
#include "xenos_2d.h"
#include <string.h>

int xenos_cpu_paint(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height, uint32_t *out) {
  uint32_t i, x, y;
  if (out != before) memcpy(out, before, (size_t)width * height * 4);   /* in place: each pixel read only where it is written */
  for (i = 0; i < count; i++) {
    const XenosComposeLayer *l = &layers[i].layer;
    Xenos2DOp op;
    xenos_compose_op(l, &op);
    if (l->right > width || l->bottom > height) return XD_GPU_REFUSED;
    for (y = l->top; y < l->bottom; y++)
      for (x = l->left; x < l->right; x++) {
        if (l->warp && !xenos_compose_covers(l, x, y)) continue;      /* r12: only the warp's own pixels */
        const uint32_t source = l->kind == XC_COPY ? xenos_compose_texel(l, layers[i].texels, x, y) : 0;
        out[y * width + x] = xenos_2d_reference(&op, source, out[y * width + x]);
      }
  }
  return XD_GPU_OK;
}
