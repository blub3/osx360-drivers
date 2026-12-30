/*
 * XenosStallCheck.h (0.0.6d15, gpusys; decision 99's open point): when the present timer writes its line "stall after
 * N frames". Plain C, shared with the host test XenosGPU/test/test-stall-check.cpp.
 *
 * Through 0.0.6d14 the timer wrote the line at the 10th busy tick in a row (_busyRun == 10, about 150 ms). A busy tick
 * is one that finds the ring not drained, whether or not the command processor's read pointer has moved since the
 * last tick. A client that submits again as soon as its fence is done keeps the ring busy at nearly every tick while
 * every batch completes, so the line came with the ring moving. Decision 99 records it: row 215 and the h13 control,
 * 7,680-word batches. Each of those lines showed rptr = wptr = sw, because the line read the pointers after
 * dumpRegisters, by which time the ring had drained.
 *
 * From 0.0.6d15 the line needs, 150 ms in, what the hang needs at 2,000 ms: the read pointer standing still for
 * kXenosStallMS by the time base while work is queued. It is the hang's own measurement (_lastReadPtr and
 * _stillSince, set again whenever the pointer moves). The line comes once per busy run, as before (_stallLogged,
 * cleared by a present). The busy run itself (_busyRun) is unchanged: the present priority counts it
 * (XenosPresentPriority.h). The line's first pointers are now the ones the tick read, before the dump, so in "rptr=0xR
 * wptr=0xW sw=0xS" R differs from S when the ring stood still with work queued.
 *
 * Not known: whether the read pointer can stand still for 150 ms while the GPU works through one long packet (a long
 * draw). Such a line would show a long packet, not a stuck ring. The line prints the standstill's length beside the
 * pointers read after the dump, so a record shows whether the ring went on.
 */

#ifndef XenosStallCheck_h
#define XenosStallCheck_h

#include <stdint.h>

enum { kXenosStallMS = 150 };   /* 10 present ticks of 15 ms: the old line's delay */

/* Whether this busy tick writes the stall line: not yet written in this busy run, and the read pointer still since
   stillSince for at least kXenosStallMS. now and stillSince are the time base's low 32 bits (perMS ticks a
   millisecond); the unsigned difference holds across the counter's wrap. */
static inline int xenosStallDue(uint32_t now, uint32_t stillSince, uint32_t perMS, int logged) {
  return !logged && (uint32_t)(now - stillSince) >= (uint32_t)kXenosStallMS * perMS;
}

#endif
