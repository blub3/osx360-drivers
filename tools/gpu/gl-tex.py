#!/usr/bin/env python3
"""Finds the values of gl-tex (roadmap G-05, the reading part) in the recording of the measuring GLD.

  gl-tex.py TEXT RECORDING

Every field is searched in GLEngine's texture container ("con0": the renderer's object's first word minus 0x34) of the drawings
that set it, as 32-bit word, 16-bit value, byte or float; a field counts as found at an offset only if every such drawing has its
value there and there are at least two different values (as gl-units.py). Then: the level records (where level 1 and 2 stand,
and so their stride); the format, type and row length GLEngine keeps for each source format, type, internal format and client
storage; whether the picture's address is the application's with client storage; the unit's target word and environment mode in
the state; the texture coordinates in the vertex with and without a texture matrix; the gld calls of the partial updates.
"""
import importlib.util, os, struct, sys
from collections import Counter, defaultdict
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/gl-draws.py'); g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)

FINISH, QUADS = 22, 14
H = 150
NAMES = [l.split('(')[1].split(')')[0] for l in open(here + '/../../XenosGLD/src/gld_exports.def') if l.startswith('GLD_EXPORT')]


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


def groups(records):
    """All records (slots and gld calls) between two finishes."""
    out, now = [], []
    for r in records:
        if r[0] == 1 and r[1] == FINISH: out.append(now); now = []
        else: now.append(r)
    return out


def block(r, tag):
    b = [x for t, _, x in r[3] if t == tag]
    return b[0] if b else b''


def search(pairs, kinds, tol=1e-4):
    pairs = [(v, b) for v, b in pairs if b]
    if not pairs: return 'no blocks'
    size = min(len(b) for _, b in pairs)
    if len(set(v for v, _ in pairs)) < 2: return 'only one value'
    hits = []
    for kind in kinds:
        fmt, step = {'I': ('>I', 4), 'H': ('>H', 2), 'B': ('>B', 1), 'f': ('>f', 4)}[kind]
        for off in range(0, size - step + 1, 1 if kind == 'B' else 2 if kind == 'H' else 4):
            ok = True
            for v, b in pairs:
                x, = struct.unpack_from(fmt, b, off)
                if kind == 'f':
                    if not abs(x - v) < tol: ok = False; break
                elif x != (v & {'I': 0xffffffff, 'H': 0xffff, 'B': 0xff}[kind]): ok = False; break
            if ok: hits.append('%s%04x' % (kind, off))
    return hits or 'nowhere'


def vertices(r):
    out = []
    for t, _, b in r[3]:
        if t != 'vert': continue
        for at in range(0, len(b) - 255, 256):
            out.append(struct.unpack_from('>4f', b, at) + struct.unpack_from('>4f', b, at + 0x80))
    return out


