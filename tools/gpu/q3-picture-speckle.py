#!/usr/bin/env python3
# q3-picture-speckle.py (gpu, 2026-12-29, decision 124 (1)): judge two demo records whose pictures may differ by a speckle,
# not by a surface. Written for r_primitives 1 against 2: the game sends the same triangles as strips or as one list, and
# a pass drawn with depth test EQUAL over an earlier one (the dynamic light's) then passes or fails at single pixels.
# On 12-27's record (demo-1227-2000 against demo-1227-2003, rows 52 to 479) that came to 2, 3,978 and 1,666 pixels
# (0.00, 1.45 and 0.61 %) in pictures 20, 50 and 80, never all 16 of a 4 x 4 block, and brighter on each side in 41 to
# 59 % of the differing pixels. A surface that is missing or drawn differently fills blocks.
#   python3 -I q3-picture-speckle.py DIR_A DIR_B [--top ROWS] [--frames 20,50,80]
# The pictures: xenos-capture.<pid>.<frame>.raw, a 16-byte header ('XCAP', width, height, row bytes; big-endian words),
# then the rows top first, ARGB words; alpha is not compared. --top skips that many rows at the top (default 0).
# The bound, per picture: (a) at most 2.00 % of the compared pixels differ; (b) no 4 x 4 block (on the grid from the
# first compared row) has all 16 pixels differing; (c) when at least 100 pixels differ, each side is the brighter (the
# sum of R, G, B) in at least 35 % of them. One line per picture; the last line is "all within the bound" or
# "outside the bound". Reads only. Exit 0 when the pictures exist and match in size, 1 or 2 otherwise.
import glob
import os
import struct
import sys

LIMIT_SHARE = 2.0
SIDE_MIN = 35.0


def picture(folder, frame):
    found = sorted(glob.glob(os.path.join(folder, 'xenos-capture.*.%d.raw' % frame)))
    if len(found) != 1:
        sys.exit('%s: %d pictures of frame %d (one expected)' % (folder, len(found), frame))
    data = open(found[0], 'rb').read()
    magic, width, height, row = struct.unpack('>4sIII', data[:16])
    if magic != b'XCAP' or row < width * 4 or len(data) != 16 + row * height:
        sys.exit('%s: not a capture (%r %d x %d, row %d, %d bytes)' % (found[0], magic, width, height, row, len(data)))
    return (width, height, row), data[16:]


def judge(a, b, width, height, row, top):
    rows = height - top
    differs = []
    count = brighterA = brighterB = 0
    for y in range(top, height):
        line = bytearray(width)
        base = y * row
        for x in range(width):
            i = base + x * 4
            if a[i + 1:i + 4] != b[i + 1:i + 4]:
                line[x] = 1
                count += 1
                sa = a[i + 1] + a[i + 2] + a[i + 3]
                sb = b[i + 1] + b[i + 2] + b[i + 3]
                if sa > sb:
                    brighterA += 1
                elif sb > sa:
                    brighterB += 1
        differs.append(line)
    full = most = 0
    for by in range(rows // 4):
        r0, r1, r2, r3 = differs[by * 4:by * 4 + 4]
        for bx in range(width // 4):
            x = bx * 4
            n = sum(r0[x:x + 4]) + sum(r1[x:x + 4]) + sum(r2[x:x + 4]) + sum(r3[x:x + 4])
            if n > most:
                most = n
            if n == 16:
                full += 1
    share = 100.0 * count / (width * rows)
    sideA = 100.0 * brighterA / count if count else 0.0
    sideB = 100.0 * brighterB / count if count else 0.0
    ok = share <= LIMIT_SHARE and full == 0 and (count < 100 or (sideA >= SIDE_MIN and sideB >= SIDE_MIN))
    return ok, count, share, full, most, sideA, sideB


def main(argv):
    top = 0
    frames = [20, 50, 80]
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == '--top' and i + 1 < len(argv):
            top = int(argv[i + 1])
            i += 2
        elif argv[i] == '--frames' and i + 1 < len(argv):
            frames = [int(f) for f in argv[i + 1].split(',')]
            i += 2
        else:
            args.append(argv[i])
            i += 1
    if len(args) != 2:
        sys.exit('usage: q3-picture-speckle.py DIR_A DIR_B [--top ROWS] [--frames 20,50,80]')
    within = True
    for frame in frames:
        (sa, a), (sb, b) = picture(args[0], frame), picture(args[1], frame)
        if sa != sb:
            sys.exit('frame %d: the headers differ (%r against %r)' % (frame, sa, sb))
        width, height, row = sa
        if not 0 <= top < height:
            sys.exit('--top %d outside the picture (%d rows)' % (top, height))
        ok, count, share, full, most, sideA, sideB = judge(a, b, width, height, row, top)
        within = within and ok
        print('frame %d: %s: %d pixels differ (%.2f %% of rows %d to %d), 4 x 4 blocks all differing %d, the most in a block %d '
              'of 16, brighter in A %.1f %%, in B %.1f %%' % (frame, 'within the bound' if ok else 'OUTSIDE THE BOUND', count,
                                                            share, top, height - 1, full, most, sideA, sideB))
    print('all within the bound' if within else 'outside the bound')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
