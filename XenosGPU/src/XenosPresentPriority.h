/*
 * XenosPresentPriority.h (0.0.6d14, gpusys; option 1 of docs/gpusys-r64-plan-note.md): the desktop's present ahead of a
 * submission when the present timer has fallen behind. Plain C, shared with the host test
 * XenosGPU/test/test-present-priority.cpp.
 *
 * Without it (through 0.0.6d13) the desktop's present is drawn only by the present timer (XenosGPU::present, every
 * 15 ms), and only on a drained ring. A tick that finds the ring busy draws nothing, counts a busy tick (_busyRun) and
 * waits for the next one. A client that submits again as soon as its fence is done keeps the ring busy at nearly every
 * tick: under back-to-back batches the desktop ran at 19.5 frames a second at 7,680 words and at 0.1 at 15,360 (row 215
 * on r64, 2026-12-27). The submission also holds the command gate while it copies, checks and waits for the drain, so a
 * tick that falls due then runs only after the batch is in the ring, and finds it busy.
 *
 * With the personality key XenosGPUPresentPriority (a number K from 1 to 10; absent, 0, above 10 or not a number: off,
 * as before) a submission that finds the timer K busy ticks behind draws the desktop's present itself first, on the
 * drained ring, as the timer would have (the same words: XenosGPU::presentDesktop), waits until that has drained too,
 * and then writes its batch. The timer's busy run starts again at 0. Only on the desktop's own path: not while the full
 * screen is attached (the game's Present is the picture then) and not while a flip of the screen surface or a scanout
 * test is on (those have their own present).
 *
 * Reading, not measured: the desktop then gets a present at least every K + 1 ticks plus one batch's turn, whatever a
 * client sends; the client pays one present's GPU time for each present drawn this way.
 */

#ifndef XenosPresentPriority_h
#define XenosPresentPriority_h

#include <stdint.h>

enum { kXenosPresentPriorityMaxTicks = 10 };   /* the busy ticks at which the stall line came through 0.0.6d14 */

/* The key's value as K: 0 (off) unless it is present, a number, and 1 to kXenosPresentPriorityMaxTicks. */
static inline uint32_t xenosPresentPriorityTicks(int present, int isNumber, uint32_t value) {
  return present && isNumber && value >= 1 && value <= kXenosPresentPriorityMaxTicks ? value : 0;
}

/* Whether a submission draws the desktop's present before its batch: K on, the desktop's own path, and the timer at
   least K busy ticks behind. */
static inline int xenosPresentDue(uint32_t priorityTicks, uint32_t busyRun, int desktopPath) {
  return priorityTicks != 0 && desktopPath && busyRun >= priorityTicks;
}

#endif
