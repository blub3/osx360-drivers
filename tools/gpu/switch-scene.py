#!/usr/bin/env python3
# switch-scene.py (2026-12-14, App GLD r45, decision 48 b): reads switch-scene's frames (256 x 256, 4 bytes a pixel as
# GL_BGRA 8888_REV on a big-endian Mac: bytes A R G B).
#   switch-scene.py ANALYSIS OUTDIR        one run: the GPU's frames 4, 5, 6 against Apple's 1, 2, 3 (the same kinds):
#                                          per frame the pixels whose R, G or B differ, by more than 1, the largest
#                                          difference, and alpha apart. Recorded, not judged.
#   switch-scene.py --pair OFF ON          two runs, a part off and on: the GPU's frames 4, 5, 6 byte for byte (all four
#                                          channels). PASS if every one is equal, else FAIL with the pixels that differ.
#   switch-scene.py --self-test
# Run with python3 -I.
import sys

SIDE = 256


def read(path):
    with open(path, 'rb') as f:
        data = f.read()
    if len(data) != SIDE * SIDE * 4:
        raise SystemExit('%s: %d bytes, not %d' % (path, len(data), SIDE * SIDE * 4))
    return data


def compare(a, b):
    """(pixels whose R, G or B differ, of them by more than 1, the largest RGB difference, pixels whose alpha differs)"""
    differ = over = most = alpha = 0
    for i in range(0, len(a), 4):
        d = max(abs(a[i + k] - b[i + k]) for k in (1, 2, 3))
        if d:
            differ += 1
            most = max(most, d)
            if d > 1:
                over += 1
        if a[i] != b[i]:
            alpha += 1
    return differ, over, most, alpha


def one(analysis, outdir):
    lines = []
    for n in (4, 5, 6):
        differ, over, most, alpha = compare(read('%s/frame-%d.raw' % (outdir, n - 3)), read('%s/frame-%d.raw' % (outdir, n)))
        lines.append('frame %d (GPU) against %d (Apple): RGB differs in %d pixels, by more than 1 in %d, at most %d; '
                     'alpha differs in %d' % (n, n - 3, differ, over, most, alpha))
    with open(analysis, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print('\n'.join(lines))


def pair(off, on):
    bad = 0
    for n in (4, 5, 6):
        a, b = read('%s/frame-%d.raw' % (off, n)), read('%s/frame-%d.raw' % (on, n))
        pixels = sum(1 for i in range(0, len(a), 4) if a[i:i + 4] != b[i:i + 4])
        print('frame %d: off and on differ in %d pixels' % (n, pixels))
        bad += pixels
    print('PASS' if bad == 0 else 'FAIL')
    return 0 if bad == 0 else 1


def self_test():
    a = bytes(SIDE * SIDE * 4)
    b = bytearray(a)
    b[5] = 2        # pixel 1, R by 2
    b[10] = 1       # pixel 2, G by 1
    b[12] = 9       # pixel 3, alpha
    r = compare(a, bytes(b))
    assert r == (2, 1, 2, 1), r
    print('self-test PASS')
    return 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--self-test']:
        sys.exit(self_test())
    if len(sys.argv) == 4 and sys.argv[1] == '--pair':
        sys.exit(pair(sys.argv[2], sys.argv[3]))
    if len(sys.argv) == 3:
        one(sys.argv[1], sys.argv[2])
        sys.exit(0)
    print(__doc__ or 'usage: switch-scene.py ANALYSIS OUTDIR | --pair OFF ON | --self-test')
    sys.exit(2)
