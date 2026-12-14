#!/usr/bin/env python3
# bench-compare.py: scalarbench's S lines of the G5 and of the Xbox side by side.
#   bench-compare.py G5_OUT [XBOX_OUT]      (one file alone: that machine's table, any machine)
# One core against one core: G5 t1 / Xbox t1 (above 1: the Xbox core is faster).
# All cores against all cores: (N_xbox / tN_xbox) / (N_g5 / tN_g5), each thread doing the single thread's
# work (above 1: the Xbox's processors together do more). Geometric means per group and over all nine.
import sys, math

def load(path):
    info, s = {}, {}
    for line in open(path):
        f = line.rstrip('\n').split('\t')
        if f[0] == 'I':
            info[f[1]] = f[2]
        elif f[0] == 'S':
            s[f[1]] = (float(f[2]), float(f[3]), float(f[4]), f[5])
        elif f[0] == 'C':
            info['checksums'] = f[1]
    return info, s

def gmean(xs):
    return math.exp(sum(math.log(x) for x in xs) / len(xs)) if xs else float('nan')

g_info, g = load(sys.argv[1])
x_info, x = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
ng = int(g_info.get('threads', 2))
nx = int(x_info.get('threads', 3)) if x else 3
for name, inf in ((('G5' if x else 'this machine'), g_info), ('Xbox', x_info)):
    if inf:
        print('%s: %s, %s MHz, %s processors, osrelease %s, vector unit %s, %s' % (
            name, inf.get('hw.model'), int(inf.get('hw.cpufrequency', '0')) // 1000000, inf.get('hw.ncpu'),
            inf.get('kern.osrelease'), inf.get('hw.vectorunit'), inf.get('checksums')))
print()
if not x:
    print('| Test | 1 thread, best ms | %d threads, best ms | scaling (%d x t1 / t%d) | checksum |' % (ng, ng, ng))
    # ng is the file's own thread count (its I line "threads")
    print('|---|---:|---:|---:|---|')
    for t, (t1, tn, sc, ck) in g.items():
        print('| %s | %.1f | %.1f | %.2f | %s |' % (t, t1, tn, sc, ck))
    sys.exit(0)
print('| Test | G5 1 core ms | Xbox 1 core ms | Xbox core / G5 core | G5 %d cores ms | Xbox %d cores ms | Xbox %d / G5 %d | checksums |' % (ng, nx, nx, ng))
print('|---|---:|---:|---:|---:|---:|---:|---|')
one, alln, groups = {}, {}, {}
for t in g:
    if t not in x:
        continue
    g1, gn, _, gc = g[t]
    x1, xn, _, xc = x[t]
    r1 = g1 / x1
    rn = (nx / xn) / (ng / gn)
    one[t], alln[t] = r1, rn
    groups.setdefault(t.split('-')[0], []).append(t)
    print('| %s | %.1f | %.1f | %.2f | %.1f | %.1f | %.2f | %s |' % (t, g1, x1, r1, gn, xn, rn,
                                                               'equal' if gc == xc else 'DIFFER %s %s' % (gc, xc)))
print()
for grp, ts in list(groups.items()) + [('all nine', list(one))]:
    print('- %s: one core %.2f, all cores %.2f (geometric means)' % (grp, gmean([one[t] for t in ts]),
                                                                    gmean([alln[t] for t in ts])))
