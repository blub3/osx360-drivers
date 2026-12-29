#!/usr/bin/env python3
# q3-frame-counts.py (gpu, 2026-12-28, the lead's decision 97): the frame counts of one q3-demo-run.sh run, so a rate where
# frames are dropped is never set beside one where they are drawn as like for like.
#   q3-frame-counts.py RUN_FOLDER [...]       (gpu-work/demo-<time>: gld-*.log, and kernel-xenos.txt when the run kept it)
# From the GLD's log (the conf word `times on`):
#   made      frames the game ended (one "app times" line each: these lines are never thinned)
#   gpu path  of them, frames on the GPU path (the times line's third word 1); the others went Apple's way
#   dropped   frames over a submission, not drawn: the last "app frame over a submission" note's first word, in hex.
#             The note is written at the 1st, 61st, 121st ... drop, so the true count is that word to that word + 59
#             (at most the frames on the GPU path; "0" when no note: no frame was dropped so)
#   failed    "app build failed" lines (a frame whose build failed: not drawn)
#   rates     made a second over the times lines' span (frames 21 on, as the medians), and the medians of wall, hooks, gap
# From the kernel (kernel-xenos.txt, the run's XenosGPU lines):
#   presented the presents of every "full screen test ends (...) after N presents" line (frames shown on the whole screen),
#             the attaches ("full screen test attached"), the ends, and the watchdog's "no present for" lines
import os, re, statistics, sys


def counts(folder):
    logs = sorted(f for f in os.listdir(folder) if f.startswith('gld-') and f.endswith('.log'))
    if not logs:
        return {'folder': folder, 'error': 'no gld-*.log'}
    times, drops_word, drop_notes, failed = [], 0, 0, 0
    with open(os.path.join(folder, logs[0]), errors='replace') as f:
        for line in f:
            w = line.split()
            if len(w) < 6 or w[0] != 'D':
                continue
            if w[4:6] == ['app', 'times'] and len(w) >= 14:
                times.append((int(w[2]), [int(x, 16) for x in w[6:14]]))
            elif ' app frame over a submission ' in line and 'split' not in line:
                drop_notes += 1
                drops_word = int(line.split(' app frame over a submission ')[1].split()[0], 16)
            elif ' app build failed ' in line:
                failed += 1
    out = {'folder': folder, 'log': logs[0], 'made': len(times), 'gpu path': sum(1 for t, x in times if x[2] == 1),
           'dropped': (drops_word, min(drops_word + 59, sum(1 for t, x in times if x[2] == 1))) if drop_notes else (0, 0), 'drop notes': drop_notes, 'failed': failed}
    late = [(t, x) for t, x in times if x[1] >= 21]
    if len(late) >= 2:
        span = (late[-1][0] - late[0][0]) / 1e6
        out['span s'] = round(span, 1)
        out['made a second'] = round((len(late) - 1) / span, 2) if span > 0 else None
        out['median wall ms'] = round(statistics.median(x[3] for t, x in late) / 1e3, 1)
        out['median hooks ms'] = round(statistics.median(x[4] for t, x in late) / 1e3, 1)
        gaps = [x[6] for t, x in late if x[6] != 0xFFFFFFFF]
        out['median gap ms'] = round(statistics.median(gaps) / 1e3, 1) if gaps else None
    k = os.path.join(folder, 'kernel-xenos.txt')
    if os.path.exists(k):
        text = open(k, errors='replace').read()
        ends = re.findall(r'full screen test ends \(([^)]*)\) after (\d+) presents', text)
        out['kernel'] = {'attached': len(re.findall(r'full screen test attached', text)), 'ends': len(ends),
                         'end reasons': sorted(set(e[0] for e in ends)), 'presented': sum(int(e[1]) for e in ends),
                         'watchdog lines': len(re.findall(r'full screen test: no present for', text))}
    return out


def show(c):
    if 'error' in c:
        return '%s: %s' % (c['folder'], c['error'])
    lo, hi = c['dropped']
    s = ('%s: made %d, on the GPU path %d, dropped over a submission %s, build failed %d'
         % (c['folder'], c['made'], c['gpu path'], '0' if not c['drop notes'] else '%d to %d' % (lo, hi), c['failed']))
    if 'made a second' in c:
        s += ('; frames 21 on: %.1f s, made %.2f a second, median wall %.1f hooks %.1f gap %s ms'
              % (c['span s'], c['made a second'], c['median wall ms'], c['median hooks ms'], c['median gap ms']))
    if 'kernel' in c:
        k = c['kernel']
        s += ('; kernel: %d attached, %d ended (%s), %d presented, %d watchdog lines'
              % (k['attached'], k['ends'], ', '.join(k['end reasons']) or '-', k['presented'], k['watchdog lines']))
    else:
        s += '; kernel: not kept'
    return s


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit('usage: q3-frame-counts.py RUN_FOLDER [...]')
    for folder in sys.argv[1:]:
        print(show(counts(folder)))
