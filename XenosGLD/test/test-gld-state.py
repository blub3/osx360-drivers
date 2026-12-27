#!/usr/bin/env python3
"""Checks xenos_gld_state.c against a recording of gl-draws (plan step 4.3, g1a/g1c).

  test-gld-state.py TEXT RECORDING DUMPER      DUMPER is test-gld-state, built from test-gld-state.c
Every value gl-draws announced must be what the decoder reads from the recording.
"""
import importlib.util, os, struct, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/../../tools/gpu/gl-draws.py')
g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)
draws, recs = g.truth(sys.argv[1]), g.load(sys.argv[2])
groups = g.drawings(recs)
def block(r, t): return dict((a, b) for a, _, b in r[3]).get(t, b'')
bad = checks = used = 0
H = 150
def check(ok, *what):
    global bad, checks
    checks += 1
    if not ok:
        bad += 1
        if bad < 12: print('FAIL', *what)
# From this drawing on gl-draws has given the texture a picture again (the truth's address is the old one then).
again = {}
for d in draws:
    if d['group'] == 'copied': again.setdefault(d['texture'], d['number'])
    if d['group'] == 'rowlength': again.setdefault(d['texture'], d['number'])
# The colour mask announced just before a 'mask' drawing (r 8, g 4, b 2, a 1).
masks, last = {}, None
for l in open(sys.argv[1]):
    f = l.split()
    if f and f[0] == 'mask':
        m = dict(w.split('=') for w in f[1:]); last = int(m['red']) * 8 + int(m['green']) * 4 + int(m['blue']) * 2 + int(m['alpha'])
    if f and f[0] == 'draw' and f[2] == 'mask': masks[int(f[1])] = last
wide = next(int(l.split('image=')[1].split()[0], 0) for l in open(sys.argv[1]) if 'row=200' in l)
layers, seen, feed, keep = [0, 0], {}, b'', []
for d, x in zip(draws, groups):
    if len(x) != 1 or x[0][1] not in (14, 18): continue        # one call of quads, or by pointers
    r = x[0]
    verts = [b for t, _, b in r[3] if t == 'vert']
    vertex = b''.join(verts)
    state, con = block(r, 'stat'), block(r, 'con0')
    if len(state) != 0x8000 or 'scissor' not in d: continue
    feed += struct.pack('>I', len(vertex) // 256) + vertex + state + struct.pack('>I', len(con)) + con
    keep.append((d, r))
out = subprocess.run([sys.argv[3]], input=feed, capture_output=True, check=True).stdout.decode().split('\n')
for (d, r), line in zip(keep, out):
    v = dict(f.split('=', 1) for f in line.split())
    used += 1
    num = lambda k: int(v[k], 0)
    if r[1] == 14 and d['kind'] in (0, 4) and not d['scissor']:
        xs, ys = sorted(float(a) for a in v['x'].split(',')), sorted(float(a) for a in v['y'].split(','))
        check(abs(xs[0] - d['x']) < .01 and abs(xs[-1] - d['x1']) < .01 and abs(ys[0] - min(d['winy'], d['winy1'])) < .01 and abs(ys[-1] - max(d['winy'], d['winy1'])) < .01, d['number'], 'position', xs, ys)
        if d['textured']:
            s = sorted(float(a) for a in v['s'].split(',')); t = sorted(float(a) for a in v['t'].split(','))
            check(abs(s[0] - d['s']) < .01 and abs(s[-1] - d['s1']) < .01 and abs(t[0] - d['t']) < .01 and abs(t[-1] - d['t1']) < .01, d['number'], 'texture coordinates')
    check(all(abs(float(a) * 255 - d[k]) < .5 for a, k in zip(v['color'].split(','), 'rgba')), d['number'], 'colour', v['color'])
    check(num('scissorOn') == d['scissor'], d['number'], 'scissor on')
    if d['scissor']: check((num('scissorX'), num('scissorY'), num('scissorW'), num('scissorH')) == (d['sx'], d['sy'], d['sw'], d['sh']), d['number'], 'scissor')
    check(num('blendOn') == d['blend'], d['number'], 'blend')
    if d['blend']: check(num('srcRGB') == d['src'] and num('dstRGB') == d['dst'], d['number'], 'factors')
    check(num('target0') == (4 if d['textured'] else 0), d['number'], 'target', v['target0'])
    if d['textured'] and d['group'] in ('textured', 'state', 'kinds', 'setA', 'setAconstant', 'setAunit1'):
        check(num('name') == d['texture'] and num('width') == d['tw'] and num('height') == d['th'] and (d['number'] >= again.get(d['texture'], 1 << 30) or num('picture') == d['image']), d['number'], 'texture', v['name'], v['width'], v['height'], v['picture'])
    if d['group'] == 'rowlength': check(num('row') == 200 and num('picture') == wide and num('width') == d['tw'], d['number'], 'row length', v['row'], v['picture'])
    if d['group'] == 'textured': check(num('row') == d['tw'], d['number'], 'row length', v['row'])
    if d['group'] == 'textured': check(num('env0') >> 16 == 0x2100, d['number'], 'environment', v['env0'])
    if d['blend']: check(num('srcA') == d['src'] and num('dstA') == d['dst'], d['number'], 'alpha factors')
    for key, group in (('alphaTest', 'alphatest'), ('depthTest', 'depthtest'), ('stencilTest', 'stenciltest'), ('logicOp', 'logicop'), ('fog', 'fog')):
        check(num(key) == (1 if d['group'] == group else 0), d['number'], key, v[key])
    check(num('shade') == (0x1d00 if d['group'] == 'flat' else 0x1d01), d['number'], 'shade', v['shade'])
    mode = 0x1b01 if d['group'] == 'polygonmode' else 0x1b02
    check(num('front') == mode and num('back') == mode, d['number'], 'polygon mode', v['front'])
    if r[1] == 14 and d['kind'] in (0, 4) and 'layer' in v:
        x0, y0, x1, y1 = (int(a) for a in v['layer'].split(','))
        check((x0, y0, x1, y1) == (d['x'], d['y'], d['x1'], d['y1']), d['number'], 'layer rectangle', v['layer'])
        if d['textured']: check(tuple(int(a) for a in v['src'].split(',')) == (d['s'], d['t']), d['number'], 'layer source', v['src'])
        else: check(num('argb') == d['a'] << 24 | d['r'] << 16 | d['g'] << 8 | d['b'], d['number'], 'layer colour', v['argb'])
        layers[1 if d['textured'] else 0] += 1
    check(num('mask') == masks.get(d['number'], 15), d['number'], 'mask', v['mask'])
    if d['textured']: check(num('internal') == 0x8058 and num('format') == 0x80e1 and num('type') == 0x8367, d['number'], 'format', v['internal'], v['format'], v['type'])
    if d['textured']:
        known = seen.get(d['texture'])
        if d['group'] == 'changed': check(known is not None and known != v['revision'], d['number'], 'the revision did not change')
        elif d['group'] not in ('copied', 'rowlength') and known is not None and d['number'] < min([n for n in again.values()] + [1 << 30]): check(known == v['revision'], d['number'], 'the revision changed')
        seen[d['texture']] = v['revision']
    if d['group'].startswith('setA'): check(v['env'].startswith('85700000,21002100,85781702'), d['number'], 'set A', v['env'])
check(layers[0] >= 10 and layers[1] >= 5, 'too few layers', layers)
print('test-gld-state: %s (%d drawings, %d checks, %d failures)' % ('FAIL' if bad or used < 40 else 'PASS', used, checks, bad))
sys.exit(1 if bad or used < 40 else 0)
