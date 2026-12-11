#!/usr/bin/env python3
"""lmab-check.py XHW_TEST_OUT KDIS KHEX SDIS: d24's parts A and B against Tiger's kernel (platform, 2026-12-11).

XHW_TEST_OUT: the host test's output (its LMA, LMB and LMW lines).
KDIS: `otool -tv mach_kernel.tiger` (def99c6e), at least 0x9d400 to 0xa2e40; KHEX: `otool -t` of the same.
SDIS: `otool -tv` of all LMA words, then all LMB words (each in the test's order), assembled with `.long` on the G5 (`as -arch ppc64`).
Checks, and prints each with PASS or FAIL:
  A1. each wait loop in the kernel: "li rK,0x5300; stwcx. rK,0,rK; lwz; or./rlwinm.; beq to the retry;
      b to its own lwz"; the retry a lwarx; the only branch into the loop's first word is the take's bne
      (at the four places, from li + 4) or, for the group lock, the bne after its lwarx at 0xa2e00;
  A2. A's stubs, decoded by otool: "or r1,r1,r1", Tiger's four words (byte-equal to the kernel's), a bne to
      the stub's lwz, "or r2,r2,r2", b to the kernel's retry: the only way out is through "or r2,r2,r2";
  B1. the B site: the word after the take's "bne" (after the stwcx.), not a branch; B's stub, decoded by otool:
      isync; ptesync; the site's word (byte-equal); b to the site + 4;
  W.  the LMW lines of value 0 at the A and B sites are the kernel's words; value 48's are "b" to the stubs.
"""
import re
import sys

fails = []


def check(ok, text):
    print(('PASS ' if ok else 'FAIL ') + text)
    if not ok:
        fails.append(text)


def load_dis(path):
    d = {}
    for line in open(path):
        m = re.match(r'^([0-9a-f]{8}|[0-9a-f]{16})\s+(\S+)\s*(.*)$', line.strip())
        if m:
            d[int(m.group(1), 16)] = (m.group(2), m.group(3).strip())
    return d


def load_hex(path):
    d = {}
    for line in open(path):
        p = line.split()
        if len(p) >= 2 and re.match(r'^[0-9a-f]{8}$', p[0]):
            for i, w in enumerate(p[1:]):
                if re.match(r'^[0-9a-f]{8}$', w):
                    d[int(p[0], 16) + 4 * i] = int(w, 16)
    return d


def target(ops):
    m = re.search(r'0x([0-9a-f]+)\s*$', ops)
    return int(m.group(1), 16) if m else None


def btarget(addr, word):
    off = word & 0x03FFFFFC
    if off & 0x02000000:
        off -= 0x04000000
    return (addr + off) & 0xFFFFFFFF


def stubdis(i0, sa, n):
    """SDIS words i0.. as at stub address sa: a relative branch's target moved from the .o's offset to sa."""
    out = []
    for i in range(n):
        off, op, ops = sd[i0 + i]
        tg = target(ops)
        if op.startswith('b') and tg is not None:
            ops = re.sub(r'0x[0-9a-f]+\s*$', '0x%x' % ((sa + 4 * i + tg - off) & 0xFFFFFFFF), ops)
        out.append((op, ops))
    return out


lines = [l.split() for l in open(sys.argv[1])]
kd, kh = load_dis(sys.argv[2]), load_hex(sys.argv[3])
sd = [(k, v[0], v[1]) for k, v in sorted(load_dis(sys.argv[4]).items())]   # (offset in the .o, op, operands)
lma, lmb, lmw = {}, {}, {}
for t in lines:
    if t and t[0] == 'LMA':
        lma.setdefault(int(t[1]), []).append((int(t[2], 16), int(t[3], 16)))
    elif t and t[0] == 'LMB':
        lmb.setdefault(int(t[1]), []).append((int(t[2], 16), int(t[3], 16)))
    elif t and t[0] == 'LMW':
        lmw.setdefault(int(t[1]), []).append((int(t[2]), int(t[3], 16), int(t[4], 16)))
check(sorted(lma) == [0, 1, 2, 3, 4] and all(len(v) == 8 for v in lma.values()), 'five A stubs of 8 words')
check(sorted(lmb) == [0, 1, 2, 3] and all(len(v) == 4 for v in lmb.values()), 'four B stubs of 4 words')
check(len(sd) == 5 * 8 + 4 * 4, 'SDIS has %d words (want 56)' % len(sd))
LI = [0x9d974, 0x9dc18, 0xa0350, 0xa2dac]
branches = {}
for a, (op, ops) in kd.items():
    if op.startswith('b') and not op.startswith(('bl', 'bctr', 'blr')) or op.startswith(('bne', 'beq', 'bge', 'blt', 'bgt', 'ble', 'bdnz')):
        tg = target(ops)
        if tg is not None:
            branches.setdefault(tg, []).append(a)
