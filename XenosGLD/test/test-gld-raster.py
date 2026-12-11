#!/usr/bin/env python3
"""Checks xenos_gld_read_raster (xenos_gld_state.c) against a recording of gl-raster (roadmap G-03, run g03r).

  test-gld-raster.py TEXT RECORDING DUMPER      DUMPER is test-gld-raster, built from test-gld-raster.c
Every value gl-raster announced must be what the reader reads from the recording: the raster and cull drawings (every field,
culling on only in the cull group, the back faces' stencil set equal to the front's, the alpha equation equal to the RGB one),
and the clears (the clear values).
"""
import importlib.util, os, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('g', here + '/../../tools/gpu/gl-draws.py')
g = importlib.util.module_from_spec(spec); spec.loader.exec_module(g)
src = open(here + '/../../tools/gpu/gl-raster.py').read().split('\ndef main')[0]
r = {'__file__': here + '/../../tools/gpu/gl-raster.py'}
exec(compile(src, 'gl-raster.py', 'exec'), r)

draws, recs = r['truth'](sys.argv[1]), g.load(sys.argv[2])
groups = r['u']['groups'](recs)
assert len(groups) == len(draws), (len(groups), len(draws))
chosen = []
for d, x in zip(draws, groups):
    if d['group'] in ('raster', 'cull'):
        rs = r['slotRecords'](x)
        if len(rs) == 1: chosen.append((d, r['u']['blocks'](rs[0], 'stat')[0]))
    elif d['group'] == 'clear':
        rs = [y for y in x if y[1] == 1]
        if len(rs) == 1: chosen.append((d, r['u']['blocks'](rs[0], 'stat')[0]))
out = subprocess.run([sys.argv[3]], input=b''.join(b for _, b in chosen), capture_output=True, check=True).stdout.decode().split('\n')
bad = checks = 0
def check(ok, *what):
    global bad, checks
    checks += 1
    if not ok:
        bad += 1
        if bad <= 20: print('FAIL', *what)
for (d, _), line in zip(chosen, out):
    got = dict((k, float(v)) for k, v in (w.split('=') for w in line.split()))
    if d['group'] == 'clear':
        names = ['clearr', 'clearg', 'clearb', 'cleara', 'cleardepth', 'clearstencil']
    else:
        names = ['depthfunc', 'depthmask', 'near', 'far', 'front', 'cullmode', 'factor', 'units', 'offsetfill', 'offsetline', 'offsetpoint',
                 'stencilfunc', 'stencilref', 'stencilvaluemask', 'stencilwritemask', 'sfail', 'dpfail', 'dppass', 'equation', 'blendr',
                 'blendg', 'blendb', 'blenda', 'linewidth', 'pointsize', 'dither']
        check(got['cullon'] == (d['group'] == 'cull'), d['number'], 'cullon', got['cullon'])
        for a, b in (('backfunc', 'stencilfunc'), ('backsfail', 'sfail'), ('backdpfail', 'dpfail'), ('backdppass', 'dppass'), ('equationalpha', 'equation')):
            check(got[a] == d[b], d['number'], a, got[a], d[b])
    for n in names:
        check(abs(got[n] - d[n]) < 2e-5, d['number'], n, got[n], d[n])
groupsSeen = sorted(set(d['group'] for d, _ in chosen))
ok = not bad and len(chosen) == 83 and len(out) - 1 == len(chosen)
print('test-gld-raster: %s (%d states of %s, %d checks, %d failures)' % ('PASS' if ok else 'FAIL', len(chosen), '/'.join(groupsSeen), checks, bad))
sys.exit(0 if ok else 1)
