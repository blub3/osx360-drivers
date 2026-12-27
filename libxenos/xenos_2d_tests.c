/*
 * xenos_2d_tests.c
 * libxenos: random 2D operations. See xenos_2d_tests.h.
 */

#include "xenos_2d_tests.h"
#include <stdlib.h>
#include <string.h>

static uint32_t next(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 8;
}

void xenos_2d_whole_op(const Xenos2DSurface *surface, uint32_t n, Xenos2DOp *op) {
  static const uint32_t shifts[4] = { 1, 7, 33, 500 };
  memset(op, 0, sizeof *op);
  op->dst = op->src = *surface;
  if (n < 3) {
    op->mode = (Xenos2DMode)n;
    op->color = 0x80336699u + n * 0x01020304u;
    op->rect.left = 5;
    op->rect.top = 3;
    op->rect.right = surface->width - 2;
    op->rect.bottom = surface->height - 1;
    return;
  }
  uint32_t shift = shifts[(n - 3) / 2], down = (n - 3) & 1;
  op->kind = XENOS_2D_COPY;
  op->rect.right = surface->width;
  op->rect.top = down ? shift : 0;
  op->rect.bottom = down ? surface->height : surface->height - shift;
  op->srcY = down ? 0 : shift;
}

void xenos_2d_random_op(const Xenos2DSurface surface[2], uint32_t *state, uint32_t which, Xenos2DOp *op, int *dst, int *src) {
  uint32_t maxW, maxH, width, height;
  memset(op, 0, sizeof *op);
  *dst = (int)(next(state) & 1);
  *src = next(state) % 3 == 0 ? *dst : !*dst;
  if (which == XENOS_2D_SCROLLS) *src = *dst;
  if (which == XENOS_2D_COPIES || which == XENOS_2D_BLENDED_COPIES || which == XENOS_2D_FADED) *src = !*dst;
  op->kind = which == XENOS_2D_ANY ? (next(state) % 2 ? XENOS_2D_COPY : XENOS_2D_FILL)
             : which == XENOS_2D_FILLS || which == XENOS_2D_BLENDED_FILLS ? XENOS_2D_FILL : XENOS_2D_COPY;
  op->mode = (Xenos2DMode)(next(state) % 3);
  if (which == XENOS_2D_FILLS || which == XENOS_2D_COPIES || which == XENOS_2D_SCROLLS) op->mode = XENOS_2D_REPLACE;
  else if (which != XENOS_2D_ANY && op->mode == XENOS_2D_REPLACE) op->mode = XENOS_2D_STRAIGHT;
  if (which == XENOS_2D_FADED) {
    op->mode = next(state) % 4 ? XENOS_2D_PREMULTIPLIED : XENOS_2D_REPLACE;
    op->fade = 1 + next(state) % 255;
  }
  op->dst = surface[*dst];
  op->src = surface[*src];
  op->color = next(state) ^ next(state) << 16;
  maxW = op->dst.width;
  maxH = op->dst.height;
  if (op->kind == XENOS_2D_COPY) {
    if (op->src.width < maxW) maxW = op->src.width;
    if (op->src.height < maxH) maxH = op->src.height;
  }
  width = 1 + next(state) % maxW;
  height = 1 + next(state) % maxH;
  if (next(state) % 4 == 0) width = maxW;
  if (next(state) % 4 == 0) height = maxH;
  op->rect.left = next(state) % (op->dst.width - width + 1);
  op->rect.top = next(state) % (op->dst.height - height + 1);
  op->rect.right = op->rect.left + width;
  op->rect.bottom = op->rect.top + height;
  if (op->kind == XENOS_2D_COPY) {
    op->srcX = next(state) % (op->src.width - width + 1);
    op->srcY = next(state) % (op->src.height - height + 1);
  }
}

int xenos_2d_cpu(const Xenos2DOp *op, uint32_t *dst, const uint32_t *src) {
  uint32_t width = op->rect.right - op->rect.left, height = op->rect.bottom - op->rect.top;
  uint32_t *source = malloc(width * height * 4);
  if (source == NULL) return 0;
  if (op->kind == XENOS_2D_COPY && op->scaled) {         /* C2: GL's sample from src's width x height texels */
    uint32_t *texels = malloc((size_t)op->src.width * op->src.height * 4);
    if (texels == NULL) { free(source); return 0; }
    for (uint32_t y = 0; y < op->src.height; y++)
      for (uint32_t x = 0; x < op->src.width; x++)
        texels[y * op->src.width + x] = op->src.format == XENOS_2D_TILED ? src[xenos_2d_word(&op->src, x, y)] : xenos_2d_linear_pixel(&op->src, src, x, y);
    for (uint32_t y = 0; y < height; y++)
      for (uint32_t x = 0; x < width; x++) source[y * width + x] = xenos_2d_sample(op, texels, op->src.width, op->rect.left + x, op->rect.top + y);
    free(texels);
  } else
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++)
      source[y * width + x] = op->kind != XENOS_2D_COPY ? 0 : op->src.format == XENOS_2D_TILED
                                  ? src[xenos_2d_word(&op->src, op->srcX + x, op->srcY + y)]
                                  : xenos_2d_linear_pixel(&op->src, src, op->srcX + x, op->srcY + y);
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++) {
      uint32_t *word = &dst[xenos_2d_word(&op->dst, op->rect.left + x, op->rect.top + y)];
      *word = xenos_2d_reference(op, source[y * width + x], *word);
    }
  free(source);
  return 1;
}
