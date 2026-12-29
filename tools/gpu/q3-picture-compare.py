#!/usr/bin/env python3
# q3-picture-compare.py (gpu, 2026-12-29, decision 121): compare the captured pictures of two demo records.
#   python3 -I q3-picture-compare.py DIR_A DIR_B [--box X,Y,W,H] [--frames 20,50,80]
# Each record holds xenos-capture.<pid>.<frame>.raw: a 16-byte header ('XCAP', width, height, row bytes; big-endian words)
# and the rows top first, 4 bytes a pixel. For each frame it prints one line: equal byte for byte, or the count of
# differing pixels inside the box and outside it, the largest difference of one channel, and the first places outside.
# The last line is "all equal", "equal outside the box" or "differs outside the box". Reads only; exit 0 when the pictures
# exist and have the same header, 1 or 2 otherwise.
import glob
import os
import struct
import sys


def picture(folder, frame):
    found = sorted(glob.glob(os.path.join(folder, 'xenos-capture.*.%d.raw' % frame)))
    if len(found) != 1:
        sys.exit('%s: %d pictures of frame %d (one expected)' % (folder, len(found), frame))
    data = open(found[0], 'rb').read()
    magic, width, height, row = struct.unpack('>4sIII', data[:16])
    if magic != b'XCAP' or row < width * 4 or len(data) != 16 + row * height:
        sys.exit('%s: not a capture (%r %d x %d, row %d, %d bytes)' % (found[0], magic, width, height, row, len(data)))
    return (width, height, row), data[16:]


def main(argv):
    box = None
    frames = [20, 50, 80]
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == '--box':
            box = tuple(int(v) for v in argv[i + 1].split(','))
            if len(box) != 4:
                sys.exit('--box X,Y,W,H')
            i += 2
        elif argv[i] == '--frames':
            frames = [int(v) for v in argv[i + 1].split(',')]
            i += 2
        else:
            args.append(argv[i])
            i += 1
    if len(args) != 2:
        sys.exit('usage: q3-picture-compare.py DIR_A DIR_B [--box X,Y,W,H] [--frames 20,50,80]')
    verdict = 'all equal'
    for frame in frames:
        ha, a = picture(args[0], frame)
        hb, b = picture(args[1], frame)
        if ha != hb:
            print('frame %d: the headers differ (%s, %s)' % (frame, ha, hb))
            return 2
        if a == b:
            print('frame %d: equal byte for byte (%d x %d)' % (frame, ha[0], ha[1]))
            continue
        width, height, row = ha
        inside = 0
        outside = []
        largest = 0
        largestOut = 0
        for y in range(height):
            ra = a[y * row:y * row + width * 4]
            rb = b[y * row:y * row + width * 4]
            if ra == rb:
                continue
            for x in range(width):
                pa = ra[x * 4:x * 4 + 4]
                pb = rb[x * 4:x * 4 + 4]
                if pa == pb:
                    continue
                largest = max(largest, max(abs(pa[k] - pb[k]) for k in range(4)))
                if box and box[0] <= x < box[0] + box[2] and box[1] <= y < box[1] + box[3]:
                    inside += 1
                else:
                    outside.append((x, y))
                    largestOut = max(largestOut, max(abs(pa[k] - pb[k]) for k in range(4)))
        line = 'frame %d: differs: %d pixels' % (frame, inside + len(outside))
        if box:
            line += ', %d inside the box %d,%d %dx%d, %d outside' % (inside, box[0], box[1], box[2], box[3], len(outside))
        line += ', the largest channel difference %d' % largest
        if outside:
            line += ', outside %d' % largestOut
            xs = [q[0] for q in outside]
            ys = [q[1] for q in outside]
            line += ', outside within x %d to %d, y %d to %d' % (min(xs), max(xs), min(ys), max(ys))
            line += '; outside at ' + ' '.join('%d,%d' % p for p in outside[:12]) + (' ...' if len(outside) > 12 else '')
        print(line)
        if outside:
            verdict = 'differs outside the box' if box else 'differs'
        elif verdict == 'all equal':
            verdict = 'equal outside the box'
    print(verdict)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
