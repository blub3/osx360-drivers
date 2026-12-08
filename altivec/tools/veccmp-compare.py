#!/usr/bin/env python3
"""Compare a veccmp run with the G5 reference (LOG.md, "veccmp", criteria V1 to V5).
Usage: python3 -I tools/veccmp-compare.py REF GOT

V1  the run ended: "end cases=28 errs=0", every case's in= equal to the reference's.
V2  every "check" line (formulas and C products, independent of the library version) is
    equal=M of M.
V3  every exact case byte-identical to the reference (all vImage and vBigNum cases and
    vDSP_vclipc with its counts).
V4  the three float controls within their worst-case summation bounds, n * 2^-24 * n
    (inputs and coefficients in [-1, 1)): vDSP_dotpr n 1000, vDSP_conv 16 taps,
    cblas_sgemm K 25.
V5  recorded: the header (altivec=, commpage capabilities).
"""
import struct
import sys

FLOAT = {'vDSP_dotpr': 1000, 'vDSP_conv': 16, 'cblas_sgemm': 25}


def parse(path):
    hdr, cases, data, checks, end = [], {}, {}, {}, None
    for line in open(path):
        line = line.rstrip('\n')
        if line.startswith('#'):
            hdr.append(line)
        elif line.startswith('case '):
            f = line.split()
            kv = dict(x.split('=', 1) for x in f[2:])
            cases[f[1]] = kv
            data[f[1]] = bytearray()
        elif line.startswith('d '):
            f = line.split()
            data[f[1]] += bytes.fromhex(f[3])
        elif line.startswith('check '):
            f = line.split()
            checks[f[1]] = (f[3], int(f[5]))
        elif line.startswith('end '):
            end = line
    return hdr, cases, data, checks, end


def floats(b):
    return struct.unpack('>%df' % (len(b) // 4), bytes(b))


def main():
    ref, got = sys.argv[1], sys.argv[2]
    rh, rc, rd, rk, re_ = parse(ref)
    gh, gc, gd, gk, ge = parse(got)
    v = {}
    v['V1'] = ge == 'end cases=28 errs=0' and set(gc) == set(rc) and all(
        gc[c]['in'] == rc[c]['in'] for c in rc if c in gc)
    print('V1 %s: end %r; cases %d of %d; inputs equal %d' % (
        'pass' if v['V1'] else 'FAIL', ge, len(gc), len(rc),
        sum(1 for c in rc if c in gc and gc[c]['in'] == rc[c]['in'])))
    bad = [k for k in rk if k not in gk or gk[k][0].split('=')[1] != str(gk[k][1])]
    v['V2'] = len(gk) == len(rk) and not bad
    print('V2 %s: %d check lines, failing: %s' % ('pass' if v['V2'] else 'FAIL', len(gk), bad or 'none'))
    for k in sorted(gk):
        print('   %s %s of %d' % (k, gk[k][0], gk[k][1]))
    diff = []
    for c in rc:
        if c in FLOAT or c not in gd:
            continue
        if gd[c] != rd[c]:
            n = sum(1 for a, b in zip(gd[c], rd[c]) if a != b) + abs(len(gd[c]) - len(rd[c]))
            first = next((i for i, (a, b) in enumerate(zip(gd[c], rd[c])) if a != b), min(len(gd[c]), len(rd[c])))
            diff.append((c, n, first, len(rd[c])))
    v['V3'] = not diff
    print('V3 %s: %d exact cases, differing: %d' % ('pass' if v['V3'] else 'FAIL',
          len([c for c in rc if c not in FLOAT]), len(diff)))
    for c, n, first, tot in diff:
        print('   %s: %d of %d bytes differ, first at +%d' % (c, n, tot, first))
    ok4 = True
    for c, n in FLOAT.items():
        if c not in gd:
            ok4 = False
            print('   %s missing' % c)
            continue
        bound = n * 2.0 ** -24 * n
        worst = max(abs(a - b) for a, b in zip(floats(gd[c]), floats(rd[c])))
        same = gd[c] == rd[c]
        ok4 = ok4 and worst <= bound
        print('   %s: max |diff| %.3g, bound %.3g, %s' % (c, worst, bound, 'identical' if same else 'within' if worst <= bound else 'OVER'))
    v['V4'] = ok4
    print('V4 %s' % ('pass' if ok4 else 'FAIL'))
    print('V5 recorded: ' + ' | '.join(h for h in gh if 'machine' in h))
    print('verdict: ' + ' '.join('%s=%s' % (k, 'pass' if v[k] else 'FAIL') for k in sorted(v)))


if __name__ == '__main__':
    main()
