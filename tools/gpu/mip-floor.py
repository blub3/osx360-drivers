#!/usr/bin/env python3
"""mip-floor.py (2026-12-14, decision 41 condition 4): reads mip-floor's frames and its geometry line, and compares the
level each floor pixel shows (by its colour) with GL's rule (GL 2.0 3.8.8, LINEAR_MIPMAP_NEAREST: magnification at
lambda <= 0, level 0 up to 0.5, then ceil(lambda + 0.5) - 1, at most 8), lambda computed exactly from the geometry
(the ray through the pixel's centre meets the floor; the derivatives of s and t by central differences of 1e-3 pixel).

  mip-floor.py OUTPUT.txt FRAMEDIR [FRAME ...]     (default frames: all eight)

For each frame: floor pixels, pixels of each level, pixels whose level is not GL's, the largest difference in lambda
(the distance from GL's lambda to the nearest lambda that gives the level shown; 0 where they agree), and the share of
floor pixels within 0.05 of a switch of GL's lambda (decision 41's band). Pixels near the floor's edges (any neighbour
off the floor) and colours not in the table are left out and counted."""
import math
import re
import sys

COLOURS = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0), (255, 0, 255), (0, 255, 255), (255, 255, 255),
           (255, 128, 0), (128, 0, 255)]


def geometry(text):
    m = re.search(r"^geometry (.*)$", text, re.M)
    if not m:
        sys.exit("mip-floor.py: no geometry line")
    words = m.group(1).split()
    return {words[i]: float(words[i + 1]) for i in range(0, len(words), 2)}


