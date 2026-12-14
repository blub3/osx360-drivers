#!/usr/bin/env python3
"""Finds the values of gl-raster (roadmap G-03, the reading part) in the recording of the measuring GLD.

  gl-raster.py TEXT RECORDING

Each state field is searched in GLEngine's state ("stat") of the drawings that set it, as 32-bit word, 16-bit value, byte, float
or double; flags bit by bit. A field counts as found at an offset only if every such drawing has its value there and there are
at least two different values (as gl-units.py). Then what GLEngine does before a slot is called: culling (are culled triangles
given to the renderer?), flat shading (are the colours made equal?), polygon offset (is z moved?), the depth range (is the
vertex's z in window depth?). Prints one line per field or question.
"""
import importlib.util, os, struct, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/gl-draws.py'); g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)
source = open(here + '/gl-units.py').read().replace('\nmain()\n', '\n')
u = {'__file__': here + '/gl-units.py'}
exec(compile(source, 'gl-units.py', 'exec'), u)

FINISH, CLEAR = 22, 1
DRAWING_SLOTS = set(range(6, 19))          # points to polygon by pointers


def truth(path):
    out = []
    for line in open(path):
        f = line.split()
        if not f or f[0] != 'draw': continue
        d = {'number': int(f[1]), 'group': f[2]}
        for w in f[3:]:
            k, x = w.split('=')
            d[k] = float(x) if '.' in x else int(x, 0)
        out.append(d)
    return out


def search(pairs, kinds):
    """As gl-units.search, with doubles ('d') and a looser float match for values printed with 4 to 6 decimals."""
    size = min(len(b) for _, b in pairs)
    if len(set(v for v, _ in pairs)) < 2: return 'only one value'
    hits = []
    for kind in kinds:
        fmt, step = {'I': ('>I', 4), 'H': ('>H', 2), 'B': ('>B', 1), 'f': ('>f', 4), 'd': ('>d', 8)}[kind]
        for off in range(0, size - step + 1, 1 if kind == 'B' else 2 if kind == 'H' else 4):
            ok = True
            for v, b in pairs:
                x, = struct.unpack_from(fmt, b, off)
                if kind in 'fd':
                    if not abs(x - v) < 2e-6: ok = False; break
                elif x != v: ok = False; break
            if ok: hits.append('%s%04x' % (kind, off))
    return hits or 'nowhere'


def flags(pairs):
    """Bits with one value in every drawing with the flag on and the other in every one with it off."""
    size = min(len(b) for _, b in pairs)
    if len(set(v for v, _ in pairs)) < 2: return 'only one value'
    out = []
    for off in range(size):
        for bit in range(8):
            m = 0x80 >> bit
            on = set(bool(b[off] & m) for v, b in pairs if v)
            off_ = set(bool(b[off] & m) for v, b in pairs if not v)
            if len(on) == 1 and len(off_) == 1 and on != off_:
                out.append('%04x:%02x%s' % (off, m, '' if on.pop() else ' (clear when on)'))
    return out or 'nowhere'


def slotRecords(group):
    return [r for r in group if r[1] in DRAWING_SLOTS]


def vertices(record):
    """(x, y, z, w, r, g, b, a) of each vertex in the record's 'vert' blocks."""
    out = []
    for t, _, b in record[3]:
        if t != 'vert': continue
        for at in range(0, len(b) - 255, 256):
            out.append(struct.unpack_from('>4f', b, at) + struct.unpack_from('>4f', b, at + 0x30))
    return out


