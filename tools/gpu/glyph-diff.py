#!/usr/bin/env python3
# gpu 2026-12-28: the pixels where two captures differ by more than 8, each against the text quads of a raster-replay listing
# (RASTER_REPLAY_LIST_VERTICES): the quads whose box holds the pixel's centre or lies within 1 px of it, and the distance from
# the pixel's centre to the nearest quad edge (GL: pixel centres at x+0.5, window y up; the capture's row r is y = 480-r-0.5).
import re, struct, sys

def load(p):
    b = open(p, 'rb').read()
    assert b[:4] == b'XCAP'
    w, h, rb = struct.unpack('>III', b[4:16])
    return w, h, rb, b[16:]
A, B, L = sys.argv[1], sys.argv[2], sys.argv[3]
w, h, rb, a = load(A); _, _, _, b = load(B)
quads, cur = [], None
for l in open(L):
    m = re.search(r'texture 256x256 wrap 2900.*call (\d+):', l)
    if m: cur = {'call': int(m.group(1)), 'v': []}; quads.append(cur); continue
    m = re.match(r'  v \d+: (\S+) (\S+) \S+ \S+ st (\S+) (\S+)', l)
    if m and cur is not None and len(cur['v']) < 4: cur['v'].append(tuple(map(float, m.groups())))
    elif not l.startswith('  v'): cur = None
for q in quads:
    xs = [v[0] for v in q['v']]; ys = [v[1] for v in q['v']]
    q['box'] = (min(xs), max(xs), min(ys), max(ys))
diffs = []
for r in range(h):
    for c in range(w):
        o = r * rb + c * 4
        d = max(abs(a[o + k] - b[o + k]) for k in (1, 2, 3))
        if d > 8: diffs.append((r, c, d))
inside = edge = none = 0
dist = []
for r, c, d in diffs:
    x, y = c + 0.5, h - r - 0.5
    near = [q for q in quads if q['box'][0] - 1 <= x <= q['box'][1] + 1 and q['box'][2] - 1 <= y <= q['box'][3] + 1]
    if not near: none += 1; continue
    e = min(min(abs(x - q['box'][0]), abs(x - q['box'][1]), abs(y - q['box'][2]), abs(y - q['box'][3])) for q in near)
    dist.append(e)
    if e < 0.51: edge += 1
    else: inside += 1
print(f'{len(diffs)} pixels off by more than 8: near a text quad edge (within half a pixel of the centre) {edge}, deeper inside a quad {inside}, near no text quad {none}')
import collections
print('distance to the nearest edge, by 0.1 px:', sorted(collections.Counter(round(e, 1) for e in dist).items())[:20])
# which edge kinds: the fractional part of the edge coordinate nearest to each differing pixel
fr = collections.Counter()
for r, c, d in diffs:
    x, y = c + 0.5, h - r - 0.5
    best = None
    for q in quads:
        x0, x1, y0, y1 = q['box']
        if not (x0 - 1 <= x <= x1 + 1 and y0 - 1 <= y <= y1 + 1): continue
        for val, p, kind in ((x0, x, 'left'), (x1, x, 'right'), (y0, y, 'bottom'), (y1, y, 'top')):
            if best is None or abs(p - val) < best[0]: best = (abs(p - val), val, kind)
    if best: fr[(best[2], round(best[1] % 1, 3))] += 1
print('nearest edge (side, fraction):', fr.most_common(12))
