/*
 * xenos_app_flight.h (r56b, 2026-12-29, conf `inflight 2`): the bookkeeping of two frames in flight on the whole screen, pure C
 * (the GPU path calls it under its locks; test/test-app-flight.c drives it in changed orders against a model of the GPU).
 *
 * The drawing thread hands a frame's last part to the presenter, which waits for its fence, copies its picture onto the
 * screen and presents (Present blocks until the flip). Without inflight 2 the next frame waits until the presenter is idle
 * (no frame handed and not done). With it, a frame on the whole screen waits only until at most one frame handed is not
 * done, so the frame two back is copied and its fence passed, and it uses the command and vertex set the last frame handed
 * did not use. The CPU writes, one by one, and what guards each (docs/gpu-inflight-design.md):
 *   command and vertex memory: two sets, in turn; a set's last frame is two back, its fence passed (the presenter waited it);
 *   the picture the frame draws into: the frame two back's, whose copy the presenter submitted before this frame's draws
 *     (the GPU runs the ring in order: one FIFO for every client under the kernel's command gate);
 *   the background (the last picture): read by this frame's draws after the last frame's draws, in the same order;
 *   the texture area: new copies above every kept copy; a frame that writes from the bottom again (copies dropped, not
 *     placed, no cache) or at the top (a texture never kept) waits until idle first (the caller's drain);
 *   memory that grows (the pictures, the texture area: freed and allocated again): idle first (the caller's drain);
 *   the presenter's own command buffer and back buffer: only the presenter uses them; a frame shown by the drawing thread
 *     itself (not handed over) waits until idle first;
 *   CPU-only memory (the frame's texture table, the queue's ring and its saved words, the texture memo): the GPU reads none
 *     of it, so frames in flight do not change who may write it.
 */
#ifndef XENOS_APP_FLIGHT_H
#define XENOS_APP_FLIGHT_H
#include <stdint.h>

typedef struct {
  uint32_t sequence, picture;        /* the last part's fence; the picture's GPU address */
  uint32_t width, height;
  int set;                           /* the command and vertex set it used */
} XafSlot;

typedef struct {
  int busy;                          /* frames handed and not yet done: 0 to 2 (at most 1 without inflight 2) */
  uint32_t take, put;                /* the presenter's next slot; the drawing thread's next slot */
  XafSlot slot[2];
  int lastSet;                       /* the set of the last frame handed over; -1: nothing may be in flight from the last frame */
} XenosAppFlight;

void xaf_init(XenosAppFlight *f);
/* A frame's start. wanted: inflight 2 and the frame on the whole screen with the presenter (and the second set there).
   Answers 1 if the frame is drawn in flight. *set: its command and vertex set (0 if not in flight); *limit: the caller waits
   until busy <= *limit (1 in flight, 0 otherwise) before it writes anything the GPU reads. */
int xaf_begin(const XenosAppFlight *f, int wanted, int *set, int *limit);
/* The frame handed over (the caller waits until busy <= 1 first: always so after xaf_begin's wait). */
void xaf_hand(XenosAppFlight *f, uint32_t sequence, uint32_t picture, uint32_t width, uint32_t height, int set);
/* The frame ended without a handover (shown or copied by the drawing thread, refused, failed): the next frame waits until idle. */
void xaf_not_handed(XenosAppFlight *f);
/* The presenter: the oldest frame handed (busy > 0), then its end. */
XafSlot xaf_oldest(const XenosAppFlight *f);
void xaf_done(XenosAppFlight *f);
#endif
