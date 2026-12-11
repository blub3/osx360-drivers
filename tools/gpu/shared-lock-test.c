/*
 * shared-lock-test: XenosGPU b23's own copy of the shared cursor lock (XenosGPU/src/XenosSharedLock.h) against the system's
 * ev_try_lock and ev_unlock (IOKit, the same code as Tiger's: xnu-792.24.17 iokit/IOKit/ppc/IOSharedLockImp.h), on a
 * PowerPC Mac with more than one processor (the G5). THREADS threads take one lock word ROUNDS times each; thread k uses
 * our try and release when k is even, the system's when k is odd, and a quarter of all takes mix them (ours to take, the
 * system's to release, or the other way). The system's user-space take writes -1 (Tiger's commpage, xnu-792.24.17
 * osfmk/ppc/commpage/spinlocks.s: "0==free and -1==locked"), the kernel's and ours write 1: only 0 against not 0 matters.
 * Inside the lock each thread checks that nobody else is inside and adds 1 to two
 * plain counters. The system's user-space take writes -1 (Tiger's commpage, xnu-792.24.17
 * osfmk/ppc/commpage/spinlocks.s: "0==free and -1==locked"), the kernel's and ours write 1: only 0 against not 0 matters. PASS: both counters equal THREADS x ROUNDS, nobody else was ever seen inside, the word is 0 at the end,
 * and a try on a held word returns 0 without changing it. Then the positive control (decision 31): the same run with
 * every thread using a broken take (a plain read, then a plain store of 1, no reservation) must lose: counters short of
 * THREADS x ROUNDS or somebody seen inside. The program says PASS only if our run is exact and the control loses.
 * Host only; never run on the Xbox.
 *   gcc -O2 -Wall -I XenosGPU/src -o shared-lock-test tools/gpu/shared-lock-test.c -framework IOKit -lpthread
 *   ./shared-lock-test [THREADS [ROUNDS]]
 */
#include "XenosSharedLock.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

extern int ev_try_lock(volatile int *l);     /* IOKit; boolean_t */
extern void ev_unlock(volatile int *l);

static volatile int word;
static int broken;                           /* the control: every thread takes without a reservation */

static int brokenTryLock(volatile int *l) {    /* a read, a short wait, a plain store: no reservation */
  volatile int spin;
  if (*l != 0) return 0;
  for (spin = 0; spin < 8; spin++) {}
  *l = 1;
  return 1;
}
static volatile int inside;
static unsigned long counterA, counterB, rounds;
static volatile unsigned long intruders;

static void *worker(void *arg) {
  unsigned long k = (unsigned long)arg, i;
  for (i = 0; i < rounds; i++) {
    int oursTake = (k & 1) == 0, oursGive = oursTake;
    if ((i & 3) == 3) oursGive = !oursGive;
    for (;;) {
      if (broken ? brokenTryLock(&word) : oursTake ? xenosSharedTryLock(&word) : ev_try_lock(&word)) break;
    }
    if (inside != 0) intruders++;
    inside = 1;
    {                                        /* read, wait a little, write: a second thread inside loses a count */
      unsigned long a = counterA;
      volatile int spin;
      for (spin = 0; spin < 8; spin++) {}
      counterA = a + 1;
    }
    counterB++;
    inside = 0;
    if (oursGive) xenosSharedUnlock(&word); else ev_unlock(&word);
  }
  return NULL;
}

int main(int argc, char **argv) {
  unsigned long threads = argc > 1 ? strtoul(argv[1], NULL, 10) : 4, k;
  pthread_t t[64];
  int failures = 0;
  rounds = argc > 2 ? strtoul(argv[2], NULL, 10) : 2000000;
  if (threads < 2 || threads > 64) return 2;
  word = 1;
  if (xenosSharedTryLock(&word) != 0 || word != 1) { printf("FAIL: our try on a held word\n"); failures++; }
  if (ev_try_lock(&word) != 0 || word != 1) { printf("FAIL: the system's try on a held word\n"); failures++; }
  xenosSharedUnlock(&word);
  if (word != 0) { printf("FAIL: our release\n"); failures++; }
  if (!ev_try_lock(&word) || word == 0) { printf("FAIL: the system's take\n"); failures++; }
  printf("the system's take writes %d (Tiger's commpage: -1; the kernel's copy: 1; both mean held)\n", word);
  if (xenosSharedTryLock(&word) != 0 || word == 0) { printf("FAIL: our try on a word the system holds\n"); failures++; }
  xenosSharedUnlock(&word);
  if (!xenosSharedTryLock(&word) || word != 1) { printf("FAIL: our take\n"); failures++; }
  ev_unlock(&word);
  for (k = 0; k < threads; k++) pthread_create(&t[k], NULL, worker, (void *)k);
  for (k = 0; k < threads; k++) pthread_join(t[k], NULL);
  if (counterA != threads * rounds || counterB != threads * rounds) {
    printf("FAIL: counters %lu %lu, expected %lu\n", counterA, counterB, threads * rounds); failures++;
  }
  if (intruders) { printf("FAIL: %lu times somebody else was inside\n", intruders); failures++; }
  if (word != 0) { printf("FAIL: the word is %d at the end\n", word); failures++; }
  printf("ours and the system's: %s (%lu threads x %lu rounds, counters %lu %lu, %lu intruders)\n", failures ? "FAIL" : "exact",
         threads, rounds, counterA, counterB, intruders);
  {
    unsigned long expected = threads * rounds;
    broken = 1;
    counterA = counterB = 0;
    intruders = 0;
    word = 0;
    for (k = 0; k < threads; k++) pthread_create(&t[k], NULL, worker, (void *)k);
    for (k = 0; k < threads; k++) pthread_join(t[k], NULL);
    printf("control, broken take: counters %lu %lu of %lu (%lu lost), %lu intruders: %s\n", counterA, counterB, expected,
           expected - (counterA < counterB ? counterA : counterB), intruders,
           (counterA != expected || counterB != expected || intruders) ? "lost, as it must" : "NOT LOST: the test cannot see a loss");
    if (counterA == expected && counterB == expected && !intruders) failures++;
  }
  printf("shared-lock-test: %s\n", failures ? "FAIL" : "PASS");
  return failures != 0;
}
