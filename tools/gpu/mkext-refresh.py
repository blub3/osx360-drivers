#!/usr/bin/env python3
"""Make a test mkext for XenonPE's refresh candidates: only XenonPlatform changed.

Usage: mkext-refresh.py SOURCE.mkext XenonPlatform.kext OUTPUT.mkext SOURCE.ELF OUTPUT.ELF KEY [KEY ...]

- XenonPlatform's binary comes from the kext; its Info.plist is SOURCE.mkext's own (the booting profile's keys kept),
  with each KEY added as <true/> to the XenonPE personality, before its IOClass. Nothing else in the plist changes.
- Every other entry of the archive is checked byte-identical to SOURCE.mkext after a fresh decode.
- OUTPUT.ELF is SOURCE.ELF with the mkext's name changed (XGDV.MKE -> the output's name, 4 letters + .MKE): exactly
  one occurrence, at most 3 bytes different.
LZSS and archive code from tools/host/repack_platform.py (the platform thread's), loaded without running its main().
"""
import plistlib
import sys
from pathlib import Path

KEYS = {'XenonFBRefreshInterrupts', 'XenonFBRefreshBand32', 'XenonFBRefreshBand16', 'XenonFBRefreshBand8',
        'XenonFBRefreshFastLoop', 'XenonFBRefreshTiming'}
ANCHOR = b'<key>IOClass</key>\n\t\t\t<string>XenonPE</string>'

here = Path(__file__).resolve().parent
source_text = (here.parent / 'host/repack_platform.py').read_text()
assert source_text.rstrip().endswith('\nmain()')
lib = {'__name__': 'repack_platform'}
exec(compile(source_text.rstrip()[:-len('main()')], 'repack_platform.py', 'exec'), lib)
read_archive, append_payload, IDENTIFIER = lib['read_archive'], lib['append_payload'], lib['IDENTIFIER']
import struct, zlib  # noqa: E401 (after the library, as it uses them too)


def main():
    if len(sys.argv) < 7:
        sys.exit(__doc__)
    source, kext, output, elf_in, elf_out = (Path(a) for a in sys.argv[1:6])
    keys = sys.argv[6:]
    assert keys and all(k in KEYS for k in keys), 'unknown key'
    name_in, name_out = source.name.encode(), output.name.encode()
    assert len(name_in) == len(name_out) == 8 and name_out.endswith(b'.MKE') and name_out == name_out.upper()

    original = source.read_bytes()
    entries = read_archive(original)
    row, old_plist, old_binary = entries[IDENTIFIER]
    assert old_plist.count(ANCHOR) == 1 and b'XenonFBRefresh' not in old_plist
    new_plist = old_plist.replace(ANCHOR, b''.join(b'<key>' + k.encode() + b'</key>\n\t\t\t<true/>\n\t\t\t'
                                                   for k in keys) + ANCHOR)
    before = plistlib.loads(old_plist)
    after = plistlib.loads(new_plist)
    for k in keys:
        assert after['IOKitPersonalities']['XenonPE'].pop(k) is True
    assert after == before, 'the plist changed beyond the keys'
    new_binary = (kext / 'Contents/MacOS/XenonPlatform').read_bytes()
    built = plistlib.loads((kext / 'Contents/Info.plist').read_bytes())
    assert built['CFBundleVersion'] == before['CFBundleVersion'], 'the built kext has another version'

    updated = bytearray(original)
    append_payload(updated, row, new_plist)
    append_payload(updated, row + 16, new_binary)
    while len(updated) % 32:
        updated.append(0)
    struct.pack_into('>II', updated, 8, len(updated), zlib.adler32(bytes(updated[16:])))
    reopened = read_archive(bytes(updated))
    assert reopened.keys() == entries.keys()
    for key, (_, plist, binary) in reopened.items():
        expected = (new_plist, new_binary) if key == IDENTIFIER else entries[key][1:]
        assert (plist, binary) == expected
        print(key.rsplit('.', 1)[1], 'replaced (keys: ' + ', '.join(keys) + ')' if key == IDENTIFIER else 'byte-identical')

    elf = elf_in.read_bytes()
    assert elf.count(name_in) == 1 and elf.count(name_out) == 0
    new_elf = elf.replace(name_in, name_out)
    changed = sum(1 for a, b in zip(elf, new_elf) if a != b)
    assert len(new_elf) == len(elf) and 0 < changed <= 3
    print(f'{elf_out.name}: {changed} bytes differ from {elf_in.name} ({name_in.decode()} -> {name_out.decode()})')
    with output.open('xb') as handle:
        handle.write(updated)
    with elf_out.open('xb') as handle:
        handle.write(new_elf)


main()
