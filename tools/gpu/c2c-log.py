#!/usr/bin/env python3
"""Reads the pretend build's display log of a cpu-probe run (GPU plan step 4.3, c2c).

  c2c-log.py [--uncached-ok] DISPLAY_LOG [MINIMUM]
For each update: whether the GPU showed it, through the cached target or not, and whether one of its drawings became a
stretched layer (the log's ", stretched"). Prints the counts and exits 0 when nothing was given up, every GPU-shown update
went through the cached target and at least MINIMUM (default 0) GPU-shown updates had a stretched layer. --uncached-ok
(b04s-4): the cached target is not required (a boot whose XenosGPU was loaded without the h5 opt-in).
  c2c-log.py --selftest
"""
import re, sys

UPDATE = re.compile(r'^display: update (\d+): (GPU shown|software shown|nothing shown) \((.*)\)$')
GPU_PATH = re.compile(r'^display: update (\d+): GPU path (\d+\.\d+) ms for (\d+) pixels( \(cached\))?')


def read(text):
    updates, stretched, cached, given_up, reasons = {}, 0, {}, 0, {}
    for line in text.splitlines():
        if line.startswith('display: attach '):
            stretched = 0
        elif line.startswith('display: drawing slot ') and line.endswith(': ok, stretched'):
            stretched += 1
        elif line.startswith('display: given up'):
            given_up += 1
        m = GPU_PATH.match(line)
        if m: cached[int(m.group(1))] = bool(m.group(4))
        m = UPDATE.match(line)
        if m:
            updates[int(m.group(1))] = (m.group(2), stretched)
            if m.group(2) != 'GPU shown': reasons[m.group(3)] = reasons.get(m.group(3), 0) + 1
    return updates, cached, given_up, reasons


def judge(text, minimum, uncached_ok=False):
    updates, cached, given_up, reasons = read(text)
    gpu = [n for n, (how, _) in updates.items() if how == 'GPU shown']
    uncached = [n for n in gpu if not cached.get(n)]
    with_stretch = [n for n in gpu if updates[n][1]]
    layers = sum(updates[n][1] for n in with_stretch)
    lines = ['%d updates, %d shown by the GPU (%d not through the cached target), %d given up' % (len(updates), len(gpu), len(uncached), given_up),
             'shown by the GPU with a stretched layer: %d updates, %d stretched layers (at least %d wanted)' % (len(with_stretch), layers, minimum),
             'with a stretched layer but not shown by the GPU: %d' % sum(1 for n, (how, k) in updates.items() if k and how != 'GPU shown')]
    lines += ['  not shown by the GPU %d: %s' % (k, r) for r, k in sorted(reasons.items(), key=lambda x: -x[1])]
    ok = bool(updates) and not given_up and (uncached_ok or not uncached) and len(with_stretch) >= minimum
    lines.append('AS EXPECTED' if ok else 'NOT AS EXPECTED')
    return ok, '\n'.join(lines)


def selftest():
    def update(n, how='GPU shown', stretch=0, cached=True, why='ok'):
        s = 'display: attach (0, 0, 1), screen 0x0: taken; shape %d: (0, 0) 10 x 10, 1 rectangles, options 0x5\n' % n
        s += 'display: drawing slot 18 (0,0) ... format 0 0: ok\n'
        s += 'display: drawing slot 18 (0,0) ... format 80e1 8367: ok, stretched\n' * stretch
        s += 'display: update %d: GPU path 1.0 ms for 100 pixels%s\n' % (n, ' (cached)' if cached else '')
        return s + 'display: update %d: %s (%s)\n' % (n, how, why)
    good = update(1, stretch=2) + update(2) + update(3, stretch=1)
    cases = [('two with stretches', good, 2, True),
             ('too few', good, 3, False),
             ('a stretch not shown by the GPU does not count', update(1, 'software shown', 1, why='not understood: colour') + update(2, stretch=1), 2, False),
             ('the stretch count resets at each attach', update(1, stretch=1) + update(2), 2, False),
             ('not cached', update(1, stretch=1, cached=False), 1, False),
             ('given up', good + 'display: given up: slot 18\n', 0, False),
             ('a refused drawing is not a stretch', update(1).replace(': ok\n', ': linear filtering of a stretched copy\n'), 1, False),
             ('empty', '', 0, False)]
    failures = 0
    for name, text, minimum, want in cases:
        ok, _ = judge(text, minimum)
        if ok != want: failures += 1; print('FAIL selftest: %s' % name)
    if not judge(update(1, stretch=1, cached=False), 1, True)[0]: failures += 1; print('FAIL selftest: uncached allowed')
    if judge(update(1, stretch=1, cached=False) + 'display: given up: slot 18\n', 1, True)[0]: failures += 1; print('FAIL selftest: uncached allowed, given up')
    _, text = judge(good, 2)
    if 'shown by the GPU with a stretched layer: 2 updates, 3 stretched layers' not in text: failures += 1; print('FAIL selftest: the counts')
    print('selftest %s' % ('PASS' if not failures else 'FAIL'))
    return 1 if failures else 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--selftest']:
        sys.exit(selftest())
    args = sys.argv[1:]
    uncached_ok = bool(args) and args[0] == '--uncached-ok'
    if uncached_ok: args = args[1:]
    if len(args) not in (1, 2):
        print(__doc__); sys.exit(2)
    ok, text = judge(open(args[0]).read(), int(args[1]) if len(args) == 2 else 0, uncached_ok)
    print(text)
    sys.exit(0 if ok else 1)
