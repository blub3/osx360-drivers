#!/usr/bin/env python3
"""Finds where GLEngine's state says that a program is on, in the recording of gl-prog (GPU plan step 4.3, r3d).

  gl-prog.py TEXT RECORDING
For "fragment program on" and "vertex program on": the bits of the state ("stat") that have one value in every drawing with
the program on and another in every drawing with it off (off and unbound, and bound but off), looked at bit by bit. For the
bound names: the 32-bit words equal to the bound program's name in every drawing (at least two names). Prints how many records each drawing has, then the offsets.
"""
import importlib.util, os, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/gl-draws.py'); g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)
source = open(here + '/gl-units.py').read().replace('\nmain()\n', '\n')     # its helpers only
u = {'__file__': here + '/gl-units.py'}
exec(compile(source, 'gl-units.py', 'exec'), u)


def flags(pairs):
    """pairs: (on, bytes). The bits that are set in every drawing with the program on and clear in every one with it off, or
    the other way round (a flag may share its byte with others)."""
    size = min(len(b) for _, b in pairs)
    out = []
    for off in range(size):
        for bit in range(8):
            m = 0x80 >> bit
            on = set(bool(b[off] & m) for v, b in pairs if v)
            off_ = set(bool(b[off] & m) for v, b in pairs if not v)
            if len(on) == 1 and len(off_) == 1 and on != off_:
                out.append('%04x:%02x%s' % (off, m, '' if on.pop() else ' (clear when on)'))
    return out


def main():
    draws, recs = g.truth(sys.argv[1]), g.load(sys.argv[2])
    gs = u['groups'](recs)
    print('%d drawings, %d groups of records' % (len(draws), len(gs)))
    print('records per drawing: %s' % ' '.join(str(len(x)) for x in gs))
    one = [(d, x[0]) for d, x in zip(draws, gs) if len(x) == 1 and u['blocks'](x[0], 'stat')]
    print('drawings with one record and a state: %d' % len(one))
    st = [(d, u['blocks'](r, 'stat')[0]) for d, r in one]
    for name in ('fp', 'vp'):
        pairs = [(d[name], b) for d, b in st]
        print('%s on: %d drawings on, %d off; bits (offset:mask): %s' % (name, sum(1 for v, _ in pairs if v), sum(1 for v, _ in pairs if not v), flags(pairs) or 'nothing'))
        names = [(d[name + 'name'], b) for d, b in st if d[name + 'name']]
        print('%s bound name: %s' % (name, u['search'](names, 'I') if names else 'no drawings'))


main()
