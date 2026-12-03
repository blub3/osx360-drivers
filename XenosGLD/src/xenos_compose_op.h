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
#endif
