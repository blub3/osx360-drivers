/*
 * XenosSubmitLimit.h
 * How many words one submission may have in XenosGPU's ring (A1, decision 50; docs/gpusys-larger-submission.md,
 * sections 4 and 7). Plain C, shared with the host test XenosGPU/test/test-submit-limit.c.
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
  kXenosSubmitFenceWords = 3                                 /* CP_MEM_WRITE of the fence */
};

/* The suffix without the display state: WAIT_UNTIL, one type-0 write per saved register, the fence. */
static inline uint32_t xenosSubmitSuffixWords(uint32_t savedRegisters) {
  return 2 + 2 * savedRegisters + kXenosSubmitFenceWords;
}

/* The most words a submission may have. displayStateWords is what initDisplayState wrote at the start, counted
   there; 0 means not counted, and then the limit is kXenosCheckMaxWords, as before A1. */
static inline uint32_t xenosSubmitLimit(uint32_t ringWords, uint32_t savedRegisters, uint32_t displayStateWords) {
  uint32_t fixed, room;
  if (displayStateWords == 0) {
    return kXenosCheckMaxWords;
  }
  fixed = kXenosSubmitPrefixWords + xenosSubmitSuffixWords(savedRegisters) + displayStateWords;
  if (fixed + 1 >= ringWords) {
    return 0;
  }
  room = ringWords - 1 - fixed;
  return room < kXenosCheckLimitWords ? room : kXenosCheckLimitWords;
}

/* Free ring words between the write pointer and the command processor's read pointer (ringWords a power of 2). */
static inline uint32_t xenosRingRoom(uint32_t ringWords, uint32_t readPointer, uint32_t writePointer) {
  return (readPointer - writePointer - 1) & (ringWords - 1);
}

#endif
