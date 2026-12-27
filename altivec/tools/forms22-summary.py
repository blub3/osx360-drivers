#!/usr/bin/env python3
"""Tables of the 22 trapping forms from a vecscan.py output folder (files.tsv, forms22.tsv, funcs.tsv).

    forms22-summary.py SCANDIR [SCANDIR...] > summary.md

Several folders are joined (a later folder's rows of the same path replace an earlier one's: the copies of the
files that differ on the Xbox). ppc slices only. Writes Markdown:
  1. per file: words of the 22, AltiVec words, functions holding the 22, the forms with counts
  2. per form: words and files
  3. the areas the lead named (text, Dock, QuickTime, vImage and vecLib, QuickDraw): each file's top functions
  4. files with a G4 or G5 slice (subtype 10, 11 or 100), which Tiger's dyld would pick on a 970-reported host
A count is static: words in the file, not executions.
"""
import os
import sys
from collections import defaultdict

TRAP22 = ('vmhaddshs vmhraddshs vmladduhm vmsumubm vmsummbm vmsumuhm vmsumuhs vmsumshm vmsumshs vmuleub vmulesb '
          'vmuleuh vmulesh vmuloub vmulosb vmulouh vmulosh vsum4ubs vsum4sbs vsum4shs vsum2sws vsumsws').split()

AREAS = [
    ('Text (CoreGraphics, ATS, the font and text libraries)',
     ('CoreGraphics.framework/', 'ATS.framework/', 'QD.framework/', 'HIServices.framework/', 'CoreText',
      'ATSServer', 'FontStreams', 'libFontParser', 'FontRegistry', 'HIToolbox.framework/', 'AppKit.framework/',
      'Foundation.framework/', 'libRIP', 'libCSync', 'ColorSync.framework/', 'ImageIO.framework/',
      'libJPEG', 'libPng', 'libTIFF', 'libGIF', 'libJP2')),
    ('The Dock and the window server', ('Dock.app/', 'WindowServer', 'QuartzCore.framework/', 'CoreImage',
                                        'OpenGL.framework/', 'libGL', 'GLEngine')),
    ('QuickTime and its decoders', ('QuickTime', 'Components/', 'CoreAudio', 'AudioToolbox', 'AudioUnit',
                                    'CoreVideo', 'DVD', 'Preview.app/')),
    ('vImage and vecLib (Accelerate)', ('vImage.framework/', 'vecLib.framework/', 'Accelerate.framework/')),
]


def short(p):
    parts = p.split('/')
    name = parts[-1]
    for i in range(len(parts) - 1, -1, -1):
        q = parts[i]
        for suf in ('.framework', '.app', '.component', '.bundle', '.plugin', '.qtx', '.dylib'):
            if q.endswith(suf) and q[:-len(suf)] != name and i != len(parts) - 1:
                return name + ' (' + q + ')'
    return name


def owner(p):
    third = ('/Applications/Aquafox.app', '/Applications/Art Directors Toolkit', '/Applications/GraphicConverter',
             '/Applications/OmniGraffle.app', '/Applications/OmniOutliner.app', '/Applications/Toast',
             '/Applications/Quake 3', '/Library/Printers')
    for t in third:
        if p.startswith(t):
            return 'other'
    if p.startswith('/Applications/') or p.startswith('/Library/'):
        return 'app'
    return 'system'


