/*
 * xenos_app_engine.h (r34, 2026-12-14): which GLEngine context a window drawable's buffer is read from.
 *
 * r23 to r33 took it from CGLGetCurrentContext only. Quake 3 (1.32c) never makes its context current: it calls GL through
 * the CGL macros and ends a frame with CGLFlushDrawable (its GPL source, code/macosx), so queue 129 and 130 refused its
 * window (reason 3: the current context's GL state is not the game's). r34 adds a second candidate: the address GLEngine
 * gives the renderer's gldCreateContext to store the new renderer context in (its first argument). In Tiger's CGL the
 * renderer context is the first field of the CGL context object (CGLContext.h: rend, then the dispatch), so that address
 * is most likely the CGL context itself, which the window check reads as GLEngine's context. Not measured yet: queue row E1
 * compares the two on a program that makes its context current.
 *
 * r35: queue 136 (Chess) showed the guess wrong: gldCreateContext's address was 0x4ee5cc, the current context 0x1834c00,
 * the renderer context 0x1836200: the generic renderer's context lies inside GLEngine's at +0x1600. The second candidate
 * (XE_CREATED here) is now that address minus 0x1600 (xenos_gld_app_gpu.c, embeddedEngine).
 *
 * Either candidate counts only if it holds the same GL state as the renderer context at kEngineState (as before); the
 * current context is tried first, so programs that worked before take the same path.
 */
#ifndef xenos_app_engine_h
#define xenos_app_engine_h
#include <stdint.h>

typedef enum { XE_NONE = 0, XE_CURRENT = 1, XE_CREATED = 2 } XenosEngineFrom;

/* read: one aligned word of this process's memory, 0 if it cannot be read. Returns the engine (0: none) and where it came
   from; *why as refreshWindow's reasons: 2 no candidate at all, 3 a candidate but no state agrees. */
static inline uint32_t xenos_app_pick_engine(uint32_t current, uint32_t created, uint32_t state, uint32_t stateAt,
                                             int (*read)(uint32_t address, uint32_t *value), XenosEngineFrom *from,
                                             uint32_t *why) {
  uint32_t value = 0;
  *from = XE_NONE;
  if (!current && !created) { *why = 2; return 0; }
  if (current && read(current + stateAt, &value) && value == state) { *from = XE_CURRENT; *why = 0; return current; }
  value = 0;
  if (created && read(created + stateAt, &value) && value == state) { *from = XE_CREATED; *why = 0; return created; }
  *why = 3;
  return 0;
}

#endif
