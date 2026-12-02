/*
 * xenos_gld_hybrid.c
 * XenosGLD: the hybrid GLD's answers (GPU plan step 4.2).
 */

#include "xenos_gld_hybrid.h"

const uint32_t xenos_hybrid_stock_list[9] = {53, 4, 8, 32, 11, 8, 7, 0, 0};
const uint32_t xenos_hybrid_float_list[13] = {53, 4, 8, 32, 11, 8, 7, 0, 12, 0, 13, 0, 0};

int xenos_hybrid_is_compositor_list(const uint32_t *attributes) {
  static const uint32_t wanted[12] = {80, 20, 8, 21, 8, 22, 8, 12, 0, 13, 0, 0};
  unsigned i;
  for (i = 0; i < 12; i++)
    if (attributes[i] != wanted[i])
      return 0;
  return 1;
}

int xenos_hybrid_format_fits(const XenosGLDPixelFormat *format, uint32_t displayMask) {
  return (format->displayMask & displayMask) != 0 && (format->flags & 0x111) != 0 &&
         (format->colorMode == 0x8000 || format->colorMode == 0x4000) && format->depthMode == 1 &&
         format->stencilMode == 1 && format->auxBuffers == 0;
}

unsigned xenos_hybrid_prepare(XenosGLDPixelFormat *list, uint32_t displayMask, uint32_t *nodes) {
  unsigned fits = 0;
  *nodes = 0;
  while (list && *nodes < kXenosHybridNodes) {
    if (list->displayMask == 0)
      list->displayMask = displayMask;
    fits += (unsigned)xenos_hybrid_format_fits(list, displayMask);
    (*nodes)++;
    list = (XenosGLDPixelFormat *)(uintptr_t)list->next;
  }
  return fits;
}
