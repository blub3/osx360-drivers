#!/usr/bin/env python3
"""Checks an avtest output against a second, independent description of some
instructions, written here in Python after the manual's pseudocode.

    avmodel.py OUTPUT

This does not test the G5. It tests the test: that "a=", "b=" and "c=" on a
line really are vA, vB and vC of the instruction, that the immediate on the
line is the one in the stub, that loads and stores see the memory the program
says they see, and that sat= and cr6= are read from the right bits. A harness
that mixed up two registers would give a reference that looks fine and means
something else.

Modelled: 76 mnemonic forms (see MODEL and the functions below). For
floating-point instructions only those elements are checked whose operands
are zero or normal numbers and whose exact result is a normal number; the
rest (NaN, infinity, denormal, results of zero) is left to the G5.

Exit status 0 if every modelled line agrees.
"""
import re
import sys
from fractions import Fraction

M32 = 0xFFFFFFFF


def split(v, size):
    """bytes(16) -> list of unsigned elements of size bytes."""
    return [int.from_bytes(v[i:i + size], 'big') for i in range(0, 16, size)]


def join(elems, size):
    return b''.join((e & ((1 << (8 * size)) - 1)).to_bytes(size, 'big') for e in elems)


def signed(x, bits):
    return x - (1 << bits) if x >> (bits - 1) else x


def elementwise(size, fn, sat=None):
    """fn(a, b) -> element (not yet clamped); sat: 'u' or 's' clamps and flags."""
    def run(a, b, c, imm):
        out, flag = [], 0
        for x, y in zip(split(a, size), split(b, size)):
            r = fn(x, y)
            bits = 8 * size
            if sat == 'u':
                if r < 0 or r >= 1 << bits:
                    flag = 1
                r = min(max(r, 0), (1 << bits) - 1)
            elif sat == 's':
                lo, hi = -(1 << (bits - 1)), (1 << (bits - 1)) - 1
                if r < lo or r > hi:
                    flag = 1
                r = min(max(r, lo), hi)
            out.append(r)
        return join(out, size), flag
    return run


def s8(f):
    return lambda x, y: f(signed(x, 8), signed(y, 8))


def s16(f):
    return lambda x, y: f(signed(x, 16), signed(y, 16))


def s32(f):
    return lambda x, y: f(signed(x, 32), signed(y, 32))


def whole(fn):
    def run(a, b, c, imm):
        r = fn(int.from_bytes(a, 'big'), int.from_bytes(b, 'big'), int.from_bytes(c, 'big') if c else 0)
        return (r & ((1 << 128) - 1)).to_bytes(16, 'big'), 0
    return run


def vperm(a, b, c, imm):
    src = a + b
    return bytes(src[x & 31] for x in c), 0


def vsldoi(a, b, c, imm):
    return (a + b)[imm:imm + 16], 0


