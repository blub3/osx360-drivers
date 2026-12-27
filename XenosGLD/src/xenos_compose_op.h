/*
 * xenos_compose_op.h
 * XenosGLD: a compositor layer as libxenos' 2D operation (needs libxenos on the include path, xenos_compose.h does not).
 */
#ifndef xenos_compose_op_h
#define xenos_compose_op_h
#include "xenos_compose.h"
#include "xenos_2d.h"

/* The 2D operation for the layer, in the layer's own window positions (rect), without dst and src; C2's mapping for a
   stretched copy included. */
void xenos_compose_op(const XenosComposeLayer *layer, Xenos2DOp *op);
/* r15: op (from xenos_compose_op or _op_clipped) moved to draw from the layer's whole texture staged at (0, 0) */
void xenos_compose_op_whole(const XenosComposeLayer *layer, Xenos2DOp *op);
/* B-03 (roadmap): the operation of a layer whose picture's top left is at (originX, originY) on the screen, clipped to the
   screen rectangle [left, right) x [top, bottom) (not negative). The source follows the clipped rectangle (an unscaled copy's
   srcX, srcY; a stretched copy's s0, t0), so every pixel inside gets what the unclipped operation gives it. 0 if nothing is
   inside. */
int xenos_compose_op_clipped(const XenosComposeLayer *layer, int32_t originX, int32_t originY, int32_t left, int32_t top,
                             int32_t right, int32_t bottom, Xenos2DOp *op);
#endif
