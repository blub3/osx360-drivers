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

/* pointer (b06-4's fix, 2026-12-04; WindowServer builds only, NULL elsewhere): called with hold 1 and the area before the
   screen is read or written there, and with hold 0 (area NULL) right after; it keeps IOFramebuffer's software pointer out of
   that area meanwhile (xenos_pointer_take_out with the shared cursor lock held). Returns 1 if the lock is held (then the call
   with hold 0 must follow), 0 if not (busy or no pointer memory: the screen is used anyway, as before). */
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

/* b06-4's fix: IOFramebuffer's software pointer taken out of the screen before the GLD reads or writes area. The classic
   software cursor (Apple's IOFramebuffer in 10.4, read for its behaviour) draws the pointer into the screen and keeps the
   pixels it covered; it puts them back when the pointer moves. So a write under the drawn pointer is undone at the next move
   (a square of old pixels: pointer-under on the Xbox, 10 of 10), and a read under it takes the pointer's image along. Here,
   if the pointer is drawn (show 0, not a hardware cursor) and its saved rectangle (minx, maxx, miny, maxy: right and bottom
   exclusive) touches area, the saved pixels (save: rows of the saved rectangle's width) go back into the screen, and the
   pointer is marked hidden until it next moves (*show 1, *obscured 1): IOFramebuffer then draws it again at the move, saving
   the new pixels under it. Returns 1 taken out, 0 nothing to do, -1 not plausible (nothing written). The caller holds the
   shared cursor lock. */
typedef struct { int32_t minx, maxx, miny, maxy; } XenosBounds;
int xenos_pointer_take_out(int32_t *show, int32_t *obscured, int hardware, XenosBounds saveRect, const volatile uint32_t *save,
                           const XenosRect *area, const XenosScreen *screen);
#endif
