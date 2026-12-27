#!/usr/bin/env python3
"""Finds the values of gl-units (GPU plan step 4.3, r3a) in the recording of the measuring GLD.

  gl-units.py TEXT RECORDING
Each field is searched in the block it belongs to, as 32-bit word, 16-bit value, byte or float; a field counts as found at an
offset only if every drawing of its group has its value there and the group has at least two different values (the
counter-example is the drawing with another value). Prints one line per field: the offsets found.
"""
import importlib.util, os, struct, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/gl-draws.py'); g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)

def groups(records):
    out, now = [], []
    for r in records:
        if r[0] != 1: continue
        if r[1] == 22: out.append(now); now = []
        else: now.append(r)
    return out

def blocks(r, tag):
    return [b for t, _, b in r[3] if t == tag]

def search(pairs, kinds):
    """pairs: (value, bytes). Offsets where every pair matches, for each kind."""
    size = min(len(b) for _, b in pairs)
    values = set(v for v, _ in pairs)
    if len(values) < 2: return 'only %d value' % len(values)
    hits = []
    for kind in kinds:
        fmt, step = {'I': ('>I', 4), 'H': ('>H', 2), 'B': ('>B', 1), 'f': ('>f', 4)}[kind]
        for off in range(0, size - step + 1, step if kind != 'B' else 1):
            ok = True
            for v, b in pairs:
                x, = struct.unpack_from(fmt, b, off)
                if kind == 'f':
                    if not abs(x - v) < 1e-4: ok = False; break
                elif x != v: ok = False; break
            if ok: hits.append('%s%04x' % (kind, off))
    return hits

def main():
    draws, recs = g.truth(sys.argv[1]), g.load(sys.argv[2])
    gs = groups(recs)
    print('%d drawings, %d groups of records' % (len(draws), len(gs)))
    one = [(d, x[0]) for d, x in zip(draws, gs) if len(x) == 1]
    def sel(name): return [(d, r) for d, r in one if d['group'] == name]
    def field(label, group, tag, value, kinds):
        pairs = [(value(d), blocks(r, tag)[0]) for d, r in sel(group) if blocks(r, tag)]
        print('%-34s %-10s %s' % (label, group, search(pairs, kinds) if pairs else 'no drawings'))
    for k, c in enumerate('rgba'):
        field('unit 0 constant colour %s' % c, 'envcolor0', 'stat', lambda d, c=c: d['c%s0' % c] / 255.0, 'f')
        field('unit 1 constant colour %s' % c, 'constunit1', 'stat', lambda d, c=c: d['c%s1' % c] / 255.0, 'f')
    field('LOD bias of unit 0', 'lod', 'stat', lambda d: d['lodq'] / 4.0, 'f')
    field('alpha test function', 'alpha', 'stat', lambda d: d['func'], 'H')
    field('alpha test reference', 'alpha', 'stat', lambda d: d['ref'] / 255.0, 'f')
    for name in ('mag', 'min', 'wraps', 'wrapt'):
        field('texture %s (container of unit 0)' % name, 'filter', 'cs0 ', lambda d, n=name: d[n], 'IH')
    field('texture name, unit 0 (container)', 'filter', 'cs0 ', lambda d: d['texture0'], 'I')
    field('texture name, unit 1 (container)', 'constunit1', 'cs1 ', lambda d: d['texture1'], 'I')
    field('texture name, unit 1 (container)', 'three', 'cs1 ', lambda d: d['texture1'], 'I')
    field('texture name, unit 2 (container)', 'three', 'cs2 ', lambda d: d['texture2'], 'I')
    # vertices: the first vertex of the quad is (x, y); each unit's coordinate there is its offset
    for grp, units in (('constunit1', (1,)), ('three', (1, 2))):
        for u in units:
            for axis in ('s', 't'):
                pairs = []
                for d, r in sel(grp):
                    vs = blocks(r, 'vert')
                    if vs and len(vs[0]) >= 256: pairs.append((float(d['%s%d' % (axis, u)]), vs[0][:256]))
                print('%-34s %-10s %s' % ('vertex: unit %d coordinate %s' % (u, axis), grp, search(pairs, 'f')))
    for k, c in enumerate('rgba'):
        pairs = []
        for d, r in sel('smooth'):
            vs = blocks(r, 'vert')
            if vs and len(vs[0]) >= 1024:
                for i in range(4): pairs.append((d['%s%d' % (c, i)] / 255.0, vs[0][i * 256:(i + 1) * 256]))
        print('%-34s %-10s %s' % ('vertex: colour %s, each vertex' % c, 'smooth', search(pairs, 'f')))
    # the units' targets and set-ups in the state (unit stride 0x7c from g1a)
    for grp in ('constunit1', 'three'):
        d, r = sel(grp)[0]
        st = blocks(r, 'stat')[0]
        for u in range(3):
            base = 0x31d4 + u * 0x7c
            words = ' '.join('%08x' % struct.unpack_from('>I', st, base + 4 * i)[0] for i in range(11))
            print('state of unit %d in %-10s targets..: %s' % (u, grp, words))

main()
