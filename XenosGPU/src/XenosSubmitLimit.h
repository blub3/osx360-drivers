/*
 * XenosSubmitLimit.h
 * How many words one submission may have in XenosGPU's ring (A1, decision 50; docs/gpusys-larger-submission.md,
 * sections 4 and 7; the 64 KiB ring of decision 73, 0.0.6d10; the full-screen client's limit, 0.0.6d11). Plain C, shared with the host test XenosGPU/test/test-submit-limit.c.
 *
 * A submission is written into a drained ring (XenosGPU_Submit.cpp): the prefix (WAIT_UNTIL, then the 192 fetch
 * constants zeroed), the client's words, the suffix (WAIT_UNTIL, the saved registers, the display state of
 * initDisplayState, the fence). All of it must fit in ring - 1 words: with ring words written, the write pointer
 * would equal the read pointer and the command processor would see an empty ring.
 */

#ifndef XenosSubmitLimit_h
#define XenosSubmitLimit_h

#include <stdint.h>
#include "XenosCommandCheck.h"

enum {
  kXenosSubmitPrefixWords = 2 + 2 + kXenosCheckFetchWords,   /* WAIT_UNTIL; SET_CONSTANT header, index, 192 zeros */
  kXenosSubmitFenceWords = 3,                                /* CP_MEM_WRITE of the fence */
  kXenosRingWords32K = 8192,          /* the ring since the start (include/XenosRegs.hpp's kXenosRingbufferLength) */
  kXenosRingWords64K = 16384,         /* 0.0.6d10 (decision 73): with the personality key XenosGPURing64K */
  kXenosSubmitCeiling32K = 7680,      /* the most a 32 KiB ring publishes (A1, decision 50), as before 0.0.6d10 */
  kXenosSubmitCeiling64K = 15360      /* the most a 64 KiB ring publishes (decision 73): kXenosCheckLimitWords */
};

/* The most words one submission may have in a ring of ringWords, before the room left by the kernel's own words. */
static inline uint32_t xenosSubmitCeiling(uint32_t ringWords) {
  const uint32_t ceiling = ringWords >= kXenosRingWords64K ? kXenosSubmitCeiling64K : kXenosSubmitCeiling32K;
  return ceiling < kXenosCheckLimitWords ? ceiling : kXenosCheckLimitWords;
}

/* 0.0.6d11: the most words one client may submit. limit is xenosSubmitLimit's. With fullScreenOnly (the personality key
   XenosGPUSubmitWordsFullScreenOnly) only the attached full-screen client may submit more than a 32 KiB ring's ceiling;
   every other client is held to it, so a windowed client's back-to-back batches hold the desktop's present off no
   longer than with 0.0.6d8 (row 215 on r64: the desktop at 0.1 frames a second under 15,360-word batches, 19.5 under
   7,680). Without the key every client has limit, as in 0.0.6d10. */
static inline uint32_t xenosSubmitLimitFor(uint32_t limit, int fullScreenOnly, int attachedFullScreen) {
  if (!fullScreenOnly || attachedFullScreen || limit <= kXenosSubmitCeiling32K) {
    return limit;
  }
  return kXenosSubmitCeiling32K;
}

/* RB_CNTL's size field (bits 0 to 5): the ring's size as log2 of its quad words (8 bytes); 12 for 32 KiB, 13 for
   64 KiB. ringWords a power of 2, at least 4. */
static inline uint32_t xenosRingSizeField(uint32_t ringWords) {
  uint32_t field = 0;
  while ((2u << field) < ringWords) field++;
  return field;
}

/* The suffix without the display state: WAIT_UNTIL, one type-0 write per saved register, the fence. */
static inline uint32_t xenosSubmitSuffixWords(uint32_t savedRegisters) {
  return 2 + 2 * savedRegisters + kXenosSubmitFenceWords;
}

/* The most words a submission may have. displayStateWords is what initDisplayState wrote at the start, counted
   there; 0 means not counted, and then the limit is kXenosCheckMaxWords, as before A1. At most xenosSubmitCeiling. */
static inline uint32_t xenosSubmitLimit(uint32_t ringWords, uint32_t savedRegisters, uint32_t displayStateWords) {
  uint32_t fixed, room, ceiling;
  if (displayStateWords == 0) {
    return kXenosCheckMaxWords;
  }
  fixed = kXenosSubmitPrefixWords + xenosSubmitSuffixWords(savedRegisters) + displayStateWords;
  if (fixed + 1 >= ringWords) {
    return 0;
  }
  room = ringWords - 1 - fixed;
  ceiling = xenosSubmitCeiling(ringWords);
  return room < ceiling ? room : ceiling;
}

/* Free ring words between the write pointer and the command processor's read pointer (ringWords a power of 2). */
static inline uint32_t xenosRingRoom(uint32_t ringWords, uint32_t readPointer, uint32_t writePointer) {
  return (readPointer - writePointer - 1) & (ringWords - 1);
}

#endif
