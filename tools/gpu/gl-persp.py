#!/usr/bin/env python3
"""Reads the recording of gl-persp (roadmap G-03, the reading part): what a vertex holds under a perspective projection.

  gl-persp.py TEXT RECORDING
For each triangle drawn under glFrustum: the vertex's +0x00 to +0x0c against the window position GL computes from the
announced clip coordinates, and +0x0c against w, 1/w and 1; +0x10 to +0x1c against the clip coordinates. Prints the worst
difference of each guess over all vertices, then the slanted quad's line from the text (affine or perspective-correct colour).
"""
import importlib.util, os, struct, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('r', here + '/gl-raster.py')
src = open(here + '/gl-raster.py').read().split('\ndef main')[0]
r = {'__file__': here + '/gl-raster.py'}
exec(compile(src, 'gl-raster.py', 'exec'), r)
W, H = 200, 150

def main():
    draws, recs = r['truth'](sys.argv[1]), r['g'].load(sys.argv[2])
    gs = r['u']['groups'](recs)
    print('%d drawings, %d groups of records' % (len(draws), len(gs)))
    if len(gs) != len(draws): print('FAIL the groups do not match the drawings'); return 1
    worst = {'window x': 0, 'window y': 0, 'window z': 0, '+0c = w': 0, '+0c = 1/w': 0, '+0c = 1': 0, '+10 = clip': 0}
    n = 0
    for d, x in zip(draws, gs):
        if d['group'] != 'persp': continue
        rs = r['slotRecords'](x)
        if len(rs) != 1: print('persp %d: %d records' % (d['number'], len(rs))); continue
        blocks = [b for t, _, b in rs[0][3] if t == 'vert']
        if not blocks or len(blocks[0]) < 3 * 256: print('persp %d: no vertices' % d['number']); continue
        for k in range(3):
            v = struct.unpack_from('>8f', blocks[0], k * 256)
            xc, yc, zc, wc = d['xc%d' % k], d['yc%d' % k], d['zc%d' % k], d['wc%d' % k]
            worst['window x'] = max(worst['window x'], abs(v[0] - (xc / wc + 1) / 2 * W))
            worst['window y'] = max(worst['window y'], abs(v[1] - (yc / wc + 1) / 2 * H))
            worst['window z'] = max(worst['window z'], abs(v[2] - (zc / wc + 1) / 2))
            worst['+0c = w'] = max(worst['+0c = w'], abs(v[3] - wc))
            worst['+0c = 1/w'] = max(worst['+0c = 1/w'], abs(v[3] - 1 / wc))
            worst['+0c = 1'] = max(worst['+0c = 1'], abs(v[3] - 1))
            worst['+10 = clip'] = max(worst['+10 = clip'], max(abs(v[4] - xc), abs(v[5] - yc), abs(v[6] - zc), abs(v[7] - wc)))
            n += 1
    print('%d vertices' % n)
    for k, v in worst.items(): print('%-12s worst difference %.3g' % (k, v))
    for line in open(sys.argv[1]):
        if line.startswith('slant'): print(line.strip())
    return 0

sys.exit(main())
