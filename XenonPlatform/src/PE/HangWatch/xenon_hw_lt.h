/*
 * xenon_hw_lt.h: test (C)'s take loop (XenonPlatform 0.0.5d21, docs/platform-log.md entry "d21"). One text,
 * used by the kernel's copy (xenon_hw_lt.c) and by the G5 reference run (tools/host/hangwatch/xhw-lt-g5.c), so
 * that both run the same instruction words.
 *
 * Tiger's take and release of the TLB lock at 0x5180, instruction for instruction as at hw_rem_map's 64-bit
 * place (0x9d960 to 0x9d99c, its wait at 0x9da24; mach_kernel.tiger def99c6e, otool -tv), on words of our own:
 *
 *   Tiger                         here                          why it differs
 *   li     r9,0x5180              ori    r9,r16,0               our lock word's address (r16)
 *   sync                          sync
 *   lwarx  r5,0,r9                lwarx  r5,0,r9
 *   rldicl r23,r23,0,16           rldicl r23,r23,0,16           (Tiger's tlbie operand; kept, not used)
 *   or.    r5,r5,r5               or.    r5,r5,r5
 *   li     r5,1                   li     r5,1
 *   bne--  wait                   bne--  wait
 *   stwcx. r5,0,r9                stwcx. r5,0,r9
 *   bne--  lwarx                  bne--  fail                   fail: one count (r15), then to the lwarx
 *   tlbie  r23                    isync                         the counter's load not before the take
 *   eieio                         takes++ (r12); the counter:   the critical section: a lost update is a
 *   tlbsync                         load, +1, two more,           double take
 *   ptesync                         store; sync                 sync stands where Tiger has ptesync
 *   li     r0,0                   li     r0,0
 *   rlwinm r2,r21,28,29,31        rlwinm r2,r21,28,29,31        (Tiger's; kept, not used)
 *   stw    r0,0x5180(0)           stw    r0,0(r9)               the release
 *   (the next take)               bdnz   (the next take)
 * wait:                         wait:  waits++ (r14)
 *   li     r5,0x5300              ori    r5,r17,0               our kill word's address (r17)
 *   stwcx. r5,0,r5                stwcx. r5,0,r5                drops the reservation (XHW_LT_F_NOKILL: nop)
 *   lwz    r5,0(r9)               lwz    r5,0(r9)
 *   or.    r5,r5,r5               or.    r5,r5,r5
 *   beq++  lwarx                  beq++  lwarx
 *   b      lwz                    b      lwz
 *
 * The branch hints are Tiger's: bne-- is "bc 6,2" (0x40c2....), beq++ is "bc 15,2" (0x41e2....).
 * In: r10 the counter's address, r12/r14/r15 the counts, r16 the lock word's, r17 the kill word's, CTR the
 * takes to do. Also changes r0, r2, r5, r6, r7, r9, r23, cr0. Falls out at label 6. Local labels 3 to 8.
 * KILL is the wait's kill: "stwcx. r5,0,r5\n" (Tiger's), with a label before it in the kernel's copy.
 */
#ifndef XENON_HW_LT_H
#define XENON_HW_LT_H

#define XHW_LT_CORE(KILL) \
    "3:  ori     r9,r16,0\n" \
    "    sync\n" \
    "4:  lwarx   r5,0,r9\n" \
    "    .long   0x7af70400\n" \
    "    or.     r5,r5,r5\n" \
    "    li      r5,1\n" \
    "    bc      6,2,7f\n" \
    "    stwcx.  r5,0,r9\n" \
    "    bc      6,2,8f\n" \
    "    isync\n" \
    "    addi    r12,r12,1\n" \
    "    lwz     r6,0(r10)\n" \
    "    addi    r6,r6,1\n" \
    "    xor     r7,r6,r6\n" \
    "    or      r6,r6,r7\n" \
    "    stw     r6,0(r10)\n" \
    "    sync\n" \
    "    li      r0,0\n" \
    "    rlwinm  r2,r21,28,29,31\n" \
    "    stw     r0,0(r9)\n" \
    "    bdnz    3b\n" \
    "    b       6f\n" \
    "7:  addi    r14,r14,1\n" \
    "    ori     r5,r17,0\n" \
    KILL \
    "5:  lwz     r5,0(r9)\n" \
    "    or.     r5,r5,r5\n" \
    "    bc      15,2,4b\n" \
    "    b       5b\n" \
    "8:  addi    r15,r15,1\n" \
    "    b       4b\n" \
    "6:\n"

#endif
