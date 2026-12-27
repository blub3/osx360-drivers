/*
 * xenos_app_policy.h
 * XenosGLD, roadmap G-07 (fallback policy), first form (2026-12-12, work-ahead: host only, nothing on the console). Per
 * application context: which frames the GPU path draws and which Apple's renderer draws, and what happens when a GPU frame
 * meets a call the GPU path cannot do (docs/gpu-app-frames.md).
 *
 * The unit is the frame, as in G-03 (xenos_raster.h): from its first clear to finish, flush or swap. The policy:
 *   - A context starts on Apple's renderer. While a frame is drawn there, G-03's recorder follows it in shadow (no drawing,
 *     only the reasons), so the policy knows whether the GPU path could have taken it.
 *   - After `enter` frames in a row that the shadow could have taken, and no back-off left, the next frame is the GPU's: its
 *     calls go to the recorder only, and at its end it is built, submitted, and its colour read back into the drawable.
 *   - A GPU frame that meets a call the GPU path cannot do is moved: what the recorder holds is built and submitted, the
 *     colour (and the depth, if the frame used it so far) is read back into Apple's buffers, and Apple's renderer draws this
 *     call and the rest of the frame. The context goes back to Apple's renderer with a back-off that doubles with each move
 *     (up to `backoffCap` frames) and returns to `enter` after `forgive` GPU frames without a move.
 * So every call is drawn once, by one of the two, in the order the application gave; within a frame the GPU's part comes
 * first. A frame that alternates between takeable and not never reaches the GPU (no move at all).
 *
 * What the caller must provide for a move (not here): the readback of colour (xenos_tile_read) and, where `depth` is set,
 * of depth into Apple's depth buffer, whose form is not measured yet (docs/gpu-app-frames.md, unknown U2).
 * Pure C99; nothing here touches the GPU or GL.
 */
#ifndef xenos_app_policy_h
#define xenos_app_policy_h
#include <stdint.h>

typedef enum { XA_STOCK = 0, XA_GPU = 1 } XenosAppMode;

typedef enum {
  XA_DRAW_STOCK = 0,   /* Apple's renderer draws the call (the recorder follows in shadow while the frame is Apple's) */
  XA_DRAW_GPU = 1,     /* the recorder takes the call; Apple's renderer does not see it */
  XA_MOVE = 2          /* move first (build, submit, read back; depth too if XenosAppPolicy.moveDepth), then Apple draws it */
} XenosAppAction;

typedef enum { XA_END_STOCK = 0, XA_END_SUBMIT = 1 } XenosAppEnd;

typedef struct {
  uint32_t enter, backoffCap, forgive;   /* settings: frames in a row before the GPU; the largest back-off; the reset */
  XenosAppMode mode;                     /* the next frame's (between frames) or this frame's (inside one) */
  int inFrame, moved, shadowRefused, depthUsed, moveDepth;
  uint32_t clean, backoff, holdoff, gpuStreak;
  uint32_t frames, gpuFrames, stockFrames, moves, depthMoves, entries;   /* counts for the log */
} XenosAppPolicy;

void xenos_app_init(XenosAppPolicy *p, uint32_t enter, uint32_t backoffCap, uint32_t forgive);
/* A frame begins (its first clear). Returns the frame's mode. */
XenosAppMode xenos_app_begin(XenosAppPolicy *p);
/* One drawing call of the frame. refused: the recorder's reason was not 0 (it cannot take this call, or did not for an
 * earlier one of this frame); depth: the call tests or writes depth. */
XenosAppAction xenos_app_call(XenosAppPolicy *p, int refused, int depth);
/* The frame ends (finish, flush or swap). XA_END_SUBMIT: build, submit and read back the colour. */
XenosAppEnd xenos_app_end(XenosAppPolicy *p);
#endif
