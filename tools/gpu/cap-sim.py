#!/usr/bin/env python3
"""cap-sim.py RESULT_DIR [CAP ...]: decision 27 (a), 2026-12-11. From a scene run's display log (split by scenes.txt as
scene-split.py does), the share of the scenes' updates fully on the GPU had the pixel cap been CAP (an update over it goes to
WindowServer), the staging seconds left in the scenes, and the scenes that lose updates; and the window-bench's taken updates
by size. Only meaningful for a run whose own cap is at least CAP. A prediction for a run, not a result."""
import glob, json, re, sys

def updates(d):
    log = open(glob.glob(d + '/xenos-display.*.log')[0], 'rb').read()
    out = []
    for row in open(d + '/scenes.txt').read().splitlines()[1:]:
        f = row.split(); name, a, b = f[0], int(f[-2]), int(f[-1])
        cur = None
        for l in log[a:b].decode('ascii', 'replace').splitlines():
            m = re.match(r'display: attach .*: ([^;]*); shape \d+: \((-?\d+), (-?\d+)\) (\d+) x (\d+), \d+ rect', l)
            if m:
                if cur: out.append(cur)
                cur = dict(scene=name, kind=m.group(1), w=int(m.group(4)), h=int(m.group(5)), staged=0, gpu=None)
                cur['px'] = cur['w'] * cur['h']; continue
            if not cur: continue
            m = re.match(r'display: staged parts: .* us of (\d+)', l)
            if m: cur['staged'] = int(m.group(1))
            m = re.match(r'display: update \d+: GPU path [\d.]+ ms for \d+ pixels( \(cached\))?(, CPU caught up)?$', l)
            if m: cur['gpu'] = 'cpu' if m.group(2) else 'only'
        if cur: out.append(cur)
    return out

if __name__ == '__main__':
    u = updates(sys.argv[1])
    sc = [r for r in u if r['scene'] != 'window-bench']
    print('scenes: %d updates offered, %.2f %% fully on the GPU as run' % (len(sc), 100.0 * sum(r['gpu'] == 'only' for r in sc) / len(sc)))
    for cap in [int(c) for c in sys.argv[2:]] or [300000, 460000, 480000, 500000]:
        only = sum(1 for r in sc if r['px'] <= cap and r['gpu'] == 'only')
        lost = {}
        for r in sc:
            if r['px'] > cap and r['gpu'] == 'only': lost[r['scene']] = lost.get(r['scene'], 0) + 1
        print('cap %7d: scenes %.2f %% fully on the GPU, staged %.1f s; lost: %s' % (cap, 100.0 * only / len(sc),
              sum(r['staged'] for r in sc if r['px'] <= cap) / 1e6, json.dumps(lost, sort_keys=True)))
    wb = [r['px'] for r in u if r['scene'] == 'window-bench']
    print('window-bench sizes over 300000: smallest %d, %d updates' % (min(p for p in wb if p > 300000), sum(p > 300000 for p in wb)))
