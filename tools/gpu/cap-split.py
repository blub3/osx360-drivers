#!/usr/bin/env python3
# cap-split.py DISPLAY_LOG: sizes of the regions refused as "too many pixels", and drawing time after the paced wait against
# pixels for the taken updates (plan log 2026-12-09 07:55).
import re, sys, statistics
log = open(sys.argv[1], encoding='ascii', errors='replace').read().splitlines()
ref = []; taken = []; drawn = []
for i, l in enumerate(log):
    m = re.search(r'too many pixels; shape \d+: \((\d+), (\d+)\) (\d+) x (\d+), (\d+) rect', l)
    if m: ref.append(int(m.group(3)) * int(m.group(4)))
    m = re.search(r'update \d+: GPU path ([\d.]+) ms for (\d+) pixels', l)
    if m: taken.append((int(m.group(2)), float(m.group(1))))
    m = re.search(r'paced update: rows (\d+) to (\d+), drawn (\d+) us after the wait, staged (\d+) us', l)
    if m: drawn.append((int(m.group(3)), int(m.group(4))))
print('refused too many pixels (attach lines):', len(ref))
for lo, hi in [(300000, 600000), (600000, 1000000), (1000000, 1500000), (1500000, 2100000), (2100000, 10**9)]:
    print('  %7d..%7d: %d' % (lo, hi, sum(1 for p in ref if lo <= p < hi)))
print('taken GPU updates:', len(taken))
for lo, hi in [(0, 50000), (50000, 150000), (150000, 300001)]:
    s = [ms for p, ms in taken if lo <= p < hi]
    if s: print('  pixels %6d..%6d: %d updates, GPU path median %.1f ms, 90th %.1f ms' % (lo, hi, len(s), statistics.median(s), sorted(s)[int(.9*len(s))]))
# drawn time after the wait vs pixels unknown per line; print drawn-us distribution
d = [a for a, b in drawn]
print('drawn after the wait: median %.0f us, 90th %.0f, max %d (one refresh 16667 us)' % (statistics.median(d), sorted(d)[int(.9*len(d))], max(d)))
pairs = []; last = None
for l in log:
    m = re.search(r'paced update: rows \d+ to \d+, drawn (\d+) us after the wait, staged (\d+) us', l)
    if m: last = (int(m.group(1)), int(m.group(2))); continue
    m = re.search(r'update \d+: GPU path ([\d.]+) ms for (\d+) pixels', l)
    if m and last: pairs.append((int(m.group(2)), last[0], last[1])); last = None
print('paired', len(pairs))
for lo, hi in [(0, 50000), (50000, 150000), (150000, 250000), (250000, 300001)]:
    s = [(d, st) for p, d, st in pairs if lo <= p < hi]
    if s: print('  pixels %6d..%6d: %4d, drawn median %5.0f us max %5d; staged median %5.0f us' % (lo, hi, len(s), statistics.median(x[0] for x in s), max(x[0] for x in s), statistics.median(x[1] for x in s)))
big = [(p, d) for p, d, st in pairs if p >= 200000]
if big:
    r = statistics.median(d / p for p, d in big)
    print('drawn us per pixel (>=200k): median %.4f -> 1.0M px %.0f us, 1.5M %.0f us, 2.07M %.0f us' % (r, r*1e6, r*1.5e6, r*2073600))
