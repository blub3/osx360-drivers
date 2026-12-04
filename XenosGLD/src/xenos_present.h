/*
 * xenos_present.h
 * XenosGLD: the answer of XenosAccel's query client, and the copy of a picture's rectangles to the screen (GPU plan step
 * 4.3, g2b). Pure C99. The screen is memory of the GPU that is not cached: the copy uses 32-bit loads and stores and nothing
 * else (memcpy and bzero use dcbz, which traps there).
 */
#ifndef xenos_present_h
#define xenos_present_h
#include <stdint.h>

enum { XP_MAX_RECTS = 508 };
typedef struct XenosRectTag { int32_t x, y, w, h; } XenosRect;
typedef struct {
  uint32_t sequence, options;
  XenosRect bounds;                    /* in screen coordinates */
  uint32_t count;
  XenosRect rect[XP_MAX_RECTS];        /* in screen coordinates (as the caller of the shape sent them) */
} XenosShape;

/* Reads the answer (include/XenosSurfaceQuery.h). 1 if it is whole and consistent, else 0 and *shape is untouched. */
int xenos_shape_read(const uint8_t *answer, uint32_t bytes, XenosShape *shape);

/* pointer (b06-4's fault, 2026-12-04; WindowServer builds only, NULL elsewhere): called with hold 1 and the area before the
   screen is read or written there, and with hold 0 (area NULL) right after. It asks XenosGPU (b07, XenosPointerHold.h) to keep
   IOFramebuffer's software pointer out of that area meanwhile and to draw it again after. Returns 1 if held (then the call
   with hold 0 must follow), 0 if not (refused, or a kernel without it: the screen is used anyway, as before). */
typedef struct {
  volatile uint32_t *base;
  uint32_t rowBytes, width, height;
  int (*pointer)(const struct XenosRectTag *area, int hold);
} XenosScreen;

/* Copies the shape's rectangles, clipped to the bounds and to the screen. picture is bounds.w x bounds.h pixels (its
   first pixel is the top left of the bounds), rows of pictureRow pixels. Returns the pixels copied; nothing else is
   written. 0 if bounds or screen are not plausible. */
uint32_t xenos_present(const XenosShape *shape, const uint32_t *picture, uint32_t pictureRow, const XenosScreen *screen);

/* B-03 (roadmap): the shape's rectangles clipped to its bounds and to a width x height screen, the empty ones left out, into
   out (XP_MAX_RECTS). The count, or -1 if the bounds are not plausible (as xenos_present). *overlap is 1 if two of them
   overlap: a layer that blends must then not be drawn rectangle by rectangle (it would be blended twice there). */
int xenos_shape_clips(const XenosShape *shape, uint32_t width, uint32_t height, XenosRect *out, int *overlap);

#endif
