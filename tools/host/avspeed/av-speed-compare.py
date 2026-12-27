#!/usr/bin/env python3
"""av-speed-compare.py NEW.txt BASE.txt [LIMIT] (platform, 2026-12-27): judges V4 of queue row 225 from two
av-speed.sh files: NEW the profile under test (l3v, the vector unit on), BASE the default (l3t). LIMIT is the
ratio NEW may reach against BASE (default 1.10, row 225; the default's stricter 1.05, D3, is for later).
Criteria (written before the run):
  C0  both files complete (GO and END), the same binaries, the same processor count (3/3 for row 225), the same
      boot kind (desk.sh state), NEW with hw.vectorunit 1 and BASE with 0
  C1  NEW's avcost: three rounds, each within +-10 % of their median (the median is the cost of one trapped word)
  C2  cgbench's fills, strokes, images, text: the median of rounds 2 to 5, NEW at most LIMIT x BASE in each
  C3  TextEdit's and Preview's launch (the median of the 3 activate times): NEW at most LIMIT x BASE in each
V3's counters and HEALTH are judged by l3v-check.sh and xbox-health.sh, not here.
Prints PASS or FAIL per criterion, REC lines, and a RESULT line; exit 0 PASS, 1 FAIL, 2 bad arguments.
Run it with python3 -I.
"""
import re
import statistics
import sys

KINDS = ('fills', 'strokes', 'images', 'text')
APPS = ('TextEdit', 'Preview')


def parse(path):
    r = {'go': None, 'end': False, 'cg': {}, 'act': {a: [] for a in APPS}, 'quit': {a: [] for a in APPS},
         'avcost': [], 'skipped': False, 'state': None, 'desk': ''}
    for line in open(path, errors='replace'):
        line = line.rstrip('\n')
        m = re.match(r'\S+ \S+ (.*)$', line)
        body = m.group(1) if m else line
        if body.startswith('GO '):
            r['go'] = body
        elif body.startswith('END '):
            r['end'] = True
        elif body.startswith('[desk] '):
            r['desk'] = body
        elif body.startswith('[state] boot '):
            r['state'] = body
        elif body.startswith('[avcost] skipped'):
            r['skipped'] = True
        m = re.match(r'\[cgbench\] cgbench: (\w+)((?:\s+[0-9.]+)+)\s*$', body)
        if m and m.group(1) in KINDS:
            r['cg'][m.group(1)] = [float(v) for v in m.group(2).split()]
        m = re.match(r'\[avcost\] avcost: round \d+: a trapped word costs (-?[0-9.]+) ns', body)
        if m:
            r['avcost'].append(float(m.group(1)))
        m = re.match(r'\[(\w+)\] (activate|quit) ([0-9.]+) s$', body)
        if m and m.group(1) in APPS:
            r['act' if m.group(2) == 'activate' else 'quit'][m.group(1)].append(float(m.group(3)))
    return r


def field(state, key):
    m = re.search(r'\b%s (\S+)' % key, state or '')
    return m.group(1) if m else None


def kind(desk):
    if 'driver cache used' in desk:
        return 'cache'
    if 'loaded one by one' in desk:
        return 'one by one'
    return None


def binaries(go):
    m = re.search(r'binaries (.*)$', go or '')
    return m.group(1).split() if m else None


def main(a):
    if len(a) < 2:
        print(__doc__)
        return 2
    new, base = parse(a[0]), parse(a[1])
    limit = float(a[2]) if len(a) > 2 else 1.10
    ok, bad, n = True, [], 0

    def check(tag, good, text):
        nonlocal ok, n
        n += 1
        print('%s %s %s' % ('PASS' if good else 'FAIL', tag, text))
        if not good:
            ok = False
            bad.append(tag)

    probs = []
    for nm, r in (('NEW', new), ('BASE', base)):
        if not r['go'] or not r['end']:
            probs.append('%s incomplete (GO %s, END %s)' % (nm, bool(r['go']), r['end']))
    bn, bb = binaries(new['go']), binaries(base['go'])
    if bn is None or bn != bb:
        probs.append('binaries differ: %s against %s' % (bn, bb))
    cn, cb = field(new['state'], 'cpus'), field(base['state'], 'cpus')
    if cn is None or cn != cb:
        probs.append('processors %s against %s' % (cn, cb))
    kn, kb = kind(new['desk']), kind(base['desk'])
    if kn is None or kn != kb:
        probs.append('boot kind %s against %s' % (kn, kb))
    vn, vb = field(new['state'], 'vectorunit'), field(base['state'], 'vectorunit')
    if vn != '1' or vb != '0':
        probs.append('hw.vectorunit %s and %s (want 1 and 0)' % (vn, vb))
    if base['avcost'] or not base['skipped']:
        probs.append('BASE ran avcost (%d rounds), it must skip it' % len(base['avcost']))
    check('C0', not probs, 'like for like: processors %s, boot kind %s, binaries %s%s' %
          (cn, kn, ' '.join(bn or []), '; ' + '; '.join(probs) if probs else ''))
    av = new['avcost']
    if len(av) == 3:
        med = statistics.median(av)
        spread = [abs(v - med) / med if med > 0 else 9 for v in av]
        check('C1', med > 0 and max(spread) <= 0.10, "NEW's avcost rounds %s ns, median %.1f ns, the widest %.1f %% "
              'from it (limit 10 %%)' % (' '.join('%.1f' % v for v in av), med, 100 * max(spread)))
    else:
        check('C1', False, "NEW's avcost has %d rounds (want 3)" % len(av))
    for k in KINDS:
        a_, b_ = new['cg'].get(k, []), base['cg'].get(k, [])
        if len(a_) == 5 and len(b_) == 5:
            mn, mb = statistics.median(a_[1:]), statistics.median(b_[1:])
            q = mn / mb if mb > 0 else 99
            check('C2.' + k, q <= limit, 'cgbench %s, the median of rounds 2 to 5: %.1f ms against %.1f ms, %.3f x '
                  '(limit %.2f)' % (k, mn, mb, q, limit))
        else:
            check('C2.' + k, False, 'cgbench %s: %d and %d rounds (want 5 and 5)' % (k, len(a_), len(b_)))
    for app in APPS:
        a_, b_ = new['act'][app], base['act'][app]
        if len(a_) == 3 and len(b_) == 3:
            mn, mb = statistics.median(a_), statistics.median(b_)
            q = mn / mb if mb > 0 else 99
            check('C3.' + app, q <= limit, '%s launch, the median of 3 activates: %.2f s against %.2f s, %.3f x '
                  '(limit %.2f)' % (app, mn, mb, q, limit))
        else:
            check('C3.' + app, False, '%s: %d and %d activate times (want 3 and 3)' % (app, len(a_), len(b_)))
    for app in APPS:
        print('REC %s quit: NEW %s s, BASE %s s' % (app, ' '.join('%.2f' % v for v in new['quit'][app]),
                                                   ' '.join('%.2f' % v for v in base['quit'][app])))
    for k in KINDS:
        if new['cg'].get(k) and base['cg'].get(k):
            print('REC cgbench %s round 1 (not judged): NEW %.1f ms, BASE %.1f ms' % (k, new['cg'][k][0], base['cg'][k][0]))
    print('RESULT V4 %s (%d criteria%s)' % ('PASS' if ok else 'FAIL', n, '; failed: ' + ', '.join(bad) if bad else ''))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
