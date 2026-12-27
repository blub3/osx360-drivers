#!/usr/bin/env python3
"""V2 of queue row 224: judges one step's three copies against the G5's reference.

    v2-judge.py STEP REFERENCE DIR

STEP is cold, yield, avtest or avmig. DIR holds STEP-1.txt to STEP-3.txt and STEP-1.rc to STEP-3.rc
(the exit status of each copy). The rules, written before the run (altivec/LOG.md, 2026-12-27, "V2"):

    cold, yield  every line that does not start with '#' equal to the reference's (61 of 61)
    avtest       every line that does not start with '#' equal to the reference's, except the lines of
                 vsl, vsr and vlogefp (the census's three differences, allowed by the manual)
    avmig        every line equal to the reference's, except the S line (the time) and the
                 'I hw.model' line (the machine's name)
    every copy   exit 0; an exit of 132 is named SIGILL

Prints one line per copy, then 'STEP PASS' or 'STEP FAIL why'. Exit 0 PASS, 1 FAIL, 2 a file is missing.
"""
import os
import sys

SKIP_AVTEST = ('vsl', 'vsr', 'vlogefp')


def lines(path):
    with open(path, errors='replace') as f:
        return [l.rstrip('\n') for l in f]


def keep(step, ls):
    if step in ('cold', 'yield'):
        return [l for l in ls if not l.startswith('#')]
    if step == 'avtest':
        return [l for l in ls if not l.startswith('#') and l.split(' ', 1)[0] not in SKIP_AVTEST]
    return [l for l in ls if not l.startswith('S\t') and not l.startswith('I\thw.model\t')]


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ('cold', 'yield', 'avtest', 'avmig'):
        print(__doc__.strip().splitlines()[2].strip())
        return 2
    step, refp, d = sys.argv[1:4]
    try:
        ref = keep(step, lines(refp))
    except OSError as e:
        print('%s FAIL the reference cannot be read: %s' % (step, e))
        return 2
    why = []
    for k in (1, 2, 3):
        out, rcp = os.path.join(d, '%s-%d.txt' % (step, k)), os.path.join(d, '%s-%d.rc' % (step, k))
        try:
            rc = open(rcp).read().strip()
            raw = lines(out)
        except OSError as e:
            print('copy %d: missing (%s)' % (k, e))
            why.append('copy %d missing' % k)
            continue
        got = keep(step, raw)
        same = sum(1 for a, b in zip(ref, got) if a == b)
        note = ''
        if step == 'avtest':
            set_aside = sum(1 for l in raw if not l.startswith('#') and l.split(' ', 1)[0] in SKIP_AVTEST)
            note = ', %d lines of vsl, vsr and vlogefp set aside' % set_aside
        if step == 'avmig':
            extra = [l for l in raw if l.startswith('S\t') or l.startswith('I\thw.model\t')]
            note = ', set aside: ' + ' | '.join(l.replace('\t', ' ') for l in extra)
        sig = ' (SIGILL)' if rc == '132' else (' (signal %d)' % (int(rc) - 128) if rc.isdigit() and int(rc) > 128 else '')
        print('copy %d: exit %s%s, %d of %d lines equal to the G5%s%s' % (
            k, rc, sig, same, len(ref), '' if len(got) == len(ref) else ' (the copy has %d)' % len(got), note))
        bad = [(i, a, b) for i, (a, b) in enumerate(zip(ref, got)) if a != b]
        for i, a, b in bad[:5]:
            print('  line %d  G5:   %s' % (i + 1, a[:160].replace('\t', ' ')))
            print('  line %d  Xbox: %s' % (i + 1, b[:160].replace('\t', ' ')))
        if rc != '0':
            why.append('copy %d exit %s%s' % (k, rc, sig))
        if same != len(ref) or len(got) != len(ref):
            why.append('copy %d %d of %d lines equal' % (k, same, len(ref)))
    if why:
        print('%s FAIL %s' % (step, '; '.join(why)))
        return 1
    print('%s PASS 3 of 3 copies exit 0, %d of %d lines equal in each' % (step, len(ref), len(ref)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
