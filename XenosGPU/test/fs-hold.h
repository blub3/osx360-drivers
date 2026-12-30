/*
 * fs-hold.h: fs-test's hold (row 315; platform's request in coordination/notes/gpusys.md, 2026-12-30 01:49, decision 137).
 * Plain C over libxenos' 2D recorder, shared by fs-test (Tiger) and the host test test-fs-hold.c.
 *
 * The hold: one frame of one plain colour into the attach's first back buffer, one present, then nothing more presented
 * for SECONDS, so that the display certainly shows that buffer and not the desktop's. Its parts that need no kernel:
 *   fs_record_fill   the frame: one whole-buffer fill of one colour (fs-frame.h's fill, without the bar);
 *   fs_hold_refusal  SECONDS 1 to 60, and the hold at least kFsHoldMarginMS inside the watchdog (XenosFullScreen.h);
 *   fs_hold_shown    whether the kernel says that buffer is shown, from the present's answer, the status and the next
 *                    buffer.
 * The colour 0xFF00FF00 is green whether the scanout takes red or blue first, and not the panic screen's dark blue.
 */
#ifndef fs_hold_h
#define fs_hold_h

#include <stdint.h>
#include <string.h>
#include "xenos_cmd.h"
#include "xenos_2d.h"
#include "fs-frame.h"

enum { kFsHoldColor = 0xFF00FF00u, kFsHoldMinS = 1, kFsHoldMaxS = 60, kFsHoldMarginMS = 2000 };

/* Records one fill of the whole of dst in color after what cmd holds, each chunk at its own scratch slot (as
   fs_record_frame). Returns 1, 0 if it does not fit. */
static inline int fs_record_fill(XenosCmd *cmd, const Xenos2DSurface *dst, const Xenos2DScratch *scratch, uint32_t color) {
  Xenos2DOp op;
  Xenos2DScratch mine;
  uint32_t c, chunks;
  memset(&op, 0, sizeof op);
  op.kind = XENOS_2D_FILL;
  op.mode = XENOS_2D_REPLACE;
  op.dst = *dst;
  op.rect.left = op.rect.top = 0;
  op.rect.right = kFsWidth;
  op.rect.bottom = kFsHeight;
  op.color = color;
  chunks = xenos_2d_chunks(&op);
  if (chunks == 0 || chunks > XENOS_2D_MAX_CHUNKS) return 0;
  mine = *scratch;
  for (c = 0; c < chunks; c++) {
    if (!xenos_2d_record(cmd, &op, c, &mine)) return 0;
  }
  return !cmd->overflow;
}

/* NULL if SECONDS may be held under a watchdog of watchdogMS (the kernel's: no present for that long ends the full
   screen), else why not. */
static inline const char *fs_hold_refusal(uint32_t seconds, uint32_t watchdogMS) {
  if (seconds < kFsHoldMinS || seconds > kFsHoldMaxS) return "1 to 60 seconds";
  if (seconds * 1000u + kFsHoldMarginMS > watchdogMS)
    return "the hold and 2 s are longer than the watchdog (XenosGPUFullScreenWatchdogMS)";
  return NULL;
}

/* 1 when the kernel says back is the buffer shown: the present answered KERN_SUCCESS (it returns once the flip to the
   frame's buffer has happened, XenosFullScreen.h), the screen's status is 2 (the program's frame shown), and the next
   buffer is another one. *shown is then back (whatever address the attach gave). 0 otherwise, *shown 0. */
static inline int fs_hold_shown(int presentOK, uint32_t status, uint32_t back, uint32_t next, uint32_t *shown) {
  const int ok = presentOK && status == 2 && back != 0 && next != 0 && next != back;
  *shown = ok ? back : 0;
  return ok;
}

#endif