def main():
    draws, recs = truth(sys.argv[1]), g.load(sys.argv[2])
    gs = u['groups'](recs)
    print('%d drawings, %d groups of records' % (len(draws), len(gs)))
    if len(gs) != len(draws):
        print('FAIL the groups do not match the drawings'); return 1
    by = lambda name: [(d, x) for d, x in zip(draws, gs) if d['group'] == name]

    # The state fields, from the drawings with one drawing record and a state.
    def states(names):
        out = []
        for d, x in zip(draws, gs):
            if d['group'] not in names: continue
            rs = slotRecords(x)
            if len(rs) == 1 and u['blocks'](rs[0], 'stat'): out.append((d, u['blocks'](rs[0], 'stat')[0], rs[0]))
        return out
    raster = states(('raster',))
    print('raster drawings with one record and a state: %d of %d; slots %s' % (len(raster), len(by('raster')),
          sorted(set('0x%x' % (r[1] * 4) for _, _, r in raster))))
    words = ['depthfunc', 'front', 'cullmode', 'stencilfunc', 'sfail', 'dpfail', 'dppass', 'equation']
    numbers = ['stencilref', 'stencilvaluemask', 'stencilwritemask']
    floats = ['factor', 'units', 'blendr', 'blendg', 'blendb', 'blenda', 'linewidth', 'pointsize', 'near', 'far']
    bools = ['depthmask', 'depthon', 'offsetfill', 'offsetline', 'offsetpoint', 'stencilon', 'dither']
    for name in words: print('%-18s %s' % (name, search([(d[name], b) for d, b, _ in raster], 'HI')))
    for name in numbers: print('%-18s %s' % (name, search([(d[name], b) for d, b, _ in raster], 'IHB')))
    for name in floats: print('%-18s %s' % (name, search([(d[name], b) for d, b, _ in raster], 'fd')))
    for name in bools: print('%-18s %s' % (name, flags([(d[name], b) for d, b, _ in raster])))
    both = states(('raster', 'cull'))
    print('%-18s %s' % ('cull on', flags([(1 if d['group'] == 'cull' else 0, b) for d, b, _ in both])))

    # Culling: are culled triangles handed to the renderer?
    cull = by('cull')
    # GL's rule from the recorded fields (gl-raster's own "culled=" of build 9fbf61fe took the y flip of its glOrtho for a change of
    # winding; it is not one: a triangle clockwise on the screen is clockwise in window coordinates).
    def culledByRule(d):
        isFront = (d['cw'] == 1) == (d['front'] == 0x900)
        return d['cullmode'] == 0x408 or (d['cullmode'] == 0x404 and isFront) or (d['cullmode'] == 0x405 and not isFront)
    culled = [len(slotRecords(x)) for d, x in cull if culledByRule(d)]
    kept = [len(slotRecords(x)) for d, x in cull if not culledByRule(d)]
    wrong = [d['number'] for d, x in cull if bool(slotRecords(x)) == culledByRule(d)]
    print('cull: drawings against the rule: %s' % (wrong or 'none'))
    print('cull: %d culled by GL\'s rule, %d of them reached a slot; %d not culled, %d of them reached a slot' %
          (len(culled), sum(1 for n in culled if n), len(kept), sum(1 for n in kept if n)))

    # Flat shading: the colours of the three vertices.
    for d, x in by('flat'):
        rs = slotRecords(x)
        vs = vertices(rs[0]) if len(rs) == 1 else []
        given = [(d['r%d' % i] / 255, d['g%d' % i] / 255, d['b%d' % i] / 255) for i in range(3)]
        got = [tuple(round(c, 4) for c in v[4:7]) for v in vs]
        same = len(set(got)) == 1
        which = [i for i in range(3) if got and all(abs(got[0][k] - given[i][k]) < 1e-3 for k in range(3))]
        print('flat %d: slot %s, %d vertices, colours %s%s' % (d['number'], ['0x%x' % (r[1] * 4) for r in rs], len(vs),
              'all equal' if same else 'different', (', equal to the given colour of vertex %s' % which) if same else ''))

    # Polygon offset: the same triangle without and with it.
    off = by('offset')
    for a, b in zip(off[0::2], off[1::2]):
        ra, rb = slotRecords(a[1]), slotRecords(b[1])
        va, vb = (vertices(ra[0]) if len(ra) == 1 else []), (vertices(rb[0]) if len(rb) == 1 else [])
        if any(a[0]['%s%d' % (k, i)] != b[0]['%s%d' % (k, i)] for k in 'xyz' for i in range(3)):
            print('offset %d/%d: FAIL not the same triangle' % (a[0]['number'], b[0]['number'])); continue
        if len(va) != 3 or len(vb) != 3:
            print('offset %d/%d: records %d and %d' % (a[0]['number'], b[0]['number'], len(ra), len(rb))); continue
        dz = [vb[i][2] - va[i][2] for i in range(3)]
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = [v[:3] for v in va]
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        dzdx = ((z1 - z0) * (y2 - y0) - (z2 - z0) * (y1 - y0)) / area
        dzdy = ((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) / area
        expect = b[0]['factor'] * max(abs(dzdx), abs(dzdy))
        print('offset %d/%d factor %.1f: z moved by %s; GL\'s factor term %.6g' % (a[0]['number'], b[0]['number'], b[0]['factor'],
              ' '.join('%.6g' % v for v in dz), expect))

    # The depth range: the vertex's z against window depth and against z itself.
    worst = {'window': 0, 'ndc': 0}
    n = 0
    for d, _, r in raster:
        vs = vertices(r)
        if len(vs) != 3: continue
        given = sorted((d['x%d' % i], d['winy%d' % i], d['z%d' % i]) for i in range(3))
        got = sorted(v[:3] for v in vs)
        for (gx, gy, gz), (x, y, z) in zip(given, got):
            ndc = -gz                                  # glOrtho(..., -1, 1) maps eye z to -z
            worst['window'] = max(worst['window'], abs(z - (d['near'] + (d['far'] - d['near']) * (ndc + 1) / 2)))
            worst['ndc'] = max(worst['ndc'], abs(z - ndc))
            n += 1
    print('depth range over %d vertices: worst |z - window depth| %.3g, worst |z - z in -1..1| %.3g' % (n, worst['window'], worst['ndc']))

    # Clear: the slot's arguments and the values in the state.
    clears = []
    for d, x in by('clear'):
        rs = [r for r in x if r[1] == CLEAR]
        if len(rs) == 1 and u['blocks'](rs[0], 'stat'): clears.append((d, rs[0]))
    print('clear drawings with one clear record: %d of %d; arguments %s' % (len(clears), len(by('clear')),
          ' '.join('mask=0x%x:%s' % (d['mask'], ','.join('%x' % a for a in r[2][:3])) for d, r in clears)))
    for name, kinds in (('clearr', 'fd'), ('clearg', 'fd'), ('clearb', 'fd'), ('cleara', 'fd'), ('cleardepth', 'fd'), ('clearstencil', 'IHB')):
        print('%-18s %s' % (name, search([(d[name], u['blocks'](r, 'stat')[0]) for d, r in clears], kinds)))
    for name in ('lines', 'points'):
        print('%s: slots %s' % (name, sorted(set('0x%x' % (r[1] * 4) for d, x in by(name) for r in slotRecords(x)))))
    return 0


sys.exit(main())
