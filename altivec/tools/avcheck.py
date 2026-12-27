#!/usr/bin/env python3
"""Checks an avtest output of the G5 against criteria R1 to R4 of LOG.md.

    avcheck.py instructions.tsv OUTPUT

R1  the end line counts the file's non-comment lines
R2  every mnemonic form has a result line; every immediate value of the list
    has a line; every floating-point form has nj=0 and nj=1 lines; every line
    of a record form has cr6=; every line with a vector result has sat=
R3  the stubs line says changed=0
R4  exactly two TRAP lines, the two self-tests; no side effect on any line

Exit status 0 if all pass.
"""
import re
import sys

FP_TESTS = ('fp', 'fpest', 'fx2fp', 'fp2fx')
SIDE = re.compile(r' (vscr=|vscrhi=|cr=|a!=|b!=|c!=|d!=|ra[+-]|rb[+-])')


def main():
    tsv, path = sys.argv[1], sys.argv[2]
    forms = {}      # mnemonic form -> (imm values or None, test, record form)
    for line in open(tsv):
        if line.startswith('#') or not line.strip():
            continue
        c = line.rstrip('\n').split('\t')
        mnem, variant, imm, test = c[0], c[5], c[6], c[7]
        values = None
        if imm != '-':
            lo, hi = imm.split('..')
            values = set(range(int(lo), int(hi) + 1))
        forms[mnem] = (values, test, False)
        if variant == 'rc':
            forms[mnem + '.'] = (values, test, True)
        elif variant == 't':
            forms[mnem + 't'] = (values, test, False)
        elif variant == 'a':
            forms['dssall'] = (None, test, False)

    seen = {m: {'n': 0, 'imm': set(), 'nj': set(), 'nocr6': 0, 'nosat': 0} for m in forms}
    count, end, changed, traps, side, unknown = 0, None, None, [], [], set()
    for line in open(path):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        count += 1
        word = line.split()[0]
        if word == 'end':
            end = dict(f.split('=') for f in line.split()[1:])
        elif word == 'stubs':
            changed = dict(f.split('=') for f in line.split()[1:]).get('changed')
        if ' > ' not in line and ' ~ ' not in line:
            continue
        key, value = re.split(r' [>~] ', line, 1)
        if value.startswith('TRAP'):
            traps.append(line)
        if word in ('pre', 'selftest'):
            continue
        if word not in seen:
            unknown.add(word)
            continue
        s = seen[word]
        s['n'] += 1
        fields = dict(f.split('=', 1) for f in key.split()[1:] if '=' in f)
        if 'i' in fields:
            s['imm'].add(int(fields['i']))
        if 'nj' in fields:
            s['nj'].add(fields['nj'])
        if forms[word][2] and ' cr6=' not in value:
            s['nocr6'] += 1
        if (value.startswith('d=') or value.startswith('mem=')) and ' sat=' not in value \
                and word != 'mfvscr':
            s['nosat'] += 1
        v = value
        if word == 'mtvscr':            # there vscr= is the result
            v = v.replace('vscr=', 'result=', 1)
        if SIDE.search(' ' + v):
            side.append(line)

    ok = True

    def result(name, passed, text):
        nonlocal ok
        ok = ok and passed
        print('%s %s: %s' % (name, 'pass' if passed else 'FAIL', text))

    result('R1', end is not None and int(end.get('lines', -1)) == count,
           'end line %s, %d non-comment lines in the file' % (end, count))
    no_line = [m for m in forms if seen[m]['n'] == 0]
    no_imm = [m for m in forms if forms[m][0] is not None and seen[m]['imm'] != forms[m][0]]
    no_nj = [m for m in forms if forms[m][1] in FP_TESTS and seen[m]['nj'] != {'0', '1'}]
    nj_int = [m for m in forms if forms[m][1] not in FP_TESTS and seen[m]['nj']]
    no_cr6 = [m for m in forms if seen[m]['nocr6']]
    no_sat = [m for m in forms if seen[m]['nosat']]
    nimm = sum(1 for m in forms if forms[m][0] is not None)
    nfp = sum(1 for m in forms if forms[m][1] in FP_TESTS)
    nrc = sum(1 for m in forms if forms[m][2])
    result('R2', not (no_line or no_imm or no_nj or nj_int or no_cr6 or no_sat or unknown),
           '%d of %d forms have result lines; %d of %d forms with an immediate have every value; '
           '%d of %d floating-point forms have nj=0 and nj=1; %d of %d record forms have cr6= on every line; '
           '%d forms lack sat= on a line; %d names are not in the list'
           % (len(forms) - len(no_line), len(forms), nimm - len(no_imm), nimm, nfp - len(no_nj), nfp,
              nrc - len(no_cr6), nrc, len(no_sat), len(unknown)))
    for label, names in (('no line', no_line), ('immediate values missing', no_imm), ('nj missing', no_nj),
                         ('nj on an integer form', nj_int), ('cr6 missing', no_cr6), ('sat missing', no_sat),
                         ('not in the list', sorted(unknown))):
        if names:
            print('   %s: %s' % (label, ' '.join(names)))
    result('R3', changed == '0', 'stubs changed=%s' % changed)
    expected = ['selftest illegal > TRAP ILL at=insn', 'selftest badaddr > TRAP MEM at=insn']
    result('R4', traps == expected and not side,
           '%d TRAP lines (%s), %d lines with a side effect' % (len(traps), '; '.join(traps), len(side)))
    for line in side[:10]:
        print('   ' + line)
    print('%d result lines, %d lines in all' % (sum(s['n'] for s in seen.values()), count))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
