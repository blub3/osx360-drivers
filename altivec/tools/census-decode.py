#!/usr/bin/env python3
"""Decodes the AV-3 census: the properties of the kext AVCensus (output of
Tiger's `ioreg -w0 -c AVCensus`: the whole tree, the class's node followed by
its properties in braces; keys are found by name) or the output of the G5
twin, which has the same key lines. Record layouts: census/census.h.

    census-decode.py show FILE WORDS            one line per record
    census-decode.py merge WORDS FILE...        one file from the loads of a sitting
    census-decode.py compare XBOX G5 WORDS      the census table
    census-decode.py check FILE FIRST COUNT PHASEB
                                                T1: the load's record is complete
                                                (state; range; for COUNT > 0 CensusA
                                                4,200 and CensusB 67,200 bytes)
    census-decode.py logcheck FILE WORDS GROUP LOG...
                                                C4: the kernel's lines of the load
                                                against its record (lost lines are
                                                counted, not failed)
    census-decode.py cost FILE                  the cost group's record (CensusCost):
                                                ns per word, longest window
    census-decode.py vrsave FILE                G14's record (CensusVRSave): VRSAVE in
                                                supervisor mode, a verdict per VEC state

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
  emulated trapped in phase A and XenonPE's hook emulated it (only with the
           key AVCensusChain); "emulated" if every phase B record equals the
           G5's, "emulated, differs" (sets given) if not
  differs  ran in A, but a phase B record differs from the G5's (sets given)
  ran      ran in A, phase B not run on the console
  vecoff / notrun   not run
"""
import re
import struct
import sys

OUT = {0: 'ran', 1: 'TRAP', 2: 'vecoff', 3: 'notrun', 4: 'emulated'}
COST_FMT = '>6Q10I'     # struct cs_cost, census.h: 88 bytes
VR_FMT = '>8I'          # struct cs_vr, census.h: 32 bytes, 14 records
VR_N = 14
VR_STEPS = ('read start', 'write pattern 1', 'read', 'write pattern 2', 'read', 'write start back', 'read')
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
    # word, set, outcome, cr, vd[4], vscr, mem[8]; not the pads, not trapno/srr1.
    # "emulated" (4) is compared as "ran" (0): the G5's records ran.
    return r[0:2] + ((0 if r[2] == 4 else r[2]),) + r[3:9] + r[12:20]


def show(path, wpath):
    f = load(path)
    span = 'words %d to %d' % (f['first'], f['first'] + f['count'] - 1) if f['count'] else 'no words'
    print('# state: %s; phase %s, %s' % (f['state'], f['phase'], span))
    if f['a'] is None:
        return
    state, a, b = need_records(f)
    w = words(wpath)
    for (i, name, word), r in zip(w, a):
        extra = ' trapno=0x%X srr1=0x%08X' % (r[2], r[3]) if r[1] in (1, 4) else ''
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
        if not (f['state'].startswith('ready') or f['state'] in ('cost done', 'vrsave done')):
            problems.append('%s: dry or cost load, state "%s"' % (name, f['state']))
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
        elif inside and r[1] not in (0, 1, 2, 4):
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
            emu = x[1] == 4
            head = 'trapno 0x%X, SRR1 0x%08X' % (x[2], x[3]) if emu else ''
            if all(r[2] == 3 for r in xr):
                verdict, detail = ('emulated' if emu else 'ran'), (head + '; ' if emu else '') + 'phase B not run'
            elif any(r[2] == 1 for r in xr):
                verdict = 'emulated, traps in B' if emu else 'traps'
                detail = 'in phase B, sets ' + ' '.join(str(r[1]) for r in xr if r[2] == 1)
            else:
                bad = [str(s) for s in range(NSETS) if bkey(xr[s]) != bkey(gr[s])]
                if emu:
                    verdict = 'emulated, differs' if bad else 'emulated'
                    detail = head + ('; sets ' + ' '.join(bad) if bad else '')
                else:
                    verdict, detail = ('differs', 'sets ' + ' '.join(bad)) if bad else ('works', '')
        count[verdict] = count.get(verdict, 0) + 1
        print('| %d | `%s` | 0x%08X | %s | %s |' % (i, name, word, verdict, detail))
    print()
    print('summary: ' + ', '.join('%s %d' % (k, count[k]) for k in sorted(count)))


