/*
 * xenos_display.h
 * XenosGLD: one update of the screen through a surface drawable (GPU plan step 4.3, g2c): what is taken, which picture is
 * shown, and what happens when something is missing. No GL and no IOKit here: the query, the GPU and the screen are hooks
 * (xenos_gld_display.c has Tiger's, test-display.c has stand-ins). Portable C99.
 *
 * An update: attach (asks the query client for the shape, gives a picture in ordinary memory), drawings (collected as in
 * xenos_compose.h while the software renderer draws into that picture), flush (asks the query again; the GPU draws the same
 * from the picture as it was; the software's or the GPU's picture goes to the screen). Nothing is ever shown of an update
 * whose shape is gone or has changed by then.
 */
#ifndef xenos_display_h
#define xenos_display_h
#include "xenos_compose.h"
#include "xenos_present.h"

/* XD_DIRECT (roadmap B-03): the CPU picture goes to the screen as in check mode (Tiger's framebuffer stays right), and the
   GPU draws the same update into the shown screen surface (hooks.direct), with no readback and nothing compared. */
typedef enum { XD_REFUSE = 0, XD_CHECK = 1, XD_SHOW = 2, XD_DIRECT = 3 } XenosDisplayMode;
#define XD_UNLIMITED_UPDATES 2147483647u    /* reserved in show mode */

/* Why an attach was refused. Every reason has a name. */
typedef enum {
  XD_TAKEN = 0, XD_MODE, XD_LIMIT, XD_PIXELS, XD_QUERY, XD_SCREEN, XD_OFFSCREEN, XD_LATCHED, XD_MEMORY, XD_STOCK, XD_GAVE_UP, XD_SLOW, XD_SLOW_REGION, XD_ATTACH_REASONS
} XenosAttachReason;
/* What was shown at the flush and why. */
typedef enum {
  XD_SHOWN_NOTHING = 0, XD_SHOWN_SOFTWARE, XD_SHOWN_GPU
} XenosShown;
typedef enum {
  XD_WHY_OK = 0, XD_WHY_NO_DRAWING, XD_WHY_QUERY, XD_WHY_CHANGED, XD_WHY_COMPOSE, XD_WHY_GPU_REFUSED, XD_WHY_GPU_LOST, XD_WHY_CHECK, XD_WHY_GAVE_UP, XD_WHY_REASONS
} XenosShownWhy;
const char *xenos_attach_name(XenosAttachReason reason);
const char *xenos_why_name(XenosShownWhy why);

enum { XD_GPU_OK = 0, XD_GPU_REFUSED = 1, XD_GPU_LOST = 2 };
enum { XD_LIVE_X = 300, XD_LIVE_Y = 540, XD_LIVE_W = 48, XD_LIVE_H = 40, XD_LIVE_RIGHT_X = 388 };
enum { XD_LIVE_STALE = -1, XD_LIVE_DONE, XD_LIVE_MORE };
/* A layer with its texels taken out (copies), as the GPU gets it. texels is rows of (right - left) words, NULL for a fill. */
/* r15: whole, if not NULL, the whole texture's texels (texture.width x height words), taken when the layer was; one copy
   shared by the update's layers of the same texture whose own texels it holds unchanged (wholeOwn on the first); wholeGen
   counts the copies of one texture in the update (0 first). */
typedef struct { XenosComposeLayer layer; uint32_t *texels; uint32_t *whole; uint32_t wholeGen; int wholeOwn; } XenosDisplayLayer;