def main():
    draws, recs = truth(sys.argv[1]), g.load(sys.argv[2])
    gs = groups(recs)
    print('%d drawings, %d groups of records' % (len(draws), len(gs)))
    if len(gs) != len(draws):
        print('FAIL the groups do not match the drawings'); return 1
    tex = []
    for d, x in zip(draws, gs):
        if d['group'] != 'tex': continue
        rs = [r for r in x if r[0] == 1 and r[1] == QUADS]
        if len(rs) == 1: tex.append((d, rs[0], x))
    print('tex drawings with one quads record: %d of %d' % (len(tex), sum(1 for d in draws if d['group'] == 'tex')))
    ok = [(d, r, x) for d, r, x in tex if d.get('paramerr', 0) == 0]
    print('of them without a parameter error: %d' % len(ok))
    con = lambda r: block(r, 'con0')
    print('con0 blocks: %d of %d; cs0 equal to con0 in %d' % (sum(1 for _, r, _ in ok if con(r)), len(ok),
          sum(1 for _, r, _ in ok if con(r) and block(r, 'cs0 ') == con(r))))

    # The container's fields.
    for name, kinds in (('wraps', 'H'), ('wrapt', 'H'), ('min', 'H'), ('mag', 'H'), ('internal', 'H'), ('base', 'IHB'),
                        ('maxlevel', 'IH'), ('minlod', 'f'), ('maxlod', 'f'), ('bias', 'f'), ('borderr', 'f'), ('borderg', 'f'),
                        ('borderb', 'f'), ('bordera', 'f'), ('w', 'HI'), ('h', 'HI')):
        print('%-10s %s' % (name, search([(d[name], con(r)) for d, r, _ in ok], kinds)))

    # The level records: level k's width and height (16 bits), in the drawings that have that level.
    for k in (1, 2, 3):
        have = [(d, r) for d, r, _ in ok if d['levels'] > k]
        print('level %d width  %s' % (k, search([(max(d['w'] >> k, 1), con(r)) for d, r in have], 'H')))
        print('level %d height %s' % (k, search([(max(d['h'] >> k, 1), con(r)) for d, r in have], 'H')))

    # What GLEngine keeps: level 0's format (+e4), type (+e6), row length (+e0), the client storage bit (+dc), the address (+e8).
    kept = defaultdict(Counter)
    for d, r, _ in ok:
        b = con(r)
        if len(b) < 0xec: continue
        fmt, typ = struct.unpack_from('>HH', b, 0xe4)
        row, = struct.unpack_from('>H', b, 0xe0)
        flag, = struct.unpack_from('>I', b, 0xdc)
        addr, = struct.unpack_from('>I', b, 0xe8)
        kept[(d['format'], d['type'], d['internal'], d['client'])][(fmt, typ, 'row=w' if row == d['w'] else 'row=%d' % row,
             'client' if flag & 1 else 'copy', 'addr=app' if addr == d.get('addr0') else 'addr=other')] += 1
    print('kept by GLEngine for (source format, type, internal format, client storage):')
    for key in sorted(kept):
        print('  %04x %04x %04x %d -> %s' % (key + (', '.join('%04x %04x %s %s %s x%d' % (k + (n,)) for k, n in kept[key].items()),)))

    # The reported sizes.
    sizes = defaultdict(set)
    for d, _, _ in ok:
        sizes[d['internal']].add((d['redbits'], d['alphabits'], d['lumbits'], d['intbits']))
    print('bits (red, alpha, luminance, intensity) by internal format: %s' % ', '.join('%04x %s' % (k, sorted(v)) for k, v in sorted(sizes.items())))

    # Where the state points to the container (con0's address as a word in the state).
    pairs = [(next(a for t, a, _ in r[3] if t == 'con0'), block(r, 'stat')) for d, r, _ in ok if con(r)]
    print('container address in the state at %s' % search(pairs, 'I'))
    # The level records: each level's width, height, row length, format, type and address, from the stride found.
    bad = Counter()
    for d, r, _ in ok:
        b = con(r)
        for k in range(d['levels']):
            at = 0xd4 + 0x18 * k
            if at + 0x18 > len(b): bad['short'] += 1; continue
            wk, hk = struct.unpack_from('>HH', b, at + 4)
            if (wk, hk) != (max(d['w'] >> k, 1), max(d['h'] >> k, 1)): bad['size'] += 1
            if struct.unpack_from('>H', b, at + 0xc)[0] != wk: bad['row'] += 1
            if struct.unpack_from('>I', b, at + 0x14)[0] == 0: bad['no address'] += 1
            if k and struct.unpack_from('>HH', b, at + 0x10) != struct.unpack_from('>HH', b, 0xe4): bad['format differs from level 0'] += 1
        bad['levels'] += d['levels']
    print('level records at 0xd4 + 0x18 k (+4 width, +6 height, +c row, +10 format, +12 type, +14 address): %s' % dict(bad))

    # The state: target word of unit 0 and its environment mode.
    print('state 31d4 (target word) values: %s' % sorted(set(struct.unpack_from('>I', block(r, 'stat'), 0x31d4)[0] for _, r, _ in ok)))
    print('env        %s' % search([(d['env'], block(r, 'stat')) for d, r, _ in ok], 'H'))

    # The texture coordinates.
    worst = {'raw': 0, 'matrix': 0}
    counts = Counter()
    for d, r, _ in ok:
        vs = vertices(r)
        if len(vs) != 4: counts['not 4 vertices'] += 1; continue
        corners = [(d['x0'], d['y0'], d['s0'], d['t0']), (d['x1'], d['y0'], d['s1'], d['t0']), (d['x1'], d['y1'], d['s1'], d['t1']),
                   (d['x0'], d['y1'], d['s0'], d['t1'])]
        for x, y, s, t in corners:
            v = min(vs, key=lambda v: abs(v[0] - x) + abs(v[1] - (H - y)))
            if abs(v[0] - x) + abs(v[1] - (H - y)) > 0.01: counts['corner not found'] += 1; continue
            key = 'matrix' if d['matrix'] else 'raw'
            es, et = (d['ms'] * s + d['mt'], 2 * d['ms'] * t - d['mt']) if d['matrix'] else (s, t)
            worst[key] = max(worst[key], abs(v[4] - es), abs(v[5] - et))
            worst[key + ' (untransformed)'] = max(worst.get(key + ' (untransformed)', 0), abs(v[4] - s), abs(v[5] - t))
            counts['corners'] += 1
            if abs(v[6]) > 1e-6 or abs(v[7] - 1) > 1e-6: counts['r, q not (0, 1)'] += 1
    print('texture coordinates: %s; worst difference from the matrix applied: %s' % (dict(counts), {k: '%.3g' % v for k, v in worst.items()}))

    # Partial updates: the gld calls and their arguments.
    for d, x in zip(draws, gs):
        if d['group'] != 'sub': continue
        calls = ['%s(%s)' % (NAMES[r[1]] if r[1] < len(NAMES) else r[1], ','.join('%x' % a for a in r[2][:7])) for r in x if r[0] == 2]
        print('sub %d x=%d y=%d w=%d h=%d: %s' % (d['number'], d['x'], d['y'], d['w'], d['h'], ' '.join(calls) or 'no gld call'))
    calls = Counter(NAMES[r[1]] for d, x in zip(draws, gs) if d['group'] == 'tex' for r in x if r[0] == 2)
    print('gld calls in the tex drawings: %s' % dict(calls))
    return 0


sys.exit(main())
