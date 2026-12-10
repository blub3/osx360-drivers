#!/usr/bin/env python3
"""obs-mode-check.py OTOOL_TV_OUTPUT [END_HEX]: the observer's code runs in 64-bit mode (the waiting thread's
MSR 0x9000000002003000, SF set) although it is compiled as 32-bit code (platform, 2026-12-10, d19).

In 64-bit mode the low 32 bits of every result are those of 32-bit mode; the mode matters only for effective
addresses, CTR/LR branch targets and the CTR test of bdnz/bdz, CR0 of record forms (an instruction ending in
'.'), CA/OV and their users, and compares with L=1. So this check (a) refuses any instruction outside a known
list (no record form, no carry or overflow user, no 64-bit compare, no CTR-decrementing branch, no division),
(b) refuses any rlwinm whose mask wraps (it would copy the word into the upper half), and (c) follows, block by
block, which registers are known to hold zero in their upper half, and refuses any load, store, dcbf or mtctr
whose address register or source is not known to. At each branch target every register but r1 and r30 is
reset to unknown. The entry has r1 and r3 from the stub (lis/addi of addresses below 2 GiB).

Input: `otool -tv xenon_hw_obs.o` (G5). END_HEX: the end of the copied code (default 10c8, xhw_obs_end).
Prints PASS or the offending instructions. Bounds of sums (no carry beyond bit 31) are not checked here: they
follow from the arm's checks (every address below 512 MiB) and the code's loop bounds.
"""
import re
import sys

KNOWN = {'lwz', 'lbz', 'lhz', 'stw', 'sth', 'stwu', 'stmw', 'dcbf', 'mtspr', 'bctr', 'sync', 'mftb', 'li',
         'addi', 'add', 'subf', 'neg', 'mulli', 'mullw', 'rlwinm', 'srw', 'srawi', 'xor', 'or', 'and',
         'cmpw', 'cmpwi', 'cmplw', 'cmplwi', 'b', 'beq', 'bne', 'blt', 'ble', 'bgt', 'bge'}


def imm(s):
    v = int(s, 16) if s.startswith('0x') else int(s)
    return v - 0x10000 if v >= 0x8000 else v


def main():
    end = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x10c8
    code = []
    for line in open(sys.argv[1]):
        p = line.rstrip('\n').split('\t')
        if len(p) >= 2 and re.fullmatch(r'[0-9a-f]{8}', p[0]) and int(p[0], 16) < end:
            code.append((int(p[0], 16), p[1], p[2] if len(p) > 2 else ''))
    targets = set()
    for _, m, o in code:
        if m.startswith('b') and m != 'bctr' and o.split(',')[-1].startswith('0x'):
            targets.add(int(o.split(',')[-1], 16))
    zero = {}

    def reset():
        for r in range(32):
            zero['r%d' % r] = False
        zero['r1'] = zero['r30'] = True

    reset()
    zero['r3'] = True
    bad = []
    mem = re.compile(r'^(r\d+),(-?0x[0-9a-f]+|\d+)\((r\d+)\)$')
    for a, m, o in code:
        if a in targets:
            reset()
        ops = o.split(',')
        if m.rstrip('-+') not in KNOWN:
            bad.append((a, m, o, 'instruction not in the list'))
            continue
        m = m.rstrip('-+')
        if m in ('lwz', 'lbz', 'lhz', 'stw', 'sth', 'stwu', 'stmw'):
            g = mem.match(o)
            if not zero[g.group(3)]:
                bad.append((a, m, o, 'address register'))
            if m in ('lwz', 'lbz', 'lhz'):
                zero[g.group(1)] = True
        elif m == 'dcbf':
            if ops[0] != '0' or not zero[ops[1]]:
                bad.append((a, m, o, 'address register'))
        elif m == 'mtspr':
            if not zero[ops[1]]:
                bad.append((a, m, o, 'CTR source'))
        elif m in ('bctr', 'sync') or m.startswith('b') or m.startswith('cmp'):
            pass
        elif m == 'rlwinm':
            if int(ops[3], 0) > int(ops[4], 0):
                bad.append((a, m, o, 'wrapping mask'))
            zero[ops[0]] = int(ops[3], 0) <= int(ops[4], 0)
        elif m == 'srw':
            zero[ops[0]] = True
        elif m == 'li':
            zero[ops[0]] = imm(ops[1]) >= 0
        elif m in ('addi', 'mulli'):
            zero[ops[0]] = zero[ops[1]] and imm(ops[2]) >= 0
        elif m in ('add', 'mullw', 'xor', 'or'):
            zero[ops[0]] = zero[ops[1]] and zero[ops[2]]
        elif m == 'and':
            zero[ops[0]] = zero[ops[1]] or zero[ops[2]]
        else:   # subf, neg, srawi, mftb
            zero[ops[0]] = False
    print('%d instructions, %d branch targets' % (len(code), len(targets)))
    for b in bad:
        print('FAIL %04x %s %s (%s)' % b)
    print('PASS' if not bad else 'FAIL: %d' % len(bad))
    return 0 if not bad else 1


sys.exit(main())