typedef struct {
  void *context;
  /* The shape of the surface with this ID now; 1 if there is one, 0 if not (no client, gone, not full). */
  int (*query)(void *context, uint32_t id, XenosShape *shape);
  /* Draws the layers over before (width x height, rows of width) and puts the result into out. XD_GPU_*. */
  int (*gpu)(void *context, const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width,
             uint32_t height, uint32_t *out);
  /* The screen, NULL if it cannot be mapped. */
  const XenosScreen *(*screen)(void *context);
  /* XD_DIRECT only. XD_DIRECT_DRAW: the layers of an update (in the picture, whose top left is at shape->bounds' top left)
     drawn into the screen surface only inside the shape's rectangles, then presented; the first call attaches the surface
     (the kernel seeds it with the desktop). XD_GPU_*. XD_DIRECT_DETACH: give the surface up (the desktop is shown from
     Tiger's framebuffer again; a later draw attaches anew); XD_GPU_OK if it was attached. */
  int (*direct)(void *context, int operation, const XenosDisplayLayer *layers, uint32_t count, const XenosShape *shape);
  /* XD_DIRECT with directLazy (B-03's next form): the screen surface's pixels inside bounds (clipped to the screen; the rest
     of out, bounds.w x bounds.h words, left as it is). XD_GPU_*. */
  int (*surfaceRead)(void *context, const XenosRect *bounds, uint32_t *out);
  /* XD_DIRECT with directLazy: the whole screen surface written into Tiger's framebuffer (B-07's write-back). XD_GPU_*. */
  int (*writeBack)(void *context);
} XenosDisplayHooks;
/* XD_DIRECT_STALE (directLazy): asked once the surface is attached and before an update leaves Tiger's framebuffer behind:
   XD_GPU_OK if XenosGPU agrees to show the surface without the framebuffer (it then stops re-presenting the framebuffer and
   draws the pointer itself); anything else keeps the framebuffer current as before (the CPU picture of every update). */
enum { XD_DIRECT_DRAW = 0, XD_DIRECT_DETACH = 1, XD_DIRECT_STALE = 2 };
/* An answer to XD_DIRECT_STALE only: not now (the pointer is still moving, the GPU busy); asked again after a later update. */
enum { XD_GPU_AGAIN = 3 };

/* The differences of the GPU's picture from the software's, by the allowed limit of the pixel (the owner's rule: 1 for each
   blended layer, 2 for a faded one, 0 for opaque ones, a faded REPLACE 1). */
enum { XD_LIMITS = 9, XD_DIFFERENCES = 8 };
typedef struct {
  uint32_t updates, taken, shown[3], why[XD_WHY_REASONS], attach[XD_ATTACH_REASONS], wrongPixels, wrongUpdates, outside, compared;
  uint32_t cpuDeferred;                    /* drawings the CPU path left to the GPU (lazy CPU path, show mode) */
  uint32_t cpuCatchUps;                    /* updates whose CPU picture was painted afterwards from the GPU's layers */
  uint32_t gpuOnly;                        /* updates shown by the GPU without any CPU picture (nothing compared) */
  uint32_t pictureLayers, picturePixels;   /* B-05: drawings taken as copies of the CPU picture, and their pixels */
  uint32_t wholeTaken, wholeShared, wholeNot;  /* r15: whole textures copied, shared by a later layer, not taken (memory, copies) */
  uint32_t alphaZeroTaken, alphaZeroCpu;    /* decision 16, route 1: alpha-tested copies taken without the test; left to the CPU */
  uint32_t direct, directUploads, directDetaches;   /* XD_DIRECT: drawn by the GPU, CPU pictures uploaded, surface given up */
  uint32_t directGpuOnly, staleRefused, staleLater, surfaceReads, surfaceReadFailures, writeBacks, writeBackFailures;   /* directLazy */
  uint32_t staleEarly;                     /* b10: XD_DIRECT_STALE asked before an update's own work */
  uint32_t checksLost;                     /* b17: stale checks dropped, the framebuffer written back (whole) before them */
  uint32_t differences[XD_LIMITS][XD_DIFFERENCES];
  /* the last comparison's wrong pixels (b04t, for diagnosis: b05-1 (b) had 75 not explained): their box (x0, y0, x1, y1,
     rows from the top), and the first: x, y, GPU's and CPU's pixel, its limit and how many layers cover it */
  int32_t wrongBox[4];
  uint32_t wrongFirst[6];
} XenosDisplayCounts;

