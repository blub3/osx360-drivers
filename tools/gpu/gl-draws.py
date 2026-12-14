#!/usr/bin/env python3
"""Find the values of gl-draws again in the recording of the measuring GLD (plan step 4.3, g1a).

  gl-draws.py TEXT RECORDING [find NAME... | slots | calls]
"""
import struct, sys

def load(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'XDRW\0\0\0\1'
    at, out = 8, []
    while at < len(d):
        assert d[at:at+4] == b'XREC', at
        kind, index = struct.unpack('>II', d[at+4:at+12])
        args = struct.unpack('>8I', d[at+12:at+44])
        n, = struct.unpack('>I', d[at+44:at+48]); at += 48
        blocks = []
        for _ in range(n):
            tag, addr, length = d[at:at+4], *struct.unpack('>II', d[at+4:at+12]); at += 12
            blocks.append((tag.decode(), addr, d[at:at+length])); at += length
        out.append((kind, index, args, blocks))
    return out

def truth(path):
    draws = []
    for l in open(path):
        f = l.split()
        if f and f[0] == 'draw':
            v = {'number': int(f[1]), 'group': f[2]}
            for w in f[3:]:
                k, x = w.split('=')
                v[k] = int(x, 0)
            draws.append(v)
    return draws

def drawings(records):
    """What was recorded for each announced drawing: the slot records between two calls of finish (slot 0x58)."""
    groups, now = [], []
    for r in records:
        if r[0] != 1: continue
        if r[1] == 22: groups.append(now); now = []
        else: now.append(r)
    return groups[1:]                    # the first one is the clear

def find(draws, recs, name, tag, where):
    """Offsets in the block where the values of NAME stand, in every drawing that has it; as int, float, short, byte."""
    pairs = [(d[name], dict((t, b) for t, _, b in r[3]).get(tag, b'')) for d, r in zip(draws, recs) if where(d) and name in d]
    values = set(v for v, _ in pairs)
    hits = []
    size = min((len(b) for _, b in pairs), default=0)
    if len(values) < 3 and not (len(values) == 2): return hits, len(values), len(pairs)
    for fmt, step, conv in (('>I', 4, lambda v: v & 0xffffffff), ('>f', 4, float), ('>H', 2, lambda v: v), ('>B', 1, lambda v: v), ('/255', 4, lambda v: v / 255)):
        for off in range(0, size - step + 1, step if fmt != '>B' else 1):
            ok = True
            for v, b in pairs:
                if fmt in ('>H', '>B') and not 0 <= v < (65536 if fmt == '>H' else 256): ok = False; break
                x, = struct.unpack_from('>f' if fmt == '/255' else fmt, b, off)
                if fmt in ('>f', '/255'):
                    if not abs(x - conv(v)) < 0.01 if fmt == '>f' else not abs(x - conv(v)) < 0.0005: ok = False; break
                elif x != conv(v): ok = False; break
            if ok: hits.append((fmt, off))
    return hits, len(values), len(pairs)

if __name__ == '__main__':
    draws, records = truth(sys.argv[1]), load(sys.argv[2])
    groups = drawings(records)
    assert len(groups) == len(draws), (len(groups), len(draws))
    if sys.argv[3:4] == ['slots']:
        from collections import Counter
        for k, n in sorted(Counter((d['group'], ' '.join('0x%x(%d)' % (r[1] * 4, r[2][2] if r[1] < 16 else r[2][2] & 0xff) for r in g) or 'nothing') for d, g in zip(draws, groups)).items()): print(n, *k)
    elif sys.argv[3:4] == ['find']:
        one = [(d, g[0]) for d, g in zip(draws, groups) if len(g) == 1 and g[0][1] == 14 and d['kind'] == 0 and d['group'] != 'two']
        print(len(one), 'drawings with one call of quads')
        for name in sys.argv[4:]:
            for tag in ('vert', 'ctx ', 'stat'):
                hits, values, n = find([d for d, _ in one], [r for _, r in one], name, tag, lambda d: True)
                if hits: print(name, tag, '%d values in %d drawings:' % (values, n), ' '.join('%s+0x%x' % h for h in hits[:14]))
