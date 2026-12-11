#!/usr/bin/env python3
"""lt-check.py LT_HEX TIGER_HEX: test (C)'s take loop against Tiger's, word by word (platform, 2026-12-11, d21).

LT_HEX: `otool -t xenon_hw_lt.o`; TIGER_HEX: `otool -t mach_kernel.tiger` (def99c6e), at least 0x9d960 to 0x9da3c.
Each of our words is paired with Tiger's at hw_rem_map's 64-bit place (take 0x9d960 to 0x9d99c, wait 0x9da24 to
0x9da38). 'same' must be the identical word; 'branch' the same opcode, BO and BI (the upper 16 bits; the targets
differ with the layout); 'b' an unconditional branch both; 'ours' a documented difference (xenon_hw_lt.h).
Prints the table and PASS, or FAIL with the rows that do not hold.
"""
import sys

PAIRS = [  # (our offset, Tiger's address or None, kind, note); d21 with the control and the inside word
    (0x68, 0x9d960, 'ours', 'our lock word address (Tiger: li r9,0x5180)'),
    (0x6c, 0x9d964, 'same', 'sync'),
    (0x70, 0x9d968, 'same', 'lwarx r5,0,r9'),
    (0x74, 0x9d96c, 'same', 'rldicl r23,r23,0,16'),
    (0x78, 0x9d970, 'same', 'or. r5,r5,r5'),
    (0x7c, 0x9d974, 'same', 'li r5,1'),
    (0x80, 0x9d978, 'branch', 'bne-- to the wait'),
    (0x84, 0x9d97c, 'same', 'stwcx. r5,0,r9 (_xhw_lt_take; the control copies stw r5,0(r9) here)'),
    (0x88, 0x9d980, 'branch', 'bne-- back (ours through the fail count)'),
    (0x8c, 0x9d984, 'ours', 'isync (Tiger: tlbie r23)'),
    (0x90, 0x9d988, 'ours', 'takes++ (Tiger: eieio)'),
    (0x94, 0x9d98c, 'ours', 'the inside word: lwz (Tiger: tlbsync)'),
    (0x98, None, 'ours', 'addic (CA = inside word not 0)'),
    (0x9c, None, 'ours', 'addze (inside count += CA)'),
    (0xa0, None, 'ours', 'li 1'),
    (0xa4, None, 'ours', 'stw: inside word 1'),
    (0xa8, None, 'ours', 'the counter: lwz'),
    (0xac, None, 'ours', 'addi'),
    (0xb0, None, 'ours', 'xor'),
    (0xb4, None, 'ours', 'or'),
    (0xb8, None, 'ours', 'stw'),
    (0xbc, None, 'ours', 'li 0'),
    (0xc0, None, 'ours', 'stw: inside word 0'),
    (0xc4, 0x9d990, 'ours', 'sync (Tiger: ptesync)'),
    (0xc8, 0x9d994, 'same', 'li r0,0'),
    (0xcc, 0x9d998, 'same', 'rlwinm r2,r21,28,29,31'),
    (0xd0, 0x9d99c, 'ours', 'stw r0,0(r9) (Tiger: stw r0,0x5180(0))'),
    (0xdc, None, 'ours', 'waits++'),
    (0xe0, 0x9da24, 'ours', 'our kill word address (Tiger: li r5,0x5300)'),
    (0xe4, 0x9da28, 'same', 'stwcx. r5,0,r5 (the kill; _xhw_lt_kill)'),
    (0xe8, 0x9da2c, 'same', 'lwz r5,0(r9)'),
    (0xec, 0x9da30, 'same', 'or. r5,r5,r5'),
    (0xf0, 0x9da34, 'branch', 'beq++ to the lwarx'),
    (0xf4, 0x9da38, 'b', 'b to the lwz'),
]


def words(path):
    w = {}
    for line in open(path):
        p = line.split()
        if len(p) >= 2 and len(p[0]) == 8:
            try:
                a = int(p[0], 16)
                for i, x in enumerate(p[1:5]):
                    w[a + 4 * i] = int(x, 16)
            except ValueError:
                pass
    return w


def main():
    ours, tiger = words(sys.argv[1]), words(sys.argv[2])
    bad = 0
    for o, t, kind, note in PAIRS:
        a = ours.get(o)
        b = tiger.get(t) if t is not None else None
        if kind == 'same':
            ok = a is not None and a == b
        elif kind == 'branch':
            ok = a is not None and b is not None and (a >> 16) == (b >> 16) and (a >> 26) == 16
        elif kind == 'b':
            ok = a is not None and b is not None and (a >> 26) == 18 and (b >> 26) == 18 and (a & 3) == (b & 3)
        else:
            ok = a is not None
        bad += 0 if ok else 1
        print('%04x %08x  %s  %-6s %-4s %s' % (o, a or 0, ('%05x %08x' % (t, b)) if b is not None else ' ' * 14,
                                               kind, 'ok' if ok else 'BAD', note))
    print('PASS' if bad == 0 else 'FAIL, %d rows' % bad)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