def check(path, first, count, phase_b):
    """T1 (the lead, 2026-12-07 09:08): the load's record is on the PC and
    decodes. Exit 0 if so; the run step unloads the kext only then."""
    bad = []
    try:
        text = open(path).read()
    except OSError as e:
        sys.exit('T1 FAIL %s: %s' % (path, e))
    for key in ('CensusState', 'CensusFirst', 'CensusCount', 'CensusPhase'):
        n = len(re.findall(r'"%s" = ' % key, text))
        if n != 1:
            bad.append('%s found %d times' % (key, n))
    if count > 0:
        for key, size in (('CensusA', NWORDS * 24), ('CensusB', NWORDS * NSETS * 96)):
            m = re.findall(r'"%s" = <([0-9a-fA-F]*)>' % key, text)
            if len(m) != 1:
                bad.append('%s: %d complete values' % (key, len(m)))
            elif len(m[0]) != 2 * size:
                bad.append('%s: %d bytes, not %d' % (key, len(m[0]) // 2, size))
    if '"CensusCost" = ' in text:
        m = re.findall(r'"CensusCost" = <([0-9a-fA-F]*)>', text)
        if len(m) != 1 or len(m[0]) != 2 * struct.calcsize(COST_FMT):
            bad.append('CensusCost: not one complete value of %d bytes' % struct.calcsize(COST_FMT))
    if '"CensusVRSave" = ' in text:
        m = re.findall(r'"CensusVRSave" = <([0-9a-fA-F]*)>', text)
        if len(m) != 1 or len(m[0]) != 2 * VR_N * struct.calcsize(VR_FMT):
            bad.append('CensusVRSave: not one complete value of %d bytes' % (VR_N * struct.calcsize(VR_FMT)))
    if not bad:
        try:
            f = load(path)
        except (ValueError, struct.error, SystemExit) as e:
            sys.exit('T1 FAIL %s: does not decode: %s' % (path, e))
        want = (first, count, 'B' if phase_b else 'A')
        if (f['first'], f['count'], f['phase']) != want:
            bad.append('range %d+%d %s, the load is %d+%d %s' % ((f['first'], f['count'], f['phase']) + want))
    if bad:
        sys.exit('T1 FAIL %s: %s' % (path, '; '.join(bad)))
    print('T1 pass %s: state "%s", range %d+%d %s%s' % (path, f['state'], f['first'], f['count'], f['phase'],
          ', CensusA 4200 and CensusB 67200 bytes' if count > 0 else ''))


def logcheck(path, wpath, group, logs):
    """C4 with the lead's terms of 2026-12-07 09:08 (T3, T4): the properties
    are the result. The kernel's lines of this load (dmesg after this load's
    own start line; system.log lines with kernel[0]:, after this load's
    logger line) must agree with the record; lines the kernel's buffer or
    syslogd lost are counted as lost, not as a failure."""
    f = load(path)
    w = words(wpath)
    start = re.compile(r'AVCensus: group %d: (start|ready)' % group)
    lines = []
    for lp in logs:
        text = open(lp).read().splitlines()
        if lp.endswith('.syslog'):
            text = [l for l in text if 'kernel[0]: AVCensus: ' in l]
        else:
            idx = [i for i, l in enumerate(text) if start.search(l)]
            text = text[idx[-1]:] if idx else []    # without this load's start line, nothing is this load's
        lines += [(lp, l) for l in text]
    summary = any(re.search(r'AVCensus: group %d: (phase A ran|ready|cost|vrsave done)' % group, l) for _, l in lines)
    seen, disagree = set(), []
    for lp, l in lines:
        m = re.search(r'AVCensus: trap (\S+) 0x([0-9a-f]{8}) trapno 0x([0-9a-f]+) srr1 0x([0-9a-f]{8})', l)
        if not m:
            continue
        word, trapno, srr1 = int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16)
        hit = [i for i, n, ww in w if ww == word and n == m.group(1)]
        r = f['a'][hit[0]] if hit and f['a'] is not None else None
        if r is None or r[1] != 1 or r[2] != trapno or r[3] != srr1:
            disagree.append('%s: %s' % (lp, l.strip()))
        else:
            seen.add(hit[0])
    trapped = [i for i, r in enumerate(f['a'] or []) if r[1] == 1]
    lost = len(set(trapped) - seen)
    verdict = 'FAIL' if disagree else ('pass' if summary and not lost else 'pass with lost lines')
    print('C4 %s: group %d, summary line %s, %d words trapped, %d trap lines found, %d lost, %d disagree' % (
        verdict, group, 'found' if summary else 'LOST', len(trapped), len(seen), lost, len(disagree)))
    for d in disagree:
        print('C4 disagrees: ' + d)
    if disagree:
        sys.exit(1)


def cost(path):
    """CC5 (LOG.md, "The census for step A"): the cost group. ns per word is
    the window's time over its words (the harness's own time is in both
    words alike); the difference is what a trap and its emulation add."""
    text = open(path).read()
    m = re.search(r'"CensusCost" = <([0-9a-fA-F]*)>', text)
    st = re.search(r'"CensusState" = "([^"]*)"', text)
    if not m or len(m.group(1)) != 2 * struct.calcsize(COST_FMT):
        sys.exit('%s: no complete CensusCost' % path)
    v = struct.unpack(COST_FMT, bytes.fromhex(m.group(1)))
    ticks, ns, mx = v[0:2], v[2:4], v[4:6]
    n, k, windows, emul, caught, stopped = v[6], v[7], v[8:10], v[10:12], v[12:14], v[14]
    print('# state: %s; n %d, %d words per window%s' % (st.group(1) if st else '?', n, k,
          ', stopped in %s' % ('vaddshs', 'vmsumshs')[stopped - 1] if stopped else ''))
    per = []
    for w, name in enumerate(('vaddshs', 'vmsumshs')):
        words_run = windows[w] * k
        per.append(ns[w] / words_run if words_run else float('nan'))
        print('%-9s windows %d, words %d, ticks %d, ns %d, ns per word %.1f, longest window %.1f us, '
              'emulated %d, caught %d' % (name, windows[w], words_run, ticks[w], ns[w], per[w], mx[w] / 1000.0,
                                          emul[w], caught[w]))
    print('vmsumshs - vaddshs: %.1f ns per word; longest window %.1f us (limit 1000 us)' % (
          per[1] - per[0], max(mx) / 1000.0))


def vr_verdict(recs, vec):
    """As cs_vr_verdict (census_vr.c)."""
    v = recs[vec * 7:(vec + 1) * 7]
    if any(r[3] == 2 for r in v):
        return 'vecoff'
    if any(r[3] in (1, 4) for r in v):
        return 'traps'
    return 'works' if all(v[k][6] == v[k][7] for k in (2, 4, 6)) else 'not kept'


def vrsave(path):
    """G3 and G4 (LOG.md, "G14, VRSAVE in supervisor mode"): one line per
    step, then the verdict per VEC state: works (no trap, each read returns
    what was written), traps (a step trapped: trap number and SRR1 given),
    not kept (no trap, a read differs), vecoff (VEC could not be set)."""
    text = open(path).read()
    m = re.search(r'"CensusVRSave" = <([0-9a-fA-F]*)>', text)
    st = re.search(r'"CensusState" = "([^"]*)"', text)
    size = VR_N * struct.calcsize(VR_FMT)
    if not m or len(m.group(1)) != 2 * size:
        sys.exit('%s: no complete CensusVRSave (state "%s")' % (path, st.group(1) if st else '?'))
    raw = bytes.fromhex(m.group(1))
    recs = [struct.unpack(VR_FMT, raw[i:i + 32]) for i in range(0, size, 32)]
    print('# state: %s' % (st.group(1) if st else '?'))
    bad = []
    for i, (vec, step, word, outcome, trapno, srr1, value, pattern) in enumerate(recs):
        if vec != i // 7 or step != i % 7:
            bad.append('record %d holds VEC %d step %d' % (i, vec, step))
        extra = ' trapno=0x%X srr1=0x%08X' % (trapno, srr1) if outcome in (1, 4) else ''
        want = ' want=0x%08X%s' % (pattern, '' if value == pattern else ' DIFFERS') if step in (2, 4, 6) else ''
        print('VEC %s step %d %-16s 0x%08X %-8s value=0x%08X%s%s' % (
            ('off', 'on')[vec & 1], step, VR_STEPS[step % 7], word, OUT.get(outcome, outcome), value, want, extra))
    for vec in (0, 1):
        print('VEC %s: %s' % (('off', 'on')[vec], vr_verdict(recs, vec)))
    if bad:
        sys.exit('%s: %s' % (path, '; '.join(bad)))


def main():
    if len(sys.argv) == 4 and sys.argv[1] == 'show':
        show(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 6 and sys.argv[1] == 'check':
        check(sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]))
    elif len(sys.argv) >= 6 and sys.argv[1] == 'logcheck':
        logcheck(sys.argv[2], sys.argv[3], int(sys.argv[4]), sys.argv[5:])
    elif len(sys.argv) >= 4 and sys.argv[1] == 'merge':
        merge(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) == 5 and sys.argv[1] == 'compare':
        compare(sys.argv[2], sys.argv[3], sys.argv[4])
    elif len(sys.argv) == 3 and sys.argv[1] == 'cost':
        cost(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == 'vrsave':
        vrsave(sys.argv[2])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
