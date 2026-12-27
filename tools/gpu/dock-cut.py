#!/usr/bin/env python3
# dock-cut.py: the numbers of a level-2 use run (queue 69 part 4, queue 76) per action, from the GLD's display log and the
# marker loop's file (use-markers.sh: "HH:MM:SS BYTES" every 5 s). Run with python3 -I.
#   dock-cut.py DISPLAY_LOG MARKS name=HH:MM:SS ... end=HH:MM:SS
# Per action: updates; updates shown per second (over the action, and median and max over the marker windows with any
# update, which stand for the genies); CPU-path updates over 100 ms; whole updates (CPU path + GPU path of the same update) over 100 ms;
# the GPU path's median and 90th percentile; slow-region and cap refusals; give-ups and write-backs; drawing lines by reason
# ("picture layer for perspective", "too many layers", ...) and drawing lines taken as warps (", warp"). Per minute in brackets.
# Part 4's Dock (08:01:22 to 08:04:59, 217 s): 283 updates, CPU over 100 ms 24 (6.6), whole over 100 ms 46 (12.7), GPU path
# median 34.4 ms, 90th percentile 108.8 ms, 2,772 drawing lines "for perspective", 799 "too many layers".
import re
import sys
from collections import Counter

log = open(sys.argv[1], 'rb').read()
marks = [(l.split()[0], int(l.split()[1])) for l in open(sys.argv[2]) if len(l.split()) > 1 and l.split()[1].isdigit()]
acts = [a.split('=') for a in sys.argv[3:]]


def at(t):
    s = 0
    for mt, sz in marks:
        if mt <= t:
            s = sz
    return s


def secs(t):
    h, m, s = map(int, t.split(':'))
    return h * 3600 + m * 60 + s


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p))] if v else 0.0


for i in range(len(acts) - 1):
    a, b = at(acts[i][1]), at(acts[i + 1][1])
    seg = log[a:b].decode('latin-1').splitlines()
    dur = secs(acts[i + 1][1]) - secs(acts[i][1])
    pm = 60.0 / dur if dur > 0 else 0.0
    ups = {}
    for l in seg:
        m = re.match(r'display: update (\d+): (CPU|GPU) path ([\d.]+) ms', l)
        if m:
            ups.setdefault(m.group(1), {})[m.group(2)] = float(m.group(3))
    cpu = [u['CPU'] for u in ups.values() if 'CPU' in u]
    gpu = [u['GPU'] for u in ups.values() if 'GPU' in u]
    cpu_over = sum(x > 100 for x in cpu)
    whole_over = sum(sum(u.values()) > 100 for u in ups.values())
    slow = sum(1 for l in seg if l.startswith('display: refused: a region the CPU path was too slow'))
    cap = sum(1 for l in seg if l.startswith('display: refused: too many pixels'))
    given = sum('screen surface given up' in l for l in seg)
    wb = [float(m.group(1)) for l in seg for m in [re.search(r'write-back took ([\d.]+) ms', l)] if m]
    reasons = Counter(re.sub(r'\d+', 'N', l.rsplit(': ', 1)[1]) for l in seg if l.startswith('display: drawing slot'))
    warps = sum(1 for l in seg if l.startswith('display: drawing slot') and ', warp' in l)
    # the lead's ask after 79 (the owner's eye follows frames shown): updates shown per second over the action, and in the
    # marker windows (about 5 s each) with any update: the busy windows stand for the genies
    rates = []
    for (t0, o0), (t1, o1) in zip(marks, marks[1:]):
        if o0 < a or o1 > b or secs(t1) <= secs(t0): continue
        n = len({m.group(1) for l in log[o0:o1].decode('latin-1').splitlines() for m in [re.match(r'display: update (\d+): (CPU|GPU) path', l)] if m})
        if n: rates.append(n / (secs(t1) - secs(t0)))
    shown = f"shown {len(ups) / dur if dur > 0 else 0:.2f}/s, busy windows {len(rates)} median {pct(rates, .5):.2f}/s max {max(rates or [0]):.2f}/s | "
    print(f"{acts[i][0]:14s} {acts[i][1]}-{acts[i + 1][1]} {dur:4d} s | updates {len(ups)} | " + shown +
          f"CPU>100ms {cpu_over} ({cpu_over * pm:.1f}/min) | whole>100ms {whole_over} ({whole_over * pm:.1f}/min) | "
          f"GPU path med {pct(gpu, .5):.1f} p90 {pct(gpu, .9):.1f} max {max(gpu or [0]):.1f} ms | CPU sum {sum(cpu) / 1000:.1f} s | "
          f"slow-region refused {slow} ({slow * pm:.1f}/min), cap refused {cap} | gave up {given} ({given * pm:.1f}/min), "
          f"write-backs {len(wb)} {sum(wb):.0f} ms | warp drawings {warps} | drawings: "
          + ', '.join(f"{k} {n}" for k, n in reasons.most_common(6)))
