#!/usr/bin/env python3
"""Remove kexts from an mkext (format 1) and prove every other entry is unchanged.

Usage: mkext_remove.py SOURCE.mkext OUTPUT.mkext BUNDLE_ID [BUNDLE_ID ...]

The kept entries keep their stored bytes (compressed or not) and their table fields; only their offsets change.
The reader is tools/host/repack_platform.py's, as repack_kext.py uses it.
"""
import struct
import sys
import zlib
from pathlib import Path

helper = Path(__file__).resolve().parents[2] / "tools/host/repack_platform.py"
src = helper.read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
read_archive = ns["read_archive"]

source, output, drop = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]
assert drop, "name at least one bundle identifier"
original = source.read_bytes()
entries = read_archive(original)
for ident in drop:
    assert ident in entries, ident + " is not in " + str(source)
keep = [k for k, v in sorted(entries.items(), key=lambda kv: kv[1][0]) if k not in drop]

out = bytearray(original[:32])
out.extend(bytes(32 * len(keep)))
for index, ident in enumerate(keep):
    row = entries[ident][0]
    for part in (0, 16):
        start, compressed, full, stamp = struct.unpack_from(">4I", original, row + part)
        blob = original[start:start + (compressed or full)]
        while len(out) % 32:
            out.append(0)
        struct.pack_into(">4I", out, 32 + index * 32 + part, len(out), compressed, full, stamp)
        out.extend(blob)
while len(out) % 32:
    out.append(0)
struct.pack_into(">I", out, 20, len(keep))
struct.pack_into(">II", out, 8, len(out), zlib.adler32(bytes(out[16:])))

reopened = read_archive(bytes(out))
assert list(reopened.keys()) == keep
for ident in entries:
    if ident in drop:
        print(ident.rsplit(".", 1)[1], "removed")
    else:
        assert reopened[ident][1:] == entries[ident][1:]
        print(ident.rsplit(".", 1)[1], "byte-identical")
with output.open("xb") as handle:
    handle.write(out)