typedef struct {
  XenosDisplayHooks hooks;
  /* Keep the software backing unless the selected shape changed. G4f can defer the flip until the second update. */
  int (*liveScanout)(void *context, uint32_t id, const XenosShape *shape, const XenosDisplayLayer *layer);
  int livePair, liveDeferred, liveFinished, liveNext;
  /* Lazy CPU path (GPU alone, show mode; step 4.3, after G4g): while every drawing of the update is a layer the GPU part
     holds, the CPU path need not draw. cpuPaint paints those layers over before (as the GPU would, xenos_cpu_paint) when a
     CPU picture is needed after all: a drawing the GPU part does not understand, a GPU that refuses or is lost, a software
     picture to show. deferCpu is set by the glue; cpuBehind is true while d->picture lacks the layers. */
  int (*cpuPaint)(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                  uint32_t *out);
  int deferCpu, cpuBehind;
  /* B-05 with the lazy CPU path (b07-6b, 2026-12-04): after a drawing the GPU part does not understand, the CPU picture is
     whole, and its rectangle becomes a picture layer. The CPU path then falls behind again (later drawings it understands
     are left to the GPU part); the picture holds before and the first paintedLayers layers, so a later catch-up paints only
     the layers after them. 0: the picture is painted from before. */
  uint32_t paintedLayers;
  /* The slow-CPU limit (h6, B after h8b-2): if one update's CPU work (the CPU path and any catch-up) took longer than
     cpuLimitSeconds, its bounds become a slow region: a later update whose bounds lie inside one is refused (XD_SLOW_REGION),
     so WindowServer draws it. After XD_SLOW_REGIONS of them, nothing more is taken at all (XD_SLOW). 0: off. */
  double cpuLimitSeconds;
  int slowLatched;
  XenosRect slowRegion[8];
  uint32_t slowRegions;
  /* directLazy (2026-12-05, after b09-6): a slow region is not for good. After slowWait[i] updates refused inside it
     (slowLeft[i] counts them down) one is taken and timed again: under the limit, the region is dropped; over it, kept with
     the wait doubled (XD_SLOW_WAIT_FIRST up to XD_SLOW_WAIT_MOST). Once the framebuffer may be stale, an update's CPU work is
     only its picture layers, so the first full CPU picture after an attach is no measure for later ones (b09-6: update 1,
     the whole menu bar, 134 ms; the 152 later menu bar updates were all refused). slowTrying: 1 + the region the update
     being taken tries again, else 0; slowTried and slowTriedAfter: the region and its wait, for the log. */
  uint32_t slowWait[8], slowLeft[8], slowTrying, slowTriedAfter;
  XenosRect slowTried;
  /* Decision 24 (limits word "quick", directLazy only): a new slow region's first wait is 0, so the next update inside it is
     its try; a region slow on a try waits at least XD_SLOW_WAIT_FIRST. One slow update alone refuses nothing (queue 42: the
     Dock's 9 single slow updates of 105 to 118 ms each refused 16, 144 in all; every try after them was under the limit).
     0: the waits as before (XD_SLOW_WAIT_FIRST, then doubled). */
  int slowQuick;
  int slowFirstFree;                       /* r11: the first taken update makes no slow region (direct without lazy, E2) */
  XenosDisplayMode mode;
  uint32_t limitUpdates, limitPixels;      /* 0 updates: nothing is taken */
  uint32_t done;                           /* updates flushed */
  int latched;                             /* the GPU was lost: nothing more is taken */
  int broken;                              /* this update had a drawing nobody here can draw (GPU alone) */
  int givenUp;                             /* then nothing more is taken */
  int fromScreen;                          /* the picture begins as the screen's pixels in the bounds (else black) */
  /* B-03's next form (2026-12-04, work-ahead): in XD_DIRECT with deferCpu and cpuPaint, an update the GPU draws is not drawn
     by the CPU at all; Tiger's framebuffer then lacks it (stale). A CPU picture that is needed after all starts from the
     surface's pixels (hooks.surfaceRead); before the surface is given up it is written back (hooks.writeBack). Only once
     XenosGPU has agreed (XD_DIRECT_STALE); until then, and if it refuses, every update keeps the framebuffer current. */
  int directLazy;
  int stale;                               /* Tiger's framebuffer lacks updates the GPU drew */
  int staleAgreed;                         /* XenosGPU said yes to XD_DIRECT_STALE for this attach of the surface */
  int surfaceUp;                           /* b10: a draw reached the surface since its last give-up (asked early then) */
  int pictureUnread;                       /* this update's picture has not been read from the surface yet */
  /* The referee while the framebuffer is stale (set by the glue before the attach): this update's CPU picture is made after
     all and, after the GPU has drawn the update, compared with the surface inside the bounds. Result in lastCheck*. */
  int checkNext, lastCheckDone;
  uint32_t lastCheckPixels, lastCheckOver2, lastCheckWorst;
  /* The update. */
  int attached, drew;
  uint32_t id, tooBig, stockFailed;
  XenosShape shape;
  uint32_t width, height;
  uint32_t *picture, *before, *gpuPicture;
  uint32_t capacity;                       /* pixels the three pictures hold */
  void *map;
  uint32_t mapBytes;
  XenosCompose compose;
  XenosDisplayLayer layers[XC_MAX_LAYERS];
  uint32_t layerCount;
  /* B-05: the drawings of the current GL call that the compose step did not understand, waiting for the CPU path to draw them
     (their bounds joined, in the picture, y from the top), and the first one's reason. */
  int pending;
  XenosRect pendingBounds;
  XenosComposeReason pendingReason, lastPendingReason;
  uint32_t pendingDrawings;                /* drawings made pending so far (for the glue's log) */
  XenosDisplayCounts counts;
} XenosDisplay;