def splat(size):
    def run(a, b, c, imm):
        return b[imm * size:(imm + 1) * size] * (16 // size), 0
    return run


def splat_imm(size):
    def run(a, b, c, imm):
        return join([imm] * (16 // size), size), 0
    return run


def merge(size, high):
    def run(a, b, c, imm):
        ea, eb = split(a, size), split(b, size)
        n = len(ea) // 2
        half = range(0, n) if high else range(n, 2 * n)
        out = []
        for i in half:
            out += [ea[i], eb[i]]
        return join(out, size), 0
    return run


def pack(size, mode):
    """Packs elements of size bytes into half the size. mode: 'm', 'ss'."""
    def run(a, b, c, imm):
        out, flag = [], 0
        bits = 4 * size
        for x in split(a, size) + split(b, size):
            if mode == 'ss':
                x = signed(x, 8 * size)
                lo, hi = -(1 << (bits - 1)), (1 << (bits - 1)) - 1
                if x < lo or x > hi:
                    flag = 1
                x = min(max(x, lo), hi)
            out.append(x)
        return join(out, size // 2), flag
    return run


def unpack(size, high):
    def run(a, b, c, imm):
        e = split(b, size)
        n = len(e) // 2
        e = e[:n] if high else e[n:]
        return join([signed(x, 8 * size) for x in e], 2 * size), 0
    return run


def octet_shift(left):
    def run(a, b, c, imm):
        n = (b[15] >> 3) & 15
        if left:
            return a[n:] + bytes(n), 0
        return bytes(n) + a[:16 - n], 0
    return run


def bit_shift(left):
    def run(a, b, c, imm):
        n = b[15] & 7
        if any((x & 7) != n for x in b):
            return None, 0          # the manual leaves it undefined
        v = int.from_bytes(a, 'big')
        v = (v << n) & ((1 << 128) - 1) if left else v >> n
        return v.to_bytes(16, 'big'), 0
    return run


def rotl(x, n, bits):
    n %= bits
    return ((x << n) | (x >> (bits - n))) & ((1 << bits) - 1)


def vmladduhm(a, b, c, imm):
    return join([x * y + z for x, y, z in zip(split(a, 2), split(b, 2), split(c, 2))], 2), 0


def mule(size, even, sgn):
    def run(a, b, c, imm):
        ea, eb = split(a, size), split(b, size)
        out = []
        for i in range(0 if even else 1, len(ea), 2):
            x, y = ea[i], eb[i]
            if sgn:
                x, y = signed(x, 8 * size), signed(y, 8 * size)
            out.append(x * y)
        return join(out, 2 * size), 0
    return run


def vsum4ubs(a, b, c, imm):
    out, flag = [], 0
    for i, w in enumerate(split(b, 4)):
        r = w + sum(a[4 * i:4 * i + 4])
        if r > M32:
            flag, r = 1, M32
        out.append(r)
    return join(out, 4), flag


def vsumsws(a, b, c, imm):
    r = signed(split(b, 4)[3], 32) + sum(signed(w, 32) for w in split(a, 4))
    flag = 0
    if r > 0x7FFFFFFF:
        flag, r = 1, 0x7FFFFFFF
    elif r < -0x80000000:
        flag, r = 1, -0x80000000
    return join([0, 0, 0, r], 4), flag


def compare(size, fn):
    """Element is all ones where fn(a, b). Also returns CR6 for the record form."""
    def run(a, b, c, imm):
        t = [fn(x, y) for x, y in zip(split(a, size), split(b, size))]
        d = join([-1 if x else 0 for x in t], size)
        return d, 0, (8 if all(t) else 0) | (2 if not any(t) else 0)
    return run


MODEL = {
    'vaddubm': elementwise(1, lambda x, y: (x + y) & 0xFF),
    'vadduhm': elementwise(2, lambda x, y: (x + y) & 0xFFFF),
    'vadduwm': elementwise(4, lambda x, y: (x + y) & M32),
    'vsububm': elementwise(1, lambda x, y: (x - y) & 0xFF),
    'vsubuhm': elementwise(2, lambda x, y: (x - y) & 0xFFFF),
    'vsubuwm': elementwise(4, lambda x, y: (x - y) & M32),
    'vaddubs': elementwise(1, lambda x, y: x + y, 'u'),
    'vsubuws': elementwise(4, lambda x, y: x - y, 'u'),
    'vaddsws': elementwise(4, s32(lambda x, y: x + y), 's'),
    'vsubsbs': elementwise(1, s8(lambda x, y: x - y), 's'),
    'vsubshs': elementwise(2, s16(lambda x, y: x - y), 's'),
    'vand': whole(lambda a, b, c: a & b),
    'vandc': whole(lambda a, b, c: a & ~b),
    'vor': whole(lambda a, b, c: a | b),
    'vnor': whole(lambda a, b, c: ~(a | b)),
    'vxor': whole(lambda a, b, c: a ^ b),
    'vsel': whole(lambda a, b, c: (a & ~c) | (b & c)),
    'vperm': vperm,
    'vsldoi': vsldoi,
    'vspltb': splat(1), 'vsplth': splat(2), 'vspltw': splat(4),
    'vspltisb': splat_imm(1), 'vspltish': splat_imm(2), 'vspltisw': splat_imm(4),
    'vmrghb': merge(1, True), 'vmrglw': merge(4, False), 'vmrglh': merge(2, False),
    'vpkuhum': pack(2, 'm'), 'vpkshss': pack(2, 'ss'), 'vpkswss': pack(4, 'ss'),
    'vupkhsb': unpack(1, True), 'vupklsh': unpack(2, False),
    'vslo': octet_shift(True), 'vsro': octet_shift(False),
    'vsl': bit_shift(True), 'vsr': bit_shift(False),
    'vrlh': elementwise(2, lambda x, y: rotl(x, y & 15, 16)),
    'vslw': elementwise(4, lambda x, y: (x << (y & 31)) & M32),
    'vsrb': elementwise(1, lambda x, y: x >> (y & 7)),
    'vsrab': elementwise(1, lambda x, y: signed(x, 8) >> (y & 7)),
    'vmladduhm': vmladduhm,
    'vmuleub': mule(1, True, False), 'vmulosh': mule(2, False, True),
    'vmaxsb': elementwise(1, s8(max)), 'vminuh': elementwise(2, min),
    'vavgub': elementwise(1, lambda x, y: (x + y + 1) >> 1),
    'vsum4ubs': vsum4ubs, 'vsumsws': vsumsws,
    'vcmpequb': compare(1, lambda x, y: x == y),
    'vcmpgtsh': compare(2, lambda x, y: signed(x, 16) > signed(y, 16)),
    'vcmpgtuw': compare(4, lambda x, y: x > y),
}

# ---- floating point: exact arithmetic, only where the result is a normal number


def f32_value(bits):
    """Fraction for zero and normal numbers, None for the rest."""
    e, m = (bits >> 23) & 0xFF, bits & 0x7FFFFF
    if e == 255 or (e == 0 and m):
        return None
    if e == 0:
        return Fraction(0)
    v = Fraction(m | 0x800000) * Fraction(2) ** (e - 150)
    return -v if bits >> 31 else v


def f32_round(x):
    """Bits of x rounded to nearest even, None unless the result is normal."""
    if x == 0:
        return None
    sign, x = (1 if x < 0 else 0), abs(x)
    e = x.numerator.bit_length() - x.denominator.bit_length()
    if Fraction(2) ** e > x:
        e -= 1
    q = x / Fraction(2) ** (e - 23)
    m = q.numerator // q.denominator
    rem = q - m
    if rem > Fraction(1, 2) or (rem == Fraction(1, 2) and m & 1):
        m += 1
    if m == 1 << 24:
        m, e = 1 << 23, e + 1
    if e < -126 or e > 127:
        return None
    return sign << 31 | (e + 127) << 23 | (m - (1 << 23))


def fp_elementwise(fn, uses_c=False):
    """Returns a list of four expected bit patterns, None where not modelled."""
    def run(a, b, c, imm):
        out = []
        for i in range(4):
            vals = [f32_value(split(v, 4)[i]) for v in ((a, b, c) if uses_c else (a, b))]
            out.append(None if any(v is None for v in vals) else f32_round(fn(*vals)))
        return out
    return run


def vcf(sgn):
    def run(a, b, c, imm):
        out = []
        for w in split(b, 4):
            x = Fraction(signed(w, 32) if sgn else w) / (1 << imm)
            out.append(0 if x == 0 else f32_round(x))
        return out
    return run


FP_MODEL = {
    'vaddfp': fp_elementwise(lambda a, b: a + b),
    'vsubfp': fp_elementwise(lambda a, b: a - b),
    'vmaddfp': fp_elementwise(lambda a, b, c: a * c + b, True),
    'vnmsubfp': fp_elementwise(lambda a, b, c: -(a * c - b), True),
    'vcfsx': vcf(True), 'vcfux': vcf(False),
}


def vct(sgn):
    """Returns (elements or None, sat or None)."""
    def run(b, imm):
        out, flag = [], 0
        for w in split(b, 4):
            v = f32_value(w)
            if v is None:
                return None, None
            x = v * (1 << imm)
            t = x.numerator // x.denominator if x >= 0 else -((-x.numerator) // x.denominator)
            lo, hi = (-(1 << 31), (1 << 31) - 1) if sgn else (0, M32)
            if t < lo or t > hi:
                flag = 1
            out.append(min(max(t, lo), hi))
        return join(out, 4), flag
    return run


# ---- memory, as avtest sets it up
MEM = bytes((i * 7 + 0x11) & 0xFF for i in range(64))
PAT = bytes.fromhex('a55ac33c817eff000ff099660180fe7f')


def main():
    inputs, checked, bad, per = {}, 0, 0, {}

    def report(line, expected):
        nonlocal bad
        bad += 1
        if bad <= 20:
            print('MISMATCH: %s\n    the model expects %s' % (line, expected))

    for line in open(sys.argv[1]):
        line = line.rstrip('\n')
        if line.startswith('in '):
            _, name, value = line.split()
            inputs[name] = bytes.fromhex(value)
            continue
        if line.startswith('#') or ' > ' not in line:
            continue
        key, value = line.split(' > ', 1)
        name = key.split()[0]
        kf = dict(f.split('=', 1) for f in key.split()[1:] if '=' in f)
        vf = dict(f.split('=', 1) for f in value.split() if '=' in f)
        base = name.rstrip('.')
        a, b, c = (inputs.get(kf.get(k)) for k in 'abc')
        imm = int(kf['i']) if 'i' in kf else None
        sat0 = int(kf.get('sat0', 0))

        if base in MODEL and (name == base or base.startswith('vcmp')):
            res = MODEL[base](a, b, c, imm)
            if res[0] is None:
                continue
            exp = 'd=%s sat=%d' % (res[0].hex(), res[1] | sat0)
            if name.endswith('.'):
                exp += ' cr6=%x' % res[2]
            if value != exp:
                report(line, exp)
        elif name in FP_MODEL:
            exp = FP_MODEL[name](a, b, c, imm)
            got = split(bytes.fromhex(vf['d']), 4)
            if all(e is None for e in exp):
                continue
            if any(e is not None and e != g for e, g in zip(exp, got)):
                report(line, ' '.join('--------' if e is None else '%08x' % e for e in exp))
        elif name in ('vctsxs', 'vctuxs'):
            d, flag = vct(name == 'vctsxs')(b, imm)
            if d is None:
                continue
            exp = 'd=%s sat=%d' % (d.hex(), flag | sat0)
            if value != exp:
                report(line, exp)
        elif name in ('lvx', 'lvxl', 'lvebx', 'lvehx', 'lvewx', 'lvsl', 'lvsr'):
            off = int(kf['off'])
            if name in ('lvx', 'lvxl'):
                d = MEM[16:32].hex()
            elif name == 'lvsl':
                d = bytes(range(off, off + 16)).hex()
            elif name == 'lvsr':
                d = bytes(range(16 - off, 32 - off)).hex()
            else:
                size = {'lvebx': 1, 'lvehx': 2, 'lvewx': 4}[name]
                first = off & ~(size - 1)
                d = ''.join(MEM[16 + i:17 + i].hex() if first <= i < first + size else '..' for i in range(16))
            exp = 'd=%s sat=0' % d
            if value != exp:
                report(line, exp)
        elif name in ('stvx', 'stvxl', 'stvebx', 'stvehx', 'stvewx'):
            off = int(kf['off'])
            size = {'stvx': 16, 'stvxl': 16, 'stvebx': 1, 'stvehx': 2, 'stvewx': 4}[name]
            first = off & ~(size - 1)
            mem = bytearray(MEM[:48])
            mem[16 + first:16 + first + size] = PAT[first:first + size]
            exp = 'mem=%s sat=0' % mem.hex()
            if value != exp:
                report(line, exp)
        elif name == 'mfvscr':
            exp = 'd=%032x' % int(kf['in'], 16)
            if value != exp:
                report(line, exp)
        else:
            continue
        checked += 1
        per[name] = per.get(name, 0) + 1

    print('%d lines of %d instruction forms checked against the model, %d mismatches' % (checked, len(per), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
