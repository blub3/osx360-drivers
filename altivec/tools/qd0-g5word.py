#!/usr/bin/env python3
"""qd0-g5word.py: QD0's G5 half (docs/ALTIVEC-TO-DEFAULT.md, section 10).

Usage: python3 -I qd0-g5word.py IMAGEPATH SYMBOL OFFSET
       python3 -I qd0-g5word.py --otool FILE SYMBOL OFFSET    (FILE: otool's output, saved; no SSH)

IMAGEPATH and "SYMBOL + OFFSET" come from an "E" line of qd0-parse.py. This reads the word at SYMBOL + OFFSET
in the G5's copy of Tiger (the volume in $TIGER_VOL, default "/Volumes/Macintosh HD Tiger"; 3,298 of the
Xbox's 3,301 files have the G5's MD5), by `otool -arch ppc -tv -p SYMBOL` over SSH, and prints one W line:
the image, the place, the address, the instruction, and its kind: TRAP22 (one of the 22 forms that trap
on the Xenon), vector (another AltiVec word), or scalar. It fails when the symbol is not found or the
offset lies past the function (another label comes first). It compares no MD5: that is for the caller.
"""
import os
import re
import shlex
import subprocess
import sys

TRAP22 = set('vmhaddshs vmhraddshs vmladduhm vmsumubm vmsummbm vmsumuhm vmsumuhs vmsumshm vmsumshs vmuleub '
             'vmulesb vmuleuh vmulesh vmuloub vmulosb vmulouh vmulosh vsum4ubs vsum4sbs vsum4shs vsum2sws '
             'vsumsws'.split())
VECTOR = re.compile(r'^(v[a-z]|lvx|stvx|lve|stve|lvs|mfvscr|mtvscr|dst|dss)')


def word(lines, symbol, offset):
    """(address, mnemonic, operands) of the word at symbol + offset, or an error text."""
    start = None
    for i, line in enumerate(lines):
        if line.strip() == symbol + ':':
            start = i
            break
    if start is None:
        return 'symbol %s not found' % symbol
    want, n = offset // 4, 0
    for line in lines[start + 1:]:
        if re.match(r'^\S+:\s*$', line):
            return 'offset %d is past %s (label %s first)' % (offset, symbol, line.strip())
        m = re.match(r'^([0-9a-fA-F]{8})\s+(\S+)\s*(.*)$', line)
        if not m:
            continue
        if n == want:
            return (m.group(1), m.group(2), m.group(3).strip())
        n += 1
    return 'offset %d is past the end of the output' % offset


def main(argv):
    args = argv[1:]
    saved = None
    if args and args[0] == '--otool':
        if len(args) != 5:
            print(__doc__.strip().split('\n')[2])
            return 2
        saved, args = args[1], args[2:]
    if len(args) != 3 or not re.match(r'^\d+$', args[2]) or int(args[2]) % 4:
        print(__doc__.strip().split('\n')[2])
        print('OFFSET: a whole number of bytes, a multiple of 4')
        return 2
    image, symbol, offset = args[0], args[1], int(args[2])
    if saved:
        try:
            text = open(saved, errors='replace').read()
        except OSError as e:
            print('W\tFAIL\t%s' % e)
            return 1
    else:
        vol = os.environ.get('TIGER_VOL', '/Volumes/Macintosh HD Tiger')
        cmd = 'otool -arch ppc -tv -p %s %s' % (shlex.quote(symbol), shlex.quote(vol + image))
        try:
            text = subprocess.run(['ssh', '-o', 'IgnoreUnknown=UseKeychain', '-o', 'BatchMode=yes', 'g5', cmd],
                                  capture_output=True, text=True, timeout=120).stdout
        except (OSError, subprocess.TimeoutExpired) as e:
            print('W\tFAIL\t%s' % e)
            return 1
    r = word(text.split('\n'), symbol, offset)
    if isinstance(r, str):
        print('W\tFAIL\t%s\t%s + %d\t%s' % (image, symbol, offset, r))
        return 1
    addr, mn, ops = r
    kind = 'TRAP22' if mn in TRAP22 else ('vector' if VECTOR.match(mn) else 'scalar')
    print('W\t%s\t%s + %d\t%s\t%s %s\t%s' % (image, symbol, offset, addr, mn, ops, kind))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
