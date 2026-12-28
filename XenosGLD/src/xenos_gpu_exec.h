/* xenos_gpu_exec.h: draws the layers of an update with the GPU (libxenos, XenosGPU's client), for xenos_gld_display.c. */
#ifndef xenos_gpu_exec_h
#define xenos_gpu_exec_h
#include "xenos_display.h"
#include "xenos_texture_cache.h"
/* Draws the layers over before into out (both width x height). XD_GPU_*; refused: nothing was lost, the software picture is
   right; lost: the GPU does not answer. Opens the client and its memory at the first call. */
int xenos_gpu_exec(const XenosDisplayLayer *layers, uint32_t count, const uint32_t *before, uint32_t width, uint32_t height,
                   uint32_t *out);
/* G4d only. Draw one opaque-based 1080p frame and ask the kernel to show it after its final fence. */
int xenos_gpu_exec_scanout(const XenosDisplayLayer *layers, uint32_t count, uint32_t *fence);
int xenos_gpu_exec_scanout_release(void);
/* Seed from the live desktop, then draw selected layers at their screen origins before show. */
int xenos_gpu_exec_live_seed(void);
int xenos_gpu_exec_live_second_armed(void);
int xenos_gpu_exec_live_draw(const XenosDisplayLayer *layer, uint32_t x, uint32_t *fence);
int xenos_gpu_exec_live_show(uint32_t fence);
/* E-03 and B-03 (roadmap): a kept composite surface (tiled 32-bit ARGB, width x height) that updates are drawn into at their
   place without a picture from before and without readback. standIn: also a second surface in the scanout's byte order that
   xenos_gpu_exec_screen_present_standin copies damaged rectangles into (E-03's stand-in for the kernel's present). */
int xenos_gpu_exec_screen_open(uint32_t width, uint32_t height, int standIn);
int xenos_gpu_exec_screen_compose(const XenosDisplayLayer *layers, uint32_t count, uint32_t originX, uint32_t originY,
                                  uint32_t *fence);
/* r: left, top, right, bottom (exclusive), grown to whole blocks of 8 x 8 and clipped to width x height */
void xenos_gpu_exec_present_rect(uint32_t r[4], uint32_t width, uint32_t height);
int xenos_gpu_exec_screen_present_standin(const uint32_t damage[4], uint32_t *fence);
int xenos_gpu_exec_screen_read(int standIn, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t *out);
/* B-03 (roadmap): XenosGPU's screen surface (B-01, the second scanout buffer, 1920 x 1080). attach: XD_GPU_OK once the kernel has
   seeded it with the desktop (needs the WindowServer process and the XenosGPUScreen key, or an administrator and
   XenosGPUScreenTest). compose_clipped: the layers of an update whose picture's top left is at (originX, originY) on the
   screen, drawn only inside clips (screen coordinates, disjoint: xenos_shape_clips); also into a surface of screen_open.
   present: the update's fence; the first present shows the surface. xenos_gpu_exec_end detaches. */
int xenos_gpu_exec_screen_attach(void);
int xenos_gpu_exec_screen_compose_clipped(const XenosDisplayLayer *layers, uint32_t count, int32_t originX, int32_t originY,
                                          const XenosRect *clips, uint32_t clipCount, uint32_t *fence);
int xenos_gpu_exec_screen_present(uint32_t fence);
/* B-09, simplest form (b05, roadmap B-09 "with polling"): 1 makes every compose into the kernel's screen surface wait, just
   before its first batch, until the scanout has just passed the rows the update draws (XenosGPU's kXenosGPUScreenWait), so the
   drawing has nearly a whole frame before the scanout reaches those rows again. 0 by default. A kernel without the wait
   (b04 and older) refuses it: the update is drawn anyway and the refusal is in the report. */
void xenos_gpu_exec_screen_pace(int on);
/* b14: 1 draws each update of the attached screen surface into a private surface of the same size and byte order (its
   rectangles copied in from the screen first), then, after the paced wait, copies the rectangles to the screen: the update
   reaches what is shown whole. 0 by default; 0 again frees the surface. */
