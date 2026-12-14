#!/usr/bin/env python3
"""mip-floor.py (2026-12-14, decisions 41 condition 4 and 42): reads mip-floor's frames and its geometry line, and
compares the level each floor pixel shows (by its colour) with GL's rule. GL 2.1, section 3.8.8: lambda = log2(rho),
rho by equation 3.21; for LINEAR_MIPMAP_NEAREST (c = 0, section 3.8.9) level 0 up to lambda 0.5, then
ceil(lambda + 0.5) - 1, at most the top level (equation 3.27). The same section lets an implementation replace rho by f
with max(m_u, m_v) <= f <= m_u + m_v, m_u = max(|du/dx|, |du/dy|) and m_v alike: the levels of that interval are the
ones the specification allows. lambda is computed exactly from the geometry (the ray through the pixel's centre meets the
floor; the derivatives of s and t by central differences of 1e-3 pixel).

  mip-floor.py OUTPUT.txt FRAMEDIR [FRAME ...]     (default frames: all twelve; frame n has pose "ABC"[(n - 1) % 3])
  mip-floor.py --selftest GEOMETRY.txt              (synthetic frames)

For each frame, decision 42's numbers: (a) the largest difference in lambda between the level shown and GL's exact
lambda (0 where they agree); (b) the share of floor pixels not at GL's level; (c) the share of floor pixels outside the
band (GL's lambda 0.05 or more from a switch) not at GL's level. Also: the share within the band, and the pixels whose
level is outside what the specification allows, with the largest distance in lambda outside that interval, and those
outside it by more than 0.05 (decision 43's gate: at most 0.1 % of the floor pixels). Pixels at
the floor's edges (any neighbour off the floor) and colours not in the table are left out and counted."""
import math
import re
import sys

COLOURS = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0), (255, 0, 255), (0, 255, 255), (255, 255, 255),
           (255, 128, 0), (128, 0, 255)]
BAND = 0.05


def geometry(text):
    m = re.search(r"^geometry (.*)$", text, re.M)
    if not m:
        sys.exit("mip-floor.py: no geometry line")
    words = m.group(1).split()
    return {words[i]: float(words[i + 1]) for i in range(0, len(words), 2)}


def poses(g):
    return [p for p in "ABC" if "roll" + p in g]


def pose_of(g, f):
    ps = poses(g)
    return ps[(f - 1) % len(ps)]


def rot(g, pose):
    """M = Rz(roll) as glRotatef(roll, 0, 0, 1), rows; the pose's texture turn rides along as m[3]."""
    roll = math.radians(g["roll" + pose])
    cr, sr = math.cos(roll), math.sin(roll)
    return [[cr, -sr, 0], [sr, cr, 0], [0, 0, 1], math.radians(g["turn" + pose])]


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
    if not (abs(p[0]) <= -g["spread"] * p[2] and g["zfar"] <= p[2] <= g["znear"]) or -w[2] > g["far"]:
        return None
    a = m[3]
    return (p[0] * math.cos(a) - p[2] * math.sin(a)) * g["scale"], (p[0] * math.sin(a) + p[2] * math.cos(a)) * g["scale"]


def log2(v):
    return math.log2(v) if v > 0 else -1e30


def lam(g, m, x, y):
    """(GL's lambda, the specification's lowest, its highest) at window position (x, y), or None off the floor."""
    e = 1e-3
    a, b, c, d = st(g, m, x + e, y), st(g, m, x - e, y), st(g, m, x, y + e), st(g, m, x, y - e)
    if None in (a, b, c, d):
        return None
    tex = g["tex"]
    ux, vx = (a[0] - b[0]) / (2 * e) * tex, (a[1] - b[1]) / (2 * e) * tex
    uy, vy = (c[0] - d[0]) / (2 * e) * tex, (c[1] - d[1]) / (2 * e) * tex
    mu, mv = max(abs(ux), abs(uy)), max(abs(vx), abs(vy))
    return log2(max(math.hypot(ux, vx), math.hypot(uy, vy))), log2(max(mu, mv)), log2(mu + mv)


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
    """(GL, lowest, highest) lambda at every pixel centre (None off the floor), rows from the bottom."""
    m, side = rot(g, pose), int(g["side"])
    return [[lam(g, m, x + 0.5, y + 0.5) for x in range(side)] for y in range(side)]


def synthetic(g, grids, frame, kind, shift=0.0):
    """A frame as a chip would draw it: kind 0 GL's lambda plus shift, 1 the specification's lowest, 2 its highest."""
    side, top = int(g["side"]), int(g["levels"]) - 1
    out = bytearray(side * side * 4)
    L = grids[pose_of(g, frame)]
    for y in range(side):
        for x in range(side):
            v = L[y][x]
            rgb = (32, 32, 32) if v is None else COLOURS[gl_level(v[kind] + shift, top)]
            out[4 * (y * side + x):4 * (y * side + x) + 4] = bytes((255,) + rgb)
    return bytes(out)


