#!/usr/bin/env python3
"""Decodes the AV-3 census: the properties of the kext AVCensus (output of
`ioreg -l -w0 -r -c AVCensus`) or the output of the G5 twin, which has the
same form. Record layouts: census/census.h.

    census-decode.py show FILE WORDS            one line per record
    census-decode.py merge WORDS FILE...        one file from the loads of a sitting
    census-decode.py compare XBOX G5 WORDS      the census table

WORDS is build/words.txt (index, name, word). One load runs one range of
words (build/run/loads.txt): phase A over one group, or phase A again and
phase B over all words. `merge` takes the records of each file's range
(CensusFirst, CensusCount, CensusPhase), checks each file, and writes one
file in the same form; a file without a range is a run over all words.
Words that no file covers stay "notrun". The phase A records of a B load are
compared with those of the A loads (the repeat check). `compare` takes
merged or whole files of the console and of the G5 twin.

In the table each word is:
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
NWORDS = 175


def load(path):
    text = open(path).read()
    f = {'path': path}
    m = re.search(r'"CensusState" = "([^"]*)"', text)
    f['state'] = m.group(1) if m else '?'
    nums = {}
    for key in ('CensusFirst', 'CensusCount'):
        m = re.search(r'"%s" = (\d+)' % key, text)
        nums[key] = int(m.group(1)) if m else None
    m = re.search(r'"CensusPhase" = "([AB])"', text)
    if nums['CensusFirst'] is None and nums['CensusCount'] is None and not m:
        f['first'], f['count'], f['phase'] = 0, NWORDS, 'B'      # a run over all words
    elif nums['CensusFirst'] is None or nums['CensusCount'] is None or not m:
        sys.exit('%s: the range is incomplete' % path)
    else:
        f['first'], f['count'], f['phase'] = nums['CensusFirst'], nums['CensusCount'], m.group(1)
    data = {}
    for key in ('CensusA', 'CensusB'):
        m = re.search(r'"%s" = <([0-9a-fA-F]*)>' % key, text)
        data[key] = bytes.fromhex(m.group(1)) if m else None
    if data['CensusA'] is None or data['CensusB'] is None:
        f['a'] = f['b'] = None                                  # a dry load, or refused
    else:
        f['a'] = [struct.unpack('>6I', data['CensusA'][i:i + 24]) for i in range(0, len(data['CensusA']), 24)]
        f['b'] = [struct.unpack('>24I', data['CensusB'][i:i + 96]) for i in range(0, len(data['CensusB']), 96)]
    return f


def need_records(f):
    if f['a'] is None:
        sys.exit('%s: no records (state "%s")' % (f['path'], f['state']))
    return f['state'], f['a'], f['b']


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
    f = load(path)
    span = 'words %d to %d' % (f['first'], f['first'] + f['count'] - 1) if f['count'] else 'no words'
    print('# state: %s; phase %s, %s' % (f['state'], f['phase'], span))
    if f['a'] is None:
        return
    state, a, b = need_records(f)
    w = words(wpath)
    for (i, name, word), r in zip(w, a):
        extra = ' trapno=0x%X srr1=0x%08X' % (r[2], r[3]) if r[1] == 1 else ''
        print('A %3d %-12s 0x%08X %s msr=0x%08X/0x%08X%s' % (i, name, r[0], OUT[r[1]], r[4], r[5], extra))
    for k, r in enumerate(b):
        i, name, word = w[k // NSETS]
        print('B %3d %-12s set=%d %s cr=%08X vd=%08X%08X%08X%08X vscr=%08X mem=%s' % (
            i, name, r[1], OUT[r[2]], r[3], r[4], r[5], r[6], r[7], r[8],
            ''.join('%08X' % x for x in r[12:20])))


def check_file(f, w, problems):
    """C2 and C3 of the sitting's criteria (LOG.md), for one load."""
    name = '%s (phase %s, %d+%d)' % (f['path'], f['phase'], f['first'], f['count'])
    if f['count'] == 0:
        if not f['state'].startswith('ready'):
            problems.append('%s: dry load, state "%s"' % (name, f['state']))
        return
    if f['state'] not in ('done', 'done, phase B not possible') or f['a'] is None:
        problems.append('%s: state "%s"' % (name, f['state']))
        return
    if len(f['a']) != NWORDS or len(f['b']) != NWORDS * NSETS:
        problems.append('%s: %d A and %d B records' % (name, len(f['a']), len(f['b'])))
        return
    lo, hi = f['first'], f['first'] + f['count']
    harness = [i for i, n, _ in w if n in ('lvx', 'stvx', 'mtvscr', 'mfvscr')]
    for i, n, word in w:
        r = f['a'][i]
        inside = lo <= i < hi or (f['phase'] == 'B' and i in harness)
        if r[0] != word:
            problems.append('%s: A record %d holds 0x%08X, not the word of %s' % (name, i, r[0], n))
        elif inside and r[1] not in (0, 1, 2):
            problems.append('%s: A record %d (%s) is "%s" inside the range' % (name, i, n, OUT.get(r[1], r[1])))
        elif not inside and r[1] != 3:
            problems.append('%s: A record %d (%s) ran outside the range' % (name, i, n))
        for s in range(NSETS):
            rb = f['b'][i * NSETS + s]
            if rb[0] != word or rb[1] != s:
                problems.append('%s: B record %d set %d holds another word or set' % (name, i, s))
            elif rb[2] != 3 and not (f['phase'] == 'B' and lo <= i < hi):
                problems.append('%s: B record %d (%s) set %d ran outside the range' % (name, i, n, s))


