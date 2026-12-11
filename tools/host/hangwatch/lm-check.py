#!/usr/bin/env python3
"""lm-check.py XHW_TEST_OUT KDIS KHEX SDIS: the d22 lock marks against Tiger's kernel (platform, 2026-12-11).

XHW_TEST_OUT: the host test's output (its LM and LMSPAN lines: our stubs and our copy of Tiger's words).
KDIS: `otool -tv mach_kernel.tiger` (def99c6e), at least 0x9d400 to 0xa2e40; KHEX: `otool -t` of the same.
SDIS: `otool -tv` of our stub words assembled with `.long` on the G5 (`as -arch ppc64`), in LM order.
Checks, and prints each with PASS or FAIL:
  A. all eight places: "li rD,0x1" with the owner table's rD; the lwarx and the stwcx. around it; the release
     "stw rZ,0x5180(0)" after it, with "li rZ,0x0" between: every release stores 0;
  B. the four marked places: our copy of Tiger's words, li to release, equals the kernel's, word by word;
  C. the stubs, decoded by otool: the take's (mfspr rD,sprg0; ori rD,rD,place<<4|1; b li+4: the bne to the
     wait follows), the sync stub (mfspr; ori |2; stw 0x5180(0); tlbsync; Tiger's words; ori 1; stw; [li 0];
     ptesync; b after Tiger's ptesync); no record form (CR0 of the take's or. is the bne's);
  D. the registers: rS appears in Tiger's words from tlbsync to the return only as "li rS,0x0", and from the
     return to the release only in a write or in the release; at a 'zero' place the stub leaves rS 0;
  E. the readers: each take's bne goes to a wait that tests the word with "or." and "beq": zero or not zero.
"""
import re
import sys

OWNER = {0x9d4b4: 5, 0x9d82c: 2, 0x9d974: 5, 0x9dc18: 2, 0xa0170: 0, 0xa0350: 0, 0xa2ca8: 0, 0xa2dac: 0}
PLACES = {3: (0x9d974, 6, 7, 5, 0, 0), 4: (0x9dc18, 14, 16, 2, 2, 1), 6: (0xa0350, 13, 16, 0, 0, 1),
          8: (0xa2dac, 8, 9, 0, 0, 1)}   # place: li, sync, ptesync, rd, rs, zero (xenon_hw.c)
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


def btarget(addr, word):
    off = word & 0x03FFFFFC
    if off & 0x02000000:
        off -= 0x04000000
    return (addr + off) & 0xFFFFFFFF


def regs_in(ops):
    return set(int(r) for r in re.findall(r'\br(\d+)\b', ops))


# d23: an optional 5th argument VALUE (XenonHangWatchLockMarksParts, 0 to 15): the stubs and the branch sites as
# under that value (the test's LMS and LMV lines; SDIS then the otool of that value's stub words). Default: d22's.
VALUE = int(sys.argv[5]) if len(sys.argv) > 5 else None
test = [l.split() for l in open(sys.argv[1]) if l.startswith('LM')]
if VALUE is not None:
    test = [t for t in test if t[0] == 'LMSPAN'] + [['LM'] + t[2:] for t in test if t[0] == 'LMS' and int(t[1]) == VALUE]
    lmv = {}
    for t in [l.split() for l in open(sys.argv[1]) if l.startswith('LMV ')]:
        if int(t[1]) == VALUE:
            lmv.setdefault(int(t[2]), []).append((int(t[3], 16), int(t[4], 16)))
kd, kh = load_dis(sys.argv[2]), load_hex(sys.argv[3])
sd = [v for k, v in sorted(load_dis(sys.argv[4]).items())]
stubs = {}
for t in test:
    if t[0] == 'LM':
        stubs.setdefault(int(t[1]), []).append((int(t[3], 16), int(t[4], 16)))
span = {}
for t in test:
    if t[0] == 'LMSPAN':
        span.setdefault(int(t[1]), []).append((int(t[2], 16), int(t[3], 16)))
check(len(sd) == sum(len(v) for v in stubs.values()), 'otool decoded %d stub words, the test gave %d'
      % (len(sd), sum(len(v) for v in stubs.values())))

