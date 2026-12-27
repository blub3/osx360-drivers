#!/usr/bin/env python3
"""Checks the outputs of the AV-4 emulator test against the pass criteria of
LOG.md (K1, K2, E3 to E8) and prints the table for the log.

    emucheck.py DIR

DIR holds what tools/g5-emu.sh fetched: build.txt, run1.txt, run2.txt,
plant-bit.txt, plant-sat.txt, swap-round.txt, swap-sat.txt.
Exit status 0: every criterion passed.
"""
import hashlib
import os
import re
import sys

SATURATING = ['vsum4ubs', 'vsum4shs', 'vsum2sws', 'vsum4sbs', 'vsumsws',
              'vmhaddshs', 'vmhraddshs', 'vmsumuhs', 'vmsumshs']
FULL = {'cases': 1572864, 'random': 1048576, 'edge': 262144, 'mixed': 262144, 'blocks': 6144}

results = []


def check(name, ok, detail):
    results.append((name, ok, detail))
    print('%-4s %s  %s' % (name, 'pass' if ok else 'FAIL', detail))


def parse(path):
    rows, mism, head = {}, [], {}
    for line in open(path):
        line = line.rstrip('\n')
        m = re.match(r'(\S+)\s+base=0x([0-9A-F]{8}) (.*)', line)
        if m:
            rows[m.group(1)] = dict(kv.split('=') for kv in m.group(3).split())
            rows[m.group(1)]['base'] = m.group(2)
        elif line.startswith('MISMATCH'):
            mism.append(line)
        elif line.startswith(('selfcheck', 'end')):
            head[line.split()[0] + ' ' + (line.split()[1] if line.startswith('selfcheck') else '')] = line
    return rows, mism, head


def main():
    d = sys.argv[1]
    build = open(os.path.join(d, 'build.txt')).read()
    check('K1', build.count('K1 pass') == 2 and 'FAIL' not in build,
          '%d of 2 objects (gcc-4.2 and gcc-4.0, -mkernel) without undefined symbols' % build.count('K1 pass'))
    k2 = re.findall(r'K2 pass (\S+): (\d+) instructions', build)
    check('K2', len(k2) == 2, ', '.join('%s %s instructions' % x for x in k2) + ', no vector or floating-point instruction')

    rows, mism, head = parse(os.path.join(d, 'run1.txt'))
    sc = open(os.path.join(d, 'run1.txt')).read()
    check('E3', 'selfcheck word' not in sc and len(rows) == 32,
          '%d test lines, every base word equal to the list\'s' % len(rows))
    check('E8', 'selfcheck list forms=175 set=35 other=140' in sc and 'selfcheck reserved n=11 taken as the base form' in sc
          and 'selfcheck notmine n=1' in sc
          and 'selfcheck bad=0' in sc, '175 forms: 35 taken, 140 refused; 11 reserved-field words taken as the base form, 1 other word refused')
    bad4 = [n for n, r in rows.items() if any(int(r[k]) != v for k, v in FULL.items())]
    check('E4', not bad4 and len(rows) == 32, '32 instructions x %d cases%s' % (FULL['cases'], (' wrong: ' + ' '.join(bad4)) if bad4 else ''))
    total = sum(int(r['cases']) for r in rows.values())
    nmis = sum(int(r['mismatches']) for r in rows.values())
    endline = [l for l in sc.splitlines() if l.startswith('end ')]
    check('E5', nmis == 0 and not mism and endline and 'mismatches=0 selfcheck_bad=0' in endline[0],
          '%d cases, %d mismatches' % (total, nmis))
    nosat = [n for n in SATURATING if int(rows.get(n, {}).get('sat_set', 0)) == 0]
    check('E5b', not nosat, 'sat_set > 0 for all 9 saturating instructions' + (' except ' + ' '.join(nosat) if nosat else ''))

    h1 = hashlib.sha1(open(os.path.join(d, 'run1.txt'), 'rb').read()).hexdigest()
    h2 = hashlib.sha1(open(os.path.join(d, 'run2.txt'), 'rb').read()).hexdigest()
    check('E6', h1 == h2, 'run1 %s, run2 %s' % (h1[:12], h2[:12]))

    def self_test(fname, name, expect_exact, case=None):
        r, m, _ = parse(os.path.join(d, fname))
        per = {n: int(x['mismatches']) for n, x in r.items()}
        others = {n: v for n, v in per.items() if n != name and v}
        n = per.get(name, 0)
        if expect_exact:
            ok = n == 1 and not others and len(m) == 1 and ('case=%d ' % case) in m[0]
        else:
            ok = n > 0 and not others
        return ok, '%s: %d mismatches on %s, %d on others%s' % (fname, n, name, sum(others.values()),
                                                               ('; ' + m[0][:70]) if m else '')

    ok1, t1 = self_test('plant-bit.txt', 'vmsumshs', True, 1000)
    ok2, t2 = self_test('plant-sat.txt', 'vsum4ubs', True, 2000)
    ok3, t3 = self_test('swap-round.txt', 'vmhraddshs', False)
    ok4, t4 = self_test('swap-sat.txt', 'vmsumuhs', False)
    for ok, t in ((ok1, t1), (ok2, t2), (ok3, t3), (ok4, t4)):
        check('E7', ok, t)

    print()
    print('| Instruction | Cases | Random | Edge | Mixed | Register blocks | SAT set by the G5 | Mismatches |')
    print('| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |')
    for n, r in rows.items():
        print('| `%s` | %s | %s | %s | %s | %s | %s | %s |' % (
            n, format(int(r['cases']), ','), format(int(r['random']), ','), format(int(r['edge']), ','),
            format(int(r['mixed']), ','), format(int(r['blocks']), ','), format(int(r['sat_set']), ','), r['mismatches']))
    print('| all 32 | %s | | | | | | %d |' % (format(total, ','), nmis))
    failed = [n for n, ok, _ in results if not ok]
    print()
    print('criteria failed: ' + (' '.join(failed) if failed else 'none'))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
