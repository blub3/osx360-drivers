#!/usr/bin/env python3
"""Decodes the AV-3 census: the properties of the kext AVCensus (output of
`ioreg -l -w0 -r -c AVCensus`) or the output of the G5 twin, which has the
same form. Record layouts: census/census.h.

    census-decode.py show FILE WORDS            one line per record
    census-decode.py compare XBOX G5 WORDS      the census table

WORDS is build/words.txt (index, name, word). In the table each word is:
  works    ran in phase A, and every phase B record equals the G5's
  traps    trapped in phase A (trap number and SRR1 given)
  differs  ran in A, but a phase B record differs from the G5's (sets given)
  ran      ran in A, phase B not run on the console
  vecoff / notrun   not run
"""
import re
import struct
import sys

OUT = {0: 'ran', 1: 'TRAP', 2: 'vecoff', 3: 'notrun'}
NSETS = 4


def load(path):
    text = open(path).read()
    data = {}
    for key in ('CensusA', 'CensusB'):
        m = re.search(r'"%s" = <([0-9a-fA-F]*)>' % key, text)
        if not m:
            sys.exit('%s: no %s' % (path, key))
        data[key] = bytes.fromhex(m.group(1))
    m = re.search(r'"CensusState" = "([^"]*)"', text)
    a = [struct.unpack('>6I', data['CensusA'][i:i + 24]) for i in range(0, len(data['CensusA']), 24)]
    b = [struct.unpack('>24I', data['CensusB'][i:i + 96]) for i in range(0, len(data['CensusB']), 96)]
    return (m.group(1) if m else '?'), a, b


def words(path):
    w = []
    for line in open(path):
        i, name, word = line.split()
        w.append((int(i), name, int(word, 16)))
    return w


def bkey(r):
    # word, set, outcome, cr, vd[4], vscr, mem[8]; not the pads, not trapno/srr1
    return r[0:9] + r[12:20]


def show(path, wpath):
    state, a, b = load(path)
    w = words(wpath)
    print('# state: %s' % state)
    for (i, name, word), r in zip(w, a):
        extra = ' trapno=0x%X srr1=0x%08X' % (r[2], r[3]) if r[1] == 1 else ''
        print('A %3d %-12s 0x%08X %s msr=0x%08X/0x%08X%s' % (i, name, r[0], OUT[r[1]], r[4], r[5], extra))
    for k, r in enumerate(b):
        i, name, word = w[k // NSETS]
        print('B %3d %-12s set=%d %s cr=%08X vd=%08X%08X%08X%08X vscr=%08X mem=%s' % (
            i, name, r[1], OUT[r[2]], r[3], r[4], r[5], r[6], r[7], r[8],
            ''.join('%08X' % x for x in r[12:20])))


def compare(xpath, gpath, wpath):
    xs, xa, xb = load(xpath)
    gs, ga, gb = load(gpath)
    w = words(wpath)
    if len(xa) != len(w) or len(ga) != len(w) or len(xb) != len(w) * NSETS or len(gb) != len(w) * NSETS:
        sys.exit('record counts differ from the word list')
    count = {}
    print('# console: %s; G5: %s' % (xs, gs))
    print('| # | Instruction | Word | Census | Detail |')
    print('| ---: | --- | --- | --- | --- |')
    for i, name, word in w:
        x, g = xa[i], ga[i]
        if g[1] != 0 or g[0] != word or x[0] != word:
            verdict, detail = 'BAD', 'G5 record A not "ran", or the word differs'
        elif x[1] == 1:
            verdict, detail = 'traps', 'trapno 0x%X, SRR1 0x%08X' % (x[2], x[3])
        elif x[1] in (2, 3):
            verdict, detail = OUT[x[1]], ''
        else:
            xr = xb[i * NSETS:(i + 1) * NSETS]
            gr = gb[i * NSETS:(i + 1) * NSETS]
            if all(r[2] == 3 for r in xr):
                verdict, detail = 'ran', 'phase B not run'
            elif any(r[2] == 1 for r in xr):
                verdict = 'traps'
                detail = 'in phase B, sets ' + ' '.join(str(r[1]) for r in xr if r[2] == 1)
            else:
                bad = [str(s) for s in range(NSETS) if bkey(xr[s]) != bkey(gr[s])]
                verdict, detail = ('differs', 'sets ' + ' '.join(bad)) if bad else ('works', '')
        count[verdict] = count.get(verdict, 0) + 1
        print('| %d | `%s` | 0x%08X | %s | %s |' % (i, name, word, verdict, detail))
    print()
    print('summary: ' + ', '.join('%s %d' % (k, count[k]) for k in sorted(count)))


def main():
    if len(sys.argv) == 4 and sys.argv[1] == 'show':
        show(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 5 and sys.argv[1] == 'compare':
        compare(sys.argv[2], sys.argv[3], sys.argv[4])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
