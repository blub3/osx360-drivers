#!/usr/bin/env python3
"""scene-split.py: A-02/B-10 (2026-12-07). Splits the GLD's display log of a `ws-g3.sh --scenes N` run by scene, with the
log sizes that ws-g3.sh wrote into scenes.txt before and after each run, and compares with the software baseline A1.

  scene-split.py RESULT_DIR          (reads RESULT_DIR/scenes.txt and the one RESULT_DIR/xenos-display.*.log)
  scene-split.py --self-test

Per scene (all its runs together): updates offered (attaches taken + refused), taken, refused (by reason), given up,
GPU-shown updates without a CPU picture ("fully on the GPU") and with one ("CPU caught up"), paced updates drawn over one
refresh (16,700 us after the wait) and their median, direct checks with pixels over 2, wall and WindowServer CPU seconds
(median of the runs) against A1. Then the totals and window-bench's moves against phase 3's software figures.
Lines starting with RESULT are facts; the criteria are in the plan log, written before the run.
"""
import os
import re
import statistics
import sys

# A1, the software desktop (plan log 2026-12-04): median wall s, median WindowServer CPU s; scene 9 from its five-run set.
A1 = {1: (60.46, 0.02), 2: (8.70, 0.43), 3: (16.57, 7.84), 4: (17.78, 4.48), 5: (8.17, 0.85), 6: (18.91, 14.49),
      7: (8.92, 1.00), 8: (10.03, 1.58), 9: (9.53, 2.96)}
# Phase 3's window-bench on the software desktop (plan log): ms per move, wall.
MOVES_SOFTWARE = {'400 x  300': 11.0, '800 x  600': 24.0, '1200 x  900': 44.1}
ONE_REFRESH_US = 16700

TAKEN = re.compile(r'^display: attach .*: taken;', re.M)
REFUSED = re.compile(r'^display: refused: (.*)$', re.M)
GIVEN = re.compile(r'^display: given up', re.M)
GPU_PATH = re.compile(r'^display: update \d+: GPU path \d+\.\d+ ms for \d+ pixels( \(cached\))?(, CPU caught up)?$', re.M)
PACED = re.compile(r'^display: paced update: rows \d+ to \d+, drawn (\d+) us after the wait', re.M)
DIRECT = re.compile(r'^display: direct check: (\d+) pixels differ, (\d+) by more than 2', re.M)
MOVES = re.compile(r'^moves\s+(\d+ x\s+\d+):\s+([\d.]+) ms per move \(wall\),\s+([\d.]+) ms WindowServer CPU', re.M)


def count(text):
    refused = REFUSED.findall(text)
    gpu = GPU_PATH.findall(text)
    paced = [int(d) for d in PACED.findall(text)]
    direct = [(int(a), int(b)) for a, b in DIRECT.findall(text)]
    reasons = {}
    for r in refused:
        reasons[r] = reasons.get(r, 0) + 1
    return {'taken': len(TAKEN.findall(text)), 'refused': len(refused), 'reasons': reasons,
            'given': len(GIVEN.findall(text)), 'gpu_only': sum(1 for _, c in gpu if not c),
            'gpu_cpu': sum(1 for _, c in gpu if c), 'paced': paced, 'direct': direct}


def merge(a, b):
    out = dict(a)
    for k in ('taken', 'refused', 'given', 'gpu_only', 'gpu_cpu'):
        out[k] = a[k] + b[k]
    out['paced'] = a['paced'] + b['paced']
    out['direct'] = a['direct'] + b['direct']
    out['reasons'] = dict(a['reasons'])
    for r, n in b['reasons'].items():
        out['reasons'][r] = out['reasons'].get(r, 0) + n
    return out


EMPTY = {'taken': 0, 'refused': 0, 'reasons': {}, 'given': 0, 'gpu_only': 0, 'gpu_cpu': 0, 'paced': [], 'direct': []}


def share(c):
    offered = c['taken'] + c['refused']
    return (100.0 * c['gpu_only'] / offered) if offered else None


