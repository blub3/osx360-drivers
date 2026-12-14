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
from fractions import Fraction

def scene2Texel(i, j):
    k = (j % 64) * 64 + (i % 64)
    return 0xff000000 | (((k * 2654435761 + 1 * 7919) & 0xffffffff) >> 8)

# Decision 37 (the lead, 2026-12-13): tie pixels from the scene's geometry in exact arithmetic, the band 1/1000 texel, NEAREST in
# effect; their count must equal the geometry's, worked out by hand: scene 2 (quad (8,8)-(200,220), s and t 0 to 2 on 64
# texels: u = (2x - 15) * 64 / 192, v = (2y - 15) * 64 / 212) has boundary columns where 3 divides x (x = 9 ... 198: 64) and
# boundary rows where 53 divides 2y - 15 (y = 34, 87, 140, 193: 4): 64 * 212 + 4 * 192 - 64 * 4 = 14,080 pixels.
# Scene 15 (the guard: quad (8.25,8.25)-(200.25,200.25), the same texture and scale) has none and no sample nearer than 1/6.
BAND = Fraction(1, 1000)
TIE_SCENES = {'scene-02.raw': (Fraction(8), Fraction(8), Fraction(200), Fraction(220), 14080),
              'scene-15.raw': (Fraction(33, 4), Fraction(33, 4), Fraction(801, 4), Fraction(801, 4), 0)}

def tieMap(name):
    """{(x, y): set of candidate texels} for the scene's tie pixels, and the smallest distance of any sample to a boundary."""
    x0, y0, x1, y1, _ = TIE_SCENES[name]
    ties, nearest = {}, Fraction(1)
    for y in range(SIDE):
        for x in range(SIDE):
            cx, cy = x + Fraction(1, 2), y + Fraction(1, 2)
            if not (x0 <= cx < x1 and y0 <= cy < y1):
                continue
            u = (cx - x0) / (x1 - x0) * 128; v = (cy - y0) / (y1 - y0) * 128
            du = abs(u - round(u)); dv = abs(v - round(v))
            nearest = min(nearest, du, dv)
            if du < BAND or dv < BAND:
                us = {math.floor(u)} | ({round(u) - 1, round(u)} if du < BAND else set())
                vs = {math.floor(v)} | ({round(v) - 1, round(v)} if dv < BAND else set())
                ties[(x, y)] = {scene2Texel(i, j) for i in us for j in vs}
    return ties, nearest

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
        if a == b and not (ties and n in TIE_SCENES):     # decision 37: a tie scene's ties are counted even when equal
            print(n, 'equal'); continue
        over, most, tieRight, tieWrong = 0, 0, 0, 0
        tmap, tieBad = None, False
        if ties and n in TIE_SCENES:
            tmap, nearest = tieMap(n)
            tieBad = len(tmap) != TIE_SCENES[n][4] or (TIE_SCENES[n][4] == 0 and nearest < Fraction(1, 6))
            print('%s ties by geometry: %d (expected %d), nearest sample %s texel from a boundary' %
                  (n, len(tmap), TIE_SCENES[n][4], nearest))
        for i in range(0, len(a), 4):
            d = max(abs(a[i + k] - b[i + k]) for k in range(4))
            if tmap is not None and ((i // 4) % SIDE, (i // 4) // SIDE) in tmap:
                if int.from_bytes(b[i:i + 4], 'big') in tmap[((i // 4) % SIDE, (i // 4) // SIDE)]: tieRight += 1
                else: tieWrong += 1
                continue
            most = max(most, d)
            over += d > LIMIT
        corner = max(abs(a[k] - b[k]) for k in range(4)) <= cornerLimit
        right = corner and over <= SHARE * SIDE * SIDE and tieWrong == 0 and not tieBad
        if n in filtered:
            right = corner and most <= 8
        bad += not right
        if tmap is not None:
            print('%s ties: %d equal to a texel at their boundary, %d not' % (n, tieRight, tieWrong))
        if n in filtered:
            print('%s filtered (D-01): largest %d, at most 8' % (n, most))
        print('%s differs: %d pixels over %d (%.2f %%), largest %d, corner %s: %s' %
              (n, over, LIMIT, 100.0 * over / (SIDE * SIDE), most, 'within %d' % cornerLimit if corner else 'DIFFERS (byte order?)',
               'within' if right else 'FAIL'))
    print('a1-compare: %s, %d scenes, %d wrong' % ('PASS' if bad == 0 else 'FAIL', len(names), bad))
    return 0 if bad == 0 else 1

if __name__ == '__main__':
    sys.exit(main())
