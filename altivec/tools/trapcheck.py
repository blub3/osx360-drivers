#!/usr/bin/env python3
"""Checks the outputs of tools/g5-trap.sh against LOG.md's criteria T1 to T4
(AV-5, host part).

    trapcheck.py REFERENCE DIR

DIR holds plain.txt, names.txt, one-NAME.txt and .err for every name,
all1/all2 (.txt, .err) and nowrite (.txt, .err). Every .err ends with the
avtest's counts and a line "exit N". Exit status 0: all criteria pass.
"""
import hashlib
import os
import re
import subprocess
import sys

COUNTS = re.compile(r'avtest: emulated (\d+) traps \(context without all registers (\d+), refused (\d+)\)')
NO_WRITE = {'dst', 'dstt', 'dstst', 'dststt', 'dss', 'dssall'}


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def counts(path):
    """(emulated, notvalid, refused, exit status) from an .err file."""
    text = read(path).decode('ascii', 'replace')
    m = COUNTS.search(text)
    e = re.search(r'^exit (\d+)$', text, re.M)
    if not m or not e:
        return None
    return int(m.group(1)), int(m.group(2)), int(m.group(3)), int(e.group(1))


def main():
    if len(sys.argv) != 3:
        sys.stderr.write(__doc__)
        return 2
    ref_path, d = sys.argv[1], sys.argv[2]
    ref = read(ref_path)
    fail = 0

    plain = read(os.path.join(d, 'plain.txt'))
    sha_ref, sha_plain = hashlib.sha1(ref).hexdigest(), hashlib.sha1(plain).hexdigest()
    if plain == ref:
        print('T1 pass: the plain run is byte-identical to %s (SHA-1 %s)' % (ref_path, sha_ref))
        base = ref
    else:
        print('T1 FAIL: the plain run differs from %s (SHA-1 %s, reference %s); T2 and T3 are judged against the plain run'
              % (ref_path, sha_plain, sha_ref))
        base = plain
        fail = 1

    names = read(os.path.join(d, 'names.txt')).decode().split()
    total = 0
    t2 = []
    for n in names:
        out = read(os.path.join(d, 'one-%s.txt' % n))
        c = counts(os.path.join(d, 'one-%s.err' % n))
        ok = out == base and c is not None and c[0] > 0 and c[1:] == (0, 0, 0)
        t2.append((n, c, out == base, ok))
        if c:
            total += c[0]
        if not ok:
            fail = 1
    good = sum(1 for x in t2 if x[3])
    print('T2 %s: %d of %d forms, each forced alone, give the reference byte for byte with 0 refused'
          % ('pass' if good == len(t2) else 'FAIL', good, len(t2)))
    print('   %-12s %8s  %s' % ('form', 'traps', 'output'))
    for n, c, same, ok in t2:
        print('   %-12s %8s  %s%s' % (n, c[0] if c else '?', 'identical' if same else 'DIFFERS',
                                    '' if ok else '  <- FAIL %s' % (c,)))

    for i in (1, 2):
        out = read(os.path.join(d, 'all%d.txt' % i))
        c = counts(os.path.join(d, 'all%d.err' % i))
        ok = out == base and c is not None and c == (total, 0, 0, 0)
        print('T3 %s: all %d forms at once, run %d: output %s, counts %s (sum of T2: %d)'
              % ('pass' if ok else 'FAIL', len(names), i, 'identical' if out == base else 'DIFFERS', c, total))
        if not ok:
            fail = 1

    c = counts(os.path.join(d, 'nowrite.err'))
    r = subprocess.run([sys.executable, '-I', os.path.join(os.path.dirname(__file__), 'avcompare.py'), '--table',
                        ref_path, os.path.join(d, 'nowrite.txt')], capture_output=True, text=True)
    m = re.search(r'^instructions with differences \(\d+\): (.*)$', r.stdout, re.M)
    got = set(m.group(1).split()) if m else set()
    want = set(names) - NO_WRITE
    ok = got == want and c is not None and c[0] == total and c[1:] == (0, 0, 0)
    print('T4 %s: the control without write-back differs in %d forms, expected %d; counts %s'
          % ('pass' if ok else 'FAIL', len(got), len(want), c))
    if got - want:
        print('   differs but should not: %s' % ' '.join(sorted(got - want)))
    if want - got:
        print('   should differ but does not: %s' % ' '.join(sorted(want - got)))
    if not ok:
        fail = 1
    with open(os.path.join(d, 'nowrite-compare.txt'), 'w') as f:
        f.write(r.stdout)
    return fail


if __name__ == '__main__':
    sys.exit(main())
