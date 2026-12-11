#ifndef XenosPointerHold_h
#define XenosPointerHold_h
/*
 * XenosPointerHold.h
 * Build b07 (2026-12-04): b06-4's pointer fault. The GLD writes pictures into Tiger's framebuffer with plain stores; where
 * IOFramebuffer's software pointer is drawn, its saved pixels (the desktop under it) go stale, and its next move puts them
 * back: a 16 x 16 square of old pixels (pointer-under, 2026-12-04). The shared cursor memory is read-only for the GLD
 * (IOFramebuffer maps it so for every client but WindowServer's own server connection), so XenosGPU does it for the GLD:
 * the pointer is held out of the area while the GLD writes there, and drawn again after.
 *
 * The rules of the classic software cursor of 10.4 (Apple's IOGraphics-179.2, APSL, read for behaviour only; nothing
 * copied): cursorShow counts the reasons the pointer is hidden, 0 means drawn; drawing saves the pixels under saveRect
 * (rows of the rectangle's width, in IOFramebuffer's cursorSave) and blends the image on top; hiding from 0 writes the saved
 * pixels back. A move removes the pointer if drawn (show + 1), clears an obscured pointer (cursorObscured: show - 1), and
 * draws it again when show comes back to 0. The shared lock (cursorSema) guards all of it; IOFramebuffer only tries it.
 *
 * Take (under the lock): one more reason to hide (show + 1), and if the pointer was drawn, its saved pixels back into the
 * framebuffer. Moves while it is held keep it hidden (a move's + 1 and - 1 cancel), so nothing of it lands in the area.
 * Give (under the lock): the reason given back. If it was the only one, the pointer is left as IOFramebuffer leaves an
 * obscured one (show 1, obscured 1: drawn again at its next move), and the caller then asks IOFramebuffer to move it where
 * it is, which draws it at once over the new pixels. If that move does not happen (IOFramebuffer found the lock busy), the
 * state is still IOFramebuffer's own and the pointer comes back at the next real move.
 * Only taken when the pointer is near the area (kXphMargin): a pointer far away is not touched (no flicker); one that moves
 * more than the margin into the area during the write is counted (raced) and not repaired.
 *
 * Pure C99 (and C++), no allocation, no system call, no 64-bit division. Tested on the host by test-pointer-guard.
 */
#include <stdint.h>

enum { kXphMargin = 64, kXphMaxSide = 64 };

typedef struct { int32_t minx, maxx, miny, maxy; } XphBounds;   /* as IOGBounds: max exclusive */
typedef struct { int32_t x, y, w, h; } XphArea;

static inline int xph_touch(XphBounds b, XphArea a, int32_t margin) {
  return b.minx < b.maxx && b.miny < b.maxy && a.w > 0 && a.h > 0 && b.minx < a.x + a.w + margin && a.x - margin < b.maxx &&
         b.miny < a.y + a.h + margin && a.y - margin < b.maxy;
}

/* The rectangle the pointer covers when drawn at its place (cursorLoc less the hot spot, the image's size). */
static inline XphBounds xph_pointer_bounds(int32_t locX, int32_t locY, int32_t hotX, int32_t hotY, int32_t w, int32_t h) {
  XphBounds b;
  b.minx = locX - hotX; b.miny = locY - hotY;
  b.maxx = b.minx + w; b.maxy = b.miny + h;
  return b;
}

/* Is the pointer near the area: where it is drawn (saveRect, when show is 0) or where it would be drawn. */
static inline int xph_near(int32_t show, XphBounds save, XphBounds at, XphArea area) {
  return (show == 0 && xph_touch(save, area, kXphMargin)) || xph_touch(at, area, kXphMargin);
}

/* Take, under the lock. show: a copy of cursorShow (a byte in Tiger's StdFBShmem_t; the caller writes it back). pixels: the
   framebuffer (rowWords words a row, width x height); saved: IOFramebuffer's saved pixels.
   1: taken (show + 1; the saved pixels written back if it was drawn). -1: not as expected, nothing changed. */
static inline int xph_take(int32_t *show, XphBounds save, const volatile uint32_t *saved, volatile uint32_t *pixels,
                           uint32_t rowWords, uint32_t width, uint32_t height) {
  const int32_t s = *show;
  if (s < 0 || s > 200) return -1;
  if (s == 0) {
    const int32_t w = save.maxx - save.minx, h = save.maxy - save.miny;
    int32_t x, y;
    if (w == 0 || h == 0) {           /* nothing of it on the screen (IOFramebuffer's own removal then copies nothing) */
      *show = s + 1;
      return 1;
    }
    if (saved == 0 || pixels == 0 || w < 0 || h < 0 || w > kXphMaxSide || h > kXphMaxSide || save.minx < 0 || save.miny < 0 ||
        save.maxx > (int32_t)width || save.maxy > (int32_t)height)
      return -1;
    for (y = 0; y < h; y++)
      for (x = 0; x < w; x++) pixels[(uint32_t)(save.miny + y) * rowWords + (uint32_t)(save.minx + x)] = saved[y * w + x];
  }
  *show = s + 1;
  return 1;
}

/* Give, under the lock, after a take (show and obscured: copies, written back by the caller). 1: the only reason given back, left obscured (show 1, obscured 1): the caller asks
   IOFramebuffer to move the pointer where it is, which draws it. 0: others still hide it (show - 1). -1: not as a take leaves
   it (show below 1, or 1 and obscured): left alone. */
static inline int xph_give(int32_t *show, int32_t *obscured) {
  const int32_t s = *show;
  if (s < 1 || s > 201) return -1;
  if (s > 1) { *show = s - 1; return 0; }
  if (*obscured) return -1;
  *obscured = 1;
  return 1;
}

#endif
