/*
 * xenos_app_fs.h
 * App GLD r52 (decision 94, from gpusys's review of 2026-12-28 09:14): the App GLD's full-screen rules as small functions
 * a host test can drive (test-app-fs.c) with a fake screen call instead of XenosGPU. Portable C99; header only.
 *
 * b1: the attach's answer is taken as a back buffer only if it can be one: not 0 and 4 KiB aligned. On an archive without
 *     XenosGPUFullScreenTest a root client's attach goes the screen surface's way and answers the seed fence number (K10);
 *     a fence number is 4 KiB aligned only by chance (1 in 4,096), and then the kernel's check refuses the copy's resolve
 *     target, which gives the full screen up by the rule below. Whenever the full screen is given up while the status says
 *     attached (1) or shown (2), the client detaches: before r52 the process held the screen surface until it ended.
 * b2: `split` (r50f) keeps a band's EDRAM tile from one submission to the next. That holds only while the full screen is
 *     attached (gpusys's rows 216 and 221); on the desktop the kernel's present draws through EDRAM between submissions
 *     and takes no fence, so the fence-gap count cannot see it. So a frame is split only while attached; otherwise a frame
 *     whose fullest band is over one submission is dropped, as `count on` drops it.
 * c1: the submission's words are asked again after the attach and after the full screen ends (libxenos's rule in
 *     xenos_client.h: the attached client's number, 15,360 with XenosGPUSubmitWordsFullScreenOnly, holds only while
 *     attached). The caller does it with xenos_submit_words; xenos_app_fs_words_changed says whether to note it.
 */

#ifndef xenos_app_fs_h
#define xenos_app_fs_h

#include <stdint.h>

/* the screen operations as XenosGPUProtocol.h numbers them (checked against it where both are included) */
enum { XAF_ATTACH = 0, XAF_PRESENT = 1, XAF_DETACH = 2, XAF_STATUS = 3 };

/* one screen call: the operation, its argument, its value (may be NULL); 0 on success, as KERN_SUCCESS */
typedef int (*XenosAppScreenCall)(void *ctx, uint32_t operation, uint32_t argument, uint32_t *value);

/* b1: whether an attach's answer can be the first back buffer */
static inline int xenos_app_fs_back_ok(uint32_t back) {
  return back != 0 && (back & 4095u) == 0;
}

/* b1: the full screen is given up: detach if the status says attached or shown. 2 detached, 1 not attached (nothing to do),
   0 the status could not be read or the detach was refused. */
static inline int xenos_app_fs_release(XenosAppScreenCall call, void *ctx) {
  uint32_t status = 0;
  if (call(ctx, XAF_STATUS, 0, &status) != 0) return 0;
  if (status == 0) return 1;
  return call(ctx, XAF_DETACH, 0, 0) == 0 ? 2 : 0;
}

/* b2: the split threshold to use for this frame: the conf's, only while the full screen is attached (fsState 1) */
static inline uint32_t xenos_app_fs_split_words(uint32_t splitWords, int fsState) {
  return fsState == 1 ? splitWords : 0;
}

/* b2: a frame whose fullest band has `most` words: 0 drawn by parts as usual, 1 drawn split over submissions,
   2 dropped (not drawn on the GPU: over one submission and no split) */
enum { XAF_FRAME_PARTS = 0, XAF_FRAME_SPLIT = 1, XAF_FRAME_DROP = 2 };
static inline int xenos_app_fs_frame(uint32_t most, uint32_t partWords, uint32_t splitNow) {
  if (most <= partWords) return XAF_FRAME_PARTS;
  return splitNow ? XAF_FRAME_SPLIT : XAF_FRAME_DROP;
}

/* c1: whether a new answer of the submission's words differs from the one in use */
static inline int xenos_app_fs_words_changed(uint32_t inUse, uint32_t now) {
  return now != 0 && now != inUse;
}

/* r53 (conf `fsdrop`, decision 104): a frame dropped for its size counts toward `fullscreen N` too, and the attach may come on
   such a frame (before r53 only drawn frames counted, so a map whose frames were all dropped never attached: row 238 (2)).
   1 when the attach is due: on, not attached yet, and the frames seen (this one counted) at least N. */
static inline int xenos_app_fs_attach_on_drop(int on, int state, uint32_t seen, uint32_t at) {
  return on && state == 0 && at != 0 && seen >= at;
}

/* r53 (`fsdrop N`, a test aid): the words a frame may use while not attached capped at N, so the demo's frames drop before
   the attach as the map's do at 7,680; attached, the kernel's number as before. A cap of 0 changes nothing. */
static inline uint32_t xenos_app_fs_words_cap(uint32_t words, uint32_t cap, int attached) {
  return cap != 0 && !attached && words > cap ? cap : words;
}

