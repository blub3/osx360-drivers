#!/usr/bin/env python3
"""mkext-compact.py IN.mkext OUT.mkext  (2026-12-29, gpusys; the lead's question (2) of 09:04)

Writes IN again without the payloads no row refers to. tools/host/repack_kext.py replaces a kext by appending its new
plist and executable at the end and pointing the kext's row at them; the old payloads stay in the file, unreferenced.
This writes the archive in tools/make-mkext.py's layout: the 32-byte header (IN's, with the new length and adler32), the
rows in IN's order, then for each row its plist and its executable, each at a 32-byte boundary (the length rounded up
to 32, the gap zero). Every payload's stored bytes are copied from IN as they are (compressed or not, never encoded
again), and every row keeps its sizes and its fourth word; only the offsets change. Checks before writing: the result
read back by repack_platform.py's reader (read only, as repack_kext.py uses it) has the same kexts in the same rows with
every plist and executable equal to IN's; its stored payload bytes equal IN's; the header equal but for length and
adler32; nothing after the last payload. OUT is never overwritten.
"""
import struct
import sys
import zlib
from pathlib import Path

repo = Path(__file__).resolve().parent.parent.parent
src = (repo / "tools/host/repack_platform.py").read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
read_archive = ns["read_archive"]

inp, outp = Path(sys.argv[1]), Path(sys.argv[2])
data = inp.read_bytes()
magic, sig, length, checksum, version, count = struct.unpack_from(">IIIIII", data, 0)
assert (magic, sig, version) == (0x4D4B5854, 0x4D4F5358, 0x01008000) and length == len(data)
assert checksum == zlib.adler32(data[16:])
old = read_archive(data)
assert len(old) == count

def stored(start, comp, full):
    return data[start:start + (comp or full)]

rows = []
for i in range(count):
    r = 32 + i * 32
    rows.append([list(struct.unpack_from(">4I", data, r)), list(struct.unpack_from(">4I", data, r + 16))])
pos = 32 + count * 32
assert pos % 32 == 0
out = bytearray(data[:32]) + bytearray(count * 32)
for i, row in enumerate(rows):
    for j, (start, comp, full, word) in enumerate(row):
        raw = stored(start, comp, full)
        assert len(out) == pos
        out += raw
        out += bytes((-len(raw)) % 32)
        struct.pack_into(">4I", out, 32 + i * 32 + j * 16, pos, comp, full, word)
        pos = len(out)
struct.pack_into(">II", out, 8, len(out), zlib.adler32(bytes(out[16:])))
new = read_archive(bytes(out))
assert list(new.keys()) == list(old.keys()), "the kexts or their rows differ"
for k in old:
    assert new[k][0] == old[k][0] and new[k][1:] == old[k][1:], k
for i, row in enumerate(rows):
    for j, (start, comp, full, word) in enumerate(row):
        s2, c2, f2, w2 = struct.unpack_from(">4I", out, 32 + i * 32 + j * 16)
        assert (c2, f2, w2) == (comp, full, word) and out[s2:s2 + (c2 or f2)] == stored(start, comp, full)
assert out[:8] == data[:8] and out[16:32] == data[16:32]
referenced = sum(len(stored(*r[:3])) for row in rows for r in row)
print("kexts: %d, every plist and executable equal to IN's; stored payloads copied as they are" % count)
print("IN %d bytes, OUT %d bytes; referenced payload bytes %d; removed %d bytes" % (len(data), len(out), referenced, len(data) - len(out)))
with outp.open("xb") as handle:
    handle.write(out)
