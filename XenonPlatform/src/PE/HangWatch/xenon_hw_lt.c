/*
 * xenon_hw_lt.c: test (C)'s code, copied to XHW_OBS_CODE behind the observer's stub (r3 = XHW_LT_BLOCK)
 * and entered from the release loop's dispatch, by each of two or three of PIR 3, 4, 5, in real mode with
 * the waiting thread's MSR (64-bit, EE off). XenonPlatform 0.0.5d21; docs/platform-log.md, entry "d21".
 *
 * Hand-written, so that the take is Tiger's, word for word (xenon_hw_lt.h). It needs no stack and calls
 * nothing; every branch is relative, so the copy runs anywhere. Every address it uses comes from a lwz of
 * the block (zero in the upper half) or from r3 (the stub's lis/addi, below 2 GiB) plus a small offset, so
 * 64-bit mode changes no address; or. after lwz/lwarx tests the zero-extended word; bdnz counts a CTR set
 * from a small positive number (tools/host/hangwatch/lt-check.py checks the words).
 *
 *   entry:  medium thread priority (or 2,2,2, as Tiger's processors run), own slot = block + 0x200 + PIR*0x80,
 *           the addresses and the block count from the header, the counts 0, the time base, started = 1;
 *   blocks: 65536 takes (XHW_LT_CORE), then takes, waits, fails, inside and the blocks left to the slot; a stop word
 *           (the kernel's, at shutdown or "xhwbeat locktest 0") ends early;
 *   end:    the time base, done = 1, sync; own mailbox 0, sync; back to the waiting loop, which sets the
 *           waiting thread's priority again at 0x60.
 */
#ifndef XHW_HOST_TEST

#include "xenon_hw.h"
#include "xenon_hw_lt.h"

#define XHW_LT_S(x)   #x
#define XHW_LT_STR(x) XHW_LT_S(x)

__asm__ (
    "    .text\n"
    "    .align  2\n"
    "    .globl  _xhw_lt_main\n"
    "_xhw_lt_main:\n"
    "    or      r2,r2,r2\n"
    "    mfspr   r24,1023\n"
    "    rlwinm  r18,r24,7,18,24\n"
    "    addi    r18,r18," XHW_LT_STR(XHW_LT_SLOTS) "\n"
    "    add     r18,r18,r3\n"
    "    stw     r24," XHW_LT_STR(XHW_LT_S_PIR) "(r18)\n"
    "    lwz     r16," XHW_LT_STR(XHW_LT_O_LOCK) "(r3)\n"
    "    lwz     r10," XHW_LT_STR(XHW_LT_O_COUNTER) "(r3)\n"
    "    lwz     r17," XHW_LT_STR(XHW_LT_O_KILL) "(r3)\n"
    "    lwz     r19," XHW_LT_STR(XHW_LT_O_BLOCKS) "(r3)\n"
    "    li      r12,0\n"
    "    li      r14,0\n"
    "    li      r15,0\n"
    "    li      r11,0\n"
    "1:  mftbu   r25\n"
    "    mftb    r26\n"
    "    mftbu   r27\n"
    "    cmpw    r25,r27\n"
    "    bne     1b\n"
    "    stw     r25," XHW_LT_STR(XHW_LT_S_TB0U) "(r18)\n"
    "    stw     r26," XHW_LT_STR(XHW_LT_S_TB0L) "(r18)\n"
    "    li      r0,1\n"
    "    stw     r0," XHW_LT_STR(XHW_LT_S_STARTED) "(r18)\n"
    "    sync\n"
    "2:  lis     r0,1\n"
    "    mtctr   r0\n"
    XHW_LT_CORE("    .globl  _xhw_lt_take\n"
                "_xhw_lt_take:\n"
                "    stwcx.  r5,0,r9\n",
                "    .globl  _xhw_lt_kill\n"
                "_xhw_lt_kill:\n"
                "    stwcx.  r5,0,r5\n")
    "    stw     r12," XHW_LT_STR(XHW_LT_S_TAKES) "(r18)\n"
    "    stw     r14," XHW_LT_STR(XHW_LT_S_WAITS) "(r18)\n"
    "    stw     r15," XHW_LT_STR(XHW_LT_S_FAILS) "(r18)\n"
    "    stw     r11," XHW_LT_STR(XHW_LT_S_INSIDE) "(r18)\n"
    "    addi    r19,r19,-1\n"
    "    stw     r19," XHW_LT_STR(XHW_LT_S_LEFT) "(r18)\n"
    "    lwz     r0," XHW_LT_STR(XHW_LT_O_STOP) "(r3)\n"
    "    cmpwi   cr1,r0,0\n"
    "    bne     cr1,9f\n"
    "    cmpwi   r19,0\n"
    "    bne     2b\n"
    "9:  mftbu   r25\n"
    "    mftb    r26\n"
    "    mftbu   r27\n"
    "    cmpw    r25,r27\n"
    "    bne     9b\n"
    "    stw     r25," XHW_LT_STR(XHW_LT_S_TB1U) "(r18)\n"
    "    stw     r26," XHW_LT_STR(XHW_LT_S_TB1L) "(r18)\n"
    "    li      r0,1\n"
    "    stw     r0," XHW_LT_STR(XHW_LT_S_DONE) "(r18)\n"
    "    sync\n"
    "    lwz     r5," XHW_LT_STR(XHW_LT_O_MAILBOX) "(r3)\n"
    "    rlwinm  r6,r24,2,27,29\n"
    "    li      r0,0\n"
    "    stwx    r0,r5,r6\n"
    "    sync\n"
    "    lwz     r5," XHW_LT_STR(XHW_LT_O_LOOP) "(r3)\n"
    "    mtctr   r5\n"
    "    bctr\n"
    "    .globl  _xhw_lt_end\n"
    "_xhw_lt_end:\n"
);

#endif
