#!/usr/bin/env python3
# q3scan-summary.py: q3scan's out.tsv as the answer: per executable of the game the 22 forms and the AltiVec
# words in all; then the system libraries they load with their counts, and beside them the G5 census of
# Tiger (files-tiger.tsv of vecscan.py) where it has the file.
#   q3scan-summary.py OUT_TSV [CENSUS_FILES_TSV ...]
import sys

rows, deps, T, other = [], {}, None, []
for line in open(sys.argv[1]):
    f = line.rstrip('\n').split('\t')
    if f[0] == 'T':
        T = f[1:]
    elif f[0] in ('F', 'L'):
        keys = 'words av trap22 emu stream moves vrsave op4_other cap_word cap_test cap_byte ppcf'.split()
        r = dict(zip(keys, map(int, f[5:17])))
        r.update(tag=f[0], path=f[1], kind=f[2], slice=f[3], sysctl=f[17], t22=dict(zip(T, map(int, f[18:40]))))
        rows.append(r)
    elif f[0] == 'D':
        deps.setdefault(f[1], []).append(f[2])
    else:
        other.append(line.rstrip('\n'))

census = {}
for path in sys.argv[2:]:
    for line in open(path):
        if line.startswith('#'):
            continue
        f = line.rstrip('\n').split('\t')
        if f[2] == 'ppc':
            census[f[0]] = (int(f[4]), int(f[5]), int(f[7]))

def forms(r):
    return ', '.join('%s %d' % (k, v) for k, v in r['t22'].items() if v) or '-'

def check(r):
    c = [k for k in ('cap_word', 'cap_test', 'cap_byte', 'ppcf') if r[k]]
    return ','.join(c + ([r['sysctl']] if r['sysctl'] != '-' else [])) or '-'

print('## The game\'s code files\n')
print('| File | Slice | Words | AltiVec words | Of the 22 | By form | AltiVec checks |')
print('|---|---|---:|---:|---:|---|---|')
for r in rows:
    if r['tag'] == 'F':
        print('| %s | %s | %d | %d | %d | %s | %s |' % (r['path'], r['slice'], r['words'], r['av'], r['trap22'],
                                                     forms(r), check(r)))
print('\n## System libraries they load (closure)\n')
print('| Library | Words | AltiVec words | Of the 22 | G5 census (words/AltiVec/22) |')
print('|---|---:|---:|---:|---|')
tot = [0, 0, 0]
for r in rows:
    if r['tag'] == 'L':
        c = census.get(r['path'])
        cs = '%d/%d/%d%s' % (c + ('' if c == (r['words'], r['av'], r['trap22']) else ' DIFFERS',)) if c else 'not in it'
        print('| %s | %d | %d | %d | %s |' % (r['path'], r['words'], r['av'], r['trap22'], cs))
        tot[0] += r['words']; tot[1] += r['av']; tot[2] += r['trap22']
print('| **all %d** | %d | %d | %d | |' % (len([r for r in rows if r['tag'] == 'L']), tot[0], tot[1], tot[2]))
print('\n## Loaded directly by the game\'s files\n')
for k in sorted(deps):
    if not k.startswith('/'):
        print('- %s: %s' % (k, ', '.join(deps[k])))
print('\n## Other lines\n')
for o in other:
    if not o.startswith('T'):
        print('    ' + o)
