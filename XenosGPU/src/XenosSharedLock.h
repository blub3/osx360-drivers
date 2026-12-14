//
// XenosSharedLock.h
// XenosGPU b23 (C-05, docs/gpu-c05-boot-plan.md, section 6.1): IOFramebuffer's shared cursor lock (cursorSema) taken and
// given back by XenosGPU's own code, so that XenosGPU imports neither _ev_try_lock nor _ev_unlock. No kext of the boot
// mkext imports them, and a kext in the mkext may not import what none of them does (CLAUDE.md, section 12).
//
// The same instructions on the same word as Tiger's own (xnu-792.24.17, iokit/IOKit/ppc/IOSharedLockImp.h, _ev_try_lock and
// _ev_unlock; public source): the word is 0 when free and 1 when held; a try reads it first and gives up if it is held, then
// lwarx / stwcx. of 1 and isync; on a held word the reservation is killed with a stwcx. to a word of our own (Tiger's code
// uses its red zone); the release is sync, then a store of 0. WindowServer, in user space, takes the same word through the
// commpage, which writes -1 (xnu-792.24.17 osfmk/ppc/commpage/spinlocks.s: "0==free and -1==locked"); the kernel's copy and
// this one write 1. All of them read any value but 0 as held. WindowServer and IOFramebuffer take the same word with their
// own copies of that code, so this copy must agree with it exactly. Plain C with GCC inline assembly, PowerPC only; the
// G5 test tools/gpu/shared-lock-test.c runs it against the system's ev_try_lock from several threads.
// The two addresses use the "b" constraint: a base register of lwarx and stwcx. must not be r0 (read as 0).
//
#ifndef XenosSharedLock_h
#define XenosSharedLock_h

// 1 if the lock was free and is now held by the caller; 0 if it was held (nothing changed).
static inline int xenosSharedTryLock(volatile int *word) {
  int seen;
  int one = 1;
  int scratch = 0;
  if (*word != 0) return 0;
  __asm__ __volatile__(
    "1:  lwarx   %[seen],0,%[addr]\n"
    "    cmpwi   %[seen],0\n"
    "    bne-    2f\n"
    "    stwcx.  %[one],0,%[addr]\n"
    "    bne-    1b\n"
    "    isync\n"
    "    b       3f\n"
    "2:  stwcx.  %[seen],0,%[own]\n"   // kill the reservation on a word of our own
    "3:\n"
    : [seen] "=&r" (seen), "+m" (*word), "+m" (scratch)
    : [addr] "b" (word), [one] "r" (one), [own] "b" (&scratch)
    : "cr0", "memory");
  return seen == 0;
}

// Gives the lock back: everything written while it was held is visible before the word is 0 again.
static inline void xenosSharedUnlock(volatile int *word) {
  __asm__ __volatile__("sync" : : : "memory");
  *word = 0;
}

#endif
