#!/usr/bin/env python3
"""clamp-edge.py (2026-12-14, App GLD r42): reads clamp-edge's six frames and compares each with GL's rule for GL_CLAMP with
linear filtering (GL 2.1 3.8.8: the coordinate clamped to [0, 1]; bilinear indices outside the image take the border colour;
p. 176). Pixel (x, y), rows from the bottom: u = 4 (-0.5 + 2 (x + 0.5) / 256), v alike.

  clamp-edge.py OUTPUT.txt FRAMEDIR      (frames 1 to 6; kind (n - 1) % 3 + 1)
  clamp-edge.py --selftest               (GL's own frames, and frames with the border's alpha 1: kind 2 tells them apart)

Per frame and region (inside: no border texel; edge: one axis reaches the border; corner: both), the pixels, the largest
difference in R, G, B from GL's value, and the pixels more than 4 off; for kind 2 the pixels drawn (not the clear colour) per
region, and what they say about the hardware black's alpha: GL (alpha 0) kills the edge and corner pixels, an alpha of 1
draws them."""
import math
import sys

SIDE, TEX = 256, 4
TEXELS = [(200, 40, 40), (40, 200, 40), (40, 40, 200), (200, 200, 40), (200, 40, 200), (40, 200, 200), (120, 120, 120),
          (240, 160, 80), (80, 160, 240), (160, 80, 240), (240, 80, 160), (100, 220, 60), (60, 100, 220), (220, 60, 100),
          (180, 180, 180), (20, 120, 220)]
CLEAR = (16, 32, 48)


def coord(p):
    return TEX * (-0.5 + 2 * (p + 0.5) / SIDE)


def texel(i, j, border):
    if i < 0 or i >= TEX or j < 0 or j >= TEX:
        return border
    r, g, b = TEXELS[j * TEX + i]
    return (r, g, b, 255)


def gl_sample(x, y, border):
    """GL's value (floats 0 to 255) and the region (0 inside, 1 edge, 2 corner)."""
    u = min(max(coord(x), 0.0), TEX)
    v = min(max(coord(y), 0.0), TEX)
    i0, j0 = math.floor(u - 0.5), math.floor(v - 0.5)
    a, b = u - 0.5 - i0, v - 0.5 - j0
    out = [0.0] * 4
    for di, dj, w in ((0, 0, (1 - a) * (1 - b)), (1, 0, a * (1 - b)), (0, 1, (1 - a) * b), (1, 1, a * b)):
        t = texel(i0 + di, j0 + dj, border)
        for k in range(4):
            out[k] += w * t[k]
    outs = sum(1 for i in (i0, i0 + 1) if i < 0 or i >= TEX) > 0, sum(1 for j in (j0, j0 + 1) if j < 0 or j >= TEX) > 0
    return out, outs[0] + outs[1]


def expected(kind, x, y, black_alpha=0):
    border = (255, 255, 255, 255) if kind == 3 else (0, 0, 0, black_alpha)
    value, region = gl_sample(x, y, border)
    if kind == 2 and not value[3] > 0.75 * 255:
        return CLEAR + (255,), region, False
    return tuple(int(math.floor(c + 0.5)) for c in value), region, True


def analyse(kind, raw, black_alpha=0):
    names = ("inside", "edge", "corner")
    stats = [[0, 0, 0, 0] for _ in range(3)]                # pixels, largest RGB difference, more than 4 off, drawn
    for y in range(SIDE):
        for x in range(SIDE):
            want, region, _ = expected(kind, x, y, black_alpha)
            o = 4 * (y * SIDE + x)
            word = int.from_bytes(raw[o:o + 4], "big")       # bytes A R G B
            got = (word >> 16 & 255, word >> 8 & 255, word & 255)
            d = max(abs(got[k] - want[k]) for k in range(3))
            s = stats[region]
            s[0] += 1
            s[1] = max(s[1], d)
            s[2] += d > 4
            s[3] += got != CLEAR
    return ", ".join("%s %d px: largest %d, over 4 %d%s" % (names[r], s[0], s[1], s[2], ", drawn %d" % s[3] if kind == 2 else "")
                     for r, s in enumerate(stats)), stats


def synthetic(kind, black_alpha):
    out = bytearray(SIDE * SIDE * 4)
    for y in range(SIDE):
        for x in range(SIDE):
            c, _, _ = expected(kind, x, y, black_alpha)
            out[4 * (y * SIDE + x):4 * (y * SIDE + x) + 4] = bytes((c[3],) + tuple(c[:3]))
    return bytes(out)


def main():
    if len(sys.argv) == 2 and sys.argv[1] == "--selftest":
        ok = True
        for kind in (1, 2, 3):
            line, st = analyse(kind, synthetic(kind, 0))
            print("GL, kind %d: %s" % (kind, line))
            ok &= all(s[2] == 0 for s in st)
        line, st = analyse(2, synthetic(2, 255))
        print("black alpha 1, kind 2 against GL: %s" % line)
        ok &= st[1][3] > 0 and st[0][3] == st[0][0]
        print("clamp-edge.py: self-test %s" % ("PASS" if ok else "FAIL"))
        sys.exit(0 if ok else 1)
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    out, folder = sys.argv[1], sys.argv[2]
    lines = []
    for n in range(1, 7):
        kind = (n - 1) % 3 + 1
        line = "frame %d (%s) kind %d: %s" % (n, "control" if n <= 3 else "GPU", kind,
                                             analyse(kind, open("%s/frame-%d.raw" % (folder, n), "rb").read())[0])
        print(line)
        lines.append(line)
    open(out, "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