def describe(c):
    s = share(c)
    over = sum(1 for d in c['paced'] if d > ONE_REFRESH_US)
    med = statistics.median(c['paced']) if c['paced'] else 0
    return ('%d offered, %d taken, %d refused%s, %d given up; %d fully on the GPU (%s), %d with a CPU picture; '
            'paced %d, %d over one refresh, median %d us; direct checks %d, pixels over 2: %s'
            % (c['taken'] + c['refused'], c['taken'], c['refused'],
               (' (' + ', '.join('%s %d' % (r, n) for r, n in sorted(c['reasons'].items())) + ')') if c['reasons'] else '',
               c['given'], c['gpu_only'], ('%.1f %%' % s) if s is not None else 'no updates', c['gpu_cpu'],
               len(c['paced']), over, med, len(c['direct']), [b for _, b in c['direct']]))


def split(scenes_text, log_bytes):
    """Returns (per-scene results, problems)."""
    rows, problems = [], []
    for line in scenes_text.splitlines()[1:]:
        f = line.split()
        if len(f) != 9:
            problems.append('scenes.txt line not complete: %r' % line)
            continue
        name, run = f[0], int(f[1])
        rows.append((name, run, float(f[2]), float(f[3]), int(f[4]), int(f[5]), int(f[6]), int(f[7]), int(f[8])))
    per = {}
    last_end = 0
    for name, run, wall, cpu, w0, w1, status, b0, b1 in rows:
        if not (0 <= b0 <= b1 <= len(log_bytes)) or b0 < last_end:
            problems.append('%s run %d: log bytes %d to %d do not fit (log %d bytes, previous end %d)'
                            % (name, run, b0, b1, len(log_bytes), last_end))
            continue
        last_end = b1
        c = count(log_bytes[b0:b1].decode('ascii', 'replace'))
        entry = per.setdefault(name, {'runs': [], 'count': EMPTY})
        entry['runs'].append((run, wall, cpu, w0, w1, status))
        entry['count'] = merge(entry['count'], c)
    return per, problems


def report(per, problems, bench_text, out=print):
    failed = 0
    total = EMPTY
    for name in sorted(per):
        e = per[name]
        runs = e['runs']
        bad = [r for r in runs if r[5] != 0 or r[3] != r[4]]
        failed += len(bad)
        walls = [r[1] for r in runs]
        cpus = [r[2] for r in runs]
        m = re.match(r'(\d\d)-', name)
        base = A1.get(int(m.group(1))) if m else None
        out('RESULT scene %s: %d runs (%d failed); wall median %.2f s%s, WindowServer CPU median %.2f s%s; %s'
            % (name, len(runs), len(bad), statistics.median(walls), (' (A1 %.2f)' % base[0]) if base else '',
               statistics.median(cpus), (' (A1 %.2f)' % base[1]) if base else '', describe(e['count'])))
        if name != 'window-bench':
            total = merge(total, e['count'])
    out('RESULT all scenes: %s' % describe(total))
    s = share(total)
    out('RESULT fully on the GPU over the scenes: %s (level 1: at least 95 %%)' % (('%.1f %%' % s) if s is not None else 'none'))
    for size, wall, cpu in MOVES.findall(bench_text or ''):
        key = re.sub(r'\s+', ' ', size)
        soft = {re.sub(r'\s+', ' ', k): v for k, v in MOVES_SOFTWARE.items()}.get(key)
        out('RESULT window-bench move %s: %s ms per move (wall), %s ms WindowServer CPU%s'
            % (key, wall, cpu, (' (software %.1f ms)' % soft) if soft else ''))
    if not MOVES.findall(bench_text or ''):
        out('RESULT window-bench: no move lines')
    out('RESULT scene runs failed (desk-drive not 0, or Finder windows left open): %d' % failed)
    for p in problems:
        out('PROBLEM %s' % p)
    return failed, s


