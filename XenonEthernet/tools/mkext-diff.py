#!/usr/bin/env python3
"""Compare two mkext archives kext by kext, and the kernel imports of their executables.

  mkext-diff.py BASE.MKE TEST.MKE [OLD.MKE]

For every kext (by bundle identifier): MD5 of the plist and of the executable in both
archives, and whether they are identical. For each executable that differs: its undefined
external symbols (the kernel imports, read from the Mach-O symbol table, 32-bit big-endian),
the ones it adds or drops against BASE, and whether every added one is imported by some kext
of BASE (the boot rule: no import that no kext in the booting mkext already imports).
With OLD.MKE: also whether TEST's differing executables equal OLD's (the same build moved to
another base). Exit 0 when exactly one kext differs and every added import is in BASE's union.
"""
import hashlib
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = (HERE.parent.parent / "tools/host/repack_platform.py").read_text().replace("\nmain()\n", "\n")
NS = {"__name__": "repack_platform"}
exec(compile(SRC, "repack_platform.py", "exec"), NS)
read_archive = NS["read_archive"]


def md5(data):
    return hashlib.md5(data).hexdigest()


def imports(binary):
    """Undefined external symbols of a 32-bit big-endian Mach-O file."""
    if not binary:
        return set()
    magic, _, _, _, ncmds, _, _ = struct.unpack_from(">7I", binary, 0)
    if magic != 0xFEEDFACE:
        raise ValueError("not a 32-bit big-endian Mach-O file")
    offset = 28
    for _ in range(ncmds):
        cmd, size = struct.unpack_from(">II", binary, offset)
        if cmd == 2:  # LC_SYMTAB
            symoff, nsyms, stroff, _ = struct.unpack_from(">4I", binary, offset + 8)
            found = set()
            for i in range(nsyms):
                strx, ntype, _, _, _ = struct.unpack_from(">IBBhI", binary, symoff + 12 * i)
                if (ntype & 0x0E) == 0 and (ntype & 0x01) and not (ntype & 0xE0):
                    end = binary.index(b"\0", stroff + strx)
                    found.add(binary[stroff + strx:end].decode())
            return found
        offset += size
    return set()


def main(base_path, test_path, old_path=None):
    base = read_archive(Path(base_path).read_bytes())
    test = read_archive(Path(test_path).read_bytes())
    old = read_archive(Path(old_path).read_bytes()) if old_path else None
    union = set()
    for _, _, binary in base.values():
        union |= imports(binary)
    print(f"{Path(base_path).name}: {len(base)} kexts, {len(union)} distinct imports in all; "
          f"{Path(test_path).name}: {len(test)} kexts")
    differing = []
    for ident in sorted(set(base) | set(test)):
        if ident not in base or ident not in test:
            print(f"  {ident}: only in {'TEST' if ident in test else 'BASE'}")
            differing.append(ident)
            continue
        _, bp, bb = base[ident]
        _, tp, tb = test[ident]
        same = (bp, bb) == (tp, tb)
        print(f"  {ident.rsplit('.', 1)[1]:22s} plist {md5(bp)[:8]} {md5(tp)[:8]}  "
              f"executable {md5(bb)[:8]} {md5(tb)[:8]}  {'identical' if same else 'DIFFERS'}")
        if not same:
            differing.append(ident)
    ok = len(differing) == 1
    for ident in differing:
        if ident not in base or ident not in test:
            continue
        bi, ti = imports(base[ident][2]), imports(test[ident][2])
        added, dropped = sorted(ti - bi), sorted(bi - ti)
        outside = [s for s in added if s not in union]
        print(f"{ident}: executable {md5(test[ident][2])}, {len(ti)} imports "
              f"(base {len(bi)}); added {len(added)}, dropped {len(dropped)}, "
              f"added but in no kext of the base: {len(outside)}")
        for s in added:
            print(f"    + {s}")
        for s in dropped:
            print(f"    - {s}")
        ok = ok and not outside
        if old is not None and ident in old:
            same_old = old[ident][1:] == test[ident][1:]
            print(f"  against {Path(old_path).name}: plist and executable "
                  f"{'identical' if same_old else 'DIFFER'}; imports "
                  f"{'identical' if imports(old[ident][2]) == ti else 'DIFFER'}")
            ok = ok and same_old
    print("RESULT", "ok" if ok else "NOT ok")
    return 0 if ok else 1


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(*sys.argv[1:]))
