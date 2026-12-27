#!/usr/bin/env python3
"""Builds instructions.tsv from the text of the AltiVec manual pages.

Source: chapter 6 ("AltiVec Instructions") of the "AltiVec Technology
Programming Environments Manual", as it is bound into PPCISA.pdf of Apple's
"PowerPC Help" (Shark 4.7.0, CHUD) on the G5:

  /Library/Application Support/Shark/Helpers/PowerPC Help.app/Contents/Resources/PPCISA.pdf

The text is extracted on the G5 with pdftext.py. This script reads that text
and writes one line per instruction page: the mnemonic, the form, the opcode
numbers of the encoding figure, the operands, and the page.

    extract_list.py ppcisa.txt > instructions.tsv

Two columns are not read from the manual's encoding figure and are marked so
in the file's header: "imm" (the range of the immediate that the test uses)
and "test" (which kind of test the program runs).
"""
import re
import sys

# The range of the immediate operand that is tested. Where it comes from:
#   element index of a splat: the page's pseudocode takes element UIMM of vB,
#     and vB has 16 bytes, 8 half words or 4 words;
#   conversions and splat-immediate: the whole 5-bit field of the figure;
#   vsldoi: the 4-bit SH field of the figure;
#   STRM: "Range for STRM is 0-3" (page 6-10).
IMM = {
    'vspltb': '0..15', 'vsplth': '0..7', 'vspltw': '0..3',
    'vcfsx': '0..31', 'vcfux': '0..31', 'vctsxs': '0..31', 'vctuxs': '0..31',
    'vspltisb': '-16..15', 'vspltish': '-16..15', 'vspltisw': '-16..15',
    'vsldoi': '0..15',
    'dst': '0..3', 'dstst': '0..3', 'dss': '0..3',
}

# The kind of test (this project's choice, see README.md).
FP = {'vaddfp', 'vsubfp', 'vmaxfp', 'vminfp', 'vmaddfp', 'vnmsubfp',
      'vcmpbfp', 'vcmpeqfp', 'vcmpgefp', 'vcmpgtfp',
      'vrfim', 'vrfin', 'vrfip', 'vrfiz'}
TEST = {
    'vrefp': 'fpest', 'vrsqrtefp': 'fpest', 'vexptefp': 'fpest', 'vlogefp': 'fpest',
    'vcfsx': 'fx2fp', 'vcfux': 'fx2fp', 'vctsxs': 'fp2fx', 'vctuxs': 'fp2fx',
    'vsl': 'bitshift', 'vsr': 'bitshift',
    'lvx': 'load', 'lvxl': 'load',
    'lvebx': 'loadelem', 'lvehx': 'loadelem', 'lvewx': 'loadelem',
    'lvsl': 'lvs', 'lvsr': 'lvs',
    'stvx': 'store', 'stvxl': 'store', 'stvebx': 'store', 'stvehx': 'store', 'stvewx': 'store',
    'dst': 'stream', 'dstst': 'stream', 'dss': 'streamstop',
    'mfvscr': 'vscr', 'mtvscr': 'vscr',
}


def main():
    text = open(sys.argv[1], encoding='utf-8').read().replace('ﬁ', 'fi').replace('ﬂ', 'fl')
    parts = re.split(r'=====PAGE (\d+)=====\n', text)
    pages = {int(parts[i]): parts[i + 1] for i in range(1, len(parts), 2)}
    rows = []
    for p in sorted(pages):
        lines = [l.strip() for l in pages[p].split('\n')]
        if not any(l.startswith('AltiVec Instruction Set') for l in lines):
            continue
        m = re.search(r'\b(6-\d+)\b', lines[0])
        pem = m.group(1)
        k = [i for i, l in enumerate(lines) if l.startswith('AltiVec Instruction Set')][0]
        # The encoding figure: a line of fields and under it the bit numbers.
        enc = [lines[i] for i in range(len(lines) - 1)
               if re.match(r'^(04|31)\s', lines[i]) and re.match(r'^0 5 6', lines[i + 1])]
        if not enc:
            continue            # second page of an instruction: figures only
        assert len(enc) == 1, (p, enc)
        title = lines[k + 2]
        syn = lines[k + 3]
        m = re.match(r'^(\S+)\s+(.*?)\s*(\([^)]*\))?\s*Form:?\s*(\w+)\s*$', syn)
        assert m, (p, syn)
        mnem, operands, form = m.group(1), m.group(2).replace(' ', ''), m.group(4)
        head = lines[k + 1].split()
        # The page heading names the instruction twice; record forms end in "x".
        assert head[0] == head[1] and head[0] in (mnem, mnem + 'x'), (p, head, mnem)
        f = enc[0].split()
        primary = int(f[0])
        variant = '-'
        if primary == 4:
            xo = int(f[-1])
            if 'Rc' in f:
                assert form == 'VXR' and f[-2] == 'Rc'
                variant = 'rc'
                assert lines[k + 4].startswith(mnem + '.'), (p, lines[k + 4])
        else:
            assert primary == 31 and f[-1] == '0', (p, f)
            xo = int(f[-2])
            if f[1] == 'T':
                variant = 't'
                assert lines[k + 4].startswith(mnem + 't '), (p, lines[k + 4])
            elif f[1] == 'A':
                variant = 'a'
                assert lines[k + 4].startswith('dssall'), (p, lines[k + 4])
        if mnem in FP:
            test = 'fp'
        else:
            test = TEST.get(mnem, 'int')
        rows.append((mnem, form, primary, xo, operands, variant, IMM.get(mnem, '-'), test, pem, p, title, enc[0]))

    out = sys.stdout
    out.write('# AltiVec instruction list. One line per instruction page of the source.\n')
    out.write('# Source: "AltiVec Technology Programming Environments Manual", chapter 6, as bound into\n')
    out.write('#   PPCISA.pdf of Apple\'s "PowerPC Help" (Shark 4.7.0) on the G5. Written by tools/extract_list.py.\n')
    out.write('# Read from the source: mnemonic, form, primary, xo, operands, variant, pem_page, pdf_page, title, figure.\n')
    out.write('#   primary, xo: the first and the last opcode number of the page\'s encoding figure (decimal).\n')
    out.write('#   variant: rc = the page also gives a record form "<mnemonic>." (Rc = 1);\n')
    out.write('#            t = also "<mnemonic>t" (T = 1); a = also "dssall" (A = 1); - = none.\n')
    out.write('#   pem_page: the manual\'s page number. pdf_page: the page index in PPCISA.pdf, from 0.\n')
    out.write('#   title: as printed, with the manual\'s own printing errors. figure: the encoding figure\'s field line.\n')
    out.write('# Not read from the source (this project\'s choice, see README.md): imm, test.\n')
    out.write('#mnemonic\tform\tprimary\txo\toperands\tvariant\timm\ttest\tpem_page\tpdf_page\ttitle\tfigure\n')
    for r in rows:
        out.write('\t'.join(str(x) for x in r) + '\n')
    sys.stderr.write('%d instruction pages, %d mnemonic forms\n' % (
        len(rows), len(rows) + sum(1 for r in rows if r[5] != '-')))


if __name__ == '__main__':
    main()