# A. all eight places
for li, rd in sorted(OWNER.items()):
    m, o = kd.get(li, ('?', ''))
    ok = (m == 'li' and o == 'r%d,0x1' % rd)
    lw = [a for a in range(li - 64, li, 4) if kd.get(a, ('', ''))[0] == 'lwarx' and kd[a][1].startswith('r%d,0,' % rd)]
    sc = [a for a in range(li + 4, li + 36, 4) if kd.get(a, ('', ''))[0] == 'stwcx.' and kd[a][1].startswith('r%d,0,' % rd)]
    rel = [a for a in range(li + 8, li + 196, 4) if kd.get(a, ('', ''))[0] == 'stw' and kd[a][1].endswith(',0x5180(0)')]
    zero = False
    if rel:
        rz = kd[rel[0]][1].split(',')[0]
        zero = any(kd.get(a, ('', ''))[0] == 'li' and kd[a][1] == rz + ',0x0' for a in range(li + 4, rel[0], 4))
    check(ok and lw and sc and rel and zero, 'A 0x%x: li r%d,0x1, lwarx %s, stwcx. %s, release %s with %s 0 before it'
          % (li, rd, hex(lw[-1]) if lw else '-', hex(sc[0]) if sc else '-', hex(rel[0]) if rel else '-',
             kd[rel[0]][1].split(',')[0] if rel else '?'))

# B. our copy of Tiger's words
for pl, (li, sy, pt, rd, rs, zero) in sorted(PLACES.items()):
    bad = [(a, w, kh.get(a)) for a, w in span[pl] if kh.get(a) != w]
    check(not bad and span[pl][0][0] == li, 'B place %d: %d words 0x%x to 0x%x as the kernel%s'
          % (pl, len(span[pl]), span[pl][0][0], span[pl][-1][0], (' (differ: %s)' % bad) if bad else ''))

