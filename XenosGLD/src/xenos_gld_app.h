/*
 * xenos_gld_app.h
 * XenosGLD, roadmap G-07 with G-03: the app variant's glue (2026-12-12, work-ahead, host and G5 only; docs/gpu-app-frames.md).
 * Applications' contexts on Apple's GLDriver: the dispatch slots are taken by the app form of the slot stubs
 * (gld_slot_stubs.sh ... app, xenos_gld_slots_take), and each call comes here first with its arguments:
 *   - the clear slot (+0x04) begins a frame: xenos_raster_begin, xenos_app_begin, then the clear as a call;
 *   - the drawing slots G-03 knows (+0x28 polygon to +0x3c quad strip; +0x48 polygons by pointers) go to xenos_raster_draw;
 *   - every other slot that draws or reads the picture (accum, read, draw and copy pixels, bitmap, points, lines, the vertex
 *     buffer, the primitive buffer, texture copies) is a call the GPU path cannot do;
 *   - finish, flush and swap (+0x58 to +0x60) end the frame: a GPU frame is handed to the submit hook.
 * What a call becomes is xenos_app_policy's: Apple's function (the stub jumps to it), the GPU (the stub returns at once), or a
 * move (the move hook first, then Apple's function). Unit 0's texture is not handed to G-03 yet, so a textured drawing is
 * refused (XT_TARGET); with depth off (the first console form) a drawing with the depth test on counts as refused too.
 * Off by default: only the variant built with it takes slots, and only for the programs its configuration names.
 */
#ifndef xenos_gld_app_h
#define xenos_gld_app_h
#include "xenos_gld.h"
#include "xenos_raster.h"
#include "xenos_app_policy.h"

enum { XGA_CONTEXTS = 8 };
extern uint32_t xenos_gld_app_record_frame;   /* r46s: the frame whose raster calls are written out (0: none) */
extern int xenos_gld_app_raster_thread;          /* r48: conf `raster thread` (xenos_raster_queue) */
extern uint32_t xenos_gld_app_census_frame;   /* r29: the frame whose calls are counted by class (0: none) */
enum { XGA_SLOT_FINISH = 22, XGA_SLOT_FLUSH = 23, XGA_SLOT_SWAP = 24, XGA_SLOT_NOTHING = 25 };

typedef struct {
  /* GLEngine's memory at an address (in the GLD: the address itself; NULL if it cannot be read) */
  const uint8_t *(*memory)(uint32_t address, uint32_t bytes);
  /* the context's drawable size (from gldAttachDrawable); 0 if none */
  int (*drawable)(uint32_t context, uint32_t *width, uint32_t *height);
  /* r36: the drawable's present picture (address, row bytes; rows as rowsTop); 0 if none. Used only with background. */
  int (*picture)(uint32_t context, uint32_t *address, uint32_t *rowBytes);
  int background, rowsTop;
  /* r49 (conf `begin draw`, the play start of 2026-12-15: Quake 3's menu draws before its first clear): with background, a frame
     also begins at the first drawing after a frame's end (the drawable's picture first), not only at a clear */
  int beginDraw;
  /* r40 ("times on"): a clock in microseconds; with times, an "app times" line at each frame's end (NULL: none) */
  uint32_t (*microseconds)(void);
  int times;
  /* a whole GPU frame at its end: build, submit, wait, read the colour back into Apple's drawable. 0: done */
  int (*submit)(uint32_t context, XenosRaster *frame);
  /* a move: the same for what the frame holds so far (frame->reason is XR_OK during the call), the depth too if depth */
  int (*move)(uint32_t context, XenosRaster *frame, int depth);
  void (*line)(char kind, const char *name, const uint32_t *words, unsigned count);
  uint32_t enter, backoffCap, forgive;
  int allowDepth;
  int textures;                      /* A1b: hand unit 0's texture to the recorder (else textured frames stay Apple's) */
  /* r20, "depth shadow" (with allowDepth): in a GPU frame each drawing that writes depth, and each clear of the depth, also
     goes to Apple's renderer, the drawing with GLEngine's colour mask zeroed for the call (restored before GLEngine sees it
     again), the clear with the depth bit alone. Apple's depth stays its own (U2, queue 88: float32 rows from the top), so a
     move in a depth frame needs only the colour. If the mask is not honoured, Apple also draws colour: the GPU's picture
     replaces it at the frame's end or the move, so the pictures are the same; only the cost differs. */
  int depthShadow;
  /* r46 (G-2), "depth gpu" (with allowDepth, without depthShadow): depth frames on the GPU and Apple's renderer not drawing their
     depth at all. A move in such a frame cannot give Apple the depth of what the GPU drew: Apple's depth is cleared to the
     frame's clear value (as depth off's redo), so drawings after the move are not hidden by the moved part. Each such move
     writes "app depth move" (a row counts them: 0 means every frame's picture is GL's). A stencil test is refused (Apple's
     stencil would not follow). */
  int depthGpu;
  /* r20b: a sum over Apple's colour buffer; the first 4 shadow calls of a context log whether it changed ("app shadow") */
  uint32_t (*pictureSum)(uint32_t context);
  /* r46 (conf `capture N`): called at each frame's end (finish, flush or swap) with the frame's number (as "app apple frame"
     gives it), after a GPU frame's picture is in the drawable and before Apple's finish, flush or swap runs; NULL: none */
  void (*capture)(uint32_t context, uint32_t frame);
  /* r46 (conf `background last`): called when a drawing outside a frame (before its clear) goes to Apple's renderer, which
     draws it into the drawable; NULL: none */
  void (*appleDrew)(uint32_t context);
  void (*frameEnd)(uint32_t context);   /* r48c (`raster pipeline`): a frame's end on the drawing thread (the window hide) */
  /* r53g (decision 109 (c)): a frame's end on the drawing thread that was not submitted (Apple's renderer drew it), before
     the capture; NULL: none */
  void (*appleEnd)(uint32_t context);
} XgaHooks;

void xenos_gld_app_setup(const XgaHooks *hooks);
/* Called by the app stubs: the stock function to jump to, or 0 (the call is the GPU's: return to GLEngine). */
uint32_t xenos_gld_app_enter(uint32_t index, const uint32_t *args);
/* gldDestroyContext: the context's frame and policy go (after xenos_gld_slots_forget). A line with its counts. */
void xenos_gld_app_forget(uint32_t context);
/* r48d: under `raster pipeline`, before any of the GLD's own entries (textures, drawables, contexts): the queue's thread
   finished, so the build of the frame before never reads what the entry changes (row 192: a texture deleted during it) */
void xenos_gld_app_quiet(void);
/* For the tests: the context's policy (NULL if none). */
const XenosAppPolicy *xenos_gld_app_policy(uint32_t context);
/* Hook failures (submit or move not done): the context stays on Apple's renderer from then on. */
uint32_t xenos_gld_app_failures(void);
#endif
