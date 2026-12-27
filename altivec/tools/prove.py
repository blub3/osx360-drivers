#!/usr/bin/env python3
"""Proof that the comparison can fail (criteria P2 to P4 of LOG.md).

    prove.py REFERENCE SECOND_RUN SWAP_RUN

REFERENCE and SECOND_RUN are two outputs of avtest on the G5. SWAP_RUN is the
output of "avtest -swap vaddubm vaddubs" (the tests of vaddubm run with the
stub of vaddubs).

P2  the reference against the second run: 0 differences, exit status 0
P3  five planted errors, each in a copy of the reference; each must be
    reported as exactly 1 difference of the right kind on the planted line,
    with exit status 1
P4  the swap run: differences for vaddubm only

Exit status 0 if all pass.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def compare(ref, cand, *opts):
    p = subprocess.run([sys.executable, os.path.join(HERE, 'avcompare.py')] + list(opts) + [ref, cand],
                       capture_output=True, text=True)
    return p.returncode, p.stdout


def nth(lines, prefix, n, also=''):
    """Index of the n-th line (from 1) that starts with prefix and holds also."""
    seen = 0
    for i, line in enumerate(lines):
        if line.startswith(prefix) and also in line:
            seen += 1
            if seen == n:
                return i
    raise SystemExit('no line %d with %r' % (n, prefix))


def plant(lines, kind):
    """Returns (new lines, key of the planted line, expected kind, what was done)."""
    out = list(lines)
    if kind == 'digit':
        i = nth(out, 'vmsumshs ', 100)
        m = re.search(r'd=([0-9a-f]{32})', out[i])
        d = m.group(1)
        new = d[:-1] + '%x' % (int(d[-1], 16) ^ 1)
        out[i] = out[i].replace('d=' + d, 'd=' + new)
        what, expect = 'last hex digit of d= changed (%s to %s)' % (d[-1], new[-1]), 'wrong result'
    elif kind == 'sat':
        i = nth(out, 'vaddsws ', 1, ' sat=0')
        out[i] = out[i].replace(' sat=0', ' sat=1')
        what, expect = 'sat=0 changed to sat=1', 'wrong result'
    elif kind == 'cr6':
        i = nth(out, 'vcmpgtub. ', 1)
        m = re.search(r'cr6=([0-9a-f])', out[i])
        new = '%x' % (int(m.group(1), 16) ^ 2)
        out[i] = out[i].replace('cr6=' + m.group(1), 'cr6=' + new)
        what, expect = 'cr6=%s changed to cr6=%s' % (m.group(1), new), 'wrong result'
    elif kind == 'trap':
        i = nth(out, 'vperm ', 7)
        out[i] = out[i].split(' > ')[0] + ' > TRAP ILL at=insn\n'
        what, expect = 'result replaced by TRAP ILL at=insn', 'traps'
    elif kind == 'missing':
        i = nth(out, 'lvsr ', 3)
        key = lines[i].split(' > ')[0]
        del out[i]
        return out, key, 'missing', 'line %d removed' % (i + 1)
    return out, lines[i].split(' > ')[0], expect, 'line %d: %s' % (i + 1, what)


def main():
    ref, second, swap = sys.argv[1:4]
    lines = open(ref).readlines()
    ok = True

    def result(name, passed, text):
        nonlocal ok
        ok = ok and passed
        print('%s %s: %s' % (name, 'pass' if passed else 'FAIL', text))

    code, out = compare(ref, second)
    result('P2', code == 0 and '\n0 differences\n' in out,
           'reference against a second run: exit status %d, "%s"' % (code, out.strip().split('\n')[-1]))

    with tempfile.TemporaryDirectory() as tmp:
        for n, kind in enumerate(('digit', 'sat', 'cr6', 'trap', 'missing'), 1):
            planted, key, expect, what = plant(lines, kind)
            path = os.path.join(tmp, kind + '.txt')
            open(path, 'w').writelines(planted)
            # The planted copy as the candidate, and (where the line count
            # allows it) as the reference, which is the brief's wording.
            ways = [('reference against the planted copy', ref, path, expect)]
            if kind != 'missing':
                ways.append(('planted copy as the reference, a real run against it', path, second,
                             'wrong result' if kind == 'trap' else expect))
            for label, r, c, exp in ways:
                code, out = compare(r, c)
                found = re.findall(r'^DIFFERENCE \(([^)]*)\): (.*)$', out, re.M)
                good = code == 1 and found == [(exp, key)]
                result('P3.%d' % n, good,
                       '%s; %s: exit status %d, %d difference(s)%s' % (
                           what, label, code, len(found),
                           ''.join(' [%s: %s]' % f for f in found[:3])))
                notes = [l for l in out.split('\n') if l.startswith('NOTE')]
                for note in notes:
                    print('      ' + note)

    code, out = compare(ref, swap, '--table')
    m = re.search(r'^instructions with differences \((\d+)\): (.*)$', out, re.M)
    found = re.findall(r'^DIFFERENCE \(([^)]*)\): (\S+)', out, re.M)
    works = len(re.findall(r'  works$', out, re.M))
    kinds = sorted(set(k for k, _ in found))
    result('P4', code == 1 and m is not None and m.group(2) == 'vaddubm' and len(found) > 0,
           'vaddubm run with the stub of vaddubs: exit status %d, %d differences (%s), instructions with differences: %s; '
           '%d other table lines say "works"' % (code, len(found), ', '.join(kinds), m.group(2) if m else '?', works))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
