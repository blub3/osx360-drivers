/*
 * test-wait-again.c (decision 67, 2026-12-26): the host test of libxenos' xenos_wait loop (xenos_types.h,
 * xenos_wait_again): after kIOReturnAborted (a signal in XenosGPU 0.0.6d7's interruptible fence sleep) the wait goes on
 * for the rest of its time limit. A fake kernel answers from a script; a fake clock moves by what each answer says.
 *   cc -std=c99 -Wall -Wextra -o test-wait-again test-wait-again.c && ./test-wait-again
 */
#include "../../libxenos/xenos_types.h"
#include <stdio.h>

#define ABORTED 0xe00002ebu
#define TIMEOUT 0xe00002d6u
#define LOST    0xe00002edu

typedef struct { uint32_t answer, spentMS, completed, elapsedUS; } Step;
static const Step *gScript;
static unsigned gSteps, gCalls;
static uint32_t gAsked[2000];
static uint64_t gClockUS;

static int fakeOnce(void *user, uint32_t sequence, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsedUS) {
  const Step *step = &gScript[gCalls < gSteps ? gCalls : gSteps - 1];
  (void)user; (void)sequence;
  if (gCalls < 2000) gAsked[gCalls] = timeoutMS;
  gCalls++;
  gClockUS += (uint64_t)step->spentMS * 1000;
  *completed = step->completed;
  *elapsedUS = step->elapsedUS;
  return (int)step->answer;
}
static uint64_t fakeNow(void) { return gClockUS; }

static unsigned checks, failures;
static void check(int ok, const char *what) {
  checks++;
  if (!ok) failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static int run(const Step *script, unsigned steps, uint32_t timeoutMS, uint32_t *completed, uint32_t *elapsed) {
  gScript = script; gSteps = steps; gCalls = 0; gClockUS = 5000000;
  return xenos_wait_again(NULL, fakeOnce, fakeNow, 7, timeoutMS, completed, elapsed);
}

int main(void) {
  uint32_t completed = 0, elapsed = 0;
  int kr;
  {
    const Step s[] = { { 0, 3, 7, 3100 } };
    kr = run(s, 1, 2000, &completed, &elapsed);
    check(kr == 0 && gCalls == 1 && completed == 7 && elapsed == 3100 && gAsked[0] == 2000,
          "no signal: one wait, the kernel's answer and elapsedUS unchanged");
  }
  {
    const Step s[] = { { TIMEOUT, 2000, 5, 2000000 } };
    kr = run(s, 1, 2000, &completed, &elapsed);
    check((uint32_t)kr == TIMEOUT && gCalls == 1 && elapsed == 2000000, "the time limit without a signal: as before");
  }
  {
    const Step s[] = { { ABORTED, 300, 5, 300000 }, { 0, 20, 7, 20000 } };
    kr = run(s, 2, 2000, &completed, &elapsed);
    check(kr == 0 && gCalls == 2 && completed == 7, "a signal, then the fence: success");
    check(gAsked[1] == 1700, "the second wait gets the rest of the limit (2000 - 300 ms)");
    check(elapsed == 320000, "elapsedUS after a signal: the whole time by the process's clock");
  }
  {
    const Step s[] = { { ABORTED, 900, 5, 0 }, { ABORTED, 900, 5, 0 }, { TIMEOUT, 200, 6, 0 } };
    kr = run(s, 3, 2000, &completed, &elapsed);
    check((uint32_t)kr == TIMEOUT && gCalls == 3 && gAsked[1] == 1100 && gAsked[2] == 200 && completed == 6,
          "two signals, then the rest runs out: the time limit");
  }
  {
    const Step s[] = { { ABORTED, 2500, 5, 0 }, { TIMEOUT, 0, 5, 0 } };
    kr = run(s, 2, 2000, &completed, &elapsed);
    check((uint32_t)kr == TIMEOUT && gCalls == 2 && gAsked[1] == 0,
          "a signal after the limit was spent: one look of 0 ms, then the time limit");
  }
  {
    const Step s[] = { { ABORTED, 10, 5, 0 }, { LOST, 0, 5, 0 } };
    kr = run(s, 2, 2000, &completed, &elapsed);
    check((uint32_t)kr == LOST && gCalls == 2, "a signal, then a lost GPU: the loss");
  }
  {
    const Step s[] = { { ABORTED, 0, 5, 0 } };
    kr = run(s, 1, 2000, &completed, &elapsed);
    check((uint32_t)kr == ABORTED && gCalls == kXenosWaitAgainMost,
          "signals for ever with a clock that stands: at most 1000 waits, then the abort");
  }
  printf("test-wait-again: %u checks, %u failed: %s\n", checks, failures, failures ? "FAIL" : "PASS");
  return failures != 0;
}