def main():
    files, f22, funcs = {}, {}, {}
    for d in sys.argv[1:]:
        rows = defaultdict(list)
        for line in open(os.path.join(d, 'files.tsv')):
            if line.startswith('#'):
                continue
            c = line.rstrip('\n').split('\t')
            if c[2] != 'ppc':
                continue
            rows[c[0]].append(c)
        for p, rs in rows.items():
            files[p] = rs
        got = defaultdict(lambda: defaultdict(int))
        for line in open(os.path.join(d, 'forms22.tsv')):
            if line.startswith('#'):
                continue
            path, sl, fn, form, n = line.rstrip('\n').split('\t')
            if sl == 'ppc':
                got[path][(fn, form)] += int(n)
        for p in rows:
            f22[p] = got.get(p, {})
        fx = defaultdict(dict)
        for line in open(os.path.join(d, 'funcs.tsv')):
            if line.startswith('#'):
                continue
            c = line.rstrip('\n').split('\t')
            if c[1] == 'ppc':
                fx[c[0]][c[2]] = c
        for p in rows:
            funcs[p] = fx.get(p, {})

    per_file = []
    for p, rs in files.items():
        t22 = sum(int(r[7]) for r in rs)
        av = sum(int(r[5]) for r in rs)
        if t22 == 0:
            continue
        forms = defaultdict(int)
        fns = defaultdict(int)
        for (fn, form), n in f22[p].items():
            forms[form] += n
            fns[fn] += n
        per_file.append((t22, av, p, forms, fns, [r[3] for r in rs]))
    per_file.sort(key=lambda x: (-x[0], x[2]))

    nall = len(files)
    print('# The 22 trapping forms in the files read (static counts, ppc slices)\n')
    print('Files read: %d (ppc slices). With words of the 22: %d. Words of the 22 in all: %d.\n' % (
        nall, len(per_file), sum(x[0] for x in per_file)))
    for cls, title in (('system', 'Tiger\'s system (/System, /usr, /bin, /sbin)'),
                       ('app', 'Apple\'s applications and /Library (as on the G5\'s Tiger volume)'),
                       ('other', 'Other makers\' programs (not Tiger\'s code; for completeness)')):
        sel = [x for x in per_file if owner(x[2]) == cls]
        print('## 1%s. Per file: %s\n' % ({'system': 'a', 'app': 'b', 'other': 'c'}[cls], title))
        print('%d files, %d words of the 22.\n' % (len(sel), sum(x[0] for x in sel)))
        print('| File | Words of the 22 | AltiVec words | Functions with the 22 | Forms (words) | Path |')
        print('|---|---:|---:|---:|---|---|')
        for t22, av, p, forms, fns, subs in sel:
            fs = ', '.join('%s %d' % (k, v) for k, v in sorted(forms.items(), key=lambda kv: (-kv[1], kv[0])))
            print('| %s | %d | %d | %d | %s | `%s` |' % (short(p), t22, av, len(fns), fs, p))
        print()

    print('## 2. Per form (Tiger\'s system and Apple\'s applications)\n')
    print('| Form | Words | Files |')
    print('|---|---:|---:|')
    tot = defaultdict(int)
    nf = defaultdict(int)
    for t22, av, p, forms, fns, subs in per_file:
        if owner(p) == 'other':
            continue
        for k, v in forms.items():
            tot[k] += v
            nf[k] += 1
    for k in sorted(TRAP22, key=lambda k: (-tot[k], k)):
        print('| `%s` | %d | %d |' % (k, tot[k], nf[k]))
    print()

    print('## 3. The areas named by the lead: the functions with the most words of the 22\n')
    print('Up to 8 functions per file. "cap" marks a function that itself reads the AltiVec capability '
          '(the comm page word or byte, or Gestalt \'ppcf\'). A function is the symbol before the word; '
          '"(none)" is a stripped file.\n')
    for title, keys in AREAS:
        sel = [x for x in per_file if owner(x[2]) != 'other' and any(k in x[2] for k in keys)]
        print('### %s\n' % title)
        if not sel:
            print('No file of this area holds a word of the 22.\n')
            continue
        print('| File | Function | Words of the 22 | Forms |')
        print('|---|---|---:|---|')
        for t22, av, p, forms, fns, subs in sel:
            top = sorted(fns.items(), key=lambda kv: (-kv[1], kv[0]))[:8]
            for fn, n in top:
                fforms = sorted(((form, c) for (f, form), c in f22[p].items() if f == fn), key=lambda kv: -kv[1])
                c = funcs[p].get(fn)
                cap = c is not None and (int(c[7]) or int(c[9]) or int(c[10]))
                print('| %s | `%s`%s | %d | %s |' % (short(p), fn, ' (cap)' if cap else '', n,
                                                     ', '.join('%s %d' % fc for fc in fforms)))
            if len(fns) > 8:
                rest = sum(sorted(fns.values(), reverse=True)[8:])
                print('| %s | %d other functions | %d | |' % (short(p), len(fns) - 8, rest))
        print()

    print('## 4. Files with a G4 or G5 slice\n')
    print('Subtype 10 (7400), 11 (7450) or 100 (970) in a ppc slice. Tiger\'s dyld picks such a slice of a fat '
          'library on a host that reports 100, in the order 970, 7450, 7400, 750, ALL.\n')
    g = [(p, rs) for p, rs in sorted(files.items()) if any(r[3] in ('10', '11', '100') for r in rs)]
    if not g:
        print('None.\n')
    else:
        print('| Path | Slices (subtype: words of the 22) |')
        print('|---|---|')
        for p, rs in g:
            print('| `%s` | %s |' % (p, ', '.join('%s: %s' % (r[3], r[7]) for r in rs)))
        print()


main()
