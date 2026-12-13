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
import math, os, sys

SIDE, LIMIT, SHARE = 256, 2, 0.01

# A1b (2026-12-13), each off unless named on the command line (a1.sh: A1_FILTERED, A1_TIES), written into a row before its run:
#   filtered=NN,NN  scenes drawn with linear filtering, judged by decision D-01 (the owner's tolerance policy: filtered results
#                   within 8 of GL per channel on synthetic scenes, the GPU's bilinear weights being 6 bits): every pixel
#                   within 8, the corner within CORNER.
#   ties            scene 2 (gl-check's textured(): a 64 x 64 NEAREST texture, seed 1, GL_REPEAT, on the quad (8,8)-(200,220)
#                   with s and t from 0 to 2): a pixel whose u or v lies within 1/1000 texel of a texel boundary passes if
#                   it equals one of the texels on either side (GL 2.0 section 3.8.8 computes u at the implementation's
#                   precision); such pixels are counted apart. Every other pixel keeps the rule above.
def scene2Texel(i, j):
    k = (j % 64) * 64 + (i % 64)
    return 0xff000000 | (((k * 2654435761 + 1 * 7919) & 0xffffffff) >> 8)

def scene2Tie(x, y, got):
    """None: not a tie pixel; True/False: a tie pixel that equals one of the candidates or not."""
    if not (8 <= x < 200 and 8 <= y < 220):
        return None
    u = (x + 0.5 - 8) / 192 * 128; v = (y + 0.5 - 8) / 212 * 128
    tu = abs(u - round(u)) < 1e-3; tv = abs(v - round(v)) < 1e-3
    if not (tu or tv):
        return None
    us = {math.floor(u)} | ({round(u) - 1, round(u)} if tu else set())
    vs = {math.floor(v)} | ({round(v) - 1, round(v)} if tv else set())
    return any(scene2Texel(i, j) == got for i in us for j in vs)

def main():
    control, app = sys.argv[1], sys.argv[2]
    cornerLimit = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    filtered, ties = set(), False
    for extra in sys.argv[4:]:
        if extra.startswith('filtered='):
            filtered = {'scene-%s.raw' % n for n in extra[9:].split(',') if n}
        elif extra == 'ties':
            ties = True
        else:
            print('a1-compare: unknown argument', extra); return 2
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
        over, most, tieRight, tieWrong = 0, 0, 0, 0
        for i in range(0, len(a), 4):
            d = max(abs(a[i + k] - b[i + k]) for k in range(4))
            if ties and n == 'scene-02.raw' and d > LIMIT:
                t = scene2Tie((i // 4) % SIDE, (i // 4) // SIDE, int.from_bytes(b[i:i + 4], 'big'))
                if t is not None:
                    tieRight += t; tieWrong += not t
                    continue
            most = max(most, d)
            over += d > LIMIT
        corner = max(abs(a[k] - b[k]) for k in range(4)) <= cornerLimit
        right = corner and over <= SHARE * SIDE * SIDE and tieWrong == 0
        if n in filtered:
            right = corner and most <= 8
        bad += not right
        if ties and n == 'scene-02.raw':
            print('%s ties: %d on a texel boundary equal to a texel there, %d not' % (n, tieRight, tieWrong))
        if n in filtered:
            print('%s filtered (D-01): largest %d, at most 8' % (n, most))
        print('%s differs: %d pixels over %d (%.2f %%), largest %d, corner %s: %s' %
              (n, over, LIMIT, 100.0 * over / (SIDE * SIDE), most, 'within %d' % cornerLimit if corner else 'DIFFERS (byte order?)',
               'within' if right else 'FAIL'))
    print('a1-compare: %s, %d scenes, %d wrong' % ('PASS' if bad == 0 else 'FAIL', len(names), bad))
    return 0 if bad == 0 else 1

if __name__ == '__main__':
    sys.exit(main())
