#!/usr/bin/python
# vecclosure.py: for each program of a vecscan.py run, the libraries it loads (closed over
# their load commands) and the words of the 22 trapping forms and of the 35 set forms in them.
#
# Runs on the G5 (Python 2.5), next to vecscan.py, reading the same volume in place.
#   vecclosure.py ROOT OUTDIR      (OUTDIR: a vecscan.py output folder with files.tsv, list.tsv)
# Writes OUTDIR/closure.tsv: program, why it is on the list, trap22 in the program itself,
# trap22 in its closure, set words in its closure, the closure's files with trap22 > 0.

import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])))
import vecscan

root, outdir = sys.argv[1], sys.argv[2]
counts, why, kind = {}, {}, {}
for line in open(os.path.join(outdir, 'files.tsv')):
    if line.startswith('#'):
        continue
    f = line.rstrip('\n').split('\t')
    if f[2] == 'ppc':
        counts[f[0]] = (int(f[7]), int(f[6]))
        kind[f[0]] = f[1]
for line in open(os.path.join(outdir, 'list.tsv')):
    f = line.rstrip('\n').split('\t')
    why[f[0]] = f[1] if len(f) > 1 else ''

deps = {}


def libs_of(p):
    if p in deps:
        return deps[p]
    full = os.path.normpath(root.rstrip('/') + '/' + p.lstrip('/'))
    out = []
    try:
        data = open(full, 'rb').read()
    except IOError:
        deps[p] = out
        return out
    for (ct, cs, so, ssz) in vecscan.slices(data):
        if ct != vecscan.CPU_PPC:
            continue
        r = vecscan.parse(data, so)
        if r:
            for lib in r[2]:
                q = vecscan.resolve(root, lib, p)
                if q:
                    out.append(q)
    deps[p] = out
    return out


o = open(os.path.join(outdir, 'closure.tsv'), 'w')
o.write('#program\twhy\ttrap22_self\ttrap22_closure\tset_closure\tfiles with trap22 (count)\n')
for p in sorted(kind):
    if kind[p] != 'prog':
        continue
    seen, todo = {}, [p]
    while todo:
        q = todo.pop()
        if q in seen:
            continue
        seen[q] = 1
        todo.extend(libs_of(q))
    t = sum(counts.get(q, (0, 0))[0] for q in seen)
    s = sum(counts.get(q, (0, 0))[1] for q in seen)
    hot = sorted([(counts[q][0], q) for q in seen if q in counts and counts[q][0]], reverse=True)
    o.write('%s\t%s\t%d\t%d\t%d\t%s\n' % (p, why.get(p, ''), counts.get(p, (0, 0))[0], t, s,
                                          ', '.join('%s (%d)' % (q.split('/')[-1], n) for n, q in hot) or '-'))
o.close()