def rot(g, pose):
    """M = Rz(roll) Ry(yaw) as glRotatef(roll, 0, 0, 1); glRotatef(yaw, 0, 1, 0), rows."""
    yaw, roll = math.radians(g["yaw" + pose]), math.radians(g["roll" + pose])
    cy, sy, cr, sr = math.cos(yaw), math.sin(yaw), math.cos(roll), math.sin(roll)
    ry = [[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]
    rz = [[cr, -sr, 0], [sr, cr, 0], [0, 0, 1]]
    return [[sum(rz[i][k] * ry[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def st(g, m, x, y):
    """Texture coordinates of the floor at window position (x, y) (GL's window coordinates, from the bottom), or None."""
    side, half, near = g["side"], g["half"], g["near"]
    d = ((2 * x / side - 1) * half, (2 * y / side - 1) * half, -near)
    n = (m[0][1], m[1][1], m[2][1])                        # M (0, 1, 0)
    nd = n[0] * d[0] + n[1] * d[1] + n[2] * d[2]
    if nd >= 0:
        return None
    t = -1 / nd                                            # n . (t d) = -1: the model's y = -1
    w = (t * d[0], t * d[1], t * d[2])
    p = [m[0][i] * w[0] + m[1][i] * w[1] + m[2][i] * w[2] for i in range(3)]   # M^T w
    if not (-g["x"] <= p[0] <= g["x"] and g["zfar"] <= p[2] <= g["znear"]) or -w[2] > g["far"]:
        return None
    return p[0] * g["scale"], p[2] * g["scale"]


def lam(g, m, x, y):
    e = 1e-3
    a, b, c, d = st(g, m, x + e, y), st(g, m, x - e, y), st(g, m, x, y + e), st(g, m, x, y - e)
    if None in (a, b, c, d):
        return None
    tex = g["tex"]
    rx = math.hypot((a[0] - b[0]) / (2 * e) * tex, (a[1] - b[1]) / (2 * e) * tex)
    ry = math.hypot((c[0] - d[0]) / (2 * e) * tex, (c[1] - d[1]) / (2 * e) * tex)
    rho = max(rx, ry)
    return math.log2(rho) if rho > 0 else -1e30


def gl_level(lmb, top):
    if lmb <= 0.5:
        return 0
    return min(math.ceil(lmb + 0.5) - 1, top)


def interval(level, top):
    """The lambdas GL maps to that level (magnification counts as level 0)."""
    if level == 0:
        return (-1e30, 0.5)
    if level == top:
        return (level - 0.5, 1e30)
    return (level - 0.5, level + 0.5)


def grid(g, pose):
    """GL's lambda at every pixel centre (None off the floor), rows from the bottom."""
    m, side = rot(g, pose), int(g["side"])
    return [[lam(g, m, x + 0.5, y + 0.5) for x in range(side)] for y in range(side)]


def synthetic(g, grids, frame, shift):
    """A frame as a chip whose lambda is GL's plus shift would draw it (the self-test)."""
    side, top = int(g["side"]), int(g["levels"]) - 1
    out = bytearray(side * side * 4)
    for y in range(side):
        for x in range(side):
            lmb = grids["A" if frame <= 4 else "B"][y][x]
            rgb = (32, 32, 32) if lmb is None else COLOURS[gl_level(lmb + shift, top)]
            out[4 * (y * side + x):4 * (y * side + x) + 4] = bytes((255,) + rgb)
    return bytes(out)


def analyse(g, grids, f, raw):
    side, top = int(g["side"]), int(g["levels"]) - 1
    pose = "A" if f <= 4 else "B"
    L = grids[pose]
    if True:
        if len(raw) != side * side * 4:
            sys.exit("mip-floor.py: frame %d has %d bytes" % (f, len(raw)))
        floor = edge = unknown = wrong = band = 0
        worst = 0.0
        worst_at = None
        per = [0] * (top + 1)
        lambdas = {}
        for y in range(side):
            for x in range(side):
                lmb = L[y][x]
                if lmb is None:
                    continue
                if x in (0, side - 1) or y in (0, side - 1) or None in (L[y][x - 1], L[y][x + 1], L[y - 1][x], L[y + 1][x]):
                    edge += 1
                    continue
                o = 4 * (y * side + x)                     # GL_BGRA 8888_REV in memory, big-endian word ARGB: bytes A R G B
                word = int.from_bytes(raw[o:o + 4], "big")
                rgb = (word >> 16 & 255, word >> 8 & 255, word & 255)
                if rgb not in COLOURS:
                    unknown += 1
                    continue
                floor += 1
                shown = COLOURS.index(rgb)
                per[shown] += 1
                if any(abs(lmb - s) < 0.05 for s in [0] + [k + 0.5 for k in range(top)]):
                    band += 1
                lo, hi = interval(shown, top)
                diff = 0.0 if lo < lmb <= hi else min(abs(lmb - lo), abs(lmb - hi))
                if gl_level(lmb, top) != shown:
                    wrong += 1
                if diff > worst:
                    worst, worst_at = diff, (x, y, lmb, shown)
        line = ("frame %d pose %s: floor pixels %d (edge %d, colour not a level %d); levels %s; not GL's level %d (%.3f %%); "
                "largest difference in lambda %.4f%s; within 0.05 of a switch %d (%.2f %%)" % (
                    f, pose, floor, edge, unknown, " ".join("%d:%d" % (k, n) for k, n in enumerate(per) if n), wrong,
                    100.0 * wrong / max(floor, 1), worst,
                    " at x %d y %d (GL lambda %.4f, level shown %d)" % worst_at if worst_at else "", band,
                    100.0 * band / max(floor, 1)))
        return line, worst, wrong


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--selftest":
        g = geometry(open(sys.argv[2]).read())
        grids = {"A": grid(g, "A"), "B": grid(g, "B")}
        for shift in (0.0, 0.1, -0.07):
            for f in (1, 5):
                line, worst, wrong = analyse(g, grids, f, synthetic(g, grids, f, shift))
                print("shift %+.2f %s" % (shift, line))
                if (shift == 0 and wrong) or (shift != 0 and abs(worst - abs(shift)) > 0.02):
                    sys.exit("mip-floor.py: self-test FAIL")
        print("mip-floor.py: self-test PASS")
        return
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out, folder = sys.argv[1], sys.argv[2]
    text = open(folder + "/out.txt").read()
    g = geometry(text)
    grids = {"A": grid(g, "A"), "B": grid(g, "B")}
    frames = [int(f) for f in sys.argv[3:]] or list(range(1, 9))
    lines = []
    for f in frames:
        line = analyse(g, grids, f, open("%s/frame-%d.raw" % (folder, f), "rb").read())[0]
        print(line)
        lines.append(line)
    open(out, "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
