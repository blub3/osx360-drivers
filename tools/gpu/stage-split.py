#!/usr/bin/env python3
# stage-split.py RESULT_DIR: sums the "staged parts" lines (GLD word stagetime) of a scene run over the run and per scene
# (scenes.txt byte ranges of the display log, as scene-split.py). Plan log 2026-12-07 22:25 and 2026-12-09 07:33.
import re, sys, statistics
d = sys.argv[1]
import glob
log = open(sorted(glob.glob(d + '/xenos-display.*.log'))[0], 'rb').read()
rows = [l.split() for l in open(d + '/scenes.txt').read().splitlines()[1:]]
pat = re.compile(rb'staged parts: hash (\d+), write (\d+), alloc (\d+), free (\d+), arena (\d+) us of (\d+)')
def parts(b):
    return [tuple(map(int, m.groups())) for m in pat.finditer(b)]
allp = parts(log)
bad = sum(1 for p in allp if sum(p[:5]) > p[5])
names = ['hash', 'write', 'alloc', 'free', 'arena']
def show(label, ps):
    if not ps: print(label, 'none'); return
    tot = [sum(p[i] for p in ps) for i in range(6)]
    S = tot[5]; rest = S - sum(tot[:5])
    sh = ', '.join('%s %.2f s (%.1f %%)' % (names[i], tot[i]/1e6, 100.0*tot[i]/S) for i in range(5))
    print('%s: %d updates, staged %.2f s, median %.1f ms; %s; rest %.2f s (%.1f %%); alloc median %.1f ms' % (
        label, len(ps), S/1e6, statistics.median(p[5] for p in ps)/1e3, sh, rest/1e6, 100.0*rest/S,
        statistics.median(p[2] for p in ps)/1e3))
print('lines %d, lines whose parts exceed S: %d' % (len(allp), bad))
show('whole run', allp)
per = {}
for f in rows:
    per.setdefault(f[0], []).extend(parts(log[int(f[7]):int(f[8])]))
for k in sorted(per): show(k, per[k])
