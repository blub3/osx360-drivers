#!/usr/bin/env python3
"""Build an mkext from another one with kexts added (C-05, H3: the level-2 archive l2a = XRSN.MKE + XenosGPU + XenosAccel).

Usage: mkext_add.py SOURCE.mkext OUTPUT.mkext KEXT_DIR [KEXT_DIR ...]

Each KEXT_DIR is a .kext folder whose Contents/Info.plist (with the keys the boot entry needs, as is) and
Contents/MacOS/<CFBundleExecutable> are added. Every kext already in SOURCE keeps its compressed bytes exactly;
only the table of offsets grows. The result is decoded again and checked: the old kexts byte-identical in plist and
binary (decoded and compressed), the new ones equal to their files, the header's size and checksum right.
Uses the reader and the compressor of tools/host/repack_platform.py. Prints one line per kext.
"""
import plistlib
import struct
import sys
import zlib
from pathlib import Path

src = (Path(__file__).resolve().parent.parent / "host" / "repack_platform.py").read_text().replace("\nmain()\n", "\n")
ns = {"__name__": "repack_platform"}
exec(compile(src, "repack_platform.py", "exec"), ns)
read_archive, encode, decode = ns["read_archive"], ns["encode"], ns["decode"]


def raw_rows(data):
    """For each kext: its two (start, compressed, full, modified) rows and the raw bytes they point at."""
    count = struct.unpack_from(">I", data, 20)[0]
    rows = []
    for index in range(count):
        pair = []
        for row in (32 + index * 32, 32 + index * 32 + 16):
            start, compressed, full, modified = struct.unpack_from(">4I", data, row)
            pair.append((start, compressed, full, modified, bytes(data[start:start + (compressed or full)]) if start else b""))
        rows.append(pair)
    return rows


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    source, output, kexts = Path(sys.argv[1]), Path(sys.argv[2]), [Path(p) for p in sys.argv[3:]]
    original = source.read_bytes()
    old = read_archive(original)
    rows = raw_rows(original)
    added = []
    for kext in kexts:
        plist = (kext / "Contents/Info.plist").read_bytes()
        info = plistlib.loads(plist)
        ident = info["CFBundleIdentifier"]
        assert ident not in old and ident not in [a[0] for a in added], f"{ident} is already in the archive"
        binary = (kext / "Contents/MacOS" / info["CFBundleExecutable"]).read_bytes()
        added.append((ident, plist, binary))
    count = len(rows) + len(added)
    archive = bytearray(original[:32])
    struct.pack_into(">I", archive, 20, count)
    archive.extend(b"\0" * (count * 32))

    def put(row, blob, full, modified, compressed):
        while len(archive) % 32:
            archive.append(0)
        struct.pack_into(">4I", archive, row, len(archive), len(blob) if compressed else 0, full, modified)
        archive.extend(blob)

    for index, pair in enumerate(rows):
        for half, (start, compressed, full, modified, blob) in enumerate(pair):
            row = 32 + index * 32 + half * 16
            if start:
                put(row, blob, full, modified, compressed)
    for index, (ident, plist, binary) in enumerate(added, len(rows)):
        for half, payload in enumerate((plist, binary)):
            blob = encode(payload)
            assert decode(blob, len(payload)) == payload
            put(32 + index * 32 + half * 16, blob, len(payload), 0, True)
    while len(archive) % 32:
        archive.append(0)
    struct.pack_into(">II", archive, 8, len(archive), zlib.adler32(bytes(archive[16:])))

    result = bytes(archive)
    reopened = read_archive(result)
    assert list(reopened)[:len(old)] == list(old), "the old kexts' order changed"
    new_rows = raw_rows(result)
    for index, ident in enumerate(old):
        assert reopened[ident][1:] == old[ident][1:], f"{ident} decodes differently"
        for half in (0, 1):
            assert new_rows[index][half][1:] == rows[index][half][1:], f"{ident}'s stored bytes changed"
        print(f"kept   {ident}: plist and binary byte-identical (stored and decoded)")
    for ident, plist, binary in added:
        assert reopened[ident][1] == plist and reopened[ident][2] == binary, f"{ident} does not match its files"
        print(f"added  {ident}: plist {len(plist)} bytes, binary {len(binary)} bytes")
    output.write_bytes(result)
    print(f"{output}: {len(result)} bytes, {count} kexts ({len(old)} kept, {len(added)} added); size and checksum checked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