idx = 0
waits, retries = {}, {}
for k in range(5):
    st = lma[k]
    sa = st[0][0]
    # the wait loop is where A's stub's words 1-4 come from: find it by the LMW lines (value 16 sets a branch there)
    w = [x for x in lmw.get(16, []) if (x[0] == 0 if k == 4 else x[0] == [3, 4, 6, 8][k])]
    wa = (w[0][1] if k == 4 else w[4][1]) if w else None
    waits[k] = wa
    ins = [kd.get(wa + 4 * i, ('?', '')) for i in range(6)] if wa else []
    ok = (wa is not None and ins[0][0] == 'li' and ins[0][1].endswith(',0x5300') and ins[1][0] == 'stwcx.' and
          ins[2][0] == 'lwz' and ins[3][0] in ('or.', 'rlwinm.') and ins[4][0].startswith('beq') and
          ins[5][0] == 'b' and target(ins[5][1]) == wa + 8)
    retry = target(ins[4][1]) if ok else None
    retries[k] = retry
    ok = ok and kd.get(retry, ('?',))[0] == 'lwarx'
    into = sorted(branches.get(wa, [])) if wa else []
    want_from = [LI[k] + 4] if k < 4 else [a for a in into if 0xa2e00 <= a < 0xa2e20]
    ok = ok and into == want_from and len(into) == 1 and kd[into[0]][0].startswith('bne')
    inner = [a for t2 in range(wa + 4, wa + 24, 4) for a in branches.get(t2, []) if not (wa <= a < wa + 24)] if wa else ['?']
    check(ok and not inner, 'A1 wait loop %d at 0x%x: Tiger\'s shape, retry 0x%x (lwarx), entered only from 0x%x%s' %
          (k, wa or 0, retry or 0, into[0] if into else 0, '' if not inner else '; other entries %s' % inner))
    d = stubdis(idx, sa, 8)
    idx += 8
    ok = (d[0] == ('or', 'r1,r1,r1') and d[6] == ('or', 'r2,r2,r2') and d[5][0].startswith('bne') and
          target(d[5][1]) == sa + 12 and d[7][0] == 'b' and target(d[7][1]) == retry and
          all(st[1 + i][1] == kh.get(wa + 4 * i) for i in range(4)) and
          [x[0] for x in d[1:5]] == [x[0] for x in ins[:4]] and btarget(sa + 28, st[7][1]) == retry)
    check(ok, 'A2 stub %d at 0x%x: %s' % (k, sa, '; '.join('%s %s' % x for x in d)))
    out = [x for x in d if x[0].startswith('b')]
    check(len(out) == 2 and d[7][0] == 'b' and d[6] == ('or', 'r2,r2,r2'),
          'A2 stub %d: one way out (b after or r2,r2,r2); the bne stays inside' % k)
for k in range(4):
    st = lmb[k]
    sa = st[0][0]
    w = [x for x in lmw.get(32, []) if x[0] == [3, 4, 6, 8][k]]
    ba = w[5][1] if len(w) == 6 else None
    prev = kd.get(ba - 4, ('?', '')) if ba else ('?', '')
    before = [kd.get(a, ('?', ''))[0] for a in range(LI[k], ba, 4)] if ba else []
    ok = (ba is not None and prev[0].startswith('bne') and 'stwcx.' in before and not kd[ba][0].startswith('b') and
          before.count('bne-') + before.count('bne') + before.count('bne+') + before.count('bne--') +
          before.count('bne++') >= 2)
    d = stubdis(idx, sa, 4)
    idx += 4
    ok2 = (d[0][0] == 'isync' and d[1][0] == 'ptesync' and st[2][1] == kh.get(ba) and d[2][0] == kd[ba][0] and
           d[3][0] == 'b' and target(d[3][1]) == ba + 4)
    check(ok, 'B1 place %d: site 0x%x (%s %s) after the take\'s %s; words li..site: %s' %
          ([3, 4, 6, 8][k], ba or 0, kd.get(ba, ('?', ''))[0], kd.get(ba, ('?', ''))[1], prev[0], ' '.join(before)))
    check(ok2, 'B1 stub %d at 0x%x: %s' % (k, sa, '; '.join('%s %s' % x for x in d)))
    into = sorted(branches.get(ba, [])) if ba else []
    print('INFO B site 0x%x: branched to from %s' % (ba or 0, ['0x%x' % a for a in into] or 'nowhere'))
w0 = {(x[1]): x[2] for x in lmw.get(0, [])}
w48 = {(x[1]): x[2] for x in lmw.get(48, [])}
sites = [waits[k] for k in range(5)] + [x[1] for x in lmw.get(32, []) if True][5::6]
check(all(w0.get(a) == kh.get(a) for a in sites) and len(sites) == 9,
      'W value 0: the nine A and B sites hold the kernel\'s words')
stubs = [lma[k][0][0] for k in range(5)] + [lmb[k][0][0] for k in range(4)]
check(all((w48.get(a, 0) >> 26) == 18 and btarget(a, w48[a]) == s for a, s in zip(sites, stubs)),
      'W value 48: the nine sites branch to their stubs')
print('lmab-check: %s, %d failures' % ('FAIL' if fails else 'PASS', len(fails)))
sys.exit(1 if fails else 0)
