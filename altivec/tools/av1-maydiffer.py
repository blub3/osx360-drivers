#!/usr/bin/env python3
"""Counts the result lines of an avtest output that the census's three
allowed differences can touch (LOG.md, "The three differences against the
manual" and "The census for step A", CC6). Run with -I:

    python3 -I tools/av1-maydiffer.py out/run1.txt

vsl, vsr: a line may differ if the low three bits of vB's 16 bytes are not
all equal (manual p. 6-134 and 6-146: the result is undefined then).
vlogefp (p. 6-69): the table of special values fixes the result for -inf,
values below 0, +-0, +inf and NaN; every other element is an estimate. A
line may differ if one of its four elements is an estimate: positive,
finite, not 0 (a denormal counts only with nj=0; with NJ = 1 it is truncated
to 0). Of the fixed results, QNaN's bits are not given by the table; those
lines are counted apart."""
import re
import struct
import sys


def main():
    inputs, lines = {}, []
    for line in open(sys.argv[1]):
        m = re.match(r'in (v\d+) ([0-9a-f]{32})$', line.strip())
        if m:
            inputs[m.group(1)] = bytes.fromhex(m.group(2))
        elif not line.startswith('#'):
            lines.append(line.rstrip('\n'))
    result_lines = sum(1 for l in lines if ' > ' in l or ' ~ ' in l)
    count = {}
    for l in lines:
        name = l.split(' ', 1)[0]
        if name not in ('vsl', 'vsr', 'vlogefp') or (' > ' not in l and ' ~ ' not in l):
            continue
        b = inputs[re.search(r' b=(v\d+)', l).group(1)]
        c = count.setdefault(name, {'lines': 0, 'may differ': 0, 'QNaN only': 0})
        c['lines'] += 1
        if name in ('vsl', 'vsr'):
            if len(set(x & 7 for x in b)) > 1:
                c['may differ'] += 1
            continue
        nj = re.search(r' nj=(\d)', l).group(1) == '1'
        est = qnan = False
        for (w,) in struct.iter_unpack('>I', b):
            sign, exp, frac = w >> 31, (w >> 23) & 0xFF, w & 0x7FFFFF
            if exp == 0xFF:
                qnan = qnan or frac != 0 or sign == 1      # NaN, or -inf: QNaN
            elif exp == 0 and (frac == 0 or nj):
                pass                                        # +-0 (or a denormal with NJ = 1): -inf
            elif sign == 1:
                qnan = True                                 # below 0: QNaN
            else:
                est = True                                  # positive, finite: an estimate
        if est:
            c['may differ'] += 1
        elif qnan:
            c['QNaN only'] += 1
    print('result lines (" > " or " ~ "): %d' % result_lines)
    total = 0
    for name in ('vsl', 'vsr', 'vlogefp'):
        c = count.get(name, {'lines': 0, 'may differ': 0, 'QNaN only': 0})
        total += c['may differ']
        extra = ', %d more whose only fixed results are QNaN (bits not given)' % c['QNaN only'] if name == 'vlogefp' else ''
        print('%-8s %d lines, %d may differ%s' % (name, c['lines'], c['may differ'], extra))
    print('in all: %d of %d result lines may differ' % (total, result_lines))


if __name__ == '__main__':
    main()