# C, D, E per marked place
i = 0
for pl, (li, sy, pt, rd, rs, zero) in sorted(PLACES.items()):
    words = stubs[pl]
    dec = sd[i:i + len(words)]
    i += len(words)
    tig = dict(span[pl])
    st = words[0][0]
    st2 = ('stw', 'r%d,0x5180(0)' % rs) if VALUE is None or VALUE & 4 else ('nop', '')
    st3 = ('stw', 'r%d,0x5180(0)' % rs) if VALUE is None or VALUE & 8 else ('nop', '')
    exp = [('mfspr', 'r%d,sprg0' % rd), ('ori', 'r%d,r%d,0x%x' % (rd, rd, pl * 16 + 1)), ('b', li + 4),
           ('mfspr', 'r%d,sprg0' % rs), ('ori', 'r%d,r%d,0x%x' % (rs, rs, pl * 16 + 2)), st2,
           ('tlbsync', '')]
    copied = [a for a in range(li + 4 * (sy + 1), li + 4 * pt, 4)
              if not (kd[a][0] == 'li' and kd[a][1] == 'r%d,0x0' % rs)]
    exp += [('copy', a) for a in copied]
    exp += [('ori', 'r%d,r%d,0x1' % (rs, rs)), st3]
    if zero:
        exp += [('li', 'r%d,0x0' % rs)]
    exp += [('ptesync', ''), ('b', li + 4 * (pt + 1))]
    ok = len(exp) == len(words) == len(dec)
    rows = []
    for (addr, w), (m, o), (em, eo) in zip(words, dec, exp):
        if em == 'b':
            good = m == 'b' and btarget(addr, w) == eo
            note = 'b 0x%x (%s %s)' % (btarget(addr, w), kd[eo][0], kd[eo][1])
        elif em == 'copy':
            good = w == tig[eo]
            note = '%s %s (Tiger 0x%x)' % (m, o, eo)
        else:
            good = m == em and o == eo
            note = '%s %s' % (m, o)
        good = good and not m.endswith('.')
        ok = ok and good
        rows.append('    0x%08x %08x %s%s' % (addr, w, note, '' if good else '   <-- want %s %s' % (em, eo)))
    check(ok, 'C place %d: %d stub words at 0x%x (take: %s; sync stub at 0x%x)' % (pl, len(words), st, 'stage 1', st + 12))
    print('\n'.join(rows))
    # the branch sites the kernel writes (as lockMarksApply)
    bs = 0x48000000 | ((st + 12 - (li + 4 * sy)) & 0x03FFFFFC)
    bt = 0x48000000 | ((st - li) & 0x03FFFFFC)
    check(kd[li + 4 * sy][0] == 'tlbsync' and btarget(li + 4 * sy, bs) == st + 12 and btarget(li, bt) == st,
          'C place %d: 0x%x tlbsync -> %08x (b 0x%x), 0x%x li -> %08x (b 0x%x)' % (pl, li + 4 * sy, bs, st + 12, li, bt, st))
    if VALUE is not None:
        # d23: the four words the value sets: the li (take stub, or the lock owner's mfsprg rD,0), tlbsync (sync
        # stub, or Tiger's own word from the kernel), and the two stores (stw, or nop) at the stub's stw slots
        v4 = lmv[pl]
        owner = 0x7C1042A6 | (rd << 21)
        stw = 0x90000000 | (rs << 21) | 0x5180
        stw_at = [a for (a, w), (m, o), (em, eo) in zip(words, dec, exp) if em in ('stw', 'nop')]
        want = [(li, bt if VALUE & 1 else owner), (li + 4 * sy, bs if VALUE & 2 else kh[li + 4 * sy]),
                (stw_at[0], stw if VALUE & 4 else 0x60000000), (stw_at[1], stw if VALUE & 8 else 0x60000000)]
        check(v4 == want, 'V%d place %d: li %08x, tlbsync %08x, stores %08x %08x (%s)' % (VALUE, pl, v4[0][1], v4[1][1], v4[2][1],
              v4[3][1], 'as wanted' if v4 == want else 'want %s' % ['%x=%08x' % x for x in want]))
    # D. registers
    rel = li + 4 * (len(tig) - 1)
    ret = li + 4 * (pt + 1)
    inside = [(a, kd[a]) for a in range(li + 4 * sy, ret, 4) if rs in regs_in(kd[a][1])]
    d1 = all(m == 'li' and o == 'r%d,0x0' % rs for a, (m, o) in inside)
    after = [(a, kd[a]) for a in range(ret, rel + 4, 4) if rs in regs_in(kd[a][1])]
    d2 = all((a == rel) or (m == 'li' and o == 'r%d,0x0' % rs) for a, (m, o) in after)
    if zero:
        d3 = kd[rel][1].startswith('r%d,' % rs) and any(kd[a][0] == 'li' and kd[a][1] == 'r%d,0x0' % rs
                                                        for a in range(li + 4, ret, 4))
    else:
        d3 = kd[ret][0] == 'li' and kd[ret][1] == 'r%d,0x0' % rs
    check(d1 and d2 and d3, 'D place %d: r%d from tlbsync to the return only in %s; after it %s; %s'
          % (pl, rs, [x[1][0] + ' ' + x[1][1] for x in inside] or 'nothing',
             [x[1][0] + ' ' + x[1][1] for x in after] or 'nothing',
             'Tiger has it 0 at the release, the stub sets it 0' if zero else 'the return writes it: %s %s' % kd[ret]))
    # E. the reader: the bne after li goes to the wait
    m, o = kd[li + 4]
    wt = int(o.split(',')[-1], 16) if m.startswith('bne') else 0
    wait = [kd.get(a, ('', '')) for a in range(wt, wt + 24, 4)]
    e = (len(wait) == 6 and wait[0][0] == 'li' and wait[0][1].endswith(',0x5300') and wait[1][0] == 'stwcx.'
         and wait[2][0] == 'lwz' and wait[3][0] == 'or.' and wait[4][0].startswith('beq') and wait[5][0] == 'b')
    check(e, 'E place %d: the wait at 0x%x: %s' % (pl, wt, '; '.join(x[0] + ' ' + x[1] for x in wait)))

print('LM CHECK ' + ('' if VALUE is None else 'VALUE %d ' % VALUE) + ('PASS' if not fails else 'FAIL (%d)' % len(fails)))
sys.exit(1 if fails else 0)