/* B-05 (2026-12-04, work-ahead; GPU alone builds, where the CPU path draws every drawing into d->picture itself): 1 turns a
   drawing the compose step does not understand into a layer instead of refusing the update. The CPU path draws it (the
   picture brought up to date first, as for any drawing the GPU part does not hold), and xenos_display_drawn then copies the
   drawing's bounds (from its vertices, one pixel more on each side) out of the picture as an opaque layer, in its place among
   the others. Too many layers, and any drawing the CPU path cannot draw, still refuse the update. 0 by default; the limits
   word "pictures" sets it. */
extern int xenos_display_picture_layers;

void xenos_display_init(XenosDisplay *d, const XenosDisplayHooks *hooks, XenosDisplayMode mode, uint32_t limitUpdates,
                        uint32_t limitPixels);
void xenos_display_end(XenosDisplay *d);
/* The surface with this ID is to be drawn into. XD_TAKEN: the picture is d->picture, d->width x d->height pixels, and
   xenos_display_stock must be called with the stock renderer's answer. Anything else: refuse the drawable. */
XenosAttachReason xenos_display_attach(XenosDisplay *d, uint32_t id);
/* What the stock renderer answered to the off-screen drawable (0 to 4 is good for GLEngine). 1 if the update goes on. */
int xenos_display_stock(XenosDisplay *d, uint32_t answer);
/* A drawing, before the software renderer does it; texels of the texture's rectangle are copied here. */
void xenos_display_draw(XenosDisplay *d, uint32_t slot, const XenosGLDVertex *v, uint32_t count, const XenosGLDState *s,
                        const XenosGLDTexture *t);
/* Like it, for a drawing that is not even looked at (slot not collected, too many vertices). */
void xenos_display_refuse(XenosDisplay *d, uint32_t slot);
/* Lazy CPU path: called after the xenos_display_draw calls of one GL drawing call that the CPU path can draw; layersBefore is
   d->layerCount before them. 0: the GPU part holds all of it as layers and the CPU path need not draw it now. 1: the CPU path
   must draw the whole call (d->picture has been brought up to date with the layers before it first). */
int xenos_display_cpu_needed(XenosDisplay *d, uint32_t layersBefore);
/* B-05: called after the CPU path has drawn a GL call (or decided it need not). Drawings of the call that wait as pending
   become a layer copied from d->picture now. */
void xenos_display_drawn(XenosDisplay *d);
/* The slow-CPU limit: the CPU time of the update just flushed (its bounds are still d->shape.bounds). 0: under the limit (or
   off); 1: its bounds became a slow region; 2: that was one too many, nothing more is taken; directLazy, an update taken
   inside a slow region to try it again: 3: under the limit, the region dropped; 4: over it, the region kept, its wait
   doubled (d->slowTried, d->slowTriedAfter say which and after how many refusals); 5 (r11, slowFirstFree): the first taken
   update was over the limit, no region made. */
enum { XD_SLOW_REGIONS = 8, XD_SLOW_WAIT_FIRST = 16, XD_SLOW_WAIT_MOST = 1024 };
int xenos_display_cpu_time(XenosDisplay *d, double seconds);
/* GPU alone: a drawing of this update cannot be drawn; nothing of it is shown, and nothing more is taken. */
void xenos_display_give_up(XenosDisplay *d);
/* The end of the update (the software renderer has drawn everything). */
XenosShown xenos_display_flush(XenosDisplay *d, XenosShownWhy *why);
int xenos_display_live_candidate(const XenosShape *shape, const XenosDisplayLayer *layers, uint32_t count, int x);
#endif
