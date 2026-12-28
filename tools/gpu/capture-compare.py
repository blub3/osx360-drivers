#!/usr/bin/env python3
"""capture-compare.py (r46, 2026-12-15): two App GLD captures of the same frame ("capture N": the drawable's rows at frame N's
end, /var/tmp/xenos-capture.<pid>.<frame>.raw), compared pixel by pixel.

  capture-compare.py A.raw B.raw [DIFF.png]   counts the pixels by the largest difference of their R, G, B channels (0, 1 to 2,
                                               3 to 8, 9 to 32, above 32) and writes a picture of where they differ: black the
                                               same, grey 1 to 8, white above 8
  capture-compare.py --self-test

A capture: "XCAP", width, height, row bytes (big-endian words), then height rows of width ARGB words. Alpha is not compared
(the window shows none of it). Run with python3 -I.
"""
import struct
import sys
import zlib

BUCKETS = ((0, 0), (1, 2), (3, 8), (9, 32), (33, 255))


def read(path):
    with open(path, 'rb') as f:
        data = f.read()
    if len(data) < 16 or data[:4] != b'XCAP':
        raise ValueError('%s: not a capture' % path)
    width, height, row = struct.unpack('>III', data[4:16])
    if len(data) != 16 + width * height * 4:
        raise ValueError('%s: %d bytes, %d wanted' % (path, len(data), 16 + width * height * 4))
    return width, height, data[16:]


def compare(a, b):
    """counts per bucket, and per pixel the largest channel difference (a bytearray of width * height)"""
    wa, ha, pa = a
    wb, hb, pb = b
    if (wa, ha) != (wb, hb):
        raise ValueError('sizes differ: %dx%d and %dx%d' % (wa, ha, wb, hb))
    counts = [0] * len(BUCKETS)
    most = bytearray(wa * ha)
    for i in range(wa * ha):
        o = 4 * i
        d = max(abs(pa[o + 1] - pb[o + 1]), abs(pa[o + 2] - pb[o + 2]), abs(pa[o + 3] - pb[o + 3]))
        most[i] = d
        for k, (lo, hi) in enumerate(BUCKETS):
            if lo <= d <= hi:
                counts[k] += 1
                break
    return counts, most


def png(path, width, height, grey):
    rows = b''.join(b'\x00' + bytes(grey[y * width:(y + 1) * width]) for y in range(height))
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 0, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def report(a, b, diff=None):
    counts, most = compare(a, b)
    total = a[0] * a[1]
    parts = ', '.join('%s %d (%.2f %%)' % ('%d' % lo if lo == hi else '%d to %d' % (lo, hi), n, 100.0 * n / total)
                      for (lo, hi), n in zip(BUCKETS, counts))
    print('pixels %d (%dx%d): by the largest channel difference: %s' % (total, a[0], a[1], parts))
    if diff:
        png(diff, a[0], a[1], bytes(0 if d == 0 else (128 if d <= 8 else 255) for d in most))
        print('difference picture: %s' % diff)
    return counts


def self_test():
    import os
    import tempfile
    failures = 0
    w, h = 5, 3
    base = bytearray()
    for i in range(w * h):
        base += bytes((255, i * 10 % 256, i * 7 % 256, i * 3 % 256))
    other = bytearray(base)
    other[4 * 1 + 1] += 2      # pixel 1: 2
    other[4 * 2 + 3] += 5      # pixel 2: 5
    other[4 * 3 + 2] += 20     # pixel 3: 20
    other[4 * 4 + 1] += 100    # pixel 4: 100
    other[4 * 5 + 0] = 0       # pixel 5: alpha only, the same
    head = struct.pack('>4sIII', b'XCAP', w, h, w * 4)
    d = tempfile.mkdtemp()
    pa, pb = os.path.join(d, 'a.raw'), os.path.join(d, 'b.raw')
    open(pa, 'wb').write(head + bytes(base))
    open(pb, 'wb').write(head + bytes(other))
    counts = report(read(pa), read(pb), os.path.join(d, 'd.png'))
    if counts != [11, 1, 1, 1, 1]:
        print('FAIL: counts %s' % counts)
        failures += 1
    if open(os.path.join(d, 'd.png'), 'rb').read(8) != b'\x89PNG\r\n\x1a\n':
        print('FAIL: not a PNG')
        failures += 1
    open(pb, 'wb').write(head + bytes(other[:-4]))
    try:
        read(pb)
        print('FAIL: a short capture read')
        failures += 1
    except ValueError:
        pass
    print('capture-compare self-test: %s' % ('PASS' if failures == 0 else 'FAIL'))
    return failures == 0


if __name__ == '__main__':
    if sys.argv[1:] == ['--self-test']:
        sys.exit(0 if self_test() else 1)
    if len(sys.argv) not in (3, 4):
        print(__doc__)
        sys.exit(2)
    report(read(sys.argv[1]), read(sys.argv[2]), sys.argv[3] if len(sys.argv) == 4 else None)