void xenos_gpu_exec_screen_private(int on);
typedef struct {
  int waited;                 /* a wait was asked for this update */
  int result;                 /* its kern_return_t: 0 done, kIOReturnTimeout, or a refusal */
  uint32_t top, bottom;       /* the rows asked for */
  uint32_t line;              /* the scan line when the wait returned */
  uint32_t window;            /* b07: the lines after the rows that count as passed (XENOS_GPU_WAIT_WINDOW; 16 before) */
  int notShown, still;        /* b07: returned at once, the surface not shown yet; ended early, the scan line stood still */
  uint32_t waitUS, drawnUS;   /* the wait; from its return until the update's fence completed */
  uint32_t laterBatches;      /* batches of the update submitted after the first (b12: back to back, all staging before) */
  uint32_t stagedUS;          /* b12: staging every copy source of the update, before the wait (also when not paced) */
  uint32_t batches;           /* b12: all submissions of the update */
  uint32_t privateUS;         /* b14: with the private surface, from staged to drawn there (before the wait) */
  int timed;                  /* "stagetime": the parts of stagedUS below are measured (the rest: keys, clips, bookkeeping) */
  uint32_t hashUS, writeUS;   /* the texture cache's band hashes and band writes into GPU memory */
  uint32_t allocUS, releaseUS;  /* the cache's GPU memory allocations and releases (XenosGPU calls) */
  uint32_t arenaUS;           /* sources copied into the arena (not cached) */
} XenosPaceReport;
extern XenosPaceReport xenos_gpu_exec_pace;   /* of the last xenos_gpu_exec_screen_compose_clipped */
/* B-06, first form (2026-12-04, work-ahead): 1 keeps GPU copies of the direct path's copy sources between updates, at most
   budgetBytes of heap allocations (xenos_texture_cache.h: every use hashed in bands of 16 rows, changed bands written). 0 by
   default; turning it off or on again drops every copy. */
void xenos_gpu_exec_screen_cache(int on, uint32_t budgetBytes);
const XtcCounts *xenos_gpu_exec_cache_counts(void);       /* NULL while off */
/* Decision 16, route 3 (2026-12-07, limits word "texlog", logging only): at every staged use of a cached copy source, whether
   the hash found changed bands, against whether GLEngine's revision of the texture (level 0) moved since that source's last
   use. If no use ever shows changed bands at an unchanged revision, the revision can tell which sources need no hash. */
typedef struct {
  uint32_t uses, first;                       /* staged uses through the cache; first uses of a source (nothing to compare) */
  uint32_t changedSame, changedNew;           /* bands changed at an unchanged revision (must stay 0) and at a new one */
  uint32_t keptSame, keptNew;                 /* nothing changed at an unchanged revision (the hash a route could skip), at a new one */
  double keptSameBytes;                       /* texel bytes hashed in keptSame uses */
  uint32_t lastName, lastPicture, lastRevision, lastWas, lastBands;   /* the latest changedSame use */
  /* r14 (2026-12-13, queue 77: 4,324 of 5,543 misses under a new key): each cache miss, by what it staged: a copy of the CPU
     picture; a texture the cache already holds under another part (name, picture, row, format and type equal, the part
     differs: a whole-texture key would have found it); any other texture */
  uint32_t missPicture, missHeld, missOther;
  double missPictureBytes, missHeldBytes, missOtherBytes;
  uint32_t missOtherSeen;                 /* r15: of missOther, a texture seen before (its entries gone since) */
  double missOtherSeenBytes;
  /* r22 (2026-12-13, step A of the resident-texture study): the texels' own hash per source, kept across cache evictions and
     compared at each use, whatever the cache wrote (changedSame above also counts re-staged misses, so it cannot tell). */
  uint32_t hashChangedSame, hashChangedNew;   /* texels changed at an unchanged revision (a resident texture would miss these), at a new one */
  uint32_t hashKeptSame, hashKeptNew;         /* texels equal at an unchanged revision, at a new one */
  uint32_t hashLastName, hashLastPicture, hashLastRevision;   /* the latest hashChangedSame use */
} XenosTexLogCounts;
void xenos_gpu_exec_texlog(int on);
/* "stagetime" (measurement only): 1 times staging's parts per update into xenos_gpu_exec_pace (hashUS ... arenaUS). */
void xenos_gpu_exec_stagetime(int on);
/* Decision 21, "reuse" (off by default; needs the cache): evicted GPU storage kept in the texture cache's pool and given to new
   copies once the wait after its last use completed (xtc_set_reuse, xtc_completed); emptied when a wait fails, the GPU is
   lost or the client ends. */
