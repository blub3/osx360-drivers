#!/usr/bin/env python3
"""qd0-parse.py: QD0's count (docs/ALTIVEC-TO-DEFAULT.md, section 10) from crash reports already cut on the Xbox.

Usage: python3 -I qd0-parse.py CUT.txt

CUT.txt is what tools/qd0-look.sh fetches: parts after a line "=== FILE <n> <basename>", each a Tiger
crash log (entries separated by a line of asterisks). For each entry with EXC_BAD_INSTRUCTION it prints
one "E" line: file, date, command, the codes, the crashed thread's frame 0 (image, address, symbol), and
that image's path from the entry's binary images (for the G5 half, tools/qd0-g5word.py).
Then one "C" line per (command, image, symbol) with its count, and a "T" line with the totals.
Only these parsed fields are printed: no path, no host, no other line of the reports.
An entry it cannot read (not one Exception line, or no crashed frame 0) is counted as unread, never dropped.
"""
import re
import sys

STAR = re.compile(r'^\*{10,}\s*$', re.M)


def entries(text):
    """(file, entry text) for every entry of every part."""
    out = []
    parts = re.split(r'^=== FILE (\d+ .+?)\s*$', text, flags=re.M)
    # parts: [before, name1, body1, name2, body2, ...]
    for i in range(1, len(parts) - 1, 2):
        name, body = parts[i], parts[i + 1]
        for e in STAR.split(body):
            if e.strip():
                out.append((name, e))
    return out


def field(e, key):
    m = re.search(r'^' + re.escape(key) + r':\s*(\S.*?)\s*$', e, re.M)
    return m.group(1) if m else None


def frame0(e):
    ls = e.split('\n')
    for i, line in enumerate(ls):
        if re.match(r'^Thread \d+ Crashed:', line):
            for nxt in ls[i + 1:i + 3]:
                m = re.match(r'^0\s+(\S+)\s+(0x[0-9a-fA-F]+)\s+(\S.*?)\s*$', nxt)
                if m:
                    return m.group(1), m.group(2), m.group(3)
            return None
    return None


def image_path(e, image):
    """The path of IMAGE in the entry's binary images, or '?'."""
    for line in e.split('\n'):
        m = re.match(r'^\s*0x[0-9a-fA-F]+\s*-\s*0x[0-9a-fA-F]+\s+(\S+)(.*)$', line)
        if m and m.group(1) == image:
            rest = m.group(2)
            if '\t' in rest:
                return rest.split('\t')[-1].strip() or '?'
            k = rest.find(' /')
            return rest[k + 1:].strip() if k >= 0 else '?'
    return '?'


def main(argv):
    if len(argv) != 2:
        print(__doc__.strip().split('\n')[2])
        return 2
    try:
        text = open(argv[1], errors='replace').read()
    except OSError as e:
        print('T\tFAIL\t%s' % e)
        return 1
    ends = re.findall(r'^=== END (\d+)\s*$', text, re.M)
    nfiles = len(re.findall(r'^=== FILE ', text, re.M))
    if len(ends) != 1 or int(ends[0]) != nfiles:
        print('T\tFAIL\tnot complete: %d "=== END" lines (%s) for %d files' % (len(ends), ' '.join(ends), nfiles))
        return 1
    text = re.sub(r'^=== END \d+\s*$', '', text, flags=re.M)
    allx = entries(text)
    bad, unread, counts = 0, 0, {}
    for name, e in allx:
        excs = re.findall(r'^Exception:\s*(EXC_[A-Z_]+)', e, re.M)
        if len(excs) != 1:
            unread += 1
            continue
        if excs[0] != 'EXC_BAD_INSTRUCTION':
            continue
        fr = frame0(e)
        if fr is None:
            unread += 1
            continue
        bad += 1
        cmd = field(e, 'Command') or '?'
        date = field(e, 'Date/Time') or '?'
        codes = field(e, 'Codes') or ', '.join(re.findall(r'^Code\[\d\]:\s*(\S+)', e, re.M)) or '?'
        codes = codes[:60]
        print('E\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s' % (name, date, cmd, codes, fr[0], fr[1], fr[2],
                                                  image_path(e, fr[0])))
        sym = re.sub(r'\s*\+\s*\d+$', '', fr[2])
        counts[(cmd, fr[0], sym)] = counts.get((cmd, fr[0], sym), 0) + 1
    for (cmd, img, sym), n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])):
        print('C\t%d\t%s\t%s\t%s' % (n, cmd, img, sym))
    print('T\tentries %d\tEXC_BAD_INSTRUCTION %d\tunread %d\tfiles %d' % (len(allx), bad, unread, nfiles))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
