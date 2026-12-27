/*
 * xenos_types.h
 * libxenos: types shared by the host-testable parts and the Tiger client (GPU plan step 2.1).
 */

#ifndef xenos_types_h
#define xenos_types_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* GPU memory of one allocation, mapped uncached: word accesses only, no memcpy or memset (dcbz). */
typedef struct {
  uint32_t handle, gpu, size;
  volatile uint32_t *cpu;
} XenosBuffer;

typedef enum {
  XENOS_OK = 0,
  XENOS_ERROR_MEMORY,                /* no GPU memory, or a table is full */
  XENOS_ERROR_OVERFLOW,              /* more command words than a slot holds */
  XENOS_ERROR_REFUSED,               /* the address check refused the batch (see XenosRefusal) */
  XENOS_ERROR_TIMEOUT,               /* a fence did not complete in time */
  XENOS_ERROR_LOST,                  /* the GPU hung earlier in this boot */
  XENOS_ERROR_BUSY,                  /* the driver could not take the batch now */
  XENOS_ERROR_STATE,                 /* wrong order of calls */
  XENOS_ERROR_DRIVER                 /* anything else from the driver */
} XenosResult;

const char *xenos_result_name(XenosResult result);

/* Why the address check refused a batch: kXenosCheck*, packet index, offending value. */
typedef struct {
  uint32_t reason, word, detail;
} XenosRefusal;

/* Decision 67 (2026-12-26): xenos_wait's loop, without the kernel, so that a host test runs the same code. XenosGPU
   0.0.6d7 and later end a fence wait that a signal interrupts (the full screen's interruptible sleep) with
   kIOReturnAborted, 0xe00002eb. The loop waits again for the rest of the time limit, by this process's own clock
   (nowUS, microseconds); the signal's handler has run on the return to user space before the next wait, and a kill still
   ends the process. Without an abort the first answer and its elapsedUS are returned as the kernel gave them; after an
   abort elapsedUS is the whole time by nowUS. Once the limit is spent, one more wait of 0 ms looks at the fence
   (the kernel then does not sleep, so it cannot be aborted): its answer is the fence reached or the time limit. At most
   kXenosWaitAgainMost waits in all; then the last answer stands. */
#define kXenosWaitAborted   0xe00002ebu
#define kXenosWaitAgainMost 1000u
typedef int (*XenosWaitOnce)(void *user, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed,
                             uint32_t *elapsedUS);
typedef uint64_t (*XenosNowUS)(void);
static inline int xenos_wait_again(void *user, XenosWaitOnce once, XenosNowUS nowUS, uint32_t sequence,
                                   uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsedUS) {
  const uint64_t start = nowUS();
  uint32_t left = timeoutMS, waits = 0;
  for (;;) {
    const int kr = once(user, sequence, left, completed, elapsedUS);
    uint64_t spent;
    if ((uint32_t)kr != kXenosWaitAborted || ++waits >= kXenosWaitAgainMost) {
      if (waits > 0) {
        spent = nowUS() - start;
        *elapsedUS = spent > 0xffffffffu ? 0xffffffffu : (uint32_t)spent;
      }
      return kr;
    }
    spent = (nowUS() - start) / 1000;    /* milliseconds */
    left = spent >= timeoutMS ? 0 : timeoutMS - (uint32_t)spent;
  }
}

#ifdef __cplusplus
}
#endif

#endif