void xenos_gpu_exec_reuse(int on);
const XenosTexLogCounts *xenos_gpu_exec_texlog_counts(void);   /* NULL while off */
/* Checks only (B-03's validation): the whole attached screen surface (1920 x 1080) as ARGB into out, through a GPU copy into
   this client's memory and uncached reads (slow: for checks, never per update). The scanout's byte order is learnt first from
   a fill of known bytes in a surface of the same format. XD_GPU_*. */
int xenos_gpu_exec_screen_read_back(uint32_t *out);
/* A rectangle of it (inside the surface), rect->w * rect->h words in ARGB into out. */
int xenos_gpu_exec_screen_read_rect(const XenosRect *rect, uint32_t *out);
/* B-03's next form with B-02's second form (b06, work-ahead; used only when the limits file says "lazy"):
   _lazy(1): every compose into the screen surface first asks XenosGPU to lift its drawn pointer out of the rows it draws
   (kXenosGPUScreenLift; nothing happens before the framebuffer is stale). 0 by default.
   _stale(): asks XenosGPU to let Tiger's framebuffer fall behind and draw the pointer itself (kXenosGPUScreenStale):
   XD_GPU_OK yes; XD_GPU_AGAIN not now (asked again later); XD_GPU_REFUSED no (b05 and older: "bad argument").
   _lift(top, bottom): the pointer out of rows [top, bottom) until the next present has completed. XD_GPU_*.
   _pointer_rect(r): the rectangle IOFramebuffer's pointer occupies in Tiger's framebuffer (w = 0: none shown). XD_GPU_*. */
void xenos_gpu_exec_screen_lazy(int on);
int xenos_gpu_exec_screen_stale(void);
int xenos_gpu_exec_screen_lift(uint32_t top, uint32_t bottom);
int xenos_gpu_exec_screen_pointer_rect(XenosRect *r);
/* b07 (2026-12-04, b06-4's fault): XenosGPU holds IOFramebuffer's software pointer out of area of Tiger's framebuffer
   (screen coordinates; kXenosGPUPointer, XenosPointerHold.h) until _release: taken out if it is near, drawn again after.
   _hold: XD_GPU_OK held (*taken 1 if the pointer was taken out), then _release must follow; XD_GPU_REFUSED not held (the lock
   busy, a hold running, a kernel before b07 or no software pointer: after two refusals of that last kind in a row it is not
   asked again in this process). Counted in xenos_gpu_exec_pointer_counts. */
typedef struct {
  uint32_t holds, taken, drawn, nextMove, stillHidden, odd, raced, notTaken, refused, busy, releaseFailed, lastRefusal;
  int off;
} XenosPointerCounts;
int xenos_gpu_exec_pointer_hold(const XenosRect *area, int *taken);
void xenos_gpu_exec_pointer_release(void);
const XenosPointerCounts *xenos_gpu_exec_pointer_counts(void);
/* Gives the screen surface up (the kernel shows the desktop's own buffer again); a later attach seeds it anew. */
void xenos_gpu_exec_screen_detach(void);
void xenos_gpu_exec_end(void);
extern double xenos_gpu_exec_seconds[3];   /* copying in, the GPU, reading back: the sum of all calls */
extern int xenos_gpu_exec_cached;          /* h6: 1 if the last xenos_gpu_exec read back through the cached target */
#endif
