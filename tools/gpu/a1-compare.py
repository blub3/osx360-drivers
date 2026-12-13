#!/usr/bin/env python3
"""a1-compare.py: G-07's first application frames (docs/gpu-app-frames.md, section 5): gl-check's pictures through
GLDriverXenosApp against the control (the same bundle, the program not named: GLRendererFloat alone).

  a1-compare.py CONTROL_DIR APP_DIR [CORNER]
Per scene (scene-NN.raw, 256 x 256, 4 bytes a pixel): equal, or how many pixels differ by more than 2 in a channel, and the
largest difference. The verdict: a scene is right if it is equal, or (drawn on the GPU) if at most 1 % of its pixels differ
by more than 2 and the corner pixel (the clear colour) is equal. The corner shows the byte order at once. Exit 0: all right.
CORNER (A1b, 2026-12-13; default 0): the corner may differ by at most this much per channel. Queue 78's scene 13 cleared to
(0.1, 0.2, 0.3): the GPU wrote 1a 33 4d, Apple's renderer 19 33 4c (25.5 and 76.5 rounded up against down), every pixel 1
apart; a swapped byte order would put 1a against 4d, 51 apart.
"""
import os, sys

SIDE, LIMIT, SHARE = 256, 2, 0.01

def main():
    control, app = sys.argv[1], sys.argv[2]
    cornerLimit = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    if not (os.path.isdir(control) and os.path.isdir(app)):
        print('a1-compare: FAIL, a picture folder is missing'); return 1
    names = sorted(n for n in os.listdir(control) if n.startswith('scene-') and n.endswith('.raw'))
    bad = 0
    if not names or sorted(n for n in os.listdir(app) if n.endswith('.raw')) != names:
        print('the scenes differ in number or name'); return 1
    for n in names:
        a, b = open(os.path.join(control, n), 'rb').read(), open(os.path.join(app, n), 'rb').read()
        if len(a) != SIDE * SIDE * 4 or len(b) != len(a):
            print(n, 'wrong size'); bad += 1; continue
        if a == b:
            print(n, 'equal'); continue
        over, most = 0, 0
        for i in range(0, len(a), 4):
            d = max(abs(a[i + k] - b[i + k]) for k in range(4))
            most = max(most, d)
            over += d > LIMIT
        corner = max(abs(a[k] - b[k]) for k in range(4)) <= cornerLimit
        right = corner and over <= SHARE * SIDE * SIDE
        bad += not right
        print('%s differs: %d pixels over %d (%.2f %%), largest %d, corner %s: %s' %
              (n, over, LIMIT, 100.0 * over / (SIDE * SIDE), most, 'within %d' % cornerLimit if corner else 'DIFFERS (byte order?)',
               'within' if right else 'FAIL'))
    print('a1-compare: %s, %d scenes, %d wrong' % ('PASS' if bad == 0 else 'FAIL', len(names), bad))
    return 0 if bad == 0 else 1

if __name__ == '__main__':
    sys.exit(main())
