/*
 * xenos_gld_hybrid.h
 * XenosGLD: what the hybrid GLD (GPU plan step 4.2) answers differently from Apple's software renderer.
 * Only for CoreGraphics' compositor request; pure functions, tested on their own.
 */

#ifndef xenos_gld_hybrid_h
#define xenos_gld_hybrid_h

#include "xenos_gld.h"

enum {
  kXenosHybridVideoMemory = 32 << 20,    /* bytes: CGL passes the field through as it is; CoreGraphics compares it
                                            with the plain number 16, its transitions with bytes */
  kXenosHybridNodes = 16                 /* formats looked at */
};

/* Drawable types (gldAttachDrawable), and the stock renderer's answer to the display. In WindowServer it must never
   get a surface: it would ask WindowServer, from inside WindowServer, for the surface's bounds (plan step 4.4). */
enum { kXenosDrawableDisplay = 0x36, kXenosDrawableSurface = 0x50, kXenosDrawableRefused = 0x2715 };

/* What the stock renderer is asked instead: an off-screen format with 32 bit colour, 8 bit alpha and no auxiliary
   buffers (7 0: CoreGraphics wants 0 at +0x22, the stock renderer puts 4 there if nothing asks). Attribute
   4 is what its chooser insists on; CoreGraphics' list lacks it. */
extern const uint32_t xenos_hybrid_stock_list[9];
/* The same with depth 0 and stencil 0 (12 0, 13 0, as CoreGraphics asks), for GLRendererFloat, which gives both without
   them (step 4.3, g3-0). */
extern const uint32_t xenos_hybrid_float_list[13];

/* 1 if the attributes are exactly CoreGraphics' request: 80, 20 8, 21 8, 22 8, 12 0, 13 0, 0. */
int xenos_hybrid_is_compositor_list(const uint32_t *attributes);

/* 1 if CoreGraphics accepts the format (docs/gpu-tiger-gl-stack.md). */
int xenos_hybrid_format_fits(const XenosGLDPixelFormat *format, uint32_t displayMask);

/* Gives formats without a display mask the mask, and returns how many fit; *nodes is how many there are. */
unsigned xenos_hybrid_prepare(XenosGLDPixelFormat *list, uint32_t displayMask, uint32_t *nodes);

#endif