def analyse(g, grids, f, raw):
    side, top = int(g["side"]), int(g["levels"]) - 1
    pose = pose_of(g, f)
    L = grids[pose]
    if len(raw) != side * side * 4:
        sys.exit("mip-floor.py: frame %d has %d bytes" % (f, len(raw)))
    floor = edge = unknown = wrong = band = outside = wrong_outside = spec_wrong = spec_far = 0
    worst = spec_worst = 0.0
    worst_at = None
    per = [0] * (top + 1)
    switches = [0.5 + k for k in range(top)]
    for y in range(side):
        for x in range(side):
            v = L[y][x]
            if v is None:
                continue
            if x in (0, side - 1) or y in (0, side - 1) or None in (L[y][x - 1], L[y][x + 1], L[y - 1][x], L[y + 1][x]):
                edge += 1
                continue
            o = 4 * (y * side + x)                         # GL_BGRA 8888_REV in memory, big-endian word ARGB: bytes A R G B
            word = int.from_bytes(raw[o:o + 4], "big")
            rgb = (word >> 16 & 255, word >> 8 & 255, word & 255)
            if rgb not in COLOURS:
                unknown += 1
                continue
            lmb, lo_spec, hi_spec = v
            floor += 1
            shown = COLOURS.index(rgb)
            per[shown] += 1
            in_band = any(abs(lmb - s) < BAND for s in switches)
            band += in_band
            outside += not in_band
            lo, hi = interval(shown, top)
            diff = 0.0 if lo < lmb <= hi else min(abs(lmb - lo), abs(lmb - hi))
            if gl_level(lmb, top) != shown:
                wrong += 1
                wrong_outside += not in_band
            if diff > worst:
                worst, worst_at = diff, (x, y, lmb, shown)
            gap = max(0.0, lo - hi_spec, lo_spec - hi)     # between [lo_spec, hi_spec] and the shown level's lambdas
            if gap > 0:
                spec_wrong += 1
                spec_far += gap > 0.05                     # decision 43: 0.05 of tolerance at the interval's ends
                spec_worst = max(spec_worst, gap)
    line = ("frame %d pose %s: floor pixels %d (edge %d, colour not a level %d); levels %s; (a) largest difference in "
            "lambda %.4f%s; (b) not GL's level %d (%.3f %%); (c) outside the band not GL's level %d of %d (%.3f %%); "
            "within %.2f of a switch %d (%.2f %%); outside the specification's levels %d (%.3f %%), by at most %.4f; "
            "by more than 0.05 %d (%.3f %%)" % (
                f, pose, floor, edge, unknown, " ".join("%d:%d" % (k, n) for k, n in enumerate(per) if n), worst,
                " at x %d y %d (GL lambda %.4f, level shown %d)" % worst_at if worst_at else "", wrong,
                100.0 * wrong / max(floor, 1), wrong_outside, outside, 100.0 * wrong_outside / max(outside, 1), BAND, band,
                100.0 * band / max(floor, 1), spec_wrong, 100.0 * spec_wrong / max(floor, 1), spec_worst, spec_far,
                100.0 * spec_far / max(floor, 1)))
    return line, {"worst": worst, "wrong": wrong, "spec_wrong": spec_wrong, "spec_far": spec_far, "floor": floor, "unknown": unknown}


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--selftest":
        g = geometry(open(sys.argv[2]).read())
        grids = {p: grid(g, p) for p in poses(g)}
        ok = True
        for name, kind, shift in (("GL exact", 0, 0.0), ("GL +0.10", 0, 0.1), ("GL -0.07", 0, -0.07),
                                  ("spec lowest", 1, 0.0), ("spec highest", 2, 0.0), ("spec highest +0.2", 2, 0.2)):
            for f in range(1, len(grids) + 1):
                line, r = analyse(g, grids, f, synthetic(g, grids, f, kind, shift))
                print("%s: %s" % (name, line))
                if kind == 0 and shift == 0:
                    ok &= r["wrong"] == 0 and r["spec_wrong"] == 0
                elif kind == 0:
                    ok &= abs(r["worst"] - abs(shift)) <= 0.02
                elif shift == 0:
                    ok &= r["spec_wrong"] == 0
                else:
                    ok &= r["spec_far"] > 0
        print("mip-floor.py: self-test %s" % ("PASS" if ok else "FAIL"))
        sys.exit(0 if ok else 1)
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out, folder = sys.argv[1], sys.argv[2]
    g = geometry(open(folder + "/out.txt").read())
    grids = {p: grid(g, p) for p in poses(g)}
    frames = [int(f) for f in sys.argv[3:]] or list(range(1, 4 * len(grids) + 1))
    lines = []
    for f in frames:
        line = analyse(g, grids, f, open("%s/frame-%d.raw" % (folder, f), "rb").read())[0]
        print(line)
        lines.append(line)
    open(out, "w").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
