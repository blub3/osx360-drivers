#!/usr/bin/env python3
"""The four estimate instructions of two avtest outputs, element by element, against the exact value.

    estcmp.py REFERENCE CANDIDATE [--lanes]

For vrefp, vrsqrtefp, vexptefp and vlogefp: every line whose d= differs between the two files. For each element
that differs it computes the exact value of the operation on the element of vB (in double precision, from the
float32 input), and each file's error against it: relative for vrefp, vrsqrtefp and vexptefp, absolute for
vlogefp (the manual's measures, pages 6-122, 6-131, 6-67 and 6-69: one part in 4096, 4096, 16, and 2^-5).
Elements whose result is a zero, a denormal, an infinity or a NaN in either file are listed apart, with their
bits. --lanes prints every differing element. Prints one summary line per instruction.
"""
import math
import struct
import sys

BOUND = {'vrefp': ('rel', 1 / 4096.0), 'vrsqrtefp': ('rel', 1 / 4096.0), 'vexptefp': ('rel', 1 / 16.0),
         'vlogefp': ('abs', 1 / 32.0)}


def read(path):
    ins, rec = {}, {}
    for line in open(path, encoding='ascii', errors='replace'):
        line = line.rstrip('\n')
        if line.startswith('in '):
            _, name, val = line.split(' ', 2)
            ins[name] = val
        for sep in (' > ', ' ~ '):
            if sep in line and not line.startswith('#'):
                k, v = line.split(sep, 1)
                rec[k] = v
    return ins, rec


def lanes(hexs):
    raw = bytes.fromhex(hexs)
    return [struct.unpack('>I', raw[i:i + 4])[0] for i in range(0, 16, 4)]


def f32(bits):
    return struct.unpack('>f', struct.pack('>I', bits))[0]


def kind(bits):
    e, m = (bits >> 23) & 0xFF, bits & 0x7FFFFF
    if e == 0:
        return 'zero' if m == 0 else 'denormal'
    if e == 255:
        return 'inf' if m == 0 else 'nan'
    return 'normal'


def exact(op, x):
    try:
        if op == 'vrefp':
            return 1.0 / x
        if op == 'vrsqrtefp':
            return 1.0 / math.sqrt(x)
        if op == 'vexptefp':
            return 2.0 ** x
        if op == 'vlogefp':
            return math.log2(x)
    except (ZeroDivisionError, ValueError, OverflowError):
        return None
    return None


def err(op, got, ex):
    if ex is None or math.isinf(ex) or math.isnan(ex):
        return None
    if BOUND[op][0] == 'abs':
        return abs(got - ex)
    return abs(got - ex) / abs(ex) if ex != 0 else None


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    show = '--lanes' in sys.argv
    if len(args) != 2:
        print(__doc__)
        return 2
    ri, rr = read(args[0])
    ci, cr = read(args[1])
    if ri != ci:
        print('the inputs differ: the two files are not from the same program')
        return 2
    for op in ('vrefp', 'vrsqrtefp', 'vexptefp', 'vlogefp'):
        keys = [k for k in rr if k.split()[0] == op]
        diff = [k for k in keys if k in cr and rr[k] != cr[k]]
        nlanes, worst_r, worst_c, special = 0, 0.0, 0.0, []
        out_r = out_c = 0
        for k in diff:
            b = dict(f.split('=', 1) for f in k.split()[1:] if '=' in f).get('b')
            xs = lanes(ri[b])
            dr = lanes([f[2:] for f in rr[k].split() if f.startswith('d=')][0])
            dc = lanes([f[2:] for f in cr[k].split() if f.startswith('d=')][0])
            nj = '1' if 'nj=1' in k else '0'
            for i in range(4):
                if dr[i] == dc[i]:
                    continue
                nlanes += 1
                x = f32(xs[i])
                if nj == '1' and kind(xs[i]) == 'denormal':
                    x = math.copysign(0.0, x)
                ex = exact(op, x)
                if kind(dr[i]) != 'normal' or kind(dc[i]) != 'normal':
                    special.append((k, i, xs[i], x, ex, dr[i], dc[i]))
                    continue
                er, ec = err(op, f32(dr[i]), ex), err(op, f32(dc[i]), ex)
                if er is not None:
                    worst_r = max(worst_r, er)
                    out_r += er > BOUND[op][1]
                if ec is not None:
                    worst_c = max(worst_c, ec)
                    out_c += ec > BOUND[op][1]
                if show:
                    print('  %s [%d] x=%08x (%.9g): exact %.9g, ref %08x (%.9g, err %.3g), cand %08x (%.9g, err %.3g)' % (
                        k, i, xs[i], x, ex if ex is not None else float('nan'), dr[i], f32(dr[i]), er or 0,
                        dc[i], f32(dc[i]), ec or 0))
        b = BOUND[op]
        print('%-9s lines %d, differing %d (nj=0 %d, nj=1 %d), elements %d; normal results: worst %s error '
              'reference %.3g, candidate %.3g, bound %.3g; beyond it: reference %d, candidate %d; special %d' % (
                  op, len(keys), len(diff), sum('nj=0' in k for k in diff), sum('nj=1' in k for k in diff),
                  nlanes, 'relative' if b[0] == 'rel' else 'absolute', worst_r, worst_c, b[1], out_r, out_c,
                  len(special)))
        for k, i, xb, x, ex, d1, d2 in special:
            ulp = ''
            if kind(d1) in ('denormal', 'zero') and kind(d2) in ('denormal', 'zero') and ex is not None and ex != 0:
                e1, e2 = abs(f32(d1) - ex) / abs(ex), abs(f32(d2) - ex) / abs(ex)
                ulp = ', relative error reference %.3g, candidate %.3g' % (e1, e2)
            print('  special: %s [%d] x=%08x (%.9g), exact %.9g: reference %08x (%s), candidate %08x (%s)%s' % (
                k, i, xb, x, ex if ex is not None else float('nan'), d1, kind(d1), d2, kind(d2), ulp))
    return 0


if __name__ == '__main__':
    sys.exit(main())
