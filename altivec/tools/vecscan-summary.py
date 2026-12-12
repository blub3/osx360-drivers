#!/usr/bin/env python3
# vecscan-summary.py: the tables of vecscan.py's output (files.tsv, funcs.tsv)
# for one or two volumes.
#
#   vecscan-summary.py LEO_DIR [TIGER_DIR]  > summary.md
#
# Per file (the ppc slice; ppc64 in its own columns) and per function class:
#   guarded   the function itself reads the capability word or byte (read)
#   helper    saveVEC/restVEC/save_world/rest_world: the register save
#             routines, called from functions that use vectors (inferred)
#   marked    a name that marks a vector variant (inferred: chosen at run time)
#   copy      none of these, and every AltiVec word is lvx, lvxl, stvx, stvxl or
#             vxor/vor with vA = vB: the compiler's copy or clear of memory in an
#             ordinary function (inferred): possibly reached without a check
#   plain     none of these, with other vector work: possibly reached without a check
#   nosym     no symbol before the word (stripped): unknown

import sys, os, collections

HELPERS = ('saveVEC', 'restVEC', 'save_world', 'rest_world', 'eh_rest_world')


def load(d):
    files, funcs = {}, collections.defaultdict(list)
    for line in open(os.path.join(d, 'files.tsv')):
        if line.startswith('#'):
            continue
        f = line.rstrip('\n').split('\t')
        files[(f[0], f[2])] = f
    for line in open(os.path.join(d, 'funcs.tsv')):
        if line.startswith('#'):
            continue
        f = line.rstrip('\n').split('\t')
        funcs[(f[0], f[1])].append(f)
    return files, funcs


def classify(fl):
    c = collections.Counter()
    w = collections.Counter()
    for f in fl:
        av = int(f[3])
        if not av:
            continue
        name = f[2]
        if int(f[7]) or int(f[9]) or int(f[10]):
            k = 'guarded'
        elif name.startswith(HELPERS) or name.lstrip('_').startswith(HELPERS):
            k = 'helper'
        elif f[11] == 'y':
            k = 'marked'
        elif name == '(none)':
            k = 'nosym'
        elif int(f[12]) == av:
            k = 'copy'
        else:
            k = 'plain'
        c[k] += 1
        w[k] += av
    return c, w


def main():
    leo = load(sys.argv[1])
    tig = load(sys.argv[2]) if len(sys.argv) > 2 else None
    files, funcs = leo
    paths = sorted(set(p for (p, s) in files))
    print('| file | kind | ppc sub | words | AltiVec | of the 35 | of the 22 | VRSAVE | functions: copy / plain / marked / helper / guarded / nosym | AltiVec words in copy, plain, nosym functions | cap reads (word, test, byte, ppcf) | sysctl | ppc64 AltiVec | Tiger AltiVec |')
    print('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
    tot = collections.Counter()
    for p in paths:
        f = files.get((p, 'ppc'))
        if f is None:
            continue
        c, w = classify(funcs.get((p, 'ppc'), []))
        f64 = files.get((p, 'ppc64'))
        t = '-'
        if tig:
            tf = tig[0].get((p, 'ppc'))
            t = tf[5] if tf else 'absent'
        tot['files'] += 1
        tot['words'] += int(f[4])
        tot['av'] += int(f[5])
        tot['emu'] += int(f[6])
        tot['trap22'] += int(f[7])
        unw = w['copy'] + w['plain'] + w['nosym']
        tot['plainw'] += unw
        tot['copyw'] += w['copy']
        tot['copyf'] += c['copy']
        if int(f[5]):
            tot['avfiles'] += 1
        if unw:
            tot['plainfiles'] += 1
        if c['copy']:
            tot['copyfiles'] += 1
        print('| %s | %s | %s | %s | %s | %s | %s | %s | %d / %d / %d / %d / %d / %d | %d | %s, %s, %s, %s | %s | %s | %s |' % (
            p, f[1], f[3], f[4], f[5], f[6], f[7], f[9],
            c['copy'], c['plain'], c['marked'], c['helper'], c['guarded'], c['nosym'], unw,
            f[13], f[14], f[15], f[16], f[17], f64[5] if f64 else '-', t))
    print()
    print('Totals (ppc slices): %(files)d files, %(words)d instruction words, %(av)d AltiVec words '
          '(%(emu)d of the 35 set forms, %(trap22)d of the 22 that trap), %(avfiles)d files with AltiVec words, '
          '%(plainfiles)d files with words in copy, plain or unnamed functions (%(plainw)d words); '
          '%(copyfiles)d files with copy functions (%(copyf)d functions, %(copyw)d words).' % tot)


if __name__ == '__main__':
    main()
