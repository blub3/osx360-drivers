#!/usr/bin/env python3
"""Deaf windows in a ping record (Linux iputils output; reads stdin or a file).

  ping -i 0.02 -W 1 XBOX > FILE;  ping-gaps.py [INTERVAL-MS] < FILE

A ping sent while the Xbox cannot take interrupts is answered when the window ends, so the
reply times inside one window fall by one interval from ping to ping (290, 269, 248, ... ms).
A window is a run of replies slower than 2.5 intervals; its length is taken as its slowest
reply plus one interval (the ping sent just before it). Prints one summary line:
replies, lost, windows, their length (median, longest), their period (median start to start)
and the share of time the Xbox was deaf.
"""
import re
import statistics
import sys


def main():
    interval = float(sys.argv[1]) if len(sys.argv) > 1 else 20.0
    reply = re.compile(r'icmp_seq=(\d+) .*time=([\d.]+) ms')
    seqs = {}
    sent = 0
    elapsed = 0
    for line in sys.stdin:
        m = reply.search(line)
        if m:
            seqs[int(m.group(1))] = float(m.group(2))
        m2 = re.search(r'(\d+) packets transmitted.*time (\d+)ms', line)
        if m2:
            sent, elapsed = int(m2.group(1)), int(m2.group(2))
    if not seqs:
        print('ping-gaps: no replies')
        return 1
    last = max(seqs)
    sent = max(sent, last)
    windows = []          # (first seq, slowest reply ms)
    cur = None
    for seq in range(1, last + 1):
        t = seqs.get(seq)
        slow = t is None or t > 2.5 * interval
        if slow:
            if cur is None:
                cur = [seq, t or 0.0]
            elif t is not None:
                cur[1] = max(cur[1], t)
        elif cur is not None:
            windows.append(tuple(cur))
            cur = None
    if cur is not None:
        windows.append(tuple(cur))
    lengths = [w[1] + interval for w in windows]
    starts = [w[0] for w in windows]
    periods = [(b - a) * interval for a, b in zip(starts, starts[1:])]
    lost = sent - len(seqs)
    span = elapsed or sent * interval
    deaf = sum(lengths)
    print(f'ping-gaps: {len(seqs)} replies of {sent} sent ({lost} lost), {len(windows)} deaf windows; '
          + (f'length median {statistics.median(lengths):.0f} ms, longest {max(lengths):.0f} ms; '
             if lengths else 'no window; ')
          + (f'period median {statistics.median(periods):.0f} ms; ' if periods else '')
          + f'deaf {100.0 * deaf / span:.0f}% of {span / 1000:.1f} s; '
          + f'replies at most {max(seqs.values()):.0f} ms')
    return 0


if __name__ == '__main__':
    if len(sys.argv) > 2 or (len(sys.argv) == 2 and not re.fullmatch(r'[\d.]+', sys.argv[1])):
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main())
