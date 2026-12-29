/* xenos_raster_queue (r48, the lead's decisions 63 (3b) and 64, 2026-12-15): the raster's drawing calls on a thread of their own.
 *
 * Stage 1 of docs/gpu-raster-thread-plan.md: the game's thread copies a drawing call's inputs (the state, the texture unit with
 * its containers, and of each vertex the 64 bytes the raster reads) into a queue and goes on; one player thread runs the
 * unchanged xenos_raster_draw on the copies, in order. Everything else that touches a frame (begin, clear, end, build, a move)
 * stays on the caller's thread after xenos_raster_queue_drain. The caller learns a drawing's answer only after a drain: a
 * refusal found there is a late refusal (decision 64: such a frame is skipped, counted and logged, never drawn wrong).
 *
 * One producer (the caller, under its own lock) and one player. r48c: the queue is a ring of fixed size (a power of two): a
 * call waits for room while it is full; a call larger than half of it answers 0 (the caller drains and draws in line).
 */
#ifndef XENOS_RASTER_QUEUE_H
#define XENOS_RASTER_QUEUE_H

#include "xenos_raster.h"

typedef struct {
  uint32_t calls;        /* drawings and clears played by the thread */
  uint32_t refused;      /* of them answered other than XR_OK */
  uint32_t drains;       /* xenos_raster_queue_drain calls that had to wait */
  uint32_t full;         /* calls that did not fit (the caller drained) */
  uint32_t waitUs;       /* the caller's time waiting in drains */
  uint32_t busyUs;       /* the player's time playing */
  uint32_t bytes;        /* the most bytes queued at once */
  uint32_t callbacks;    /* r48c: calls of xenos_raster_queue_call played */
  uint32_t same;         /* r51a: drawings queued without their state (xenos_raster_queue_same) */
  uint32_t written;      /* r51a: bytes queued in all (wraps at 4 GiB) */
} XenosRasterQueueCounts;

/* r51a (2026-12-28; conf `queue same`, default off): a drawing whose state, raster settings and texture unit (ids, biases,
   colours and the containers' 0x200 bytes each) equal the last drawing queued in full on the same queue is queued without
   them; the player draws it with its own copy of that drawing's. On the live map 7,196 of 7,429 drawings (frame 50 of
   demo-1227-1954) have the previous drawing's state and textures. Answers and frames are the same; only the ring's bytes
   change (no container copy, no state copy). */
extern int xenos_raster_queue_same;

/* r48c: a function the player runs in the queue's order (a frame's begin, its end and build) */
typedef void (*XenosRasterQueueFunction)(void *arg, uint32_t a, uint32_t b);

/* The arena's size and the player thread, once; 0 when it runs. */
int xenos_raster_queue_start(uint32_t arenaBytes);
/* Copies the call and queues it: 1 queued, 0 no room (or not started). answer: where the player puts the call's answer (it
   is written before the drain that waits for it returns), or NULL. */
int xenos_raster_queue_draw(XenosRaster *r, uint32_t slot, const uint8_t *const *vertices, uint32_t count,
                            const XenosGLDState *s, const XenosGLDRaster *rs, const XenosRasterUnit *unit,
                            XenosRasterReason *answer);
/* r48b: a clear inside a frame, queued the same way (xenos_raster_clear on the player); 1 queued, 0 no room. */
int xenos_raster_queue_clear(XenosRaster *r, uint32_t mask, const XenosGLDState *s, const XenosGLDRaster *rs,
                             XenosRasterReason *answer);
/* r48c: queues fn(arg, a, b) for the player; end: it ends a frame (xenos_raster_queue_ahead counts it). 1 queued. */
int xenos_raster_queue_call(XenosRasterQueueFunction fn, void *arg, uint32_t a, uint32_t b, int end);
/* r48c: waits until at most `ends` queued frame ends are not yet played. */
void xenos_raster_queue_ahead(uint32_t ends);
/* 1 if calls are queued that the player has not finished. */
int xenos_raster_queue_pending(void);
/* Waits until the player has played every queued call; empties the arena. */
void xenos_raster_queue_drain(void);
int xenos_raster_queue_on_player(void);
void xenos_raster_queue_select(int which);  /* r48f: the current queue (0, 1) of the drawing thread; each its own player */     /* r48d: called on the queue's own thread */
/* The counts since the last take, then zero (the player's counts are read while it may run: statistics only). */
void xenos_raster_queue_take(XenosRasterQueueCounts *out);

#endif
