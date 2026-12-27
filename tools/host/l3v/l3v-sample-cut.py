#!/usr/bin/env python3
"""l3v-sample-cut.py SAMPLE [FROM TO] [TB]: l3v-sample.sh's rows between two of the Xbox's clock times (HH:MM:SS;
default: the whole file). Prints for that span: the seconds, the emulated words a second (EmulatedUser), the cold
claims, the hook's share of one processor (HookTicks / TB per second; TB default 49,875,000, the Xbox's timebase),
the mismatch and refusal sum's rise (R, RefusedNotMine apart), and each program's cpu seconds and share of one
processor. Rows without counters (l3t) give only the programs. Reads the file only."""
import re, sys

def secs(hms):
    h, m, s = hms.split(':')
    return int(h) * 3600 + int(m) * 60 + int(s)

def cpu(t):                       # ps's time: [h:]m:ss.cc
    f = [float(x) for x in t.split(':')]
    v = 0.0
    for x in f:
        v = v * 60 + x
    return v

def rows(path):
    for line in open(path):
        if not line.startswith('S '):
            continue
        _, rest = line.split(' ', 1)
        t, a, p = (x.strip() for x in rest.split('|', 2))
        c = dict(kv.split('=') for kv in a.split()) if a else {}
        progs = {}
        for item in re.findall(r'(\S[^:]*?):(\d+):([\d.]+):([\d:.]+)', p):
            progs[item[0].strip()] = cpu(item[3])
        yield secs(t), t, c, progs

def main():
    a = sys.argv[1:]
    if len(a) not in (1, 3, 4):
        sys.exit(__doc__)
    tb = float(a[3]) if len(a) == 4 else 49875000.0
    rs = list(rows(a[0]))
    if len(a) >= 3:
        lo, hi = secs(a[1]), secs(a[2])
        rs = [r for r in rs if lo <= r[0] <= hi]
    if len(rs) < 2:
        sys.exit('fewer than two rows in the span')
    (t0, h0, c0, p0), (t1, h1, c1, p1) = rs[0], rs[-1]
    dt = t1 - t0
    print('span %s to %s: %d s, %d rows' % (h0, h1, dt, len(rs)))
    if c0 and c1:
        d = lambda k: int(float(c1[k])) - int(float(c0[k]))
        print('emulated words: %d, %.0f a second' % (d('EU'), d('EU') / dt))
        print('cold claims: %d; cold words: %d' % (d('CC'), d('EC')))
        print("the hook's share of one processor: %.1f %% (%.1f s in the hook)" % (100.0 * d('HT') / tb / dt, d('HT') / tb))
        print('mismatch and refusal sum: %s to %s; RefusedNotMine %s to %s' % (c0['R'], c1['R'], c0['NM'], c1['NM']))
        if d('EU'):
            print('in the hook per word: %.2f us' % (1e6 * d('HT') / tb / d('EU')))
    else:
        print('no counters (no hook on this profile)')
    for n in sorted(set(p0) | set(p1)):
        if n in p0 and n in p1:
            print('%s: %.1f cpu s, %.1f %% of one processor' % (n, p1[n] - p0[n], 100.0 * (p1[n] - p0[n]) / dt))
        else:
            print('%s: present in only one end row (started or quit in the span)' % n)

if __name__ == '__main__':
    main()
