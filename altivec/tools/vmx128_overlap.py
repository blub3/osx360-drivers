#!/usr/bin/env python3
"""Do published VMX128 encodings overlap an AltiVec encoding of the list?

    vmx128_overlap.py instructions.tsv

For the source study (VMX128-SOURCES.md). Nothing here was measured: the
VMX128 patterns below are copied from two published tables, and whether the
console decodes like them is not known.

  PATCH   Sebastian Biallas, "[PATCH] Support VMX128 Instruction for PowerPC",
          binutils mailing list, 2007-03-08, patch3.txt (ppc-opc.c):
          https://sourceware.org/pipermail/binutils/attachments/20070308/6edb5bb8/attachment-0002.txt
          All its entries with primary opcode 4. Its other entries have primary
          opcode 5 or 6, which no line of the list uses (checked below).
  XENIA   xenia-project/xenia, src/xenia/cpu/ppc/ppc_opcode_table_gen.cc,
          commit 95a5c3ee25: the eight left/right loads and stores and
          dcbz128, primary opcode 31.

A pattern is (value, mask) on the 32-bit instruction word. Two patterns overlap
if some word matches both: ((v1 ^ v2) & m1 & m2) == 0.
"""
import sys

OP = lambda n: n << 26
OPMASK = 0x3F << 26

# PATCH: name, the patch's macro, its second argument.
# VX128_5(op, xop) = OP(op) | (xop & 0x10),   mask VX(0x3f, 0x10)
# VX128_1(op, xop) = OP(op) | (xop & 0x7f3),  mask VX(0x3f, 0x7f3)
PATCH = [('vsldoi128', 0x10, 16)] + [(n, 0x7F3, x) for n, x in (
    ('lvsl128', 3), ('lvsr128', 67), ('lvewx128', 131), ('lvx128', 195),
    ('stvewx128', 387), ('stvx128', 451), ('lvxl128', 707), ('stvxl128', 963),
    ('lvlx128', 1027), ('lvrx128', 1091), ('stvlx128', 1283), ('stvrx128', 1347),
    ('lvlxl128', 1539), ('lvrxl128', 1603), ('stvlxl128', 1795), ('stvrxl128', 1859))]

# XENIA: name, base word. X form: the mask is the opcode and bits 21 to 31;
# dcbz128 is the dcbz word with bit 10 set, so that bit is in its mask.
XENIA = [('lvlx', 0x7C00040E), ('lvlxl', 0x7C00060E), ('lvrx', 0x7C00044E), ('lvrxl', 0x7C00064E),
         ('stvlx', 0x7C00050E), ('stvlxl', 0x7C00070E), ('stvrx', 0x7C00054E), ('stvrxl', 0x7C00074E),
         ('dcbz128', 0x7C2007EC)]

# The list's forms: which bits of the word the manual's figure fixes.
FORM_MASK = {'VX': 0x7FF, 'VXR': 0x3FF, 'VA': 0x3F, 'X': 0x7FF}


def main():
    if len(sys.argv) != 2:
        sys.stderr.write(__doc__)
        return 2
    vmx128 = [(n, OP(4) | (x & m), OPMASK | m, 'PATCH') for n, m, x in PATCH]
    vmx128 += [(n, w, OPMASK | 0x7FF | (0x00200000 if n == 'dcbz128' else 0), 'XENIA') for n, w in XENIA]
    rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[1]) if not l.startswith('#')]
    primaries = sorted(set(int(r[2]) for r in rows))
    overlaps = 0
    for r in rows:
        name, form, primary, xo = r[0], r[1], int(r[2]), int(r[3])
        value = OP(primary) | (xo << 1 if form == 'X' else xo)
        mask = OPMASK | FORM_MASK[form]
        for n, v, m, src in vmx128:
            if (value ^ v) & mask & m == 0:
                overlaps += 1
                print('OVERLAP: %s (%08x/%08x) and %s (%08x/%08x, %s)' % (name, value, mask, n, v, m, src))
    print('%d lines of the list, primary opcodes %s' % (len(rows), ' and '.join(map(str, primaries))))
    print('%d VMX128 patterns with primary opcode 4 or 31 (%d PATCH, %d XENIA)' % (len(vmx128), len(PATCH), len(XENIA)))
    print('%d overlaps' % overlaps)
    if primaries != [4, 31]:
        print('The list uses another primary opcode: the patterns above are not enough.')
        return 1
    return 1 if overlaps else 0


if __name__ == '__main__':
    sys.exit(main())