/* r53g (decision 109 (c), row 262): a frame of Apple's renderer ended while the GLD holds the full screen (state 1). The GLD
   learned of an end only from a present's answer, and Apple's frames present nothing: when the kernel's watchdog ended the
   full screen under them (3 s without a present), the GLD stayed "attached" with the game's windows hidden (row 252's first
   start, row 262). So at each such frame the screen's status is asked: 1 when it reads 0 (not attached: ended), 0 otherwise
   (not attached here, the status not readable, or attached or shown or on the way back). No call unless the state is 1. */
static inline int xenos_app_fs_apple_frame(XenosAppScreenCall call, void *ctx, int state) {
  uint32_t status = 1;
  if (state != 1) return 0;
  if (call(ctx, XAF_STATUS, 0, &status) != 0) return 0;
  return status == 0;
}

/* r54 (decision 114, row 270): `fshold N` and `fsholdmax T`. At a map's entry the game presents nothing for over 3 s (its
   load draws on Apple's path, or draws nothing) and the kernel's watchdog ends the full screen: the desktop shows for 0.12 to
   0.60 s (row 270). While attached, after N ms without a present, the presenter shows again the picture it presented last
   (copied into the back buffer as any frame is, then Present): never a picture being drawn. A hold presents every N ms for
   at most T s from its first present (a), then stops, so the watchdog still ends a client whose presenter lives on while the
   game hangs, 3 s after the hold's last present. It stops at once when the game presents, at the attach's end and at the
   game's end (c). Each hold gives one log line at its end (d): its presents, and the ms since the game's last present.
   The presenter keeps an XafHold; these functions decide, the caller presents and logs. Times in microseconds (they wrap
   every 71 minutes: only differences are used). */
typedef struct {
  uint32_t gameUs;      /* the game's last present */
  uint32_t lastUs;      /* the last present, the game's or a hold's */
  uint32_t startUs;     /* the hold's first present (count != 0) */
  uint32_t count;       /* the hold's presents so far; 0: no hold runs */
  int bound;            /* the bound was reached: no hold until the game presents again */
  int picture;          /* the game presented in this attach: there is a picture to show again */
} XafHold;
enum { XAF_HOLD_NONE = 0, XAF_HOLD_PRESENT = 1, XAF_HOLD_BOUND = 2 };
enum { XAF_HOLD_ENDED_GAME = 1, XAF_HOLD_ENDED_BOUND = 2, XAF_HOLD_ENDED_ATTACH = 3, XAF_HOLD_ENDED_CLOSE = 4 };

/* what the presenter does now: NONE, PRESENT (show the last picture again) or BOUND (the hold has run T s: stop it) */
static inline int xenos_app_fs_hold_next(const XafHold *h, uint32_t holdMs, uint32_t mostS, int state, int closing,
                                         uint32_t now) {
  if (holdMs == 0 || state != 1 || closing || !h->picture || h->bound) return XAF_HOLD_NONE;
  if (h->count != 0 && now - h->startUs >= mostS * 1000000u) return XAF_HOLD_BOUND;
  if (now - h->lastUs >= holdMs * 1000u) return XAF_HOLD_PRESENT;
  return XAF_HOLD_NONE;
}

/* a hold's present was shown */
static inline void xenos_app_fs_hold_did(XafHold *h, uint32_t now) {
  if (h->count++ == 0) h->startUs = now;
  h->lastUs = now;
}

/* a hold ends (why: XAF_HOLD_ENDED_*): 1 if one ran, with its presents and the ms since the game's last present for the log
   line; the bound keeps further holds off until the game presents; the attach's and the game's end forget the picture */
static inline int xenos_app_fs_hold_end(XafHold *h, int why, uint32_t now, uint32_t *count, uint32_t *ms) {
  const int ran = h->count != 0;
  if (count) *count = h->count;
  if (ms) *ms = (now - h->gameUs) / 1000u;
  h->count = 0;
  if (why == XAF_HOLD_ENDED_BOUND) h->bound = 1;
  if (why == XAF_HOLD_ENDED_ATTACH || why == XAF_HOLD_ENDED_CLOSE) { h->picture = 0; h->bound = 0; }
  return ran;
}

/* the game's frame was presented: a running hold ends (1, with its counts, as xenos_app_fs_hold_end) */
static inline int xenos_app_fs_hold_game(XafHold *h, uint32_t now, uint32_t *count, uint32_t *ms) {
  const int ran = xenos_app_fs_hold_end(h, XAF_HOLD_ENDED_GAME, now, count, ms);
  h->bound = 0;
  h->picture = 1;
  h->gameUs = h->lastUs = now;
  return ran;
}

#endif