def self_test():
    checks = 0

    def check(cond, what):
        nonlocal checks
        checks += 1
        if not cond:
            print('self-test FAIL: %s' % what)
            sys.exit(1)

    a = ('display: attach (0, 0, 1), screen 0x0: taken; shape 5: (1, 2) 3 x 4, 1 rectangles, options 0xd\n'
         'display: paced update: rows 1 to 2, drawn 2000 us after the wait, staged 1 us before it, 2 batches\n'
         'display: update 1: GPU path 1.0 ms for 12 pixels\n'
         'display: update 1: GPU shown (ok)\n')
    b = ('display: attach (0, 0, 1), screen 0x0: taken; shape 6: (1, 2) 3 x 4, 1 rectangles, options 0xd\n'
         'display: paced update: rows 1 to 2, drawn 17000 us after the wait, staged 1 us before it, 2 batches\n'
         'display: update 2: GPU path 1.0 ms for 12 pixels (cached), CPU caught up\n'
         'display: attach (0, 0, 1), screen 0x0: too many pixels; shape 7: (0, 0) 1920 x 1080, 1 rectangles, options 0xd\n'
         'display: refused: too many pixels\n'
         'display: direct check: 0 pixels differ, 0 by more than 2, worst 0, box (0, 0) 0 x 0\n')
    log = ('display: limits: ok\n' + a + b).encode()
    s0 = len('display: limits: ok\n')
    s1 = s0 + len(a)
    s2 = s1 + len(b)
    scenes = ('name run ...\n03-move 1 16.50 7.00 1 1 0 %d %d\n03-move 2 16.60 7.10 1 1 0 %d %d\n'
              'window-bench 1 40.0 30.0 1 1 0 %d %d\n' % (s0, s1, s1, s2, s2, s2))
    per, problems = split(scenes, log)
    check(not problems, 'no problems: %s' % problems)
    c = per['03-move']['count']
    check(c['taken'] == 2 and c['refused'] == 1 and c['gpu_only'] == 1 and c['gpu_cpu'] == 1, 'counts %s' % c)
    check(c['paced'] == [2000, 17000] and c['direct'] == [(0, 0)], 'paced and direct %s' % c)
    check(abs(share(c) - 100.0 / 3) < 1e-9, 'share one of three')
    lines = []
    failed, s = report(per, problems, 'moves    400 x  300:   10.50 ms per move (wall),   9.00 ms WindowServer CPU\n',
                       lines.append)
    check(failed == 0, 'no failed runs')
    check(any('RESULT window-bench move 400 x 300: 10.50 ms' in l and 'software 11.0' in l for l in lines), 'move line %s' % lines)
    check(any('1 over one refresh, median 9500 us' in l for l in lines), 'paced median %s' % lines)
    check(any('A1 16.57' in l for l in lines), 'A1 baseline named')
    # a failed run: exit not 0, and windows left open
    per2, _ = split('h\n03-move 1 1 1 1 2 0 %d %d\n05-overlap 1 1 1 1 1 3 %d %d\n' % (s0, s1, s1, s2), log)
    check(report(per2, [], '', lambda x: None)[0] == 2, 'two failed runs')
    # offsets that go backwards or past the end are problems, not counted
    _, p3 = split('h\n03-move 1 1 1 1 1 0 %d %d\n03-move 2 1 1 1 1 0 %d %d\n' % (s1, s2, s0, s1), log)
    check(len(p3) == 1, 'backwards offsets found')
    _, p4 = split('h\n03-move 1 1 1 1 1 0 0 %d\n' % (len(log) + 1), log)
    check(len(p4) == 1, 'offset past the end found')
    _, p5 = split('h\n03-move 1 ssh-failed\n', log)
    check(len(p5) == 1, 'an incomplete line found')
    # a line cut at the slice edge is not counted as an update
    cut = split('h\n03-move 1 1 1 1 1 0 %d %d\n' % (s0, s0 + 20), log)[0]['03-move']['count']
    check(cut['taken'] == 0, 'cut line not counted')
    print('scene-split self-test: PASS (%d checks)' % checks)


def main():
    if sys.argv[1:] == ['--self-test']:
        self_test()
        return 0
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    d = sys.argv[1]
    logs = [f for f in os.listdir(d) if re.match(r'xenos-display\.\d+\.log$', f)]
    if len(logs) != 1:
        print('PROBLEM expected one display log in %s, found %s' % (d, logs))
        return 1
    with open(os.path.join(d, 'scenes.txt')) as f:
        scenes = f.read()
    with open(os.path.join(d, logs[0]), 'rb') as f:
        log = f.read()
    bench = ''
    if os.path.exists(os.path.join(d, 'window-bench.txt')):
        with open(os.path.join(d, 'window-bench.txt')) as f:
            bench = f.read()
    per, problems = split(scenes, log)
    failed, _ = report(per, problems, bench)
    return 1 if failed or problems else 0


if __name__ == '__main__':
    sys.exit(main())
