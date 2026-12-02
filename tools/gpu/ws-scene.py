#!/usr/bin/env python3
"""Compares two runs of ws-scene (GPU plan step 4.3, G3 "GPU alone"): the reference (GL off) and a run with GL on.

  ws-scene.py REFERENCE_DIR RUN_DIR
For each step: the copied rectangles must be the same; inside the window every pixel equal (top byte left out), everywhere
else at most 2 off per channel (the criterion of g3b to g3d). Prints one line per step and the verdict; exit 0 as expected.
  ws-scene.py --selftest
  ws-scene.py --background REFERENCE_FILE RUN_FILE
"""
import os, struct, sys, tempfile

LIMIT_OUTSIDE = 2


def load(path):
    with open(path, 'rb') as f:
        head = f.readline().split()
        x, y, w, h, ix, iy, iw, ih = (int(v) for v in head)
        data = f.read()
    if len(data) != w * h * 4:
        raise ValueError('%s: %d bytes for %d x %d' % (path, len(data), w, h))
    return (x, y, w, h), (ix, iy, iw, ih), struct.unpack('>%dI' % (w * h), data)


def compare(ref, run):
    (box, inside, a), (box2, inside2, b) = ref, run
    if box != box2 or inside != inside2:
        return None, 'the rectangles differ: %s %s and %s %s' % (box, inside, box2, inside2)
    x0, y0, w, h = box
    ix, iy, iw, ih = inside
    bad_in = bad_out = worst = 0
    first = None
    for k in range(w * h):
        px, py = x0 + k % w, y0 + k // w
        d = max(abs(((a[k] >> s) & 255) - ((b[k] >> s) & 255)) for s in (0, 8, 16))
        worst = max(worst, d)
        within = ix <= px < ix + iw and iy <= py < iy + ih
        if (within and d) or (not within and d > LIMIT_OUTSIDE):
            if within: bad_in += 1
            else: bad_out += 1
            if first is None: first = '(%d, %d) reference %08x, run %08x' % (px, py, a[k], b[k])
    ok = bad_in == 0 and bad_out == 0
    return ok, '%d pixels, inside %d wrong, outside %d beyond %d, worst %d%s' % (w * h, bad_in, bad_out, LIMIT_OUTSIDE, worst, '; first ' + first if first else '')


def run(ref_dir, run_dir):
    steps = sorted(n for n in os.listdir(ref_dir) if n.startswith('step'))
    if not steps:
        print('no steps in %s' % ref_dir); return 1
    good = True
    for n in steps:
        if not os.path.exists(os.path.join(run_dir, n)):
            print('%s: missing in the run' % n); good = False; continue
        ok, text = compare(load(os.path.join(ref_dir, n)), load(os.path.join(run_dir, n)))
        print('%s: %s' % (n, text))
        good = good and bool(ok)
    print('AS EXPECTED' if good else 'NOT AS EXPECTED')
    return 0 if good else 1


def background(reference, captured):
    try:
        ref, run = load(reference), load(captured)
        if ref[1] != (0, 0, 0, 0) or run[1] != (0, 0, 0, 0):
            raise ValueError('background capture contains a scene window')
        ok, text = compare(ref, run)
    except (OSError, ValueError, struct.error) as error:
        print('tiny scene background: %s' % error)
        return 2
    print('tiny scene background: %s' % text)
    return 2 if ok is None else 0 if ok else 1


def selftest():
    def write(d, name, box, inside, pixels):
        with open(os.path.join(d, name), 'wb') as f:
            f.write(('%d %d %d %d %d %d %d %d\n' % (box + inside)).encode())
            f.write(struct.pack('>%dI' % len(pixels), *pixels))
    box, inside = (10, 30, 4, 3), (11, 31, 2, 1)
    base = [0xff000000 | (k * 0x010203) for k in range(12)]
    cases = [
        ('equal', base, True),
        ('top byte only', [p ^ 0xff000000 for p in base], True),
        ('outside 2 off', [p + 2 if k == 0 else p for k, p in enumerate(base)], True),
        ('outside 3 off', [p + 3 if k == 0 else p for k, p in enumerate(base)], False),
        ('inside 1 off', [p + 1 if k == 5 else p for k, p in enumerate(base)], False),   # (11, 31) is inside
        ('inside green 1 off', [p + 0x100 if k == 6 else p for k, p in enumerate(base)], False),
    ]
    failures = 0
    for name, pixels, want in cases:
        with tempfile.TemporaryDirectory() as r, tempfile.TemporaryDirectory() as g:
            write(r, 'step0', box, inside, base)
            write(g, 'step0', box, inside, pixels)
            ok, _ = compare(load(os.path.join(r, 'step0')), load(os.path.join(g, 'step0')))
            if bool(ok) != want: failures += 1; print('FAIL selftest: %s' % name)
    with tempfile.TemporaryDirectory() as r, tempfile.TemporaryDirectory() as g:
        write(r, 'step0', box, inside, base)
        write(g, 'step0', (10, 31, 4, 3), inside, base)
        ok, _ = compare(load(os.path.join(r, 'step0')), load(os.path.join(g, 'step0')))
        if ok is not None: failures += 1; print('FAIL selftest: moved rectangle')
    print('selftest %s' % ('PASS' if not failures else 'FAIL'))
    return 1 if failures else 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--selftest']:
        sys.exit(selftest())
    if len(sys.argv) == 4 and sys.argv[1] == '--background':
        sys.exit(background(*sys.argv[2:]))
    if len(sys.argv) != 3:
        print(__doc__); sys.exit(2)
    sys.exit(run(sys.argv[1], sys.argv[2]))