def merge(wpath, paths):
    w = words(wpath)
    if len(w) != NWORDS:
        sys.exit('%s: %d words, expected %d' % (wpath, len(w), NWORDS))
    files = [load(p) for p in paths]
    problems = []
    for f in files:
        check_file(f, w, problems)
    a = [(word, 3, 0, 0, 0, 0) for _, _, word in w]
    b = [(word, s, 3) + (0,) * 21 for _, _, word in w for s in range(NSETS)]
    by_a = {}
    bfiles = [f for f in files if f['phase'] == 'B' and f['count'] > 0 and f['a'] is not None]
    if len(bfiles) > 1:
        problems.append('more than one B load: %s' % ' '.join(f['path'] for f in bfiles))
    for f in files:
        if f['phase'] != 'A' or f['a'] is None:
            continue
        for i in range(f['first'], f['first'] + f['count']):
            if i in by_a:
                problems.append('word %d is in two A loads: %s, %s' % (i, by_a[i], f['path']))
            by_a[i] = f['path']
            a[i] = f['a'][i]
    repeat_same, repeat_diff, from_b = 0, [], []
    for f in bfiles[:1]:
        for i in range(f['first'], f['first'] + f['count']):
            for s in range(NSETS):
                b[i * NSETS + s] = f['b'][i * NSETS + s]
            if i in by_a:
                if f['a'][i][:4] == a[i][:4]:
                    repeat_same += 1
                else:
                    repeat_diff.append('%d %s' % (i, w[i][1]))
            else:
                a[i] = f['a'][i]
                from_b.append(i)
    covered = len(set(by_a) | set(from_b))
    ranges = '; '.join('%s %d+%d %s' % (f['phase'], f['first'], f['count'], f['state']) for f in files)
    print('    "CensusState" = "merged %d loads, %d of %d words: %s"' % (len(files), covered, NWORDS, ranges))
    print('    "CensusA" = <%s>' % ''.join(struct.pack('>6I', *r).hex() for r in a))
    print('    "CensusB" = <%s>' % ''.join(struct.pack('>24I', *r).hex() for r in b))
    sys.stderr.write('merge: %d loads; %d of %d words in phase A; ' % (len(files), covered, NWORDS))
    if bfiles:
        sys.stderr.write('B load: repeat of phase A equal for %d words, different for %d%s%s\n' % (
            repeat_same, len(repeat_diff), (': ' + ', '.join(repeat_diff)) if repeat_diff else '',
            ('; %d words only in the B load' % len(from_b)) if from_b else ''))
    else:
        sys.stderr.write('no B load\n')
    for p in problems:
        sys.stderr.write('merge: PROBLEM %s\n' % p)
    if problems:
        sys.exit(1)


def compare(xpath, gpath, wpath):
    xs, xa, xb = need_records(load(xpath))
    gs, ga, gb = need_records(load(gpath))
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
    elif len(sys.argv) >= 4 and sys.argv[1] == 'merge':
        merge(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) == 5 and sys.argv[1] == 'compare':
        compare(sys.argv[2], sys.argv[3], sys.argv[4])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
