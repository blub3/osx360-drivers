#!/usr/bin/env python3
"""smp6r-check.py OUTDIR [AV]: reads rec.txt, load.txt and copy-lines.txt that smp6r-run.sh fetched
(or that were copied off the SSD after a hang) and prints the criteria T2, T3, T4, T6 and the
screen saver record. Run it with python3 -I. AV (default 6): the processor count of the run's
window (2026-12-09: two, then three); processors whose decrementer did not move in the window are
listed as not started.
2026-12-14: the times of day in rec.txt, load.txt and copy-lines.txt are counted on across midnight (a
step back of more than 12 h is a new day). Before, T2, T3, T4 and T6 kept only the lines up to 23:59:59
when a run crossed midnight (R1 on a3p, 2026-12-13 23:37 to 2026-12-14 06:37: 1,442 of 25,221 lines)."""
import re
import sys

out = sys.argv[1]
want = int(sys.argv[2]) if len(sys.argv) > 2 else 6


def secs(hms):
    h, m, s = (int(v) for v in hms.split(':'))
    return h * 3600 + m * 60 + s


DAY = 86400


def unwrap(times, ref=None, anchor=0):
    """Times of day in seconds, in record order, made into one rising count across midnight: a step
    back of more than 12 h starts a new day. With ref, the whole list moves by whole days so that the
    element at index anchor lies within 12 h of ref (to put another file's times on rec.txt's days)."""
    res, off, prev = [], 0, None
    for t in times:
        if prev is not None and t + off < prev - DAY // 2:
            off += DAY
        prev = t + off
        res.append(prev)
    if ref is not None and res:
        shift = int(round(float(ref - res[anchor]) / DAY)) * DAY
        res = [t + shift for t in res]
    return res


raw = []
for line in open(out + '/rec.txt', errors='replace'):
    m = re.match(r'(\d\d:\d\d:\d\d) av=(\d+) (.*) ss=(\d+)', line)
    if m:
        cpus = [tuple(int(v) for v in c.split('=')[1].split('/')) for c in m.group(3).split()]
        raw.append((secs(m.group(1)), m.group(1), int(m.group(2)), cpus, int(m.group(4))))
rec = [(t,) + r[1:] for t, r in zip(unwrap([r[0] for r in raw]), raw)]
print('CHECK rec.txt: %d lines, first %s, last %s' % (len(rec), rec[0][1] if rec else '-', rec[-1][1] if rec else '-'))
six = [r for r in rec if r[2] == want]
if not six:
    print('CHECK no line with av=%d' % want)
    sys.exit(0)
start = six[0][0]
win = [r for r in rec if r[0] >= start]
span = win[-1][0] - start + 1
gaps = sorted(((b[0] - a[0], a[1]) for a, b in zip(win, win[1:]) if b[0] - a[0] > 2), reverse=True)
print('CHECK T2: from %s (first av=%d) to %s: %d lines for %d s (%.1f %%); gaps over 2 s: %d, largest %s'
      % (six[0][1], want, win[-1][1], len(win), span, 100.0 * len(win) / span, len(gaps), gaps[:5]))
print('CHECK T3: lines with av other than %d after the start: %d' % (want, sum(1 for r in win if r[2] != want)))
for n in range(6):
    if win[-1][3][n][1] == win[0][3][n][1] and win[0][3][n][1] == 0:
        print('CHECK T3: processor %d: not started' % n)
        continue
    still = [b[1] for a, b in zip(win, win[1:]) if b[3][n][1] <= a[3][n][1]]
    dt = max(1, win[-1][0] - win[0][0])
    print('CHECK T3: processor %d: decrementer did not advance in %d lines%s; per second ext %.0f, dec %.0f'
          % (n, len(still), (' (first %s, last %s)' % (still[0], still[-1])) if still else '',
             (win[-1][3][n][0] - win[0][3][n][0]) / dt, (win[-1][3][n][1] - win[0][3][n][1]) / dt))
ss = [r[1] for r in rec if r[4]]
print('CHECK screen saver: ss=1 in %d lines%s' % (len(ss), (', first %s, last %s' % (ss[0], ss[-1])) if ss else ''))
kills = [l.split()[1] for l in open(out + '/rec.txt', errors='replace') if l.startswith('SSKILL')]
print('CHECK screen saver stopped: %d times%s' % (len(kills), (', first %s, last %s' % (kills[0], kills[-1])) if kills else ''))
print('CHECK last line: %s' % [l for l in open(out + '/rec.txt', errors='replace').read().strip().splitlines() if not l.startswith(('VM', 'TEMP'))][-1][:300])
try:
    lines = open(out + '/load.txt', errors='replace').read().splitlines()
    timed = [l for l in lines if re.match(r'\d\d:\d\d:\d\d', l)]
    done = [l for l, t in zip(timed, unwrap([secs(l[:8]) for l in timed], rec[0][0], 0)) if ' one=' in l and t >= start]
    print('CHECK T4: cycles finished after the start: %d; last load line: %s' % (len(done), lines[-1] if lines else '-'))
    for l in done[:2] + done[-2:]:
        print('CHECK T4:   ' + l)
except OSError:
    print('CHECK T4: no load.txt')
try:
    ct = [secs(l.split()[2]) for l in open(out + '/copy-lines.txt', errors='replace')
          if len(l.split()) >= 3 and re.match(r'\d\d:\d\d:\d\d$', l.split()[2])]
    ct = unwrap(ct, rec[-1][0], -1)
    ct = [t for t in ct if t >= start - 60]
    cg = max((b - a for a, b in zip(ct, ct[1:])), default=-1)
    print('CHECK T6: copy lines from a minute before the start: %d, largest gap %d s' % (len(ct), cg))
except OSError:
    print('CHECK T6: no copy-lines.txt')
