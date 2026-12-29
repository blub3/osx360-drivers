#!/usr/bin/env python3
"""mkext-header-check.py ARCHIVE...  (2026-12-29, gpusys; the lead's question of 09:14 after firmware's reading)

For each archive, the two checks Tiger's kernel makes before it reads an mkext, in numbers, and the file's own:
- xnu-792.24.17 libsa/catalogue.cpp, extractExtensionsFromArchive: line 958 magic 'MKXT' and signature 'MOSX'; line 966
  the header's length equal to the memory-map entry's length (our firmware writes the header's own length there and
  reads exactly that many bytes, firmware's reading of 12-29); lines 974 to 979 the adler32 from &mkext_data->version
  (byte 16: libsa/libsa/mkext.h lines 31 to 36, the fifth 32-bit field) to mkext_data + length, against the header's.
- The adler32 as libsa/mkext.c lines 42 to 64 compute it (s1 = 1, s2 = 0, NMAX 5000, BASE 65521), done here loop for
  loop, and zlib's as a second count.
- The file: the header's length equal to the file's size (nothing outside it is read), and every row's two payloads
  inside [32 + 32 * numkexts, length).
Prints one block per archive and "header check: PASS" or "FAIL" for each.
"""
import struct
import sys
import zlib
from pathlib import Path

def kernel_adler32(buf):          # libsa/mkext.c 42-64, as written
    BASE, NMAX = 65521, 5000
    s1, s2, pos, n = 1, 0, 0, len(buf)
    while n > 0:
        k = n if n < NMAX else NMAX
        n -= k
        for b in buf[pos:pos + k]:
            s1 += b
            s2 += s1
        pos += k
        assert s2 < 2 ** 32       # the 32-bit unsigned long of the PowerPC kernel does not overflow
        s1 %= BASE
        s2 %= BASE
    return (s2 << 16) | s1

bad = 0
for p in sys.argv[1:]:
    data = Path(p).read_bytes()
    magic, sig, length, adler, version, count = struct.unpack_from(">4s4sIIII", data, 0)
    ok_magic = magic == b"MKXT" and sig == b"MOSX"
    region = data[16:length]
    k = kernel_adler32(region)
    z = zlib.adler32(region)
    first = 32 + 32 * count
    ends = []
    inside = True
    for i in range(count):
        for j in range(2):
            start, comp, full, _ = struct.unpack_from(">4I", data, 32 + 32 * i + 16 * j)
            end = start + (comp or full)
            ends.append(end)
            inside &= first <= start and end <= length
    ok = ok_magic and length == len(data) and k == adler == z and inside
    print("%s: file %d bytes; header length %d (%s); numkexts %d, version 0x%08x" % (Path(p).name, len(data), length,
          "equal to the file" if length == len(data) else "NOT the file's", count, version))
    print("  header adler32 0x%08x; the kernel's loop over [16, %d) 0x%08x; zlib 0x%08x" % (adler, length, k, z))
    print("  payloads: %d, all inside [%d, %d): %s; the last ends at %d" % (len(ends), first, length, "yes" if inside else "NO", max(ends)))
    print("  header check: %s" % ("PASS" if ok else "FAIL"))
    bad |= not ok
sys.exit(1 if bad else 0)
